/* phys_bake.h — Dev Act 5 Narwhal-vs-Ice Clearance Audit (0 bytes in HALOCLINE_SHIP!). */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef HALOCLINE_DEV
#include <stdio.h>
static size_t g_phys_peak_ram_bytes = 0;
static size_t g_phys_vram_bytes     = 0;

/* Dev-only exact Act 5 Narwhal-vs-Ice triangle clearance verifier (0 bytes in SHIP release!) */
static float dev_pt_tri_d2(float px, float py, float pz,
                           float ax, float ay, float az,
                           float bx, float by, float bz,
                           float cx, float cy, float cz) {
  float abx = bx - ax, aby = by - ay, abz = bz - az, acx = cx - ax, acy = cy - ay, acz = cz - az;
  float apx = px - ax, apy = py - ay, apz = pz - az;
  float d1 = abx * apx + aby * apy + abz * apz, d2 = acx * apx + acy * apy + acz * apz;
  if (d1 <= 0.0f && d2 <= 0.0f) return apx * apx + apy * apy + apz * apz;
  float bpx = px - bx, bpy = py - by, bpz = pz - bz;
  float d3 = abx * bpx + aby * bpy + abz * bpz, d4 = acx * bpx + acy * bpy + acz * bpz;
  if (d3 >= 0.0f && d4 <= d3) return bpx * bpx + bpy * bpy + bpz * bpz;
  float vc = d1 * d4 - d3 * d2;
  if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
    float v = d1 / (d1 - d3), dx = px - (ax + abx * v), dy = py - (ay + aby * v), dz = pz - (az + abz * v);
    return dx * dx + dy * dy + dz * dz;
  }
  float cpx = px - cx, cpy = py - cy, cpz = pz - cz;
  float d5 = abx * cpx + aby * cpy + abz * cpz, d6 = acx * cpx + acy * cpy + acz * cpz;
  if (d6 >= 0.0f && d5 <= d6) return cpx * cpx + cpy * cpy + cpz * cpz;
  float vb = d5 * d2 - d1 * d6;
  if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
    float w = d2 / (d2 - d6), dx = px - (ax + acx * w), dy = py - (ay + acy * w), dz = pz - (az + acz * w);
    return dx * dx + dy * dy + dz * dz;
  }
  float va = d3 * d6 - d5 * d4;
  if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
    float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
    float dx = px - (bx + (cx - bx) * w), dy = py - (by + (cy - by) * w), dz = pz - (bz + (cz - bz) * w);
    return dx * dx + dy * dy + dz * dz;
  }
  float inv = 1.0f / (va + vb + vc), v = vb * inv, w = vc * inv;
  float dx = px - (ax + abx * v + acx * w), dy = py - (ay + aby * v + acy * w), dz = pz - (az + abz * v + acz * w);
  return dx * dx + dy * dy + dz * dz;
}

static void dev_narwhal_pos(uint32_t k, float t, float *ox, float *oy, float *oz) {
  float tu = (t - 142.5f) / 26.25f, u = mg_clamp(tu, 0.0f, 1.0f);
  float cz = 4.0f + 48.0f * (0.22f * tu + 0.78f * mg_smooth(0.0f, 0.93f, u)), dt0 = t - 146.0f;
  float nz = k == 0u ? (cz + 15.2f + 0.70f * sinf(dt0 * 0.34f))
           : (k == 1u ? (cz + 21.6f + 0.75f * cosf(dt0 * 0.30f + 1.1f))
                      : (cz +  9.8f + 0.65f * sinf(dt0 * 0.36f + 2.3f)));
  float d0 = (nz - 16.0f) / 5.8f, d1 = (nz - 31.0f) / 6.0f, d2 = (nz - 45.0f) / 6.2f;
  float dip = expf(-d0 * d0) + expf(-d1 * d1) + expf(-d2 * d2), ow = mg_smooth(50.5f, 59.5f, nz);
  float cx = 4.5f * sinf(nz * 0.048f) - 1.5f * cosf(nz * 0.09f), nx, ny;
  if (k == 0u) {
    nx = cx + (2.60f + 0.90f * ow) * sinf(dt0 * 0.42f + 0.15f) + mg_smooth(0.76f, 1.0f, u) * (-5.6f) * ow;
    ny = -8.15f + 0.56f * sinf(dt0 * 0.46f + 0.4f) - 0.72f * dip + ow * 2.10f;
  } else if (k == 1u) {
    nx = cx + (2.50f + 0.95f * ow) * sinf(dt0 * 0.38f + 2.40f) + mg_smooth(0.76f, 1.0f, u) * (6.0f) * ow;
    ny = -6.85f + 0.42f * cosf(dt0 * 0.42f + 1.7f) - 1.38f * dip + ow * 2.25f;
  } else {
    nx = cx + (2.40f + 0.85f * ow) * sinf(dt0 * 0.44f - 1.10f) + mg_smooth(0.76f, 1.0f, u) * (2.8f) * ow;
    ny = -9.95f + 0.50f * sinf(dt0 * 0.48f + 2.8f) - 0.32f * dip + ow * 2.65f;
  }
  *ox = nx; *oy = mg_clamp(ny, -12.4f, -4.5f); *oz = WZ_ICE + nz;
}

static void dev_audit_act5_narwhal_clearance(void) {
  typedef struct { float ax, ay, az, bx, by, bz, cx, cy, cz, mnx, mny, mnz, mxx, mxy, mxz; uint32_t bid; } A5Tri;
  size_t cap = 1 << 18, nt = 0;
  A5Tri *tris = (A5Tri *)malloc(cap * sizeof(A5Tri));
  for (uint32_t ii = 0; ii < g_geo.ninst; ii++) {
    const StaticInst *si = &g_geo.insts[ii];
    if (si->m[11] < WZ_ICE - 100.0f) continue;
    MeshRange *mr = &g_geo.ranges[si->blas_id];
    const GeoVert *V = g_geo.verts + mr->v_off;
    const uint32_t *I = g_geo.idx + mr->i_off;
    for (uint32_t t = 0; t < mr->i_cnt; t += 3u) {
      float px[3], py[3], pz[3];
      for (int j = 0; j < 3; j++) {
        const GeoVert *v = &V[I[t + (uint32_t)j]];
        px[j] = si->m[0] * v->px + si->m[1] * v->py + si->m[2] * v->pz + si->m[3];
        py[j] = si->m[4] * v->px + si->m[5] * v->py + si->m[6] * v->pz + si->m[7];
        pz[j] = si->m[8] * v->px + si->m[9] * v->py + si->m[10] * v->pz + si->m[11];
      }
      float mnx = fminf(px[0], fminf(px[1], px[2])), mxx = fmaxf(px[0], fmaxf(px[1], px[2]));
      float mny = fminf(py[0], fminf(py[1], py[2])), mxy = fmaxf(py[0], fmaxf(py[1], py[2]));
      float mnz = fminf(pz[0], fminf(pz[1], pz[2])), mxz = fmaxf(pz[0], fmaxf(pz[1], pz[2]));
      if (mxz < WZ_ICE - 4.0f || mnz > WZ_ICE + 92.0f || mxx < -24.0f || mnx > 24.0f) continue;
      if (nt >= cap) { cap *= 2; tris = (A5Tri *)realloc(tris, cap * sizeof(A5Tri)); }
      tris[nt++] = (A5Tri){ px[0],py[0],pz[0], px[1],py[1],pz[1], px[2],py[2],pz[2], mnx,mny,mnz, mxx,mxy,mxz, si->blas_id };
    }
  }
  enum { NB = 50 };
  int bcnt[NB] = {0}, boff[NB + 1] = {0};
  for (size_t i = 0; i < nt; i++) {
    int b0 = (int)mg_clamp(floorf((tris[i].mnz - (WZ_ICE - 4.0f)) * 0.5f), 0.0f, (float)(NB - 1));
    int b1 = (int)mg_clamp(floorf((tris[i].mxz - (WZ_ICE - 4.0f)) * 0.5f), 0.0f, (float)(NB - 1));
    for (int b = b0; b <= b1; b++) bcnt[b]++;
  }
  for (int b = 0; b < NB; b++) boff[b + 1] = boff[b] + bcnt[b];
  uint32_t *bidx = (uint32_t *)malloc((size_t)boff[NB] * sizeof(uint32_t));
  memset(bcnt, 0, sizeof bcnt);
  for (size_t i = 0; i < nt; i++) {
    int b0 = (int)mg_clamp(floorf((tris[i].mnz - (WZ_ICE - 4.0f)) * 0.5f), 0.0f, (float)(NB - 1));
    int b1 = (int)mg_clamp(floorf((tris[i].mxz - (WZ_ICE - 4.0f)) * 0.5f), 0.0f, (float)(NB - 1));
    for (int b = b0; b <= b1; b++) bidx[boff[b] + bcnt[b]++] = (uint32_t)i;
  }
  static const float pr[12][4] = {
    { -0.052f,-0.06f, 4.81f,0.05f }, { -0.052f,-0.05f, 3.80f,0.06f }, { -0.052f,-0.04f, 2.75f,0.08f },
    {  0.00f,  0.00f, 1.95f,0.40f }, {  0.00f,  0.04f, 0.80f,0.65f }, {  0.00f,  0.02f,-0.10f,0.65f },
    {  0.00f, -0.02f,-1.10f,0.46f }, {  0.00f, -0.06f,-2.10f,0.28f }, { -0.74f, -0.08f,-2.85f,0.24f },
    {  0.74f, -0.08f,-2.85f,0.24f }, { -1.14f, -0.20f, 0.65f,0.18f }, {  1.14f, -0.20f, 0.65f,0.18f }
  };
  float wmin[3] = { 999.0f, 999.0f, 999.0f };
  uint32_t wbid[3] = {0, 0, 0};
  int viol = 0;
#ifdef _OPENMP
  #pragma omp parallel for schedule(static) reduction(+:viol)
#endif
  for (int step = 0; step <= 525; step++) {
    float t = 142.5f + (float)step * 0.05f;
    for (uint32_t k = 0; k < 3u; k++) {
      float p0x,p0y,p0z, px,py,pz, p2x,p2y,p2z;
      dev_narwhal_pos(k, t - 0.14f, &p0x, &p0y, &p0z);
      dev_narwhal_pos(k, t,         &px,  &py,  &pz);
      dev_narwhal_pos(k, t + 0.14f, &p2x, &p2y, &p2z);
      float fx = p2x - p0x, fy = p2y - p0y, fz = p2z - p0z + 1e-4f, fl = sqrtf(fx * fx + fy * fy + fz * fz);
      fx /= fl; fy /= fl; fz /= fl;
      float rx = fz, rz = -fx, rl = sqrtf(rx * rx + rz * rz) + 1e-6f; rx /= rl; rz /= rl;
      float ux = fy * rz, uy = fz * rx - fx * rz, uz = -fy * rx;
      float sc = k == 2u ? 0.96f : (k == 0u ? 1.15f : 1.04f);
      float tuskSc = k == 0u ? 1.06f : (k == 1u ? 0.88f : 0.80f), best = 999.0f;
      uint32_t best_bid = 0;
      for (int p = 0; p < 12; p++) {
        float lx = pr[p][0], ly = pr[p][1], lz = p < 3 ? (1.98f + (pr[p][2] - 1.98f) * tuskSc) : pr[p][2];
        float rad = (pr[p][3] + (p >= 7 && p <= 9 ? 0.35f : 0.0f)) * sc;
        float wx = px + (rx * lx + ux * ly + fx * lz) * sc, wy = py + (uy * ly + fy * lz) * sc, wz = pz + (rz * lx + uz * ly + fz * lz) * sc;
        float lim = fminf(best, 4.5f) + rad;
        int b0 = (int)mg_clamp(floorf((wz - lim - (WZ_ICE - 4.0f)) * 0.5f), 0.0f, (float)(NB - 1));
        int b1 = (int)mg_clamp(floorf((wz + lim - (WZ_ICE - 4.0f)) * 0.5f), 0.0f, (float)(NB - 1));
        for (int b = b0; b <= b1; b++)
          for (int bi = boff[b]; bi < boff[b + 1]; bi++) {
            const A5Tri *tr = &tris[bidx[bi]];
            if (tr->mxx < wx - lim || tr->mnx > wx + lim || tr->mxy < wy - lim || tr->mny > wy + lim || tr->mxz < wz - lim || tr->mnz > wz + lim) continue;
            float clr = sqrtf(dev_pt_tri_d2(wx,wy,wz, tr->ax,tr->ay,tr->az, tr->bx,tr->by,tr->bz, tr->cx,tr->cy,tr->cz)) - rad;
            if (clr < best) { best = clr; best_bid = tr->bid; lim = fminf(best, 4.5f) + rad; }
          }
      }
      if (best < 2.0f) viol++;
#ifdef _OPENMP
      #pragma omp critical
#endif
      { if (best < wmin[k]) { wmin[k] = best; wbid[k] = best_bid; } }
    }
  }
  float gmin = fminf(wmin[0], fminf(wmin[1], wmin[2]));
  fprintf(stderr, "[ACT5 NARWHAL AUDIT] %zu ice tris | min_clr=%+.3fm (w0=%+.3fm[m%u] w1=%+.3fm[m%u] w2=%+.3fm[m%u]) | viol(<2.0m)=%d -> %s\n",
          nt, gmin, wmin[0], wbid[0], wmin[1], wbid[1], wmin[2], wbid[2], viol, (gmin >= 2.0f && viol == 0) ? "PASS" : "FAIL");
  free(tris); free(bidx);
}
#endif
