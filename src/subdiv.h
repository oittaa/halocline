/* subdiv.h — Ultra-Compact Watertight Catmull-Clark Quad Subdivision Engine in RAM. */
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float p[5]; } SubdivVert; /* xyz, uv */
typedef struct { SubdivVert *verts; uint32_t *quads, nv, nq, cap_v, cap_q; } SubdivMesh;

#ifdef HALOCLINE_DEV
static size_t   g_subdiv_peak_ram_bytes = 0;
static uint32_t g_subdiv_total_coarse_q = 0;
static uint32_t g_subdiv_total_fine_tri = 0;
#endif

MG_NOINL uint32_t subdiv_add_v(SubdivMesh *m, float x, float y, float z, float u, float v) {
  geo_grow((void **)&m->verts, &m->cap_v, m->nv + 1u, sizeof(SubdivVert));
  m->verts[m->nv] = (SubdivVert){{ x, y, z, u, v }};
  return m->nv++;
}
MG_NOINL void subdiv_add_q(SubdivMesh *m, int fl, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
  geo_grow((void **)&m->quads, &m->cap_q, m->nq + 1u, 16u);
  if (fl) { uint32_t t = b; b = d; d = t; }
  uint32_t *q = m->quads + m->nq++ * 4u;
  q[0] = a; q[1] = b; q[2] = c; q[3] = d;
}

MG_NOINL void subdiv_catmull_clark(SubdivMesh *m, int levels) {
#ifdef HALOCLINE_DEV
  g_subdiv_total_coarse_q += m->nq;
#endif
  typedef struct { uint32_t a, b, f0, f1, eid, cnt; } SE;
  while (levels-- > 0) {
    uint32_t nv = m->nv, nq = m->nq, hsz = 16u, ne = 0;
    while (hsz < nq * 8u) hsz <<= 1;
    uint32_t mask = hsz - 1u;
    SE *ht = (SE *)calloc(hsz, sizeof(SE));
    uint32_t *qe = (uint32_t *)malloc((size_t)nq * 16u);
    for (uint32_t f = 0; f < nq; f++) {
      uint32_t *q = m->quads + f * 4u;
      for (uint32_t k = 0; k < 4u; k++) {
        uint32_t a = q[k], b = q[(k + 1u) & 3u];
        if (a > b) { uint32_t t = a; a = b; b = t; }
        for (uint32_t s = (a * 73856093u ^ b * 19349663u) & mask;; s = (s + 1u) & mask) {
          if (!ht[s].cnt) { ht[s] = (SE){ a, b, f, 0u, ne, 1u }; qe[f * 4u + k] = ne++; break; }
          if (ht[s].a == a && ht[s].b == b) { ht[s].f1 = f; ht[s].cnt = 2u; qe[f * 4u + k] = ht[s].eid; break; }
        }
      }
    }
    uint32_t onv = nv + nq + ne, onq = nq * 4u;
    SubdivVert *ov = (SubdivVert *)calloc(onv, sizeof(SubdivVert)), *fp = ov + nv, *ep = fp + nq;
    float *acc = (float *)calloc((size_t)nv * 7u, 4u);
    for (uint32_t f = 0; f < nq; f++) {
      uint32_t *q = m->quads + f * 4u;
      for (int k = 0; k < 4; k++) for (int j = 0; j < 5; j++) fp[f].p[j] += m->verts[q[k]].p[j] * 0.25f;
      for (int k = 0; k < 4; k++) { float *a = acc + q[k] * 7u; for (int j = 0; j < 3; j++) a[j] += fp[f].p[j]; a[6] += 1.0f; }
    }
    for (uint32_t s = 0; s < hsz; s++) if (ht[s].cnt) {
      uint32_t a = ht[s].a, b = ht[s].b, eid = ht[s].eid;
      const float *va = m->verts[a].p, *vb = m->verts[b].p;
      float *aa = acc + a * 7u + 3u, *ab = acc + b * 7u + 3u;
      for (int j = 0; j < 5; j++) {
        float mid = 0.5f * (va[j] + vb[j]);
        ep[eid].p[j] = j < 3 ? (0.5f * mid + 0.25f * (fp[ht[s].f0].p[j] + fp[ht[s].f1].p[j])) : mid;
        if (j < 3) { aa[j] += mid; ab[j] += mid; }
      }
    }
    for (uint32_t i = 0; i < nv; i++) {
      ov[i] = m->verts[i];
      float n = acc[i * 7u + 6u], inv = 1.0f / n;
      for (int j = 0; j < 3; j++) ov[i].p[j] = (acc[i * 7u + j] * inv + 2.0f * acc[i * 7u + 3u + j] * inv + (n - 3.0f) * m->verts[i].p[j]) * inv;
    }
    uint32_t *oq = (uint32_t *)malloc((size_t)onq * 16u);
    for (uint32_t f = 0; f < nq; f++) {
      uint32_t *q = m->quads + f * 4u, *e = qe + f * 4u;
      for (uint32_t k = 0; k < 4u; k++) { uint32_t *o = oq + (f * 4u + k) * 4u; o[0] = q[k]; o[1] = nv + nq + e[k]; o[2] = nv + f; o[3] = nv + nq + e[(k + 3u) & 3u]; }
    }
#ifdef HALOCLINE_DEV
    size_t sb = (size_t)hsz * sizeof(SE) + (size_t)(nq + onq) * 16u + (size_t)onv * sizeof(SubdivVert) + (size_t)nv * 28u;
    if (sb > g_subdiv_peak_ram_bytes) g_subdiv_peak_ram_bytes = sb;
#endif
    SHIP_FREE(ht); SHIP_FREE(qe); SHIP_FREE(acc); SHIP_FREE(m->verts); SHIP_FREE(m->quads);
    m->verts = ov; m->quads = oq; m->nv = m->cap_v = onv; m->nq = m->cap_q = onq;
  }
#ifdef HALOCLINE_DEV
  g_subdiv_total_fine_tri += m->nq * 2u;
#endif
}
