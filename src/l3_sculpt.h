/* l3_sculpt.h — Ultra-Compact Deterministic Hydraulic Erosion & 3D Volumetric SDF Surface Nets. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

MG_NOINL float l3_bilerp(const float *H, int W, float px, float pz, float *gx, float *gz) {
  int ix = (int)px, iz = (int)pz, i = iz * W + ix;
  float u = px - (float)ix, v = pz - (float)iz;
  float h00 = H[i], h10 = H[i + 1], h01 = H[i + W], h11 = H[i + W + 1];
  if (gx) { *gx = (h10 - h00) * (1.0f - v) + (h11 - h01) * v; *gz = (h01 - h00) * (1.0f - u) + (h11 - h10) * u; }
  return (h00 * (1.0f - u) + h10 * u) * (1.0f - v) + (h01 * (1.0f - u) + h11 * u) * v;
}

/* Spike-free, 100% deterministic in-place L3-resident hydraulic erosion + thermal talus polish */
MG_NOINL void l3_erode_terrain(float *H, float *flow_out, int W, int n_drops, uint32_t seed) {
  int N = W * W; float lim = (float)(W - 3);
  float *H0 = (float *)malloc((size_t)N * 4u), *Ht = (float *)malloc((size_t)N * 4u);
  memcpy(H0, H, (size_t)N * 4u);
  mg_seed = seed;
  for (int drop = 0; drop < n_drops; drop++) {
    float px = 3.0f + mg_rnd() * (float)(W - 7), pz = 3.0f + mg_rnd() * (float)(W - 7);
    float dx = 0, dz = 0, vel = 1.0f, wat = 1.0f, sed = 0;
    for (int st = 0; st < 32; st++) {
      int ix = (int)px, iz = (int)pz;
      float gx, gz, hc = l3_bilerp(H, W, px, pz, &gx, &gz), u = px - (float)ix, v = pz - (float)iz;
      dx = dx * 0.15f - gx * 0.85f; dz = dz * 0.15f - gz * 0.85f;
      float len = mg_len3(dx, 0, dz);
      if (len < 1e-5f) break;
      dx /= len; dz /= len; px += dx; pz += dz;
      if (px < 2.0f || px >= lim || pz < 2.0f || pz >= lim) break;
      float dh = l3_bilerp(H, W, px, pz, 0, 0) - hc, cap = fmaxf(-dh, 0.01f) * vel * wat * 4.0f;
      if (sed > cap || dh > 0.0f) {
        float dep = fminf(dh > 0.0f ? fminf(dh, sed) : (sed - cap) * 0.25f, 0.2f);
        sed -= dep;
        for (int kz = 0; kz < 2; kz++) for (int kx = 0; kx < 2; kx++)
          H[(iz + kz) * W + ix + kx] += dep * (kx ? u : 1.0f - u) * (kz ? v : 1.0f - v);
      } else {
        float ero = fminf(fminf((cap - sed) * 0.2f, -dh * 0.9f), 0.2f);
        for (int kz = -1; kz <= 1; kz++) for (int kx = -1; kx <= 1; kx++)
          H[(iz + kz) * W + (ix + kx)] -= ero * (float)(1 << (!kx + !kz)) * 0.0625f;
        sed += ero;
      }
      vel = sqrtf(fmaxf(0.05f, vel * vel - dh * 4.0f));
      if ((wat *= 0.95f) < 0.02f) break;
    }
  }
  for (int p = 0; p < 4; p++) {
    memcpy(Ht, H, (size_t)N * 4u);
    for (int z = 1; z < W - 1; z++) for (int x = 1; x < W - 1; x++) {
      int i = z * W + x;
      float hc = Ht[i], n0 = Ht[i - 1], n1 = Ht[i + 1], n2 = Ht[i - W], n3 = Ht[i + W];
      if (p == 3 || hc - fminf(fminf(n0, n1), fminf(n2, n3)) > 0.6f)
        H[i] = hc + (0.25f * (n0 + n1 + n2 + n3) - hc) * 0.25f;
    }
  }
  SHIP_FREE(Ht);
  for (int i = 0; i < N; i++) { float d = mg_clamp(H[i] - H0[i], -3.0f, 2.0f); H[i] = H0[i] + d; flow_out[i] = d; }
  SHIP_FREE(H0);
}

static float sdf_unified(float x, float y, float z, int id);
static void  col_unified(float y, float ny, float ao, int id, float *r, float *g, float *b, float *u, float *v);

#ifndef _OPENMP
typedef struct { float *sdf, *o3, *sp; int nx, ny, nz, id; } L3SdfJob;
static void l3_sdf_slice_fn(int iz, void *ud) {
  const L3SdfJob *J = (const L3SdfJob *)ud;
  int sY = J->nx, sZ = sY * J->ny;
  for (int iy = 0; iy < J->ny; iy++) {
    int row = iz * sZ + iy * sY, bz = (!iz || iz == J->nz - 1 || !iy || iy == J->ny - 1);
    for (int ix = 0; ix < J->nx; ix++)
      J->sdf[row + ix] = (bz || !ix || ix == J->nx - 1) ? 1.0f : sdf_unified(J->o3[0] + ix * J->sp[0], J->o3[1] + iy * J->sp[1], J->o3[2] + iz * J->sp[2], J->id);
  }
}
#endif

MG_NOINL void l3_sdf_extract(const int8_t *cfg) {
  int mid = cfg[0], id = cfg[1], mat = cfg[2], sm = cfg[3], NN[3] = { cfg[4] * 4, cfg[5] * 4, cfg[6] * 4 };
  uint32_t bv = geo_begin_mesh(mid);
  int sY = NN[0], sZ = sY * NN[1], n3 = sZ * NN[2], astr[3] = { 1, sY, sZ };
  float *sdf = (float *)malloc((size_t)n3 * 4u), o3[3], sp[3];
  for (int k = 0; k < 3; k++) { o3[k] = cfg[7 + k] * 0.5f; sp[k] = (cfg[10 + k] * 0.5f - o3[k]) / (float)(NN[k] - 1); }

#ifdef _OPENMP
  #pragma omp parallel for schedule(static)
  for (int iz = 0; iz < NN[2]; iz++)
    for (int iy = 0; iy < NN[1]; iy++) {
      int row = iz * sZ + iy * sY, bz = (!iz || iz == NN[2] - 1 || !iy || iy == NN[1] - 1);
      for (int ix = 0; ix < NN[0]; ix++)
        sdf[row + ix] = (bz || !ix || ix == NN[0] - 1) ? 1.0f : sdf_unified(o3[0] + ix * sp[0], o3[1] + iy * sp[1], o3[2] + iz * sp[2], id);
    }
#else
  L3SdfJob sj = { sdf, o3, sp, NN[0], NN[1], NN[2], id };
  par_for(NN[2], 16, l3_sdf_slice_fn, &sj);
#endif

  int32_t *cid = (int32_t *)malloc((size_t)n3 * 4u);
  memset(cid, 0xFF, (size_t)n3 * 4u);
  static const uint8_t ED[12] = { 0x01,0x23,0x45,0x67, 0x02,0x13,0x46,0x57, 0x04,0x15,0x26,0x37 };
  float *vp = 0; uint32_t nv = 0, vcap = 0, ni = 0, tcap = 0, *ti = 0;

  for (int iz = 0; iz < NN[2] - 1; iz++)
    for (int iy = 0; iy < NN[1] - 1; iy++)
      for (int ix = 0; ix < NN[0] - 1; ix++) {
        int i0 = ix + sY * iy + sZ * iz, mask = 0; float v[8];
        for (int k = 0; k < 8; k++) if ((v[k] = sdf[i0 + (k & 1) + sY * ((k >> 1) & 1) + sZ * (k >> 2)]) < 0) mask |= 1 << k;
        if (!mask || mask == 255) continue;
        float p[3] = {0}; int ne = 0, ic[3] = { ix, iy, iz };
        for (int e = 0; e < 12; e++) {
          int a = ED[e] >> 4, b = ED[e] & 15;
          if (((mask >> a) & 1) == ((mask >> b) & 1)) continue;
          float t = mg_clamp(v[a] / (v[a] - v[b] + 1e-6f), 0.05f, 0.95f);
          for (int k = 0; k < 3; k++) p[k] += ((a ^ b) & (1 << k)) ? t : (float)((a >> k) & 1);
          ne++;
        }
        geo_grow((void **)&vp, &vcap, nv + 1u, 12u);
        for (int k = 0; k < 3; k++) vp[3u * nv + k] = o3[k] + ((float)ic[k] + p[k] / (float)ne) * sp[k];
        cid[i0] = (int32_t)nv++;
      }

  for (int iz = 1; iz < NN[2] - 1; iz++)
    for (int iy = 1; iy < NN[1] - 1; iy++)
      for (int ix = 1; ix < NN[0] - 1; ix++) {
        int i0 = ix + sY * iy + sZ * iz, s0 = sdf[i0] < 0, ic[3] = { ix, iy, iz };
        for (int ax = 0; ax < 3; ax++) {
          if (ic[ax] >= NN[ax] - 2 || s0 == (sdf[i0 + astr[ax]] < 0)) continue;
          int d1 = ax == 0 ? -sY : -1, d2 = ax == 2 ? -sY : -sZ;
          int32_t q[4] = { cid[i0 + d1 + d2], cid[i0 + d2], cid[i0], cid[i0 + d1] };
          if ((q[0] | q[1] | q[2] | q[3]) < 0) continue;
          geo_grow((void **)&ti, &tcap, ni + 6u, 4u);
          if ((!s0) ^ (ax == 1)) { int32_t t = q[1]; q[1] = q[3]; q[3] = t; }
          uint32_t *o = ti + ni; ni += 6u;
          o[0] = o[3] = (uint32_t)q[0]; o[1] = (uint32_t)q[1]; o[2] = o[4] = (uint32_t)q[2]; o[5] = (uint32_t)q[3];
        }
      }
  SHIP_FREE(cid);

  if (sm > 0 && nv && ni) {
    float *acc = (float *)malloc((size_t)nv * 16u);
    for (int it = 0; it < sm * 2; it++) {
      float w = (it & 1) ? -0.6f : 0.6f;
      memset(acc, 0, (size_t)nv * 16u);
      for (uint32_t i = 0; i < ni; i += 3u) {
        float s3[3] = {0};
        for (int a = 0; a < 3; a++) for (int k = 0; k < 3; k++) s3[k] += vp[3u * ti[i + a] + k];
        for (int a = 0; a < 3; a++) { uint32_t va = ti[i + a]; for (int k = 0; k < 3; k++) acc[4u * va + k] += s3[k]; acc[4u * va + 3u] += 3.0f; }
      }
      for (uint32_t i = 0; i < nv; i++) if (acc[4u * i + 3u] > 0)
        for (int k = 0; k < 3; k++) vp[3u * i + k] += (acc[4u * i + k] / acc[4u * i + 3u] - vp[3u * i + k]) * w;
    }
    SHIP_FREE(acc);
  }

  geo_col(0, 0, 0, mat);
  for (uint32_t i = 0; i < nv; i++) { float *p = vp + 3u * i; geo_v(p[0], p[1], p[2], p[0] * 0.1f, (p[1] + p[2]) * 0.1f); }
  for (uint32_t i = 0; i < ni; i += 3u) geo_add_tri(ti[i], ti[i + 1u], ti[i + 2u]);
  geo_end_mesh(mid, 1);

  GeoVert *V = g_geo.verts + bv;
  float vstep = fmaxf(sp[0], fmaxf(sp[1], sp[2])) * 2.0f;
  for (uint32_t i = 0; i < nv; i++) {
    const float *pv = &V[i].px, *nv3 = &V[i].nx; int g[3];
    for (int k = 0; k < 3; k++) g[k] = (int)mg_clamp((pv[k] - o3[k]) / sp[k] + nv3[k] * 2.0f + 0.5f, 0, (float)(NN[k] - 1));
    float ao = 0.25f + 0.75f * mg_clamp(sdf[g[0] + sY * g[1] + sZ * g[2]] / vstep, 0, 1);
    col_unified(V[i].py, V[i].ny, ao, id, &V[i].r, &V[i].g, &V[i].b, &V[i].uvx, &V[i].uvy);
  }
  SHIP_FREE(sdf); SHIP_FREE(vp); SHIP_FREE(ti);
}
