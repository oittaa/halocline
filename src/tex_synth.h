/* === [OWNER: atlas-reef-specialist] === */
/* tex_synth.h — 16-Thread OpenMP RAM-Resident Reaction-Diffusion & 2048^2 PBR Texture Synthesizer.
 * Uses our 64 GB RAM + Ryzen 7 9800X3D 96 MiB L3 V-Cache during preload (~0.4-0.8 s, ~54 MB scratch RAM)
 * to precompute organic biological & geological PBR maps impossible to evaluate live per ray:
 *   - Genuine 512x512 periodic Grey-Scott Reaction-Diffusion PDEs (coralline algae colonies & Diploria brain-coral mazes!)
 *   - Layer 0: Multi-tone directional rippled marine coral sand, sorted shell-hash troughs & embedded reef pebbles
 *   - Layer 1: Grey-Scott calcified crustose coralline algae, karst dissolution pores & stratified reef limestone
 *   - Layer 8: Wet fluted Yucatan cenote travertine flowstone, sinter banding & microbial biofilm (Act 4)
 *   - Layer 9: True 3D-normal-mapped Grey-Scott brain-coral gyri with perpendicular skeletal septa teeth (Acts 0-1) */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>

#define TS_SZ   2048
#define TS_MASK (TS_SZ - 1)
#define TS_RD_N 512
#define TS_RD_M (TS_RD_N - 1)
#define TS_TAU  6.28318530718f

typedef struct {
  double synth_sec;
  double rd_sec;
  double upload_sec;
  float  ram_mb;
  float  vram_delta_mb;
  int    n_layers;
} TexSynthStats;

static inline float ts_clamp(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
static inline float ts_sat(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
static inline float ts_lerp(float a, float b, float t) { return a + (b - a) * t; }
static inline float ts_smooth(float e0, float e1, float x) {
  float t = ts_sat((x - e0) / (e1 - e0));
  return t * t * (3.0f - 2.0f * t);
}
static inline uint8_t ts_u8(float x) {
  x = ts_sat(x);
  return (uint8_t)(x * 255.0f + 0.5f);
}

static inline uint32_t ts_pcg(uint32_t v) {
  uint32_t s = v * 747796405u + 2891336453u;
  uint32_t w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u;
  return (w >> 22u) ^ w;
}

/* Fast power-of-2 periodic integer hash (1-cycle bitmask wrap, 100% seamless tiling!) */
static inline float ts_h1(int x, int y, int mask, uint32_t seed) {
  uint32_t h = ts_pcg((uint32_t)(x & mask) ^ ts_pcg((uint32_t)(y & mask) + seed * 1013u + (uint32_t)mask * 97u));
  return (float)(h >> 8) * (1.0f / 16777216.0f);
}
static inline void ts_h2(int x, int y, int mask, uint32_t seed, float *ox, float *oy) {
  uint32_t h = ts_pcg((uint32_t)(x & mask) ^ ts_pcg((uint32_t)(y & mask) + seed * 1619u + (uint32_t)mask * 131u));
  uint32_t h2 = ts_pcg(h + 7919u);
  *ox = (float)(h  >> 8) * (1.0f / 16777216.0f);
  *oy = (float)(h2 >> 8) * (1.0f / 16777216.0f);
}

/* Seamless periodic value noise, fBM & ridge noise (base_per MUST be power of 2) */
static float ts_val(float u, float v, int per, uint32_t seed) {
  int mask = per - 1;
  float px = u * (float)per, py = v * (float)per;
  int ix = (int)floorf(px), iy = (int)floorf(py);
  float fx = px - (float)ix, fy = py - (float)iy;
  float wx = fx * fx * (3.0f - 2.0f * fx), wy = fy * fy * (3.0f - 2.0f * fy);
  float a = ts_h1(ix,     iy,     mask, seed);
  float b = ts_h1(ix + 1, iy,     mask, seed);
  float c = ts_h1(ix,     iy + 1, mask, seed);
  float d = ts_h1(ix + 1, iy + 1, mask, seed);
  return ts_lerp(ts_lerp(a, b, wx), ts_lerp(c, d, wx), wy);
}

static float ts_fbm(float u, float v, int base_per, int oct, uint32_t seed) {
  float s = 0.0f, a = 0.5f;
  int per = base_per;
  for (int i = 0; i < oct; i++) {
    s += a * ts_val(u, v, per, seed + (uint32_t)i * 37u);
    per <<= 1; a *= 0.5f;
  }
  return s;
}

static float ts_ridge(float u, float v, int base_per, int oct, uint32_t seed) {
  float s = 0.0f, a = 0.5f;
  int per = base_per;
  for (int i = 0; i < oct; i++) {
    float n = 1.0f - fabsf(ts_val(u, v, per, seed + (uint32_t)i * 53u) * 2.0f - 1.0f);
    s += a * n * n;
    per <<= 1; a *= 0.5f;
  }
  return s;
}

/* Fast periodic 2D Worley/Voronoi (per MUST be power of 2): returns F1, optional edge F2-F1 & cell ID */
static float ts_voro(float u, float v, int per, uint32_t seed, float *out_edge, float *out_id) {
  int mask = per - 1;
  float px = u * (float)per, py = v * (float)per;
  int ix = (int)floorf(px), iy = (int)floorf(py);
  float fx = px - (float)ix, fy = py - (float)iy;
  float d1 = 9.0f, d2 = 9.0f, cid = 0.0f;
  for (int dy = -1; dy <= 1; dy++) {
    for (int dx = -1; dx <= 1; dx++) {
      float jx, jy;
      ts_h2(ix + dx, iy + dy, mask, seed, &jx, &jy);
      float rx = (float)dx + jx - fx;
      float ry = (float)dy + jy - fy;
      float d = rx * rx + ry * ry;
      if (d < d1) {
        d2 = d1; d1 = d;
        if (out_id) cid = ts_h1(ix + dx, iy + dy, mask, seed + 999u);
      } else if (d < d2) {
        d2 = d;
      }
    }
  }
  float f1 = sqrtf(d1);
  if (out_edge) *out_edge = sqrtf(d2) - f1;
  if (out_id)   *out_id = cid;
  return f1;
}

/* ---- 16-Thread OpenMP Periodic Grey-Scott Reaction-Diffusion PDE Solver (512x512 in L3 Cache!) ---- */
static void ts_gray_scott(float *out_v, float F_base, float K_base, float F_var,
                          int n_seeds, int n_steps, uint32_t seed) {
  const int N = TS_RD_N, M = TS_RD_M, NN = N * N;
  float *u0 = (float *)malloc((size_t)NN * sizeof(float));
  float *v0 = (float *)malloc((size_t)NN * sizeof(float));
  float *u1 = (float *)malloc((size_t)NN * sizeof(float));
  float *v1 = (float *)malloc((size_t)NN * sizeof(float));

  for (int i = 0; i < NN; i++) { u0[i] = 1.0f; v0[i] = 0.0f; }

  /* Plant deterministic multi-scale periodic biological starter colonies */
  uint32_t s = seed;
  for (int k = 0; k < n_seeds; k++) {
    s = ts_pcg(s + 17u); int cx = (int)(s & (uint32_t)M);
    s = ts_pcg(s + 31u); int cy = (int)(s & (uint32_t)M);
    s = ts_pcg(s + 47u); int rad = 3 + (int)(s % 5u);
    for (int dy = -rad; dy <= rad; dy++) {
      for (int dx = -rad; dx <= rad; dx++) {
        if (dx * dx + dy * dy <= rad * rad) {
          int idx = ((cy + dy) & M) * N + ((cx + dx) & M);
          s = ts_pcg(s + 13u);
          float jit = (float)(s >> 8) * (1.0f / 16777216.0f);
          u0[idx] = 0.48f + 0.06f * jit;
          v0[idx] = 0.24f + 0.08f * jit;
        }
      }
    }
  }

  /* Precompute subtle periodic F modulation table (keeps PDE loop branch-free & SIMD-friendly) */
  float f_row[TS_RD_N], f_col[TS_RD_N];
  for (int i = 0; i < N; i++) {
    float a = (float)i * (TS_TAU / (float)N);
    f_row[i] = sinf(a * 2.0f + 0.4f);
    f_col[i] = cosf(a * 2.0f - 0.7f);
  }

  /* Rock-solid 2:1 diffusion ratio (Du=0.80, Dv=0.40, dt=1.0 -> zero oscillation, 5x faster front speed!) */
  const float Du = 0.80f, Dv = 0.40f;
  #pragma omp parallel
  {
    for (int step = 0; step < n_steps; step++) {
      const float *su = (step & 1) ? u1 : u0;
      const float *sv = (step & 1) ? v1 : v0;
      float       *du = (step & 1) ? u0 : u1;
      float       *dv = (step & 1) ? v0 : v1;
      #pragma omp for schedule(static)
      for (int y = 0; y < N; y++) {
        int ym = ((y - 1) & M) * N, y0 = y * N, yp = ((y + 1) & M) * N;
        float fr = f_row[y] * F_var;
        for (int x = 0; x < N; x++) {
          int xm = (x - 1) & M, xp = (x + 1) & M;
          float uc = su[y0 + x], vc = sv[y0 + x];
          float lu = -uc
            + 0.20f * (su[y0 + xm] + su[y0 + xp] + su[ym + x] + su[yp + x])
            + 0.05f * (su[ym + xm] + su[ym + xp] + su[yp + xm] + su[yp + xp]);
          float lv = -vc
            + 0.20f * (sv[y0 + xm] + sv[y0 + xp] + sv[ym + x] + sv[yp + x])
            + 0.05f * (sv[ym + xm] + sv[ym + xp] + sv[yp + xm] + sv[yp + xp]);
          float uvv = uc * vc * vc;
          float F = F_base + fr * f_col[x];
          float un = uc + Du * lu - uvv + F * (1.0f - uc);
          float vn = vc + Dv * lv + uvv - (F + K_base) * vc;
          du[y0 + x] = ts_sat(un);
          dv[y0 + x] = ts_sat(vn);
        }
      }
    }
  }

  /* Normalize converged V field to full [0..1] biological dynamic range */
  const float *fv = (n_steps & 1) ? v1 : v0;
  float vmin = 1e9f, vmax = -1e9f;
  for (int i = 0; i < NN; i++) {
    if (fv[i] < vmin) vmin = fv[i];
    if (fv[i] > vmax) vmax = fv[i];
  }
  float inv = (vmax - vmin > 1e-4f) ? (1.0f / (vmax - vmin)) : 1.0f;
  for (int i = 0; i < NN; i++) out_v[i] = ts_sat((fv[i] - vmin) * inv);

  free(u0); free(v0); free(u1); free(v1);
}

/* Smooth bilinear lookup + analytical gradient (gx, gy) on a periodic 512x512 RD field */
static inline float ts_sample_rd(const float *rd, float u, float v, float *gx, float *gy) {
  float px = u * (float)TS_RD_N, py = v * (float)TS_RD_N;
  int x0 = (int)floorf(px), y0 = (int)floorf(py);
  float fx = px - (float)x0, fy = py - (float)y0;
  int ix0 = x0 & TS_RD_M, ix1 = (x0 + 1) & TS_RD_M;
  int iy0 = (y0 & TS_RD_M) * TS_RD_N, iy1 = ((y0 + 1) & TS_RD_M) * TS_RD_N;
  float v00 = rd[iy0 + ix0], v10 = rd[iy0 + ix1];
  float v01 = rd[iy1 + ix0], v11 = rd[iy1 + ix1];
  if (gx) *gx = (v10 - v00) * (1.0f - fy) + (v11 - v01) * fy;
  if (gy) *gy = (v01 - v00) * (1.0f - fx) + (v11 - v10) * fx;
  return ts_lerp(ts_lerp(v00, v10, fx), ts_lerp(v01, v11, fx), fy);
}

/* Pass 2: 16-Thread 3x3 Periodic Sobel Normal Map + Wide Micro-Cavity AO Enhancement */
static void ts_finalize_normals(const float *H, uint8_t *alb_rgba, uint8_t *nrm_rgba, float strength) {
  #pragma omp parallel for schedule(static)
  for (int y = 0; y < TS_SZ; y++) {
    int ym = ((y - 1) & TS_MASK) * TS_SZ, y0 = y * TS_SZ, yp = ((y + 1) & TS_MASK) * TS_SZ;
    int ym4 = ((y - 4) & TS_MASK) * TS_SZ, yp4 = ((y + 4) & TS_MASK) * TS_SZ;
    for (int x = 0; x < TS_SZ; x++) {
      int xm = (x - 1) & TS_MASK, xp = (x + 1) & TS_MASK;
      float tl = H[ym + xm], tc = H[ym + x], tr = H[ym + xp];
      float ml = H[y0 + xm], hc = H[y0 + x], mr = H[y0 + xp];
      float bl = H[yp + xm], bc = H[yp + x], br = H[yp + xp];
      float dx = (tr + 2.0f * mr + br) - (tl + 2.0f * ml + bl);
      float dy = (bl + 2.0f * bc + br) - (tl + 2.0f * tc + tr);
      float nx = -dx * strength, ny = -dy * strength, nz = 1.0f;
      float il = 1.0f / sqrtf(nx * nx + ny * ny + nz * nz);
      size_t p = (size_t)(y0 + x) * 4u;
      nrm_rgba[p + 0] = ts_u8(nx * il * 0.5f + 0.5f);
      nrm_rgba[p + 1] = ts_u8(ny * il * 0.5f + 0.5f);
      /* Micro-cavity darkening from 4-px neighborhood average -> crisp contact AO around pebbles & valleys! */
      float h_avg = 0.25f * (H[ym4 + x] + H[yp4 + x] + H[y0 + ((x - 4) & TS_MASK)] + H[y0 + ((x + 4) & TS_MASK)]);
      float cav = ts_clamp(1.0f + (hc - h_avg) * 1.15f, 0.62f, 1.12f);
      float ao0 = (float)alb_rgba[p + 3] * (1.0f / 255.0f);
      alb_rgba[p + 3] = ts_u8(ao0 * cav);
    }
  }
}

/* ---- Synthesize 1 of our 4 High-Res 2048x2048 RAM PBR Material Layers ----
 * layer_id: 0 = Multi-Tone Rippled Coral Sand + Sorted Shell/Pebble Troughs
 *           1 = Grey-Scott Calcified Coralline Reef Limestone
 *           8 = Wet Fluted Yucatan Cenote Travertine & Sinter Flowstone (Act 4)
 *           9 = True Grey-Scott Reaction-Diffusion Diploria Brain Coral */
static void ts_synth_layer(int layer_id, const float *rd_reef, const float *rd_brain,
                           float *H, uint8_t *alb_out, uint8_t *nrm_out) {
  float nrm_str = (layer_id == 0) ? 3.4f : ((layer_id == 8) ? 4.2f : 4.7f);

  #pragma omp parallel for schedule(static)
  for (int y = 0; y < TS_SZ; y++) {
    float v = ((float)y + 0.5f) * (1.0f / (float)TS_SZ);
    for (int x = 0; x < TS_SZ; x++) {
      float u = ((float)x + 0.5f) * (1.0f / (float)TS_SZ);
      float ar = 0.5f, ag = 0.5f, ab = 0.5f, ao = 1.0f, rough = 0.6f, aux = 0.0f, h = 0.5f;

      if (layer_id == 0) {
        /* LAYER 0: Multi-Tone Marine Coral Sand, Sinuous Current Ripples, Sorted Shell-Gravel Troughs & Reef Pebbles */
        float warp  = (ts_fbm(u, v, 4, 4, 10u) - 0.5f) * 0.16f;
        float warp2 = (ts_fbm(u + 0.31f, v + 0.67f, 4, 3, 19u) - 0.5f) * 0.10f;
        float ph = (v * 8.0f + u * 2.0f + warp * 9.5f) * TS_TAU;
        /* Asymmetric current ripple (steeper lee face) + subtle cross-swell interference */
        float rip = 0.5f + 0.44f * sinf(ph + 0.46f * sinf(ph));
        float xRip = 0.5f + 0.5f * sinf((v * 18.0f - u * 6.0f + warp2 * 10.0f) * TS_TAU);
        float macroPatch = ts_fbm(u + warp2, v - warp2, 4, 4, 16u);
        float siltPocket = ts_smooth(0.36f, 0.72f, ts_fbm(u + 0.43f, v + 0.17f, 8, 3, 17u));
        float grain = ts_val(u, v, 256, 11u) * 0.54f + ts_val(u, v, 512, 12u) * 0.46f;
        float micro = ts_val(u, v, 1024, 13u);

        /* Trough-sorted multi-scale Worley marine pebbles, volcanic grit & broken coral-shell hash */
        float troughW = ts_sat(1.12f - rip * 0.88f);
        float pebId = 0.0f, pebE = 0.0f;
        float pebF1 = ts_voro(u + warp * 0.12f, v + warp2 * 0.12f, 16, 15u, &pebE, &pebId);
        float pebSel = (pebId > 0.68f) ? 1.0f : 0.0f;
        float pebDome = ts_smooth(0.30f, 0.08f, pebF1) * pebSel * (0.35f + 0.65f * troughW);
        float pebRim = ts_smooth(0.34f, 0.24f, pebF1) * (1.0f - ts_smooth(0.24f, 0.14f, pebF1)) * pebSel * troughW;

        float gravId = 0.0f;
        float gravF1 = ts_voro(u, v, 64, 14u, 0, &gravId);
        float shellChip = ts_smooth(0.22f, 0.05f, gravF1) * (gravId > 0.72f ? 1.0f : 0.0f) * (0.45f + 0.55f * troughW);
        float darkGrit  = ts_smooth(0.24f, 0.06f, gravF1) * (gravId < 0.24f ? 1.0f : 0.0f) * troughW;

        h = ts_sat(rip * 0.56f + xRip * 0.08f + grain * 0.12f + micro * 0.04f
                 + pebDome * 0.22f - pebRim * 0.06f + shellChip * 0.08f);

        /* Authentic high-contrast multi-toned marine seabed palette (warm red/gold-rich so it survives underwater cyan absorption!):
         * sunlit golden-ochre crests -> toasted khaki mid-slopes -> deep olive-umber pebble troughs -> warm coral-sand pockets */
        float crestT = ts_sat(rip * 0.85f + grain * 0.20f);
        float warmR = ts_lerp(0.24f, 0.86f, crestT);
        float warmG = ts_lerp(0.20f, 0.62f, crestT);
        float warmB = ts_lerp(0.11f, 0.30f, crestT);
        /* Blend olive-umber diatom silt & warm terracotta-buff carbonate pockets organically across tile */
        float pinkM = ts_smooth(0.50f, 0.80f, macroPatch);
        ar = ts_lerp(warmR, 0.72f, pinkM * 0.42f);
        ag = ts_lerp(warmG, 0.42f, pinkM * 0.42f);
        ab = ts_lerp(warmB, 0.24f, pinkM * 0.42f);
        ar = ts_lerp(ar, 0.18f, siltPocket * troughW * 0.64f);
        ag = ts_lerp(ag, 0.19f, siltPocket * troughW * 0.64f);
        ab = ts_lerp(ab, 0.10f, siltPocket * troughW * 0.64f);
        /* Individual mineral-varied smooth pebbles (dark basalt, weathered ochre limestone, dusty coralline rose, pale coral) */
        float pr, pg, pb;
        if (pebId < 0.76f)      { pr = 0.11f; pg = 0.12f; pb = 0.12f; }
        else if (pebId < 0.84f) { pr = 0.52f; pg = 0.36f; pb = 0.20f; }
        else if (pebId < 0.92f) { pr = 0.48f; pg = 0.22f; pb = 0.22f; }
        else                    { pr = 0.76f; pg = 0.64f; pb = 0.46f; }
        ar = ts_lerp(ar, pr, pebDome * 0.92f);
        ag = ts_lerp(ag, pg, pebDome * 0.92f);
        ab = ts_lerp(ab, pb, pebDome * 0.92f);
        /* Scattered ivory aragonite shell fragments & dark volcanic mineral grains */
        ar = ts_lerp(ar, 0.92f, shellChip * 0.80f);
        ag = ts_lerp(ag, 0.82f, shellChip * 0.80f);
        ab = ts_lerp(ab, 0.62f, shellChip * 0.80f);
        ar *= (1.0f - darkGrit * 0.56f) * (0.84f + 0.32f * micro);
        ag *= (1.0f - darkGrit * 0.56f) * (0.84f + 0.32f * micro);
        ab *= (1.0f - darkGrit * 0.56f) * (0.84f + 0.32f * micro);

        ao = ts_sat(0.50f + 0.48f * rip - pebRim * 0.38f - darkGrit * 0.18f);
        float glint = ts_smooth(0.84f, 0.98f, micro);
        rough = ts_lerp(0.84f, 0.24f, ts_sat(pebDome * 0.78f + shellChip * 0.65f + glint * 0.45f));
        aux = ts_sat(pebDome * 0.92f + shellChip * 0.68f + troughW * 0.40f);

      } else if (layer_id == 1) {
        /* LAYER 1: Stratified Weathered Reef Limestone, Karst Pitting & Heavily Broken-Up Organic Coralline Crust (ZERO maze rings!) */
        float wu = u + (ts_fbm(u, v, 4, 4, 20u) - 0.5f) * 0.085f;
        float wv = v + (ts_fbm(u + 0.37f, v + 0.19f, 4, 4, 21u) - 0.5f) * 0.085f;
        float strata = ts_ridge(wu, wv * 2.0f, 4, 5, 22u);
        float ledges = 0.5f + 0.5f * sinf((wv * 8.0f + ts_fbm(wu, wv, 4, 3, 29u) * 1.45f) * TS_TAU);
        float macro  = ts_fbm(wu, wv, 4, 5, 23u);
        float pit1 = ts_voro(u, v, 32, 24u, 0, 0);
        float pit2Id = 0.0f;
        float pit2 = ts_voro(u, v, 128, 25u, 0, &pit2Id);
        float pores = (0.64f + 0.36f * ts_smooth(0.08f, 0.36f, pit1)) * (0.80f + 0.20f * ts_smooth(0.06f, 0.30f, pit2));
        float fPatch = ts_smooth(0.54f, 0.80f, ts_fbm(u, v, 4, 3, 26u));
        float fissure = (1.0f - ts_smooth(0.005f, 0.026f, fabsf(ts_fbm(wu, wv, 8, 4, 27u) - 0.5f))) * fPatch;
        float fine = ts_fbm(u, v, 128, 3, 28u);

        /* Subtle heavily domain-warped biological RD micro-pitting & irregular coralline blotches (NO visible rings/mazes!) */
        float rdW1 = (ts_fbm(u + 0.13f, v + 0.57f, 8, 3, 219u) - 0.5f) * 0.24f;
        float rdW2 = (ts_fbm(u + 0.61f, v + 0.23f, 8, 3, 223u) - 0.5f) * 0.24f;
        float rdVal = ts_sample_rd(rd_reef, u * 2.0f + rdW1, v * 2.0f + rdW2, 0, 0);
        float algaePatch = ts_smooth(0.46f, 0.76f, ts_fbm(wu, wv, 4, 4, 211u));
        float coralline = ts_smooth(0.28f, 0.78f, rdVal * 0.55f + fine * 0.45f) * algaePatch * (1.0f - fissure);
        float barnacle  = ts_smooth(0.18f, 0.05f, pit2) * (pit2Id > 0.86f ? 1.0f : 0.0f) * ts_smooth(0.42f, 0.70f, macro);
        float turf      = ts_smooth(0.54f, 0.78f, ts_fbm(u + 0.5f, v + 0.25f, 8, 4, 212u)) * (1.0f - coralline) * (1.0f - fissure);

        h = ts_sat((strata * 0.36f + ledges * 0.18f + macro * 0.26f + fine * 0.14f + coralline * 0.06f)
                 * pores * (1.0f - 0.54f * fissure) + barnacle * 0.10f);

        float stT = ts_sat(strata * 0.46f + macro * 0.36f + fine * 0.26f);
        ar = ts_lerp(0.08f, 0.39f, stT);
        ag = ts_lerp(0.085f, 0.33f, stT);
        ab = ts_lerp(0.095f, 0.25f, stT);
        /* Natural patchy Porolithon rose-burgundy crustose coralline algae + olive reef turf (zero white outlines!) */
        ar = ts_lerp(ar, 0.50f, coralline * 0.62f);
        ag = ts_lerp(ag, 0.18f, coralline * 0.62f);
        ab = ts_lerp(ab, 0.28f, coralline * 0.62f);
        ar = ts_lerp(ar, 0.15f, turf * 0.54f);
        ag = ts_lerp(ag, 0.27f, turf * 0.54f);
        ab = ts_lerp(ab, 0.10f, turf * 0.54f);
        ar = ts_lerp(ar, 0.72f, barnacle * 0.58f);
        ag = ts_lerp(ag, 0.68f, barnacle * 0.58f);
        ab = ts_lerp(ab, 0.58f, barnacle * 0.58f);
        float darkM = (0.60f + 0.40f * pores) * (1.0f - 0.58f * fissure);
        ar *= darkM; ag *= darkM; ab *= darkM;

        ao = ts_sat((0.38f + 0.62f * pores) * (0.56f + 0.44f * ledges) * (1.0f - 0.66f * fissure));
        rough = ts_lerp(0.84f, 0.34f, ts_sat(coralline * 0.50f + barnacle * 0.38f + (1.0f - pores) * 0.22f));
        aux = ts_sat(coralline * 0.80f + barnacle * 0.40f);

      } else if (layer_id == 8) {
        /* LAYER 8: Wet Fluted Yucatan Cenote Travertine, Dripstone Sinter Curtains & Organic Mineral Biofilm (ZERO RD wallpaper!) */
        float wu = u + (ts_fbm(u, v, 4, 4, 801u) - 0.5f) * 0.065f;
        float wv = v + (ts_fbm(u + 0.29f, v + 0.41f, 4, 4, 802u) - 0.5f) * 0.085f;
        /* Vertical fluted mineral flowstone ribs intersecting horizontal karst travertine bedding rings */
        float flute = 0.5f + 0.5f * sinf((wu * 16.0f + sinf(wv * 4.0f * TS_TAU) * 0.35f) * TS_TAU);
        float dripR = ts_ridge(wu * 2.0f, wv, 8, 4, 803u);
        float bands = 0.5f + 0.5f * sinf((wv * 12.0f + ts_fbm(wu, wv, 4, 3, 804u) * 1.8f) * TS_TAU);
        float sinter = ts_voro(u, v * 2.0f, 32, 805u, 0, 0);
        float micro = ts_fbm(u, v, 128, 3, 806u);
        /* Organic patchy karst mineral biofilm (pure multi-octave domain-warped fBM -> ZERO maze rings on shoreline!) */
        float biofilm = ts_smooth(0.42f, 0.78f, ts_fbm(wu + 0.17f, wv + 0.53f, 8, 4, 808u));

        h = ts_sat(dripR * 0.35f + flute * 0.22f + bands * 0.20f + ts_smooth(0.08f, 0.42f, sinter) * 0.13f + micro * 0.10f);
        /* Authentic wet dark Yucatan karst travertine: cool deep limestone slate -> wet travertine sinter -> warm ochre streaks */
        float lt = ts_sat(bands * 0.44f + dripR * 0.36f + micro * 0.22f);
        ar = ts_lerp(0.11f, 0.44f, lt);
        ag = ts_lerp(0.15f, 0.48f, lt);
        ab = ts_lerp(0.17f, 0.46f, lt);
        float ochre = ts_smooth(0.54f, 0.84f, ts_fbm(wu + 0.2f, wv, 8, 3, 807u));
        ar = ts_lerp(ar, 0.38f, ochre * 0.42f);
        ag = ts_lerp(ag, 0.30f, ochre * 0.42f);
        ab = ts_lerp(ab, 0.20f, ochre * 0.42f);
        float crev = 0.58f + 0.42f * ts_smooth(0.06f, 0.38f, sinter);
        ar *= crev; ag *= crev; ab *= crev;

        ao = ts_sat((0.40f + 0.60f * dripR) * (0.64f + 0.36f * flute) * crev);
        rough = ts_lerp(0.46f, 0.14f, ts_sat(flute * 0.55f + biofilm * 0.35f + bands * 0.25f));
        aux = ts_sat(biofilm * 0.80f + ochre * 0.22f);

      } else {
        /* LAYER 9: True Grey-Scott Reaction-Diffusion Diploria Brain Coral w/ Perpendicular Skeletal Septa Teeth! */
        float rdx = 0.0f, rdy = 0.0f;
        float rdVal = ts_sample_rd(rd_brain, u, v, &rdx, &rdy);
        float gLen = sqrtf(rdx * rdx + rdy * rdy) + 1e-6f;
        /* Rounded biological gyrus ridge cross-section + deep recessed polyp sulcus groove */
        float ridge = ts_smooth(0.22f, 0.72f, rdVal);
        float crest = ts_smooth(0.58f, 0.90f, rdVal);
        float flank = ts_smooth(0.12f, 0.45f, rdVal) * (1.0f - ts_smooth(0.55f, 0.88f, rdVal));
        /* 100% seamlessly periodic perpendicular skeletal septa ribbing aligned to every winding RD ridge tangent (-rdy, rdx)! */
        float tx = -rdy / gLen, ty = rdx / gLen;
        float td1 = (tx + ty) * 0.70710678f, td2 = (tx - ty) * 0.70710678f;
        float w0 = tx * tx; w0 *= w0;
        float w1 = ty * ty; w1 *= w1;
        float w2 = td1 * td1; w2 *= w2;
        float w3 = td2 * td2; w3 *= w3;
        float wsum = w0 + w1 + w2 + w3 + 1e-5f;
        float s0 = 0.5f + 0.5f * sinf(u * 64.0f * TS_TAU);
        float s1 = 0.5f + 0.5f * sinf(v * 64.0f * TS_TAU);
        float s2 = 0.5f + 0.5f * sinf((u + v) * 48.0f * TS_TAU);
        float s3 = 0.5f + 0.5f * sinf((u - v) * 48.0f * TS_TAU);
        float septaDir = (s0 * w0 + s1 * w1 + s2 * w2 + s3 * w3) / wsum;
        float septaIso = 0.25f * (s0 + s1 + s2 + s3);
        float septa = ts_lerp(septaIso, septaDir, ts_sat(gLen * 14.0f)) * (0.35f + 0.65f * flank);
        float pore = ts_fbm(u, v, 128, 3, 901u);

        h = ts_sat(ridge * 0.64f + crest * 0.14f + septa * 0.16f + pore * 0.06f);
        /* Authentic Diploria labyrinthiformis color contrast: deep olive-moss valley -> sunlit warm golden-ivory ridges */
        float vCol = ts_sat(ridge * 0.78f + septa * 0.16f + pore * 0.12f);
        ar = ts_lerp(0.16f, 0.94f, vCol);
        ag = ts_lerp(0.26f, 0.78f, vCol);
        ab = ts_lerp(0.10f, 0.34f, vCol);
        /* Pale calcified skeletal tooth tips along septa ridges */
        ar = ts_lerp(ar, 0.98f, septa * flank * 0.40f);
        ag = ts_lerp(ag, 0.93f, septa * flank * 0.40f);
        ab = ts_lerp(ab, 0.76f, septa * flank * 0.40f);

        ao = ts_sat(0.18f + 0.82f * ridge * (0.78f + 0.22f * septa));
        rough = ts_lerp(0.62f, 0.20f, ts_sat(crest * 0.72f + septa * 0.40f));
        aux = ridge;
      }

      H[(size_t)y * TS_SZ + (size_t)x] = h;
      size_t p = ((size_t)y * TS_SZ + (size_t)x) * 4u;
      alb_out[p + 0] = ts_u8(ar);
      alb_out[p + 1] = ts_u8(ag);
      alb_out[p + 2] = ts_u8(ab);
      alb_out[p + 3] = ts_u8(ao);
      nrm_out[p + 0] = 128;
      nrm_out[p + 1] = 128;
      nrm_out[p + 2] = ts_u8(rough);
      nrm_out[p + 3] = ts_u8(aux);
    }
  }

  ts_finalize_normals(H, alb_out, nrm_out, nrm_str);
}

/* Top-level callback-driven RAM synthesizer: allocates ~54 MB scratch, runs 2x Grey-Scott RD PDEs
 * and synthesizes Layers {0, 1, 8, 9} at 2048^2, invoking upload_fn(layer, alb, nrm) per layer. */
static TexSynthStats tex_synth_generate(void (*upload_fn)(int layer, const uint8_t *alb, const uint8_t *nrm)) {
  TexSynthStats st;
  memset(&st, 0, sizeof st);
  double t0 = omp_get_wtime();

  size_t npix = (size_t)TS_SZ * (size_t)TS_SZ;
  size_t rd_sz = (size_t)TS_RD_N * (size_t)TS_RD_N;
  float   *rd_reef  = (float *)malloc(rd_sz * sizeof(float));
  float   *rd_brain = (float *)malloc(rd_sz * sizeof(float));
  float   *H        = (float *)malloc(npix * sizeof(float));
  uint8_t *alb      = (uint8_t *)malloc(npix * 4u);
  uint8_t *nrm      = (uint8_t *)malloc(npix * 4u);

  /* 1. Precompute 2 genuine 512x512 periodic Grey-Scott Reaction-Diffusion biological fields in RAM */
  double t_rd = omp_get_wtime();
  /* Preset A: Connected encrusting Porolithon coralline algae & karst dissolution biofilm (F=0.042, K=0.059) */
  ts_gray_scott(rd_reef,  0.042f, 0.0590f, 0.0014f, 110, 1400, 0xA16AE001u);
  /* Preset B: Winding Diploria labyrinthiformis brain-coral meandroid maze (F=0.046, K=0.0605) */
  ts_gray_scott(rd_brain, 0.046f, 0.0605f, 0.0012f, 130, 1700, 0xB8A14002u);
  st.rd_sec = omp_get_wtime() - t_rd;

  /* 2. Synthesize & upload all 4 CPU-powered 2048x2048 PBR layers (Layers 0, 1, 8, 9) */
  static const int layers[4] = { 0, 1, 8, 9 };
  for (int i = 0; i < 4; i++) {
    ts_synth_layer(layers[i], rd_reef, rd_brain, H, alb, nrm);
    double tu = omp_get_wtime();
    if (upload_fn) upload_fn(layers[i], alb, nrm);
    st.upload_sec += omp_get_wtime() - tu;
  }

  free(rd_reef); free(rd_brain); free(H); free(alb); free(nrm);
  st.synth_sec = omp_get_wtime() - t0;
  /* Peak RAM scratch: H (16MB) + alb (16MB) + nrm (16MB) + 2x RD out (2MB) + 4x RD pingpong (4MB) = 54.0 MB */
  st.ram_mb = (float)(npix * (sizeof(float) + 8u) + rd_sz * 6u * sizeof(float)) / (1024.0f * 1024.0f);
  /* VRAM delta from expanding MAT_LAYERS 8 -> 10 (2 new layers x 2 images x 16MB x 1.3333 mips = 85.33 MiB) */
  st.vram_delta_mb = (float)(2.0 * 2.0 * (double)(npix * 4u) * (4.0 / 3.0)) / (1024.0f * 1024.0f);
  st.n_layers = 4;
  return st;
}
/* === [/OWNER: atlas-reef-specialist] === */
