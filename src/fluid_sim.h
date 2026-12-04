// === [OWNER: fluid-magma-specialist] ===
/* fluid_sim.h — RAM-Precompute #2: Real 3D Eulerian Vorticity-Confinement Navier-Stokes Fluid Solver.
 *
 * Simulates an incompressible pulsing buoyant hydrothermal black-smoker plume on a 96 x 144 x 96 3D grid
 * across 16 Ryzen OpenMP threads during preload (~91 MiB RAM scratch, freed right after GPU upload ->
 * 10.1 MiB RGBA16F 3D volume fitting easily inside the RTX 4080 SUPER's 64 MiB L2 cache, ~1.0-1.4 s bake!):
 *   - Pulsing multi-lobe helical hot buoyant puffs + vortex-ring shear kicks at bottom center (y = 0)
 *   - Thermal buoyancy + gentle entrainment drag + cooled outer-soot overhang curl + 3D Vorticity Confinement
 *   - Warm-started Red-Black SOR incompressible pressure projection (10.1 MiB p+div 100% L3-resident!)
 *   - RK2 midpoint velocity advection + 2nd-order Clamped MacCormack scalar advection (zero overshoot/NaNs)
 *   - Per-slice normalized seamless C1 Y-periodic resampling + fast periodic 3D volumetric soot_ao in RAM
 *   - Exact Vulkan (z, y, x) RGBA16F packing: (density, temperature, soot_ao, vorticity) for 1-tap scrolling! */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef HALOCLINE_DEV
#include <stdio.h>
#endif

#define FLUID_NX 96
#define FLUID_NY 144
#define FLUID_NZ 96
#define FLUID_N  ((size_t)FLUID_NX * (size_t)FLUID_NY * (size_t)FLUID_NZ)

typedef struct {
  double bake_sec;
  double ram_mb;
  double vram_mb;
  float  max_dens;
  float  max_vort;
} FluidSimStats;

static FluidSimStats g_fluid_stats;

static inline size_t fluid_idx(int x, int y, int z) {
  return ((size_t)z * (size_t)FLUID_NY + (size_t)y) * (size_t)FLUID_NX + (size_t)x;
}

static inline float fluid_clampf(float x, float a, float b) {
  return x < a ? a : (x > b ? b : x);
}

static inline float fluid_smooth(float a, float b, float x) {
  float t = fluid_clampf((x - a) / (b - a), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

/* NaN-safe IEEE-754 float32 -> binary16 encoder for non-negative [0..65000] fluid channels */
static inline uint16_t fluid_f32_to_fp16(float v) {
  if (!(v > 0.0f)) return 0u; /* maps <= 0 and NaN cleanly to +0.0 */
  if (v > 65000.0f) v = 65000.0f;
  uint32_t u;
  memcpy(&u, &v, 4);
  int e = (int)((u >> 23) & 0xFFu) - 127 + 15;
  uint32_t mant = u & 0x7FFFFFu;
  if (e <= 0) {
    if (e < -10) return 0u;
    mant = (mant | 0x800000u) >> (1 - e);
    return (uint16_t)((mant + 0x1000u) >> 13);
  }
  if (e >= 31) return 0x7BFFu;
  return (uint16_t)(((uint32_t)e << 10) | ((mant + 0x1000u) >> 13));
}

static inline float fluid_trilin(const float *f, float x, float y, float z) {
  x = fluid_clampf(x, 0.5f, (float)(FLUID_NX - 2) + 0.5f);
  y = fluid_clampf(y, 0.5f, (float)(FLUID_NY - 2) + 0.5f);
  z = fluid_clampf(z, 0.5f, (float)(FLUID_NZ - 2) + 0.5f);
  int x0 = (int)x, y0 = (int)y, z0 = (int)z;
  float tx = x - (float)x0, ty = y - (float)y0, tz = z - (float)z0;
  const size_t sY = (size_t)FLUID_NX;
  const size_t sZ = (size_t)FLUID_NX * (size_t)FLUID_NY;
  size_t i = (size_t)z0 * sZ + (size_t)y0 * sY + (size_t)x0;
  float c00 = f[i]           + (f[i + 1]           - f[i])           * tx;
  float c10 = f[i + sY]      + (f[i + sY + 1]      - f[i + sY])      * tx;
  float c01 = f[i + sZ]      + (f[i + sZ + 1]      - f[i + sZ])      * tx;
  float c11 = f[i + sZ + sY] + (f[i + sZ + sY + 1] - f[i + sZ + sY]) * tx;
  float c0  = c00 + (c10 - c00) * ty;
  float c1  = c01 + (c11 - c01) * ty;
  return c0 + (c1 - c0) * tz;
}

/* Fast branchless nearest/periodic-Y sample for 3D volumetric soot_ao (zero libm fmodf overhead!) */
static inline float fluid_sample_ao(const float *f, float x, float y, float z) {
  int ix = (int)(x + 0.5f);
  int iz = (int)(z + 0.5f);
  if (ix < 0 || ix >= FLUID_NX || iz < 0 || iz >= FLUID_NZ) return 0.0f;
  int iy = (int)(y + 0.5f);
  if (iy >= FLUID_NY) iy -= FLUID_NY;
  else if (iy < 0)    iy += FLUID_NY;
  if ((unsigned)iy >= (unsigned)FLUID_NY) iy = ((iy % FLUID_NY) + FLUID_NY) % FLUID_NY;
  return f[fluid_idx(ix, iy, iz)];
}

static inline void fluid_trilin_bounds(const float *f, float x, float y, float z, float *out_mn, float *out_mx) {
  x = fluid_clampf(x, 0.5f, (float)(FLUID_NX - 2) + 0.5f);
  y = fluid_clampf(y, 0.5f, (float)(FLUID_NY - 2) + 0.5f);
  z = fluid_clampf(z, 0.5f, (float)(FLUID_NZ - 2) + 0.5f);
  int x0 = (int)x, y0 = (int)y, z0 = (int)z;
  const size_t sY = (size_t)FLUID_NX;
  const size_t sZ = (size_t)FLUID_NX * (size_t)FLUID_NY;
  size_t i = (size_t)z0 * sZ + (size_t)y0 * sY + (size_t)x0;
  float v0 = f[i], v1 = f[i + 1], v2 = f[i + sY], v3 = f[i + sY + 1];
  float v4 = f[i + sZ], v5 = f[i + sZ + 1], v6 = f[i + sZ + sY], v7 = f[i + sZ + sY + 1];
  float mn = v0, mx = v0;
  if (v1 < mn) mn = v1; else if (v1 > mx) mx = v1;
  if (v2 < mn) mn = v2; else if (v2 > mx) mx = v2;
  if (v3 < mn) mn = v3; else if (v3 > mx) mx = v3;
  if (v4 < mn) mn = v4; else if (v4 > mx) mx = v4;
  if (v5 < mn) mn = v5; else if (v5 > mx) mx = v5;
  if (v6 < mn) mn = v6; else if (v6 > mx) mx = v6;
  if (v7 < mn) mn = v7; else if (v7 > mx) mx = v7;
  *out_mn = mn;
  *out_mx = mx;
}

static void fluid_advect_maccormack(float *dst, const float *src, float *hat,
                                    const float *u, const float *v, const float *w,
                                    float dt, int y_hi) {
  #pragma omp parallel for schedule(static)
  for (int z = 1; z < FLUID_NZ - 1; z++) {
    for (int y = 1; y <= y_hi; y++) {
      size_t row = fluid_idx(0, y, z);
      for (int x = 1; x < FLUID_NX - 1; x++) {
        size_t i = row + (size_t)x;
        hat[i] = fluid_trilin(src, (float)x - dt * u[i], (float)y - dt * v[i], (float)z - dt * w[i]);
      }
    }
  }
  #pragma omp parallel for schedule(static)
  for (int z = 1; z < FLUID_NZ - 1; z++) {
    for (int y = 1; y <= y_hi; y++) {
      size_t row = fluid_idx(0, y, z);
      for (int x = 1; x < FLUID_NX - 1; x++) {
        size_t i = row + (size_t)x;
        float bx = (float)x - dt * u[i];
        float by = (float)y - dt * v[i];
        float bz = (float)z - dt * w[i];
        float back = fluid_trilin(hat, (float)x + dt * u[i], (float)y + dt * v[i], (float)z + dt * w[i]);
        float val = hat[i] + 0.5f * (src[i] - back);
        float mn, mx;
        fluid_trilin_bounds(src, bx, by, bz, &mn, &mx);
        dst[i] = fluid_clampf(val, mn, mx);
      }
    }
  }
}

/* Run full 3D Navier-Stokes simulation in RAM and return newly allocated RGBA16F voxel array (caller frees!). */
static uint16_t *fluid_sim_bake_plume(double (*timer_fn)(void)) {
  double t0 = timer_fn ? timer_fn() : 0.0;
  const size_t N = FLUID_N;
  const size_t fbytes = N * sizeof(float);
  const size_t sY = (size_t)FLUID_NX;
  const size_t sZ = (size_t)FLUID_NX * (size_t)FLUID_NY;

  /* 16 float32 scratch grids (81 MiB) + 1 RGBA16F output buffer (10.1 MiB) = 91.1 MiB RAM scratch */
  float *u    = (float *)calloc(N, sizeof(float));
  float *v    = (float *)calloc(N, sizeof(float));
  float *w    = (float *)calloc(N, sizeof(float));
  float *u0   = (float *)calloc(N, sizeof(float));
  float *v0   = (float *)calloc(N, sizeof(float));
  float *w0   = (float *)calloc(N, sizeof(float));
  float *d    = (float *)calloc(N, sizeof(float));
  float *d0   = (float *)calloc(N, sizeof(float));
  float *T    = (float *)calloc(N, sizeof(float));
  float *T0   = (float *)calloc(N, sizeof(float));
  float *p    = (float *)calloc(N, sizeof(float));
  float *div  = (float *)calloc(N, sizeof(float));
  float *ox   = (float *)calloc(N, sizeof(float));
  float *oy   = (float *)calloc(N, sizeof(float));
  float *oz   = (float *)calloc(N, sizeof(float));
  float *omag = (float *)calloc(N, sizeof(float));
  uint16_t *out16 = (uint16_t *)calloc(N * 4u, sizeof(uint16_t));

  const int   N_STEPS = 76;
  const float DT      = 0.90f;
  const float CX      = 0.5f * (float)(FLUID_NX - 1);
  const float CZ      = 0.5f * (float)(FLUID_NZ - 1);
  const float R_JET   = 14.8f;  /* ~31% of half-width 48 -> thick churning billows filling 55..82% of width! */
  const float V_JET   = 2.65f;  /* vigorous buoyant rise so column densely fills y = 0..143 by step 50! */
  const float BUOY_T  = 0.34f;  /* sustained upward lift all the way to y = 143 */
  const float GRAV_D  = 0.042f; /* pulls cooled outer edges outward/downward without stalling core */
  const float VORT_E  = 0.56f;  /* crisp Kelvin-Helmholtz mushroom curls */
  const float SOR_W   = 1.62f;
  const int   P_ITERS = 10;

  for (int st = 0; st < N_STEPS; st++) {
    int y_hi = 26 + st * 4;
    if (y_hi > FLUID_NY - 2) y_hi = FLUID_NY - 2;
    float stf = (float)st;

    /* 1. Pulsing multi-lobe buoyant puffs + helical vortex-ring shear kicks at bottom inlet (y = 1..10) */
    float puff_mod = 0.80f + 0.32f * sinf(stf * 0.48f) + 0.14f * cosf(stf * 0.93f);
    int zmin = (int)(CZ - R_JET - 5.0f), zmax = (int)(CZ + R_JET + 5.0f);
    int xmin = (int)(CX - R_JET - 5.0f), xmax = (int)(CX + R_JET + 5.0f);
    if (zmin < 1) zmin = 1;
    if (zmax > FLUID_NZ - 2) zmax = FLUID_NZ - 2;
    if (xmin < 1) xmin = 1;
    if (xmax > FLUID_NX - 2) xmax = FLUID_NX - 2;

    #pragma omp parallel for schedule(static)
    for (int z = zmin; z <= zmax; z++) {
      float dz = (float)z - CZ;
      for (int y = 1; y <= 10; y++) {
        float yw = fluid_smooth(11.0f, 3.0f, (float)y);
        size_t row = fluid_idx(0, y, z);
        for (int x = xmin; x <= xmax; x++) {
          float dx = (float)x - CX;
          float r = sqrtf(dx * dx + dz * dz);
          if (r > R_JET + 4.0f) continue;
          float ang = atan2f(dz, dx);
          float lobe = 1.0f + 0.24f * sinf(ang * 3.0f + stf * 0.26f)
                            + 0.16f * cosf(ang * 5.0f - stf * 0.21f + (float)y * 0.24f)
                            + 0.10f * sinf(ang * 2.0f - stf * 0.34f);
          float rn = r / (R_JET * lobe);
          float prof = fluid_smooth(1.06f, 0.16f, rn) * yw;
          if (prof <= 0.001f) continue;
          size_t i = row + (size_t)x;
          float dinj = fluid_clampf(prof * (0.92f + 0.14f * puff_mod), 0.0f, 1.0f);
          float Tinj = fluid_clampf(prof * (0.86f + 0.22f * puff_mod), 0.0f, 1.0f);
          if (dinj > d[i]) d[i] = dinj;
          if (Tinj > T[i]) T[i] = Tinj;
          float vinj = prof * V_JET * puff_mod * (0.90f + 0.20f * sinf(stf * 0.31f + ang * 3.0f));
          if (vinj > v[i]) v[i] = vinj;
          /* Outward radial puff burst + tangential swirl at shear boundary seeds big churning billows */
          float shear = fluid_smooth(0.30f, 0.80f, rn) * (1.0f - fluid_smooth(0.84f, 1.16f, rn)) * yw;
          float invr = 1.0f / (r + 1e-4f);
          float tx = -dz * invr, tz = dx * invr;
          float swirl = 0.56f * sinf(stf * 0.25f + (float)y * 0.30f);
          float radk  = 0.52f * (0.50f + 0.50f * cosf(ang * 3.0f - stf * 0.38f));
          u[i] += shear * (tx * swirl + dx * invr * radk);
          w[i] += shear * (tz * swirl + dz * invr * radk);
        }
      }
    }

    /* 2. Sustained Buoyancy + Gentle Upper Entrainment Spreading + Slow Cooling (fills entire 0..143 column!) */
    const float cool_k = expf(-0.011f * DT);
    const float diss_k = expf(-0.0010f * DT);
    #pragma omp parallel for schedule(static)
    for (int z = 1; z < FLUID_NZ - 1; z++) {
      for (int y = 1; y <= y_hi; y++) {
        float ent_drag = 1.0f - 0.010f * DT * fluid_smooth(28.0f, 88.0f, (float)y);
        float swirl_x  = 0.055f * sinf((float)y * 0.09f + stf * 0.15f) * fluid_smooth(8.0f, 32.0f, (float)y);
        float swirl_z  = 0.050f * cosf((float)y * 0.08f - stf * 0.13f) * fluid_smooth(8.0f, 32.0f, (float)y);
        size_t row = fluid_idx(0, y, z);
        for (int x = 1; x < FLUID_NX - 1; x++) {
          size_t i = row + (size_t)x;
          float di = d[i], Ti = T[i];
          if (di > 1e-4f || Ti > 1e-4f) {
            v[i] = v[i] * ent_drag + DT * (BUOY_T * Ti - GRAV_D * di);
            u[i] += DT * swirl_x * di;
            w[i] += DT * swirl_z * di;
            T[i] = Ti * cool_k;
            d[i] = di * diss_k;
          }
        }
      }
    }

    /* 3. Strong 3D Vorticity Confinement: eps * (N x omega) */
    #pragma omp parallel for schedule(static)
    for (int z = 1; z < FLUID_NZ - 1; z++) {
      for (int y = 1; y <= y_hi; y++) {
        size_t row = fluid_idx(0, y, z);
        for (int x = 1; x < FLUID_NX - 1; x++) {
          size_t i = row + (size_t)x;
          float cx = 0.5f * ((w[i + sY] - w[i - sY]) - (v[i + sZ] - v[i - sZ]));
          float cy = 0.5f * ((u[i + sZ] - u[i - sZ]) - (w[i + 1]  - w[i - 1]));
          float cz = 0.5f * ((v[i + 1]  - v[i - 1])  - (u[i + sY] - u[i - sY]));
          ox[i] = cx; oy[i] = cy; oz[i] = cz;
          omag[i] = sqrtf(cx * cx + cy * cy + cz * cz);
        }
      }
    }
    #pragma omp parallel for schedule(static)
    for (int z = 2; z < FLUID_NZ - 2; z++) {
      for (int y = 4; y <= y_hi - 1; y++) {
        float vc_y = VORT_E * DT * fluid_smooth(4.0f, 14.0f, (float)y);
        size_t row = fluid_idx(0, y, z);
        for (int x = 2; x < FLUID_NX - 2; x++) {
          size_t i = row + (size_t)x;
          float gx = 0.5f * (omag[i + 1]  - omag[i - 1]);
          float gy = 0.5f * (omag[i + sY] - omag[i - sY]);
          float gz = 0.5f * (omag[i + sZ] - omag[i - sZ]);
          float gl = sqrtf(gx * gx + gy * gy + gz * gz) + 1e-5f;
          float nx = gx / gl, ny = gy / gl, nz = gz / gl;
          float wx = ox[i], wy = oy[i], wz = oz[i];
          u[i] = fluid_clampf(u[i] + vc_y * (ny * wz - nz * wy), -5.0f, 5.0f);
          v[i] = fluid_clampf(v[i] + vc_y * (nz * wx - nx * wz), -5.0f, 5.0f);
          w[i] = fluid_clampf(w[i] + vc_y * (nx * wy - ny * wx), -5.0f, 5.0f);
        }
      }
    }

    /* 4. Incompressible Pressure Projection (Divergence + Warm-Started Red-Black SOR + Grad Subtract) */
    #pragma omp parallel for schedule(static)
    for (int z = 1; z < FLUID_NZ - 1; z++) {
      for (int y = 1; y <= y_hi; y++) {
        size_t row = fluid_idx(0, y, z);
        for (int x = 1; x < FLUID_NX - 1; x++) {
          size_t i = row + (size_t)x;
          div[i] = -0.5f * ((u[i + 1] - u[i - 1]) + (v[i + sY] - v[i - sY]) + (w[i + sZ] - w[i - sZ]));
          p[i] *= 0.82f;
        }
      }
    }
    for (int it = 0; it < P_ITERS; it++) {
      for (int color = 0; color < 2; color++) {
        #pragma omp parallel for schedule(static)
        for (int z = 1; z < FLUID_NZ - 1; z++) {
          for (int y = 1; y <= y_hi; y++) {
            size_t row = fluid_idx(0, y, z);
            int x0 = 1 + ((y + z + color) & 1);
            for (int x = x0; x < FLUID_NX - 1; x += 2) {
              size_t i = row + (size_t)x;
              float p_gs = (div[i] + p[i - 1] + p[i + 1] + p[i - sY] + p[i + sY] + p[i - sZ] + p[i + sZ]) * (1.0f / 6.0f);
              p[i] += SOR_W * (p_gs - p[i]);
            }
          }
        }
      }
      #pragma omp parallel for schedule(static)
      for (int z = 1; z < FLUID_NZ - 1; z++) {
        size_t r0 = fluid_idx(0, 0, z), r1 = fluid_idx(0, 1, z);
        for (int x = 1; x < FLUID_NX - 1; x++) p[r0 + (size_t)x] = p[r1 + (size_t)x];
      }
    }
    #pragma omp parallel for schedule(static)
    for (int z = 1; z < FLUID_NZ - 1; z++) {
      for (int y = 1; y <= y_hi; y++) {
        size_t row = fluid_idx(0, y, z);
        for (int x = 1; x < FLUID_NX - 1; x++) {
          size_t i = row + (size_t)x;
          u[i] = fluid_clampf(u[i] - 0.5f * (p[i + 1]  - p[i - 1]),  -5.0f, 5.0f);
          v[i] = fluid_clampf(v[i] - 0.5f * (p[i + sY] - p[i - sY]), -5.0f, 5.0f);
          w[i] = fluid_clampf(w[i] - 0.5f * (p[i + sZ] - p[i - sZ]), -5.0f, 5.0f);
        }
      }
    }

    /* 5. RK2 Midpoint Velocity Self-Advection */
    #pragma omp parallel for schedule(static)
    for (int z = 1; z < FLUID_NZ - 1; z++) {
      for (int y = 1; y <= y_hi; y++) {
        size_t row = fluid_idx(0, y, z);
        for (int x = 1; x < FLUID_NX - 1; x++) {
          size_t i = row + (size_t)x;
          float mx = (float)x - 0.5f * DT * u[i];
          float my = (float)y - 0.5f * DT * v[i];
          float mz = (float)z - 0.5f * DT * w[i];
          float um = fluid_trilin(u, mx, my, mz);
          float vm = fluid_trilin(v, mx, my, mz);
          float wm = fluid_trilin(w, mx, my, mz);
          u0[i] = fluid_trilin(u, (float)x - DT * um, (float)y - DT * vm, (float)z - DT * wm);
          v0[i] = fluid_trilin(v, (float)x - DT * um, (float)y - DT * vm, (float)z - DT * wm);
          w0[i] = fluid_trilin(w, (float)x - DT * um, (float)y - DT * vm, (float)z - DT * wm);
        }
      }
    }

    /* 6. Clamped 2nd-Order MacCormack Scalar Advection for Density & Temperature */
    fluid_advect_maccormack(d0, d, ox, u, v, w, DT, y_hi);
    fluid_advect_maccormack(T0, T, oy, u, v, w, DT, y_hi);

    float *tmp;
    tmp = u; u = u0; u0 = tmp;
    tmp = v; v = v0; v0 = tmp;
    tmp = w; w = w0; w0 = tmp;
    tmp = d; d = d0; d0 = tmp;
    tmp = T; T = T0; T0 = tmp;
  }

  /* 7. Final Vorticity Magnitude + Per-Slice Peak Density Normalization (guarantees lush dense billows at ALL y!) */
  #pragma omp parallel for schedule(static)
  for (int z = 1; z < FLUID_NZ - 1; z++) {
    for (int y = 1; y < FLUID_NY - 1; y++) {
      size_t row = fluid_idx(0, y, z);
      for (int x = 1; x < FLUID_NX - 1; x++) {
        size_t i = row + (size_t)x;
        float cx = 0.5f * ((w[i + sY] - w[i - sY]) - (v[i + sZ] - v[i - sZ]));
        float cy = 0.5f * ((u[i + sZ] - u[i - sZ]) - (w[i + 1]  - w[i - 1]));
        float cz = 0.5f * ((v[i + 1]  - v[i - 1])  - (u[i + sY] - u[i - sY]));
        omag[i] = sqrtf(cx * cx + cy * cy + cz * cz);
      }
    }
  }

  /* 8. Radially-Normalized Seamless C1 Y-Periodic Resampling (into reused d0, T0, ox scratch!) */
  const float Y_LO  = 14.0f;
  const float Y_PER = 98.0f;
  const float Y_OV  = 24.0f; /* Y_LO + Y_PER + Y_OV = 136 < 144 */
  float slice_peak[FLUID_NY];
  for (int y = 0; y < FLUID_NY; y++) slice_peak[y] = 0.15f;

  #pragma omp parallel for schedule(static)
  for (int z = 0; z < FLUID_NZ; z++) {
    float dz = (float)z - CZ;
    float nz = dz / (0.5f * (float)FLUID_NZ);
    for (int y = 0; y < FLUID_NY; y++) {
      float uy = (float)y / (float)FLUID_NY;
      float sy0 = Y_LO + uy * Y_PER;
      float sy1 = sy0 + Y_PER;
      /* Scale radial domain so billowing mushroom eddies span ~65-80% of width uniformly at every slice! */
      float rn0 = 0.54f + 0.40f * fluid_clampf((sy0 - Y_LO) / (Y_PER + Y_OV), 0.0f, 1.0f);
      float rn1 = 0.54f + 0.40f * fluid_clampf((sy1 - Y_LO) / (Y_PER + Y_OV), 0.0f, 1.0f);
      int in_ov = (sy0 < Y_LO + Y_OV);
      float bw = in_ov ? (0.5f - 0.5f * cosf(3.14159265f * (sy0 - Y_LO) / Y_OV)) : 1.0f;
      size_t row = fluid_idx(0, y, z);
      for (int x = 0; x < FLUID_NX; x++) {
        float dx = (float)x - CX;
        float nx = dx / (0.5f * (float)FLUID_NX);
        float border = 1.0f - fluid_smooth(0.80f, 0.96f, fmaxf(fabsf(nx), fabsf(nz)));
        float sx0 = CX + dx * rn0, sz0 = CZ + dz * rn0;
        float dv = fluid_trilin(d,    sx0, sy0, sz0);
        float Tv = fluid_trilin(T,    sx0, sy0, sz0);
        float vv = fluid_trilin(omag, sx0, sy0, sz0);
        if (in_ov) {
          float sx1 = CX + dx * rn1, sz1 = CZ + dz * rn1;
          float dv1 = fluid_trilin(d,    sx1, sy1, sz1);
          float Tv1 = fluid_trilin(T,    sx1, sy1, sz1);
          float vv1 = fluid_trilin(omag, sx1, sy1, sz1);
          dv = dv1 + (dv - dv1) * bw;
          Tv = Tv1 + (Tv - Tv1) * bw;
          vv = vv1 + (vv - vv1) * bw;
        }
        size_t i = row + (size_t)x;
        d0[i] = dv * border;
        T0[i] = Tv * border;
        ox[i] = vv * border;
      }
    }
  }
  /* Compute smooth per-slice normalization so density peaks cleanly at 1.0 across ALL 144 Y slices! */
  for (int y = 0; y < FLUID_NY; y++) {
    float mx = 0.15f;
    for (int z = 0; z < FLUID_NZ; z++) {
      size_t row = fluid_idx(0, y, z);
      for (int x = 0; x < FLUID_NX; x++) {
        float v_ = d0[row + (size_t)x];
        if (v_ > mx) mx = v_;
      }
    }
    slice_peak[y] = mx;
  }
  #pragma omp parallel for schedule(static)
  for (int z = 0; z < FLUID_NZ; z++) {
    for (int y = 0; y < FLUID_NY; y++) {
      float inv_p = 1.0f / slice_peak[y];
      size_t row = fluid_idx(0, y, z);
      for (int x = 0; x < FLUID_NX; x++) {
        size_t i = row + (size_t)x;
        float dn = fluid_clampf(d0[i] * inv_p, 0.0f, 1.0f);
        /* Crisp billowing cloud density transfer curve: fat opaque cauliflower interiors + clean dark crevices */
        d0[i] = fluid_smooth(0.06f, 0.68f, dn);
        T0[i] = fluid_clampf(T0[i] * inv_p * 1.15f, 0.0f, 1.0f);
        ox[i] = fluid_clampf(1.0f - expf(-ox[i] * 1.75f), 0.0f, 1.0f);
      }
    }
  }

  /* 9. Fast Branchless Periodic 2-Ray 4-Step 3D Volumetric Self-Shadowing (soot_ao) + Vulkan RGBA16F Packing */
  float max_dens_g = 0.0f, max_vort_g = 0.0f;
  size_t fill_cnt = 0;
  #pragma omp parallel
  {
    float loc_md = 0.0f, loc_mv = 0.0f;
    size_t loc_fill = 0;
    #pragma omp for schedule(static)
    for (int z = 0; z < FLUID_NZ; z++) {
      float nz = ((float)z - CZ) / (0.5f * (float)FLUID_NZ);
      for (int y = 0; y < FLUID_NY; y++) {
        size_t row = fluid_idx(0, y, z);
        for (int x = 0; x < FLUID_NX; x++) {
          size_t i = row + (size_t)x;
          float nx = ((float)x - CX) / (0.5f * (float)FLUID_NX);
          float dens = d0[i];
          float temp = T0[i];
          float vort = ox[i];
          float soot_ao = 1.0f;
          if (dens > 0.01f) {
            loc_fill++;
            float rl = sqrtf(nx * nx + nz * nz) + 1e-4f;
            float rx = nx / rl, rz = nz / rl;
            float tau_up = 0.0f, tau_out = 0.0f;
            for (int k = 1; k <= 4; k++) {
              float dist = (float)k * 3.8f;
              tau_up  += fluid_sample_ao(d0, (float)x,                     (float)y + dist,         (float)z);
              tau_out += fluid_sample_ao(d0, (float)x + rx * dist * 0.85f, (float)y + dist * 0.52f, (float)z + rz * dist * 0.85f);
            }
            soot_ao = 0.45f * expf(-tau_up * 0.78f) + 0.55f * expf(-tau_out * 0.72f);
          }
          if (dens > loc_md) loc_md = dens;
          if (vort > loc_mv) loc_mv = vort;
          size_t o = i * 4u;
          out16[o + 0u] = fluid_f32_to_fp16(dens);
          out16[o + 1u] = fluid_f32_to_fp16(temp);
          out16[o + 2u] = fluid_f32_to_fp16(soot_ao);
          out16[o + 3u] = fluid_f32_to_fp16(vort);
        }
      }
    }
    #pragma omp critical
    {
      if (loc_md > max_dens_g) max_dens_g = loc_md;
      if (loc_mv > max_vort_g) max_vort_g = loc_mv;
      fill_cnt += loc_fill;
    }
  }

  free(u); free(v); free(w); free(u0); free(v0); free(w0);
  free(d); free(d0); free(T); free(T0); free(p); free(div);
  free(ox); free(oy); free(oz); free(omag);

  g_fluid_stats.bake_sec = timer_fn ? (timer_fn() - t0) : 0.0;
  g_fluid_stats.ram_mb   = (double)(16u * fbytes + N * 8u) / (1024.0 * 1024.0);
  g_fluid_stats.vram_mb  = (double)(N * 8u) / (1024.0 * 1024.0);
  g_fluid_stats.max_dens = max_dens_g;
  g_fluid_stats.max_vort = max_vort_g;
#ifdef HALOCLINE_DEV
  fprintf(stderr, "FluidNS 3D (%dx%dx%d, %d steps, VortConf+MacCormack+SOR+PeriodicY): %.2f s | RAM %.1f MiB | VRAM %.1f MiB | maxD=%.2f maxV=%.2f fill=%.1f%%\n",
          FLUID_NX, FLUID_NY, FLUID_NZ, N_STEPS, g_fluid_stats.bake_sec, g_fluid_stats.ram_mb, g_fluid_stats.vram_mb,
          max_dens_g, max_vort_g, 100.0 * (double)fill_cnt / (double)N);
#endif
  return out16;
}
// === [/OWNER: fluid-magma-specialist] ===
