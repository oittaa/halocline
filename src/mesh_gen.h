/* mesh_gen.h — 64K Ultra-Compact High-RAM Procedural Geometry Engine for HALOCLINE (r6).
 * 768^2/640^2/576^2 deterministic eroded terrains, 272^3 L3-SDFs, Level-2 Catmull-Clark Arctic Terns,
 * grounded Act 2 flora, silky downhill Act 3 lava + caldera rim, Naica crystals, cleared Act 5 narwhals. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MG_PI  3.14159265f
#define MG_TAU 6.28318530f
#ifdef HALOCLINE_SHIP
#define MG_NOINL static __attribute__((noinline))
#else
#define MG_NOINL static
#endif

enum {
  MAT_SAND = 0, MAT_REEF_ROCK, MAT_CORAL_BRANCH, MAT_CORAL_BRAIN, MAT_KELP_STALK,
  MAT_KELP_BLADE, MAT_FISH_SILVER, MAT_MANTA, MAT_ABYSS_BASALT, MAT_GLASS_SPONGE,
  MAT_SULFIDE_CHIMNEY, MAT_MAGMA_CRUST, MAT_BRINE_CARBONATE, MAT_GLACIAL_ICE,
  MAT_ICE_CRYSTAL, MAT_NARWHAL, MAT_TUBEWORM, MAT_MINERAL_CRYSTAL, MAT_POLAR_BENTHIC,
  MAT_AIR_BUBBLE, MAT_BRINE_CRYSTAL, MAT_VSQUID, MAT_SEABIRD, MAT_CENOTE_ROOT
};

#define WZ_REEF  0.0f
#define WZ_ABYSS 1000.0f
#define WZ_MAGMA 2000.0f
#define WZ_BRINE 3000.0f
#define WZ_ICE   4000.0f

typedef struct { float px, py, pz, uvx, nx, ny, nz, uvy, r, g, b, mat; } GeoVert;
typedef struct { uint32_t v_off, i_off, v_cnt, i_cnt; } MeshRange;
typedef struct { float m[12]; uint32_t blas_id, custom_idx; } StaticInst;

enum {
  MESH_REEF_TERRAIN = 0, MESH_SEA_ARCH, MESH_CORAL_STAG0, MESH_CORAL_STAG1,
  MESH_CORAL_TABLE, MESH_CORAL_BRAIN, MESH_KELP0, MESH_KELP1, MESH_KELP2,
  MESH_ABYSS_CANYON, MESH_GLASS_SPONGE, MESH_MAGMA_VALLEY,
  MESH_CHIMNEY0, MESH_CHIMNEY1, MESH_CHIMNEY2,
  MESH_BRINE_BASIN, MESH_KARST_ARCH, MESH_KARST_PILLAR,
  MESH_ICE_CEILING, MESH_ICE_STALACTITE0, MESH_ICE_STALACTITE1, MESH_ICEBERG,
  MESH_DYN_FISH, MESH_DYN_MANTA, MESH_DYN_CRYSTAL,
  MESH_KARST_PILLAR2, MESH_ICEBERG2, MESH_ICE_FLOE, MESH_ICE_FLOOR, MESH_ICE_ARCH,
  MESH_BRINICLE, MESH_DYN_NARWHAL, MESH_DYN_VSQUID,
  MESH_BRINE_CRYSTALS, MESH_BRINE_RIBS, MESH_CENOTE_VAULT, MESH_STALACTITE_CURTAIN,
  MESH_ABYSS_ARCH, MESH_BASALT_PILLAR, MESH_SEA_FAN,
  MESH_LAVAFALL, MESH_TUBEWORM0, MESH_TUBEWORM1, MESH_VENT_CRYSTAL,
  MESH_POLAR_SEASTAR, MESH_ANCHOR_ICE_FLOWER, MESH_POLAR_SPONGE, MESH_DYN_BUBBLE,
  MESH_ICEBERG3, MESH_BRASH_ICE, MESH_REEF_SEAFAN, MESH_DYN_BIRD,
  MESH_KELP3, MESH_REEF_SEAFAN1, MESH_DYN_NARWHAL1, MESH_DYN_NARWHAL2,
  MESH_SAND_BOULDER, MESH_REEF_COBBLE, MESH_REEF_RUBBLE, MESH_CENOTE_ROOTS,
  MESH_SEA_FAN1, MESH_GLASS_SPONGE1, MESH_DYN_BIRD1, MESH_DYN_BIRD2, MESH_DYN_BIRD3,
  MESH_DYN_MANTA1, MESH_DYN_MANTA2,
  MESH_COUNT
};

/* ---- Core Math, Unified 3D Noise & Geometry Core ---- */
static uint32_t mg_seed;
MG_NOINL float mg_rnd(void) { mg_seed = mg_seed * 1664525u + 1013904223u; return (float)(mg_seed >> 8) * (1.0f / 16777216.0f); }
MG_NOINL float mg_clamp(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
MG_NOINL float mg_smooth(float e0, float e1, float x) { float t = mg_clamp((x - e0) / (e1 - e0), 0, 1); return t * t * (3.0f - 2.0f * t); }
MG_NOINL float mg_len3(float x, float y, float z) { return sqrtf(x * x + y * y + z * z); }
#define mg_len2(x, z) mg_len3((x), 0, (z))
MG_NOINL float mg_hash3(int x, int y, int z) {
  uint32_t h = (uint32_t)(x * 374761393 + y * 668265263 + z * 2147483647);
  h = (h ^ (h >> 13)) * 1274126177u;
  return (float)((h ^ (h >> 16)) & 0xFFFFFFu) * (1.0f / 16777216.0f);
}
MG_NOINL float mg_fbm3(float x, float y, float z, int oct, int ridge) {
  float s = 0, a = 0.5f, f = 1.0f;
  for (int i = 0; i < oct; i++) {
    float p[3] = { x * f, y * f, z * f }, fp[3], c[4]; int ip[3];
    for (int k = 0; k < 3; k++) { ip[k] = (int)floorf(p[k]); float t = p[k] - ip[k]; fp[k] = t * t * (3.0f - 2.0f * t); }
    for (int k = 0; k < 4; k++) { float u = mg_hash3(ip[0], ip[1] + (k & 1), ip[2] + (k >> 1)); c[k] = u + (mg_hash3(ip[0] + 1, ip[1] + (k & 1), ip[2] + (k >> 1)) - u) * fp[0]; }
    float d0 = c[0] + (c[1] - c[0]) * fp[1], n = (d0 + ((c[2] + (c[3] - c[2]) * fp[1]) - d0) * fp[2]) * 2.0f - 1.0f;
    if (ridge) { n = 1.0f - fabsf(n); n *= n; }
    s += a * n; f *= 2.07f; a *= 0.5f;
  }
  return s;
}
#define mg_fbm(x, z, o)   mg_fbm3((x), 0, (z), (o), 0)
#define mg_ridge(x, z, o) mg_fbm3((x), 0, (z), (o), 1)
MG_NOINL float mg_voro2(float x, float z, float *oe, float *oi) {
  int ix = (int)floorf(x), iz = (int)floorf(z);
  float fx = x - ix, fz = z - iz, d1 = 9.0f, d2 = 9.0f, cid = 0;
  for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    float rx = dx + mg_hash3(ix + dx, 0, iz + dz) - fx, rz = dz + mg_hash3(ix + dx + 31, 0, iz + dz + 17) - fz, d = rx * rx + rz * rz;
    if (d < d1) { d2 = d1; d1 = d; cid = mg_hash3(ix + dx + 71, 0, iz + dz + 53); } else if (d < d2) d2 = d;
  }
  float f1 = sqrtf(d1); if (oe) *oe = sqrtf(d2) - f1; if (oi) *oi = cid; return f1;
}
MG_NOINL float mg_smin(float a, float b, float k) { float h = mg_clamp(0.5f + 0.5f * (b - a) / k, 0, 1); return b + (a - b) * h - k * h * (1.0f - h); }
#define mg_smax(a, b, k) (-mg_smin(-(a), -(b), (k)))

typedef struct { GeoVert *verts; uint32_t nv, cap_v, *idx, ni, cap_i; MeshRange ranges[MESH_COUNT]; StaticInst *insts; uint32_t ninst, cap_inst; } GeoData;
static GeoData  g_geo;
static float    g_vent_mouths[24][4];
static uint32_t g_narwhal_rest_voff = 0, g_act2_phys_v_total = 0;

MG_NOINL void geo_grow(void **p, uint32_t *cap, uint32_t need, size_t esz) {
  if (need <= *cap) return;
  uint32_t nc = *cap ? *cap : 4096u;
  while (nc < need) nc *= 2u;
  *p = realloc(*p, (size_t)(*cap = nc) * esz);
}
#define geo_reserve_v(n) geo_grow((void **)&g_geo.verts, &g_geo.cap_v, g_geo.nv + (n), sizeof(GeoVert))
#define geo_reserve_i(n) geo_grow((void **)&g_geo.idx,   &g_geo.cap_i, g_geo.ni + (n), 4u)

static float g_cr, g_cg, g_cb, g_cmat;
MG_NOINL void geo_col(float r, float g, float b, int mat) { g_cr = r; g_cg = g; g_cb = b; g_cmat = (float)mat; }
MG_NOINL void geo_v(float x, float y, float z, float u, float v) {
  geo_reserve_v(1u); g_geo.verts[g_geo.nv++] = (GeoVert){ x, y, z, u, 0, 1, 0, v, g_cr, g_cg, g_cb, g_cmat };
}
MG_NOINL void geo_add_tri(uint32_t a, uint32_t b, uint32_t c) {
  geo_reserve_i(3u); g_geo.idx[g_geo.ni++] = a; g_geo.idx[g_geo.ni++] = b; g_geo.idx[g_geo.ni++] = c;
}
MG_NOINL void geo_grid(uint32_t st, int nx, int ny, int wrap, int flip) {
  int stride = wrap ? nx : nx + 1;
  for (int iy = 0; iy < ny; iy++) for (int ix = 0; ix < nx; ix++) {
    uint32_t a = st + (uint32_t)(iy * stride + ix), b = a + 1u - (uint32_t)(wrap && ix + 1 == nx ? nx : 0), c = a + stride, d = b + stride;
    geo_add_tri(a, flip ? d : b, flip ? b : d); geo_add_tri(a, flip ? c : d, flip ? d : c);
  }
}
MG_NOINL void geo_add_inst(uint32_t bid, float tx, float ty, float tz, float rx, float ry, float rz, float sx, float sy, uint32_t seed) {
  geo_grow((void **)&g_geo.insts, &g_geo.cap_inst, g_geo.ninst + 1u, sizeof(StaticInst));
  float cx = cosf(rx), sxr = sinf(rx), cy = cosf(ry), syr = sinf(ry), cz = cosf(rz), szr = sinf(rz);
  g_geo.insts[g_geo.ninst++] = (StaticInst){
    { (cy * cz + syr * sxr * szr) * sx, (-cy * szr + syr * sxr * cz) * sy, (syr * cx) * sx, tx,
      (cx * szr) * sx, (cx * cz) * sy, (-sxr) * sx, ty,
      (-syr * cz + cy * sxr * szr) * sx, (syr * szr + cy * sxr * cz) * sy, (cy * cx) * sx, tz },
    bid, bid | ((seed & 0xFFFu) << 12)
  };
}
MG_NOINL uint32_t geo_begin_mesh(int id) { g_geo.ranges[id].v_off = g_geo.nv; g_geo.ranges[id].i_off = g_geo.ni; return g_geo.nv; }
MG_NOINL void geo_end_mesh(int id, int mode) {
  MeshRange *r = &g_geo.ranges[id]; r->v_cnt = g_geo.nv - r->v_off; r->i_cnt = g_geo.ni - r->i_off;
  if (!mode) return;
  GeoVert *V = g_geo.verts + r->v_off; uint32_t *I = g_geo.idx + r->i_off;
  for (uint32_t i = 0; i < r->v_cnt; i++) {
    V[i].nx = V[i].ny = V[i].nz = 0;
    if (mode == 2) { V[i].r = V[i].px; V[i].g = V[i].py; V[i].b = V[i].pz; }
  }
  for (uint32_t i = 0; i < r->i_cnt; i += 3u) {
    GeoVert *a = &V[I[i]], *b = &V[I[i + 1u]], *c = &V[I[i + 2u]];
    float e1x = b->px - a->px, e1y = b->py - a->py, e1z = b->pz - a->pz, e2x = c->px - a->px, e2y = c->py - a->py, e2z = c->pz - a->pz;
    float nx = e1y * e2z - e1z * e2y, ny = e1z * e2x - e1x * e2z, nz = e1x * e2y - e1y * e2x;
    for (int k = 0; k < 3; k++) { GeoVert *v = &V[I[i + (uint32_t)k]]; v->nx += nx; v->ny += ny; v->nz += nz; }
  }
  for (uint32_t i = 0; i < r->v_cnt; i++) { float l = mg_len3(V[i].nx, V[i].ny, V[i].nz) + 1e-6f; V[i].nx /= l; V[i].ny /= l; V[i].nz /= l; }
}
MG_NOINL void geo_basis(float dx, float dy, float dz, float d[3], float u[3], float v[3]) {
  float dl = mg_len3(dx, dy, dz) + 1e-6f; d[0] = dx / dl; d[1] = dy / dl; d[2] = dz / dl;
  int f = fabsf(d[1]) < 0.9f; float ux = f ? -d[2] : 0, uy = f ? 0 : -d[2], uz = f ? d[0] : d[1], ul = mg_len3(ux, uy, uz) + 1e-6f;
  u[0] = ux / ul; u[1] = uy / ul; u[2] = uz / ul;
  v[0] = d[1] * u[2] - d[2] * u[1]; v[1] = d[2] * u[0] - d[0] * u[2]; v[2] = d[0] * u[1] - d[1] * u[0];
}

#include "l3_sculpt.h"
#include "subdiv.h"
#include "phys_bake.h"

/* ---- Shared Zone Centerlines, Exact Lava River & Ice Ceiling ---- */
MG_NOINL float lava_river_x(float z) { return 4.2f * sinf(z * 0.068f) + 0.85f * sinf(z * 0.145f + 0.6f) + 0.3f * cosf(z * 0.25f - 0.4f) + 6.5f * mg_smooth(85, 165, z); }
MG_NOINL float lava_river_w(float z) { return 2.2f + 1.25f * mg_smooth(12, 105, z) + 0.3f * sinf(z * 0.12f - 0.5f) + 0.15f * cosf(z * 0.25f + 1.0f); }
MG_NOINL float lava_river_y(float z) { return -14.55f - 0.024f * (z + 10.0f) - 4.2f * mg_smooth(65, 165, z); }
MG_NOINL float zone_cx(int z, float pz) {
  if (z == 0) return 5.5f * sinf(pz * 0.048f) - 2.0f * cosf(pz * 0.025f);
  if (z == 1) return 5.0f * sinf(pz * 0.055f);
  return z == 2 ? lava_river_x(pz) : (4.5f * sinf(pz * 0.048f) - 1.5f * cosf(pz * 0.09f));
}
MG_NOINL float ice_lead_halfw(float z) { float dz = (z - 42.0f) * 0.1f; return 4.6f + 4.0f * expf(-dz * dz) + 34.0f * mg_smooth(43, 62, z); }
MG_NOINL float ice_ceiling_height(float x, float z) {
  float d = fmaxf(fabsf(x - zone_cx(3, z)) - (ice_lead_halfw(z) - 4.6f), 0);
  float sc = mg_ridge(x * 0.13f, z * 0.13f, 4) * 5.0f + mg_fbm(x * 0.055f, z * 0.055f, 4) * 3.0f + (mg_voro2(x * 0.25f, z * 0.25f, 0, 0) - 0.45f) * 1.5f;
  return -0.35f - mg_smooth(4.4f, 8.6f, d) * (2.6f + mg_smooth(5, 24, d) * 15.0f + sc);
}

#define N_LAVA_TRIBS 12
#define NV_TRIB      84
static const int16_t g_ltrib[N_LAVA_TRIBS][7] = {
  { 1, 75,38,132,76,55, 4}, {-1,196,40,138,84,65,19}, { 1,278,41,140,88,60,31},
  {-1,358,42,140,90,68,46}, { 1,438,42,142,86,62, 9}, {-1,518,44,144,92,68,25},
  { 1,598,44,146,90,64,41}, {-1,685,48,152,96,70,53}, { 1,775,52,156,98,68,14},
  {-1,885,55,195,110,70,22}, { 1,995,60,210,115,65,38}, {-1,1115,65,225,120,75,51}
};
static float g_tx[N_LAVA_TRIBS][NV_TRIB + 1], g_tz[N_LAVA_TRIBS][NV_TRIB + 1], g_thw[N_LAVA_TRIBS][NV_TRIB + 1], g_ty[N_LAVA_TRIBS][NV_TRIB + 1];

MG_NOINL float trib_nearest(float x, float z, float *ohw, float *oys, int clr) {
  float best = clr ? (fabsf(x - lava_river_x(z)) - (lava_river_w(z) + 1.4f)) : 1e6f;
  for (int c = 0; c < N_LAVA_TRIBS; c++) {
    float z0 = g_ltrib[c][1] * 0.1f; if (z < z0 - 5.5f || z > z0 + g_ltrib[c][2] * 0.1f + 5.5f) continue;
    for (int s = 0; s < NV_TRIB; s += 3) {
      int s2 = s + 3;
      float px = g_tx[c][s], pz = g_tz[c][s], vx = g_tx[c][s2] - px, vz = g_tz[c][s2] - pz;
      float t = mg_clamp(((x - px) * vx + (z - pz) * vz) / (vx * vx + vz * vz + 1e-6f), 0, 1);
      float hw = g_thw[c][s] + (g_thw[c][s2] - g_thw[c][s]) * t;
      float v = mg_len2(x - (px + vx * t), z - (pz + vz * t)) - (clr ? (hw * 1.5f + 0.7f) : 0);
      if (v < best) { best = v; if (ohw) *ohw = hw; if (oys) *oys = g_ty[c][s] + (g_ty[c][s2] - g_ty[c][s]) * t; }
    }
  }
  return best;
}

MG_NOINL float eval_terrain_h(int zone, float x, float z) {
  float rs = zone == 1 ? 0.22f : 0.13f, rg = mg_ridge(x * rs, z * rs, 4), fb = mg_fbm(x * 0.055f, z * 0.055f, 4);
  float d = zone == 3 ? mg_len2(x, z) : fabsf(x - zone_cx(zone == 4 ? 3 : zone, z));
  if (zone == 0) {
    float sd = mg_smooth(5, 20, d), fc = mg_smooth(12, 20, d) * (1.0f - mg_smooth(90, 110, z));
    float b = -15.0f + sd * 10.0f + fb * 2.5f + rg * (0.4f + 2.2f * sd) + (1.0f - sd) * 0.2f * sinf(z * 3.0f + x + fb * 2.5f);
    return b - mg_smooth(60, 85, z) * 36.0f * (1.0f - 0.85f * fc) + fc * mg_smooth(50, 70, z) * (7.0f + 2.0f * rg);
  }
  if (zone == 1) {
    float w = mg_smooth(7.5f, 22, d) * 42.0f, cid, ed; mg_voro2(x * 0.4f, z * 0.4f, &ed, &cid);
    return -19.0f + w * 0.7f + floorf(w * 0.3f + cid * 3.0f) * 0.6f * mg_smooth(0.02f, 0.1f, ed) + rg * (7.5f + w * 0.08f) + fb * 3.0f;
  }
  if (zone == 2) {
    float rw = lava_river_w(z), ry = lava_river_y(z), bd = fmaxf(d - rw + 0.6f * fb * mg_smooth(rw, rw + 2, d), 0), bf = mg_clamp(bd / 28.0f, 0, 1);
    float cal = mg_smooth(80, 165, z) * (10.0f + 10.0f * rg) * mg_smooth(rw + 1.0f, rw + 10.0f, d)
              + mg_smooth(130, 165, z) * (28.0f + 10.0f * rg) * (1.0f - 0.65f * mg_smooth(6, 36, d));
    return ry - 0.9f * (1.0f - mg_smooth(0, rw + 1.5f, d)) + 0.25f * bd + 16.0f * bf * sqrtf(bf) + (rg * 2.2f + fb * 2.5f) * mg_smooth(rw + 0.25f, rw + 5, d) + cal;
  }
  if (zone == 3) {
    float a = atan2f(z, x), rr = 24.0f + 4.0f * sinf(a * 3.0f + 0.6f) + 2.0f * cosf(a * 5.0f);
    float pc = 1.0f - mg_smooth(2.5f, 6, mg_len2(x - 4.5f, z - 5.0f));
    return -8.5f * (1.0f - mg_smooth(rr - 12.0f, rr, d)) + (1.5f * mg_smooth(10, 15, d) + 1.5f * rg) * (1.0f - mg_smooth(19, 24, d)) * (1.0f - 0.85f * pc)
         + mg_smooth(rr - 1.5f, rr + 14, d) * 16.0f + (rg * 2.5f + fb * 2.0f) * (0.2f + 0.85f * mg_smooth(rr - 6, rr + 6, d));
  }
  float sd = mg_smooth(6, 25, d);
  return -19.0f + sd * 12.0f - mg_smooth(55, 80, z) * 18.0f + (rg * 2.5f + fb * 2.0f) * (0.4f + 0.7f * sd);
}

typedef struct { float *H; int N; float x0, x1, z0, z1; } TerrainGrid;
static TerrainGrid g_tg[5];
MG_NOINL float sample_tg(const TerrainGrid *g, float x, float z) {
  return l3_bilerp(g->H, g->N + 1, mg_clamp((x - g->x0) / (g->x1 - g->x0), 0, 0.9999f) * g->N, mg_clamp((z - g->z0) / (g->z1 - g->z0), 0, 0.9999f) * g->N, 0, 0);
}

typedef struct { float *H; int zone, N, G; float x0, dx, z0, dz; } TerrCtx;
#ifndef _OPENMP
static void terrain_row_fn(int iz, void *ud) {
  TerrCtx *c = (TerrCtx *)ud;
  float z = c->z0 + iz * c->dz;
  for (int ix = 0; ix <= c->N; ix++) c->H[iz * c->G + ix] = eval_terrain_h(c->zone, c->x0 + ix * c->dx, z);
}
#endif

/* ==== BUILDER 1: Unified Eroded Terrain (512^2 / 400^2 + 700K-900K Spike-Free Droplets!) ==== */
MG_NOINL void build_eroded_terrain(const int16_t *tc) {
  int mid = tc[0], zone = tc[1], N = tc[2], G = N + 1;
  float x0 = tc[3], x1 = tc[4], z0 = tc[5], z1 = tc[6], dx = (x1 - x0) / N, dz = (z1 - z0) / N;
  TerrainGrid *g = &g_tg[zone];
  *g = (TerrainGrid){ (float *)malloc((size_t)G * G * 4u), N, x0, x1, z0, z1 };
  float *H = g->H, *F = (float *)malloc((size_t)G * G * 4u);
#ifdef _OPENMP
  #pragma omp parallel for schedule(static)
  for (int iz = 0; iz <= N; iz++)
    for (int ix = 0; ix <= N; ix++) H[iz * G + ix] = eval_terrain_h(zone, x0 + ix * dx, z0 + iz * dz);
#else
  TerrCtx tctx = { H, zone, N, G, x0, dx, z0, dz };
  par_for(G, 16, terrain_row_fn, &tctx);
#endif
  l3_erode_terrain(H, F, G, tc[7] * 10000, 0x11A3B5u + (uint32_t)zone * 0x111111u);

  if (zone == 2) { /* Act 3 Magma: strictly monotonic downhill tributary spines + C1 smooth carved gullies! */
    for (int c = 0; c < N_LAVA_TRIBS; c++) {
      const int16_t *T = g_ltrib[c];
      for (int s = 0; s <= NV_TRIB; s++) {
        float v = (float)s / NV_TRIB, iv = 1.0f - v, wz = T[1] * 0.1f + T[2] * 0.1f * (0.3f * v + 0.7f * v * v) + 2.4f * mg_smooth(0.6f, 1.0f, v) + T[5] * 0.01f * sinf(v * 4.5f + T[6] * 0.1f) * sinf(v * MG_PI), de = lava_river_w(wz) * 0.35f;
        g_tx[c][s] = lava_river_x(wz) + T[0] * (de + (T[3] * 0.1f - de) * iv * (1.0f - 0.15f * v)); g_tz[c][s] = wz;
        g_thw[c][s] = T[4] * 0.01f * (0.1f + 0.9f * mg_smooth(0, 0.25f, v)) * (1.0f + 0.45f * mg_smooth(0.65f, 0.95f, v));
      }
      float ye = lava_river_y(g_tz[c][NV_TRIB]), yt = fmaxf(sample_tg(g, g_tx[c][0], g_tz[c][0]), ye + 3.5f);
      for (int s = 0; s <= NV_TRIB; s++) {
        float v = (float)s / NV_TRIB, we = mg_smooth(0.7f, 0.95f, v);
        g_ty[c][s] = (0.4f * sample_tg(g, g_tx[c][s], g_tz[c][s]) + 0.6f * (ye + (yt - ye) * (1.0f - v))) * (1.0f - we) + lava_river_y(g_tz[c][s]) * we;
      }
      g_ty[c][0] = yt; g_ty[c][NV_TRIB] = ye;
      for (int p = 0; p < 4; p++) for (int s = 1; s < NV_TRIB; s++) g_ty[c][s] = 0.25f * g_ty[c][s - 1] + 0.5f * g_ty[c][s] + 0.25f * g_ty[c][s + 1];
      for (int s = 1; s < NV_TRIB; s++) g_ty[c][s] = fminf(g_ty[c][s], g_ty[c][s - 1] - 0.025f);
      for (int s = NV_TRIB - 1; s >= 0; s--) g_ty[c][s] = fmaxf(g_ty[c][s], g_ty[c][s + 1] + 0.025f);
    }
    for (int iz = 0; iz <= N; iz++) {
      float z = z0 + iz * dz, rx = lava_river_x(z), rw = lava_river_w(z), ry = lava_river_y(z);
      for (int ix = 0; ix <= N; ix++) {
        float x = x0 + ix * dx, dr = fabsf(x - rx), y = H[iz * G + ix];
        if (dr < rw + 4.5f && z < 150.0f) {
          float rf = mg_clamp(dr / rw, 0, 1), by = ry - 0.9f + 0.6f * rf * rf, bt = mg_smooth(rw + 0.25f, rw + 4.5f, dr);
          float cy = dr <= rw + 0.25f ? (by + (fminf(y, by) - by) * 0.25f) : ((ry - 0.25f + 0.25f * (dr - rw)) * (1.0f - bt) + y * bt);
          y += (cy - y) * (1.0f - mg_smooth(130, 150, z));
        } else {
          float bhw = 1.0f, bys = y, bdt = trib_nearest(x, z, &bhw, &bys, 0);
          if (bdt < bhw * 2.2f + 2.2f) { float gc = (1.0f - mg_smooth(bhw * 0.9f, bhw * 2.2f + 2.0f, bdt)) * mg_smooth(rw + 0.25f, rw + 2, dr); y += ((bys - 0.3f) - y) * gc; }
        }
        H[iz * G + ix] = y;
      }
    }
  }

  static const uint8_t zmat[5] = { MAT_REEF_ROCK, MAT_ABYSS_BASALT, MAT_MAGMA_CRUST, MAT_BRINE_CARBONATE, MAT_GLACIAL_ICE };
  static const uint8_t zrgb[5][3] = { {0,0,0},{10,11,15},{10,11,10},{35,38,37},{20,36,47} };
  geo_begin_mesh(mid);
  for (int iz = 0; iz <= N; iz++) {
    float z = z0 + iz * dz, cx = zone == 0 ? zone_cx(0, z) : 0;
    for (int ix = 0; ix <= N; ix++) {
      float x = x0 + ix * dx, y = H[iz * G + ix], fl = F[iz * G + ix];
      if (zone == 0) {
        float d = fabsf(x - cx), nf = mg_fbm(x * 0.15f, z * 0.15f, 2);
        if (d < 5.5f && fl > 0.3f) H[iz * G + ix] = y = y - fl + 0.3f;
        if (d < 8.0f + 2.0f * nf + fl && z < 70.0f)
          geo_col(mg_smooth(2, 8.0f, d), mg_clamp(0.5f + fl * 0.4f, 0, 1), mg_clamp(nf * 0.6f + 0.5f, 0, 1), MAT_SAND);
        else { float n = mg_clamp(0.5f - fl * 0.25f, 0, 1); geo_col(0.3f + 0.15f * n, 0.25f + 0.1f * n, 0.25f + 0.1f * n, MAT_REEF_ROCK); }
      } else {
        if (zone == 3) { float r = mg_len2(x, z); if (r < 20.0f) H[iz * G + ix] = y = fminf(y, -1.0f - 2.6f * (1.0f - mg_smooth(12, 20, r))); }
        float c = 0.01f * mg_clamp((zone == 3 ? (1.0f + 1.2f * expf(-fabsf(y))) : 1.0f) + 0.3f * fl, 0.5f, 2.2f);
        geo_col(zrgb[zone][0] * c, zrgb[zone][1] * c, zrgb[zone][2] * c, zmat[zone]);
      }
      geo_v(x, y, z, x * 0.15f, z * 0.15f);
    }
  }
  SHIP_FREE(F); geo_grid(0, N, N, 0, 1); geo_end_mesh(mid, 1);
}

/* ==== BUILDER 2: Unified Tube, Branching Flora, Blob/Table, Eyes, Hex Prism & Fluted Spire/Chimney ==== */
MG_NOINL void add_tube_ex(uint32_t bv, const float *pts, const float *rads, int npts, int segs, float crag, int style) {
  uint32_t st = g_geo.nv - bv; float d[3] = { 0, 1, 0 }, u[3], v[3];
  for (int i = 0; i < npts; i++) {
    float px = pts[3 * i], py = pts[3 * i + 1], pz = pts[3 * i + 2], vf = (float)i / (npts - 1);
    if (i < npts - 1) geo_basis(pts[3 * i + 3] - px, pts[3 * i + 4] - py, pts[3 * i + 5] - pz, d, u, v);
    for (int s = 0; s < segs; s++) {
      float ang = s * MG_TAU / segs, ca = cosf(ang), sa = sinf(ang), rad = rads[i];
      if (crag > 0) rad *= 1.0f + crag * mg_fbm3(ca * 2.0f + px * 0.2f, vf * 6.0f, sa * 2.0f + pz * 0.2f, 3, 0);
      if (style) rad += mg_smooth(0.15f, -0.85f, u[1] * ca + v[1] * sa) * (0.6f + 0.6f * sinf(vf * 70.0f + sinf(ang * 5.0f))) * sinf(vf * MG_PI);
      geo_v(px + (u[0] * ca + v[0] * sa) * rad, py + (u[1] * ca + v[1] * sa) * rad, pz + (u[2] * ca + v[2] * sa) * rad, (float)s / segs, vf);
    }
  }
  geo_grid(st, segs, npts - 1, 1, 0);
}

MG_NOINL void add_branch_rec(uint32_t bv, float ox, float oy, float oz, float dx, float dy, float dz, float len, float rad, int depth, int mode) {
  int np = mode ? 6 : 8; float pts[24], rads[8], cx = ox, cy = oy, cz = oz, st = len / (np - 1), bx = (mg_rnd() - 0.5f) * 0.4f, bz = (mg_rnd() - 0.5f) * 0.4f;
  for (int i = 0; i < np; i++) {
    float t = (float)i / (np - 1); pts[3 * i] = cx; pts[3 * i + 1] = cy; pts[3 * i + 2] = cz;
    rads[i] = rad * (1.0f - 0.45f * t) * (i == np - 1 && !depth ? 0.15f : 1.0f);
    dx += bx * 0.15f; dy += 0.12f; dz += mode ? (mg_rnd() - 0.5f) * 0.05f : bz * 0.15f;
    float dl = mg_len3(dx, dy, dz) + 1e-6f; dx /= dl; dy /= dl; dz /= dl;
    cx += dx * st; cy += dy * st; cz += dz * st;
  }
  if (mode == 1) geo_col(mg_clamp((oy + len * 0.5f) * 0.55f, 0, 1), 1.0f - depth * 0.35f, 1.0f, MAT_CORAL_BRANCH);
  add_tube_ex(bv, pts, rads, np, depth >= 2 ? 8 : 5, mode ? 0.05f : 0.12f, 0);
  if (depth <= 0) return;
  for (int c = 0; c < (!mode && depth >= 2 ? 3 : 2); c++) {
    int att = mode ? (c + 2) : (2 + (c * 2) % (np - 3));
    float phi = mode ? 0 : mg_rnd() * MG_TAU, sp = 0.5f + 0.35f * mg_rnd();
    float ndx = dx + (mode ? (c ? 1.0f : -1.0f) : cosf(phi)) * sp, ndy = dy + 0.25f, ndz = dz + (mode ? (mg_rnd() - 0.5f) * 0.15f : sinf(phi) * sp), nl = mg_len3(ndx, ndy, ndz) + 1e-6f;
    add_branch_rec(bv, pts[3 * att], pts[3 * att + 1], pts[3 * att + 2], ndx / nl, ndy / nl, ndz / nl, len * (0.6f + 0.15f * mg_rnd()), rad * 0.65f, depth - 1, mode);
  }
}

MG_NOINL void add_blob(uint32_t bv, float ox, float oy, float oz, float rx, float ry, float rz, int nu, int nv, float crag) {
  uint32_t st = g_geo.nv - bv;
  for (int iv = 0; iv <= nv; iv++) {
    float th = (float)iv / nv * MG_PI, sth = fmaxf(sinf(th), 0.025f), cth = cosf(th);
    for (int iu = 0; iu < nu; iu++) {
      float ph = (float)iu / nu * MG_TAU, sx = sth * cosf(ph), sz = sth * sinf(ph);
      float k = crag != 0 ? (1.0f + fabsf(crag) * mg_fbm3(sx * 2.5f + ox, cth * 2.5f, sz * 2.5f + oz, 3, 0)) : 1.0f;
      float rk = crag < 0 ? k * (1.0f + 0.3f * mg_smooth(0.15f, -0.75f, cth)) : k;
      geo_v(ox + sx * rx * rk, oy + cth * ry * (crag < 0 && cth > 0 ? 0.8f : 1.0f) * k, oz + sz * rz * rk, (float)iu / nu, (float)iv / nv);
    }
  }
  geo_grid(st, nu, nv, 1, 1);
}

/* Unified table-driven blob / holdfast / boulder / cobble / table-coral / squid-mantle emitter! */
MG_NOINL void add_mesh_blobs(uint32_t bv, int mid) {
  static const uint8_t res[4][2] = { {10,6},{18,10},{28,6},{8,5} };
  static const int8_t rb[][13] = {
    { MESH_GLASS_SPONGE, MAT_ABYSS_BASALT,    0,-3, 0, 10, 8,10,  5, 15,25,35, 0 },
    { MESH_BRINE_CRYSTALS,MAT_BRINE_CARBONATE,0,-3, 0, 27,14,27,  5, 25,40,40, 0 },
    { MESH_VENT_CRYSTAL, MAT_SULFIDE_CHIMNEY, 0,-1, 0,  8, 4, 8,  5, 15,12,10, 3 },
    { MESH_REEF_RUBBLE,  MAT_REEF_ROCK,       0,-1, 0, 23, 6,20,  4, 30,25,85, 0 },
    { MESH_POLAR_SEASTAR,MAT_POLAR_BENTHIC,   0, 1, 0,  6, 2, 6,  2, 90,15, 8, 3 },
    { MESH_CORAL_STAG0,  MAT_CORAL_BRANCH,    0,-1, 0,  9, 6, 9,  5, 70,26,24, 0 },
    { MESH_REEF_SEAFAN,  MAT_CORAL_BRANCH,    0,-1, 0,  3, 2, 3,  4,  0, 0,100,0 },
    { MESH_SEA_FAN,      MAT_ABYSS_BASALT,    0,-2, 0,  9, 7, 9,  4, 15,20,25, 0 },
    { MESH_KELP0,        MAT_KELP_STALK,      0,-2, 0,  9, 7, 9,  5, 12, 0, 0, 3 },
    { MESH_SAND_BOULDER, MAT_REEF_ROCK,       0, 0, 0, 25,15,19, -5, 76,68,88, 1 },
    { MESH_SAND_BOULDER, MAT_REEF_ROCK,      10,-1, 4, 14, 9,12,  4, 56,48,86, 0 },
    { MESH_SAND_BOULDER, MAT_REEF_ROCK,      -9,-1,-4, 12, 8,10,  4, 34,34,84, 0 },
    { MESH_REEF_COBBLE,  MAT_REEF_ROCK,       0, 0, 0, 14, 9,11,  4, 66,56,88, 0 },
    { MESH_REEF_COBBLE,  MAT_REEF_ROCK,       7, 0, 3,  8, 7, 7,  4, 18,20,82, 0 },
    { MESH_REEF_COBBLE,  MAT_REEF_ROCK,      -6, 0, 4,  9, 7, 8,  4, 74,56,86, 0 },
    { MESH_REEF_COBBLE,  MAT_REEF_ROCK,       3, 0,-6,  8, 7, 7,  4, 62,34,86, 0 },
    { MESH_REEF_COBBLE,  MAT_REEF_ROCK,      -4, 0,-5,  6, 6, 6,  4, 28,29,84, 0 },
    { MESH_REEF_COBBLE,  MAT_REEF_ROCK,       8, 0,-3,  6, 6, 5,  4, 84,76,92, 0 },
    { MESH_CORAL_TABLE,  MAT_CORAL_BRANCH,    0, 5, 0,  7,17, 7,  4, 46,36,24, 2 },
    { MESH_CORAL_TABLE,  MAT_CORAL_BRANCH,    0, 6, 0, 37, 3,37,  4, 82,56,28, 2 },
    { MESH_CORAL_TABLE,  MAT_CORAL_BRANCH,    2, 8, 1, 32, 3,32,  4, 86,60,30, 2 },
    { MESH_CORAL_TABLE,  MAT_CORAL_BRANCH,   -2,10, 2, 27, 3,27,  4, 90,64,32, 2 },
    { MESH_CORAL_TABLE,  MAT_CORAL_BRANCH,    1,12,-2, 22, 3,22,  4, 94,68,35, 2 },
    { MESH_CORAL_TABLE,  MAT_CORAL_BRANCH,    0,14, 0, 16, 3,16,  4, 98,74,38, 2 },
    { MESH_DYN_BUBBLE,   MAT_AIR_BUBBLE,      0, 0, 0,  1, 1, 1,  0, 86,96,100,0 },
    { MESH_DYN_VSQUID,   MAT_VSQUID,          0, 0, 6,  5, 5,16,  0, 22, 3, 8, 1 },
    { MESH_DYN_VSQUID,   MAT_VSQUID,          4, 1, 6,  6, 1, 3,  0, 28, 4,10, 3 },
    { MESH_DYN_VSQUID,   MAT_VSQUID,         -4, 1, 6,  6, 1, 3,  0, 28, 4,10, 3 }
  };
  float sc = mid == MESH_DYN_BUBBLE ? 0.025f : 0.05f;
  for (size_t i = 0; i < sizeof(rb) / sizeof(rb[0]); i++) if (rb[i][0] == mid) {
    const int8_t *r = rb[i]; geo_col(r[9] * 0.01f, r[10] * 0.01f, r[11] * 0.01f, r[1]);
    add_blob(bv, r[2] * 0.1f, r[3] * 0.1f, r[4] * 0.1f, r[5] * sc, r[6] * sc, r[7] * sc, res[r[12]][0], res[r[12]][1], r[8] * 0.05f);
  }
}

MG_NOINL void add_eyes(uint32_t bv, float x, float y, float z, float rad, float uvy) {
  uint32_t e0 = g_geo.nv;
  for (int s = -1; s <= 1; s += 2) add_blob(bv, s * x, y, z, rad, rad, rad, 8, 5, 0);
  for (uint32_t i = e0; i < g_geo.nv; i++) g_geo.verts[i].uvy = uvy;
}

MG_NOINL void add_hex_prism(uint32_t bv, float ox, float oy, float oz, float dx, float dy, float dz, float len, float rx, float rz, float top_s, float tip_h) {
  float d[3], u[3], v[3], bp[6][3], tp[6][3], ap[3], o[3] = { ox, oy, oz }; geo_basis(dx, dy, dz, d, u, v);
  for (int k = 0; k < 3; k++) ap[k] = o[k] + d[k] * (len + tip_h);
  for (int i = 0; i < 6; i++) {
    float a = i * (MG_TAU / 6.0f), ca = cosf(a) * rx, sa = sinf(a) * rz;
    for (int k = 0; k < 3; k++) { float off = u[k] * ca + v[k] * sa; bp[i][k] = o[k] + off; tp[i][k] = o[k] + d[k] * len + off * top_s; }
  }
  static const uint8_t uv[7][2] = { {0,0},{100,0},{100,68},{0,68},{0,72},{100,72},{50,100} };
  for (int i = 0; i < 6; i++) {
    int j = (i + 1) % 6; uint32_t q = g_geo.nv - bv;
    const float *P[7] = { bp[i], bp[j], tp[j], tp[i], tp[i], tp[j], ap };
    for (int k = 0; k < 7; k++) geo_v(P[k][0], P[k][1], P[k][2], uv[k][0] * 0.01f, uv[k][1] * 0.01f);
    geo_add_tri(q, q + 1u, q + 2u); geo_add_tri(q, q + 2u, q + 3u); geo_add_tri(q + 4u, q + 5u, q + 6u);
  }
}

/* Unified Fluted Spire, Volcanic Chimney & Basalt Column: 0=Icicle, 1=Stalactite, 2=Brinicle, 3=GlassSponge, 4=PolarSponge, 5=Chimney, 6=Basalt */
MG_NOINL void add_fluted_spire(uint32_t bv, int kind, float ox, float oz, float y0, float H, float R0, int sk, float out_mouth[4]) {
  static const uint8_t cfg[7][8] = {
    { 44,24, MAT_GLACIAL_ICE,1,6, 35,78,100 }, { 30,18, MAT_BRINE_CARBONATE,1,7, 36,44,48 },
    { 48,24, MAT_GLACIAL_ICE,0,5, 52,82,100 }, { 34,20, MAT_GLASS_SPONGE,   0,10,28,76,98 },
    { 24,20, MAT_POLAR_BENTHIC,0,9,88,80,56 }, { 52,32, MAT_SULFIDE_CHIMNEY,0,7, 12,10, 9 },
    { 40,24, MAT_ABYSS_BASALT, 0,6, 10,12,16 }
  };
  const uint8_t *C = cfg[kind]; int NY = C[0], NA = C[1], dn = C[3], NR = NY - 3; uint32_t st = g_geo.nv - bv;
  geo_col(C[5] * 0.01f, C[6] * 0.01f, C[7] * 0.01f, C[2]);
  for (int iy = 0; iy <= NY; iy++) {
    float t = (kind >= 5 && iy > NR) ? 1.0f : (float)iy / (kind >= 5 ? NR : NY), lx = ox, lz = oz;
    float y = dn ? (y0 - t * H) : (y0 + t * (kind == 3 || kind == 4 ? H - y0 : H)), rad = R0, flg = 0, rsc = 1.0f, ycr = 0;
    float uvy = t * (kind == 5 ? (out_mouth ? 0.9f : 0.72f) : 1.0f), lat = 0;
    if (dn) rad = (!iy || iy == NY) ? 0.02f : R0 * (1.0f - t + expf(-t * 5.0f)) * (1.0f + 0.12f * sinf(t * 24.0f + sk));
    else if (kind == 2) { float sp = sinf(t * MG_PI); lx += 0.45f * sinf(t * 4.5f) * sp; rad = 0.4f + 0.3f * sp + 2.5f * expf(-t * 7.0f) + expf((t - 1.0f) * 7.0f); }
    else if (kind == 3) { float p = sk * 1.5f + 0.35f, ln = 0.1f + (sk ? 0.7f : 0.4f) * t * t; lx = cosf(p) * ln; lz = sinf(p) * ln; rad = (0.1f + 0.25f * sqrtf(t) + 0.1f * t * t) * (iy == NY ? 0.5f : 1.0f); lat = 0.45f * cosf(t * 24.0f) * t; }
    else if (kind == 4) { rad = R0 * (0.7f + 0.4f * sinf(t * 3.0f) + 0.1f * sinf(t * 22.0f + sk)); if (iy == NY) { rad *= 0.4f; y -= H * 0.35f; } }
    else {
      lx += 0.45f * sinf(t * 2.5f + sk) * t; lz += 0.35f * cosf(t * 2.0f + sk) * t; rad = R0 * (1.0f - (kind == 6 ? 0.25f : 0.6f) * t);
      if (iy == NR && out_mouth) { out_mouth[0] = lx; out_mouth[1] = y0 + H; out_mouth[2] = lz; out_mouth[3] = rad * 0.65f; }
      flg = fmaxf(sinf(t * 22.0f + sk), 0); flg *= flg * flg * sinf(t * MG_PI) * (kind == 6 ? 0.35f : 1.0f);
      if (iy > NR) { int d = iy - NR; rsc = 1.0f - 0.3f * d; ycr = out_mouth ? -0.6f * d : 0.15f * d; if (out_mouth) uvy = 0.92f + 0.03f * d; }
    }
    for (int ia = 0; ia < NA; ia++) {
      float ang = ia * MG_TAU / NA, ca = cosf(ang), sa = sinf(ang), r = rad, yy = y + ycr;
      if (kind == 3) r *= 1.0f + lat * sinf(ang * 10.0f);
      else if (kind >= 5) {
        if (iy > NR && out_mouth) r = rad * rsc;
        else { float crg = mg_ridge(ca * 2.2f + sk * 3.0f, t * 5.0f + sa * 2.0f, 3), sh = flg * (1.0f + 0.5f * crg) * R0; r = (rad * (0.75f + 0.4f * crg) + sh) * rsc; yy += 0.25f * sinf(ang * 3.0f) * t - sh * 0.4f; }
      }
      if (kind != 3 && kind != 5) r *= 0.9f + 0.15f * cosf(ang * C[4] + t * 3.5f + sk);
      geo_v(lx + ca * r, yy, lz + sa * r, (float)ia / NA, uvy);
    }
  }
  geo_grid(st, NA, NY, 1, dn);
}

/* ==== BUILDER 3: Table-Driven L3-SDF Sculptor (12 High-RAM 208^3 Hero Sculptures!) ==== */
MG_NOINL float sd_poly(float x, float y, float z, const int8_t (*pl)[4], int n, float k) {
  float d = -1e6f;
  for (int i = 0; i < n; i++) { float v = (pl[i][0] * x + pl[i][1] * y + pl[i][2] * z) * 0.01f - pl[i][3] * 0.2f; d = i ? mg_smax(d, v, k) : v; }
  return d;
}

/* Contiguous SDF IDs: 0=SeaArch, 1=AbyssArch, 2=BrineRibs, 3=IceArch, 4..7=Icebergs/Floe, 8..9=Karst, 10=Brain, 11=Vault */
static float sdf_unified(float x, float y, float z, int id) {
  if (id < 4) {
    static const int16_t ac[4][9] = {
      { -185,205,160,24,195,365,115,-112,56 }, { -180,225,312,19,240,420,118, -10,95 },
      {   -4, 68, 58, 4, 56, 55, 10,   0,10 }, { -195,195,165,16,200,320,110,-105,60 }
    };
    const int16_t *A = ac[id]; float d = 1e6f; int nr = id == 2 ? 1 : 0;
    for (int k = -nr; k <= nr; k++) {
      int ak = k ? 1 : 0; float y0 = A[0] * 0.1f, rx = A[1] * 0.1f - ak * 0.9f, ry = A[2] * 0.1f - ak * 0.7f;
      float ang = atan2f(fmaxf(y - y0, 0), -x), u = fabsf(mg_clamp(ang / MG_PI, 0, 1) - 0.5f) * 2.0f;
      float dx = x + rx * cosf(ang), dy = y - (y0 + ry * sinf(ang)), dz = z - k * 1.5f - A[3] * 0.1f * sinf(ang * 2.0f);
      d = mg_smin(d, sqrtf(dx * dx + dy * dy * 1.2f + dz * dz * 0.85f) - (A[4] + A[5] * u * u) * 0.01f, 0.65f);
    }
    if (id == 2) { float cz = fmaxf(fabsf(z) - 2.0f, 0); return fmaxf(mg_smin(d, mg_len3(x, y - 5.0f, cz) - 0.4f, 0.55f) + (mg_fbm3(x * 0.45f, y * 0.45f, z * 0.45f, 3, 1) - 0.45f) * 0.3f, -y - 0.2f); }
    float f = id == 1 ? 0.35f : 0.2f; d += (mg_fbm3(x * f, y * 0.2f, z * f, 3, 1) - 0.5f) * (id == 1 ? 2.4f : 1.4f);
    d = mg_smax(d, -(mg_len2(x / (A[6] * 0.1f), (y - A[7] * 0.1f) / (A[8] * 0.1f)) - 1.0f) * 5.0f, 1.0f);
    return id == 3 ? fmaxf(d, y + 0.45f) : d;
  }
  if (id < 8) {
    static const int8_t PL[][4] = {
      {80,53,28,68},{-84,50,22,67},{20,47,86,63},{-18,54,-82,69},{56,63,-54,76},{-52,65,56,79},
      {82,52,-24,52},{-80,54,-26,54},{22,50,84,50},{-20,51,-84,51},{24,96,16,88},
      {86,45,24,65},{-80,53,28,75},{18,48,86,68},{-22,50,-84,70},{54,64,-54,89},
      {84,48,-26,51},{-82,54,-20,56},{24,49,84,52},{-22,53,-82,55},
      {94,0,30,55},{-95,0,24,59},{26,0,94,53},{-24,0,-95,56},{-24,96,14,57},
      {94,0,34,82},{-92,0,39,86},{24,0,97,58},{-32,0,-95,62},{66,0,-75,74},{-68,0,-73,76},{19,98,-8,81},
      {92,0,38,47},{-90,0,42,49},{30,0,95,41},{-28,0,-96,42},{-12,99,0,41},
      {92,0,38,32},{-88,0,46,33},{34,0,94,30},{-40,0,-91,31},{76,0,-65,30},{-74,0,-67,31}
    };
    static const int8_t LB[4][3][4] = {
      { {49,3,0,6},{-52,-4,6,5},{0,0,0,0} }, { {24,6,11,5},{-36,24,16,4},{-44,-24,20,5} },
      { {0,0,25,7},{-39,-31,32,5},{0,0,0,0} }, { {0,0,37,6},{0,0,0,0},{0,0,0,0} }
    };
    int v = id - 4; float d = 1e6f;
    for (int k = 0; k < 3; k++) if (LB[v][k][3]) d = mg_smin(d, sd_poly(x + LB[v][k][0] * 0.2f, y, z + LB[v][k][1] * 0.2f, PL + LB[v][k][2], LB[v][k][3], 0.08f), 0.22f);
    if (v == 3) return fmaxf(fmaxf(d + 0.7f * expf(-y * y * 5.5f) + fmaxf(-y, 0) * 0.35f, y - 0.75f), -y - 2.65f);
    if (v == 0) {
      d = mg_smin(d, fmaxf(fmaxf(fabsf(x) - 12.0f, fabsf(z) - 7.0f), 0.95f * y + 0.25f * x - 15.0f), 0.3f);
      float ax = fabsf(x - 0.5f); d = mg_smax(d, -mg_smax(fmaxf(ax - 6.5f, -y - 5.0f), y - (11.0f - 0.15f * ax * ax - 0.7f * ax), 0.3f), 0.25f);
    } else if (v == 1) {
      float gx = x - 1.8f, gy = y - 2.0f, gz = z - 9.0f;
      d = mg_smax(d, -(sqrtf(gx * gx * 0.45f + gy * gy * 0.9f + gz * gz * 0.4f) - 5.0f), 0.25f);
      d = mg_smax(d, -fmaxf(fabsf((x - 1.5f) * 0.7f - z * 0.7f) - 2.2f, 5.5f - y), 0.25f);
    } else {
      float cx = (x - 1.8f) * 0.9f + z * 0.4f; d = mg_smax(d, -fmaxf(fabsf(cx) - (0.65f + fmaxf(y - 3.5f, 0) * 0.25f), 4.0f - y), 0.2f);
    }
    float r1 = mg_ridge(x * 0.13f + v * 3.1f, z * 0.13f + y * 0.06f, 3), r2 = mg_ridge(x * 0.28f - y * 0.1f, z * 0.28f + v * 5.0f, 2);
    float fl = fabsf(sinf(y * 0.5f + x * 0.14f - z * 0.12f + r1 * 1.1f)), rs = 0.35f + 0.65f * mg_smooth(-1.5f, 3.5f, y);
    float notch = 1.65f * expf(-((y - 0.45f) * (y - 0.45f)) * 1.6f) - 0.95f * expf(-((y + 2.2f) * (y + 2.2f)) * 0.5f);
    return fmaxf(d, -y - 10.0f) + notch + ((0.55f - r1) * 1.85f + (0.5f - r2) * 0.55f) * rs - fl * 0.28f;
  }
  if (id < 10) {
    int v = id - 8; float H = v ? 8.5f : 11.0f, lx = x - (v ? -0.15f : 0.15f) * y, lz = z - (v ? 0.15f : -0.1f) * y;
    return fmaxf(mg_len2(lx, lz) - (1.2f + 0.65f * expf(-fabsf(y) * 0.65f) + 0.7f * mg_smooth(H * 0.45f, H * 0.85f, y)), fmaxf(-y - 4.5f, y - H)) + mg_fbm3(x * 0.4f + v * 5.0f, y * 0.4f, z * 0.4f, 3, 0) * 0.6f + sinf(atan2f(lz, lx) * 7.0f + y * 0.35f) * 0.2f;
  }
  if (id == 10) {
    float r2 = x * x + z * z, y0 = y - 0.65f;
    return fmaxf(mg_smin(sqrtf(r2 * 0.55f + y0 * y0 * 0.8f) - 1.0f, fmaxf(sqrtf(r2 * 1.4f) - 0.7f, y - 0.35f), 0.3f), -y - 0.25f) - sinf(x * 12.0f + sinf(z * 12.0f + y * 4.0f) * 2.0f) * 0.08f;
  }
  float r = mg_len2(x, z), a = atan2f(z, x), crg = mg_fbm3(x * 0.12f, y * 0.12f, z * 0.12f, 3, 1);
  float d = mg_smin(fabsf(y - (24.0f - 0.01f * r * r)) - (2.6f + crg), fmaxf(28.0f - r + (crg - 0.5f) * 2.2f, y - 24.0f), 2.8f) + (crg - 0.5f) * 2.0f;
  return fmaxf(fmaxf(mg_smax(d, 9.5f + 2.0f * sinf(a * 3.0f + 0.55f) + 1.4f * cosf(a * 5.0f - 0.85f) - r, 1.4f), 9.5f - y), r - 42.0f);
}

static void col_unified(float y, float ny, float ao, int id, float *r, float *g, float *b, float *u, float *vv) {
  if (id >= 3 && id <= 7) { float sn = mg_smooth(0.6f, 0.9f, ny), c = 0.4f + 0.6f * ao; *r = (0.25f + 0.7f * sn) * c; *g = (0.65f + 0.3f * sn) * c; *b = c; *u *= 0.8f; *vv *= 0.8f; return; }
  static const uint8_t pal[7][3] = { {36,32,29},{14,18,24},{46,64,60},{64,68,68},{64,68,68},{78,64,28},{56,64,72} };
  int pi = id < 3 ? id : (id - 5);
  float s = 0.01f * (0.4f + 0.6f * ao) * ((id == 8 || id == 9) ? (1.0f + expf(-fabsf(y))) : 1.0f);
  *r = pal[pi][0] * s; *g = pal[pi][1] * s; *b = pal[pi][2] * s;
}

/* ---- BUILDER 4: Hero Narwhal & Ultra-Compact Watertight Catmull-Clark Arctic Tern ---- */
MG_NOINL void add_narwhal_mesh(uint32_t bv) {
  uint32_t st = g_geo.nv - bv; geo_col(0, 0, 0, MAT_NARWHAL);
  for (int i = 0; i <= 80; i++) {
    float s = 0.5f * (1.0f - cosf(i / 80.0f * MG_PI)), sp = sinf(sqrtf(s) * MG_PI);
    float rx = 0.55f * sp * (1.0f - 0.6f * mg_smooth(0.55f, 0.95f, s)) + 0.005f, ry = 0.55f * sp * (1.0f + 0.3f * mg_smooth(0.6f, 0.9f, s)) + 0.005f, ay = 0.05f * sinf(s * MG_PI) - 0.1f * s * s;
    for (int j = 0; j < 48; j++) { float a = j * (MG_TAU / 48.0f), sa = sinf(a); geo_v(cosf(a) * rx, ay + sa * ry, 2.2f - s * 4.75f, s, 0.5f + 0.5f * sa); }
  }
  geo_grid(st, 48, 80, 1, 1);
  static const int8_t fp[2][8] = { {7,16,21,-12,8,2,-4,4}, {0,15,-45,-8,9,5,-2,7} };
  for (int fl = 0; fl < 2; fl++) for (int sd = -1; sd <= 1; sd += 2) {
    const int8_t *F = fp[fl]; uint32_t fst = g_geo.nv - bv;
    for (int iu = 0; iu <= 20; iu++) {
      float fu = 0.5f * (1.0f - cosf(iu / 20.0f * MG_PI)), tr = sqrtf(fmaxf(1.0f - fu * fu * 0.95f, 1e-6f));
      float x = sd * (F[0] + F[1] * fu) * 0.05f, zl = (F[2] + F[3] * fu) * 0.05f;
      float ch = fmaxf((F[4] + F[5] * sinf(fu * 3.0f)) * 0.05f * tr, 0.01f), th = 0.05f * (1.0f - 0.65f * fu) * tr;
      for (int ia = 0; ia < 20; ia++) { float a = ia * (MG_TAU / 20.0f), fc = 0.5f * (1.0f - cosf(a)), sa = sinf(a); geo_v(x, F[6] * 0.05f + sa * th * sqrtf(fc + 0.005f) * (1.0f - 0.75f * fc) * 1.5f, zl - fc * ch, fu, F[7] * 0.5f + 0.5f * sa); }
    }
    geo_grid(fst, 20, 20, 1, sd > 0);
  }
  uint32_t tst = g_geo.nv - bv;
  for (int it = 0; it <= 64; it++) {
    float ft = it / 64.0f, rad = 0.05f * (1.0f - 0.9f * ft) + 0.005f;
    for (int ia = 0; ia < 20; ia++) { float a = ia * (MG_TAU / 20.0f), r = rad * (0.9f + 0.1f * sinf(a * 4.0f + ft * 48.0f)); geo_v(-0.05f + cosf(a) * r, -0.05f + sinf(a) * r, 2.0f + ft * 2.8f, ft, -2.0f); }
  }
  geo_grid(tst, 20, 64, 1, 0);
  add_eyes(bv, 0.4f, -0.1f, 1.8f, 0.03f, -3.0f);
}

/* Watertight Level-2 Catmull-Clark Arctic Tern (94 coarse quads -> 1,504 smooth quads = 3,008 tris!) */
MG_NOINL void add_arctic_tern_mesh(uint32_t bv) {
  static const int8_t rs[10][5] = { {64,22,2,2,0},{50,26,9,9,10},{40,34,20,22,18},{31,39,36,35,26},{20,28,34,32,36},{13,14,60,55,4},{-1,9,66,60,40},{-15,9,54,46,96},{-32,11,32,24,80},{-49,12,26,10,88} };
  static const int8_t exs[7][6] = {
    { 13,29, 22,35,18,22 },{ 25,59, 26,32,16,16 },{ 38,56, 15,25,12,12 },{ 53,41, -4,16, 8, 8 },{ 66,24,-25, 5, 3, 4 },
    {  5,11,-64, 8, 4, 0 },{  9, 9,-88, 4, 2, 0 }
  };
  SubdivMesh m = {0}; uint32_t R[10][4];
  for (int i = 0; i < 10; i++) {
    const int8_t *r = rs[i];
    for (int k = 0; k < 4; k++) R[i][k] = subdiv_add_v(&m, (k < 2 ? 1 : -1) * r[2] * 0.002f, (r[1] + (k == 0 || k == 3 ? 1 : -1) * r[3]) * 0.002f, r[0] * 0.01f, 0, r[4] * 0.01f);
  }
  subdiv_add_q(&m, 1, R[0][0], R[0][1], R[0][2], R[0][3]);
  for (int i = 0; i < 9; i++) for (int k = 0; k < 4; k++) if (!((i == 5 || i == 8) && !(k & 1))) subdiv_add_q(&m, 0, R[i][k], R[i][(k + 1) & 3], R[i + 1][(k + 1) & 3], R[i + 1][k]);
  subdiv_add_q(&m, 0, R[9][0], R[9][1], R[9][2], R[9][3]);
  for (int ex = 0; ex < 2; ex++) for (int sdi = 0; sdi < 2; sdi++) {
    int ri = ex ? 8 : 5, s0 = ex ? 5 : 0, s1 = ex ? 7 : 5; float sd = sdi ? -1.0f : 1.0f;
    uint32_t pv[4] = { R[ri][sdi ? 3 : 0], R[ri][sdi ? 2 : 1], R[ri + 1][sdi ? 2 : 1], R[ri + 1][sdi ? 3 : 0] };
    for (int s = s0; s < s1; s++) {
      const int8_t *w = exs[s]; uint32_t cur[4]; float ax = w[0] * 0.02f;
      for (int p = 0; p < 4; p++) {
        int te = p >> 1, top = !((p + 1) & 2);
        cur[p] = subdiv_add_v(&m, sd * ax, (w[1] + (top ? w[4] : -w[4]) + (te ? 0 : w[5])) * 0.002f, (w[2] - te * w[3]) * 0.01f, ex ? 0 : ax * 0.75f, ex ? 0.95f : (float)te);
      }
      for (int p = 0; p < 4; p++) subdiv_add_q(&m, !sdi, pv[p], cur[p], cur[(p + 1) & 3], pv[(p + 1) & 3]);
      memcpy(pv, cur, 16);
    }
    subdiv_add_q(&m, sdi, pv[0], pv[1], pv[2], pv[3]);
  }
  subdiv_catmull_clark(&m, 2);
  uint32_t st = g_geo.nv - bv; geo_col(0, 0, 0, MAT_SEABIRD);
  for (uint32_t i = 0; i < m.nv; i++) { const float *p = m.verts[i].p; geo_v(p[0], p[1], p[2], p[3], p[4]); }
  for (uint32_t f = 0; f < m.nq; f++) { uint32_t *q = m.quads + f * 4u; for (int t = 0; t < 2; t++) geo_add_tri(st + q[0], st + q[1 + t], st + q[2 + t]); }
  SHIP_FREE(m.verts); SHIP_FREE(m.quads);
  add_eyes(bv, 0.05f, 0.1f, 0.35f, 0.015f, -2.0f);
}

/* ---- BUILDER 5: Compact Table-Driven Instance Scatter Engine ---- */
typedef struct { uint8_t mids[4], nvar, zone, flags, count, seed, sc0, scsp, syv, rx; int8_t d0, yoff, ymin, ymax; int16_t z0, zsp, dsp; } ScatterCfg;
static float g_z0_obs[1200][3];
static int g_z0_nobs;

MG_NOINL void run_scatter(const ScatterCfg *s, int mult) {
  uint32_t sb = (uint32_t)s->seed * 10u; mg_seed = 0x5A179901u ^ (sb * 2654435761u);
  int cnt = s->count * mult;
  float wz = (float)(s->zone == 5 ? 4 : s->zone) * 1000.0f, z0 = s->z0 * 0.1f, zsp = s->zsp * 0.1f, dsp = s->dsp * 0.1f;
  float d0 = s->d0 * 0.2f, yoff = s->yoff * 0.2f, rxm = s->rx * 0.01f, sc0 = s->sc0 * 0.01f, scsp = s->scsp * 0.01f;
  for (int i = 0; i < cnt; i++) {
    float x, z, y, side = (s->flags & 4) ? ((i & 1) ? 1.0f : -1.0f) : (mg_rnd() > 0.5f ? 1.0f : -1.0f);
    if (s->flags & 32) {
      float a = i * (MG_TAU / cnt) + 0.15f * (mg_rnd() - 0.5f), r = z0 + d0 * sinf(a * 3.0f + 0.55f) + dsp * cosf(a * 5.0f - 0.8f) + mg_rnd() * zsp;
      x = cosf(a) * r; z = sinf(a) * r;
      y = s->yoff > 0 ? (yoff - 0.01f * r * r) : (!s->yoff ? 0 : sample_tg(&g_tg[3], x, z) + yoff);
      if (s->yoff < 0 && mg_len2(x - 4.5f, z - 5.0f) < 4.4f) continue;
    } else {
      z = (s->flags & 1) ? (z0 + ((float)i / (cnt > 1 ? cnt - 1 : 1)) * zsp + (mg_rnd() - 0.5f) * 2.0f) : (z0 + mg_rnd() * zsp);
      float cx = s->zone == 5 ? 0 : zone_cx(s->zone == 4 ? 3 : s->zone, z);
      float dist = d0 + sqrtf(mg_rnd()) * dsp + ((s->flags & 16) ? ice_lead_halfw(z) : 0);
      x = (s->flags & 2) ? (cx + (mg_rnd() * 2.0f - 1.0f) * dsp) : (cx + side * dist);
      y = s->zone == 5 ? yoff : ((s->flags & 16) ? ice_ceiling_height(x, z) : (sample_tg(&g_tg[s->zone], x, z) + yoff));
      if (s->flags & 8) y = fminf(y, sample_tg(&g_tg[s->zone], x - side * 1.8f, z) + yoff);
    }
    if (y < s->ymin * 0.25f || y > s->ymax * 0.25f) continue;
    float sc = sc0 + mg_rnd() * scsp, sy = s->syv ? sc * (0.85f + s->syv * 0.01f * mg_rnd()) : sc;
    if ((s->flags & 32) && s->yoff < 0) { sy = fminf(sc, (-0.45f - y) / 5.0f); if (sy < 0.3f) continue; sc = fminf(sc, sy * 1.2f); }
    float rx = (mg_rnd() - 0.5f) * rxm, ry = (s->flags & 64) ? (mg_rnd() - 0.5f) * 1.5f : mg_rnd() * MG_TAU;
    float rz = (s->flags & 128) ? (-side * (0.3f + 0.2f * mg_rnd())) : ((mg_rnd() - 0.5f) * rxm);
    uint8_t mid = s->mids[i % s->nvar];
    float px = x + ((s->flags & 8) ? side * 0.65f : 0);
    if (!s->zone) {
      if (s->mids[0] == MESH_KELP0) {
        if (fabsf(fabsf(z - 29.0f) - 15.0f) < 5.0f) continue;
        int j = 0;
        for (; j < g_z0_nobs; j++) if (mg_len2(px - g_z0_obs[j][0], z - g_z0_obs[j][1]) < g_z0_obs[j][2]) break;
        if (j < g_z0_nobs) continue;
      } else {
        float *o = g_z0_obs[g_z0_nobs++];
        o[0] = px; o[1] = z;
        o[2] = (mid == MESH_CORAL_TABLE ? 2.0f : mid == MESH_SAND_BOULDER || mid == MESH_CORAL_BRAIN ? 1.4f : 0.7f) * sc + 0.25f;
      }
    }
    geo_add_inst(mid, px, y, wz + z, rx, ry, rz, sc, sy, sb + (uint32_t)i * 7u);
  }
}

/* ============================================================================
 * MASTER PROCEDURAL GEOMETRY GENERATOR (ALL 65 MESHES + ALL 5 ZONES)
 * ============================================================================ */
static void generate_all_geometry(void) {
#ifdef HALOCLINE_DEV
  memset(&g_geo, 0, sizeof g_geo); memset(g_vent_mouths, 0, sizeof g_vent_mouths); g_z0_nobs = 0;
#endif
  mg_seed = 0x5A17C0DEu;

  /* 1. ALL 5 HIGH-RAM ERODED TERRAINS (768^2 Reef/Magma, 640^2 Abyss/Brine/Ice, 1.3M-1.7M droplets!) */
  static const int16_t tc[5][8] = {
    { MESH_REEF_TERRAIN,0,768,-80,80,-45,115,160 }, { MESH_ABYSS_CANYON,1,640,-52,52,-25,105,130 },
    { MESH_MAGMA_VALLEY,2,768,-74,74,-20,175,170 }, { MESH_BRINE_BASIN, 3,640,-55,55,-55, 55,130 }, { MESH_ICE_FLOOR,4,640,-56,56,-25,90,130 }
  };
  for (int i = 0; i < 5; i++) build_eroded_terrain(tc[i]);

  /* 2. ALL 12 HIGH-RAM L3-SDF HERO SCULPTURES (320x240x320 Icebergs, 272^3 Arches/Vault — compact int8_t!) */
  static const int8_t sc[12][13] = {
    { MESH_SEA_ARCH,      0, MAT_REEF_ROCK,       2, 68,48,36,-54,-42,-21,54,  8,21 },
    { MESH_ABYSS_ARCH,    1, MAT_ABYSS_BASALT,    1, 64,44,30,-55,-41,-20,55, 33,20 },
    { MESH_BRINE_RIBS,    2, MAT_BRINE_CARBONATE, 2, 48,30,26,-18, -1, -9,18, 14, 9 },
    { MESH_ICE_ARCH,      3, MAT_GLACIAL_ICE,     1, 64,44,32,-50,-42,-17,50,  1,17 },
    { MESH_ICEBERG,       4, MAT_GLACIAL_ICE,     1, 80,60,80,-58,-24,-58,58, 60,58 },
    { MESH_ICEBERG2,      5, MAT_GLACIAL_ICE,     1, 80,60,80,-58,-24,-58,58, 64,58 },
    { MESH_ICEBERG3,      6, MAT_GLACIAL_ICE,     1, 80,58,80,-56,-24,-48,56, 48,48 },
    { MESH_ICE_FLOE,      7, MAT_GLACIAL_ICE,     1, 44,18,44,-19, -6,-19,19,  4,19 },
    { MESH_KARST_PILLAR,  8, MAT_BRINE_CARBONATE, 2, 40,50,40,-10,-10,-10,11, 25,10 },
    { MESH_KARST_PILLAR2, 9, MAT_BRINE_CARBONATE, 2, 40,48,40,-10,-10,-10,10, 21,10 },
    { MESH_CORAL_BRAIN,  10, MAT_CORAL_BRAIN,     2, 44,32,44, -4, -1, -4, 4,  4, 4 },
    { MESH_CENOTE_VAULT, 11, MAT_BRINE_CARBONATE, 1, 68,34,68,-86, 17,-86,86, 57,86 }
  };
  for (int i = 0; i < 12; i++) l3_sdf_extract(sc[i]);

  /* 3. UNIFIED FLUTED SPIRES, BASALT COLUMNS & OPEN-TOP VOLCANIC CHIMNEYS (10 Meshes via 1 int8_t Table!) */
  float chimney_mouths[3][4];
  {
    static const int8_t spm[10][8] = {
      { MESH_GLASS_SPONGE,3,4,-3,13, 4,  0, 0 }, { MESH_STALACTITE_CURTAIN,1,6,22,48, 9, 38,11 },
      { MESH_ICE_STALACTITE0,0,4,35,82,30,55, 9 }, { MESH_ICE_STALACTITE1,0,4,35,60,22,48, 9 },
      { MESH_BRINICLE,2,1,-12,90, 0,  0, 0 }, { MESH_POLAR_SPONGE,4,3,-2,10, 4, 26, 7 },
      { MESH_BASALT_PILLAR,6,7,-42,95,16,72,24 },
      { MESH_CHIMNEY0,5,4,-40,73,28,110,17 }, { MESH_CHIMNEY1,5,4,-40,82,30,105,17 }, { MESH_CHIMNEY2,5,4,-40,92,34,115,17 }
    };
    for (int i = 0; i < 10; i++) {
      const int8_t *p = spm[i]; uint32_t bv = geo_begin_mesh(p[0]); add_mesh_blobs(bv, p[0]);
      for (int s = 0; s < p[2]; s++) {
        int ch = i >= 7; float h = p[4] * 0.2f - p[5] * 0.1f * s, r = ch ? (p[6] * (s ? 0.01f : 0.02f)) : (p[6] * 0.02f - s * 0.12f), sp = s ? p[7] * 0.1f : 0;
        add_fluted_spire(bv, p[1], cosf(s * 2.0f) * sp, sinf(s * 2.0f) * sp, p[3] * 0.1f, h, r, i * 10 + s, (ch && !s) ? chimney_mouths[i - 7] : 0);
      }
      geo_end_mesh(p[0], 1);
    }
  }

  /* 4. UNIFIED HEX PRISMS / CRYSTALS / TUBEWORMS / RUBBLE / SEASTARS / BRASH ICE & BLOB CLUSTERS */
  {
    static const int8_t hx[7][14] = {
      { MESH_BRINE_CRYSTALS,   MAT_BRINE_CRYSTAL, 18,3, 9, -3,22,20,13,16,10, 32,95,90 },
      { MESH_VENT_CRYSTAL,     MAT_MINERAL_CRYSTAL,11,3,1, -1, 5, 6, 6,14, 9, 88,68,26 },
      { MESH_ANCHOR_ICE_FLOWER,MAT_POLAR_BENTHIC,  12,3,1, -1, 5, 8, 2,18, 9, 22,84,100 },
      { MESH_BRASH_ICE,        MAT_GLACIAL_ICE,    8,0,28, -6, 7,68,58, 0, 9, 42,82,96 },
      { MESH_TUBEWORM0,        MAT_TUBEWORM,       14,3,3, -1, 7, 2, 2, 8,14, 72,64,54 },
      { MESH_REEF_RUBBLE,      MAT_REEF_ROCK,      7,3, 5,  1, 4, 4, 4,28, 9, 90,84,94 },
      { MESH_POLAR_SEASTAR,    MAT_POLAR_BENTHIC,  5,6, 1,  1, 3, 7, 3,30, 5, 94,16, 8 }
    };
    for (int m = 0; m < 7; m++) {
      const int8_t *h = hx[m]; uint32_t bv = geo_begin_mesh(h[0]); add_mesh_blobs(bv, m == 4 ? MESH_VENT_CRYSTAL : h[0]);
      for (int c = 0; c < h[2]; c++) {
        float a = m == 6 ? (c * MG_TAU * 0.2f) : (c * 2.4f), ca = cosf(a), sa = sinf(a), fr = (float)c / h[2], sc_ = m == 6 ? 1.0f : (1.0f - (m == 0 ? 0.65f : 0.45f) * fr);
        float rd = (c || m >= 5) ? (0.3f + 0.7f * fr) * h[4] * 0.1f : 0, tl = (c || m >= 5) ? (0.2f + (m >= 5 ? 0.8f : fr)) * h[9] * 0.05f : 0.05f, st = sinf(tl);
        float ln = h[6] * 0.2f * sc_; int gold = m == 0 && (c % 3 == 2);
        geo_col(gold ? 0.9f : h[11] * 0.01f, gold ? 0.85f : h[12] * 0.01f, gold ? 0.5f : h[13] * 0.01f, h[1]);
        add_hex_prism(bv, ca * rd, h[5] * 0.1f, sa * rd, ca * st, cosf(tl), sa * st, ln, h[7] * 0.02f * sc_, h[8] * 0.02f * sc_, h[10] * 0.1f, ln * h[3] * 0.1f);
      }
      geo_end_mesh(h[0], 1);
    }
    uint32_t cbv = geo_begin_mesh(MESH_DYN_CRYSTAL); geo_col(0.8f, 0.95f, 1.0f, MAT_ICE_CRYSTAL);
    for (int c = -1; c <= 1; c += 2) add_hex_prism(cbv, 0, 0, 0, 0, (float)c, 0, 0.025f, 0.025f, 0.025f, 0.9f, 0.03f);
    geo_end_mesh(MESH_DYN_CRYSTAL, 1);

    static const uint8_t bm[4] = { MESH_SAND_BOULDER, MESH_REEF_COBBLE, MESH_CORAL_TABLE, MESH_DYN_BUBBLE };
    for (int m = 0; m < 4; m++) { uint32_t bv = geo_begin_mesh(bm[m]); add_mesh_blobs(bv, bm[m]); geo_end_mesh(bm[m], 1); }
  }

  /* 5. UNIFIED BRANCHING CORALS/SEA-FANS, KELP (0..3), KARST ARCH, CURVED ROOTS & ICE CEILING */
  {
    static const uint8_t bids[6] = { MESH_CORAL_STAG0, MESH_CORAL_STAG1, MESH_REEF_SEAFAN, MESH_REEF_SEAFAN1, MESH_SEA_FAN, MESH_SEA_FAN1 };
    for (int v = 0; v < 6; v++) {
      int mode = v / 2; mg_seed = 0x5EAF0020u + (uint32_t)v * 4099u; uint32_t bv = geo_begin_mesh(bids[v]);
      add_mesh_blobs(bv, bids[mode * 2]);
      if (!mode) geo_col(v ? 0.9f : 0.95f, v ? 0.25f : 0.35f, v ? 0.5f : 0.2f, MAT_CORAL_BRANCH);
      for (int s = 0; s < 7 - mode * 2; s++) {
        float a = !mode ? (s * 0.9f + 0.35f * v) : (mode == 1 ? (-0.9f + 0.45f * s) : ((s - 1.0f) * 0.65f)), ca = cosf(a), sa = sinf(a);
        if (mode == 2) geo_col(0.92f, 0.3f + 0.1f * s, 0.65f, MAT_GLASS_SPONGE);
        add_branch_rec(bv, mode ? sa * 0.1f : ca * 0.15f, mode == 2 ? -0.25f : 0, mode ? 0 : sa * 0.15f,
                       mode ? sa * (mode == 2 ? 0.35f : 1) : ca * 0.5f, mode == 1 ? ca : 0.9f, mode ? (((s + v) & 1) ? 0.08f : -0.08f) : sa * 0.5f,
                       mode == 1 ? 0.85f : 1.2f, !mode ? 0.13f : (mode == 1 ? 0.05f : 0.08f), mode ? 3 : 2, mode);
      }
      if (mode == 2) for (int s = 0; s < 2 + (v & 1); s++) {
        float sd = s == 2 ? 0.15f : (s ? 1.0f : -1.0f), h = 1.6f + 0.5f * ((s + v) % 3), pts[24], rads[8];
        for (int i = 0; i < 8; i++) { float t = i / 7.0f; pts[3 * i] = sd * (0.2f + (0.5f + 0.25f * (v & 1)) * t * t); pts[3 * i + 1] = -0.25f + h * t - 0.3f * t * t * t; pts[3 * i + 2] = (s ^ (v & 1) ? -0.25f : 0.25f) * t + 0.25f * sinf(t * 2.5f + s); rads[i] = 0.03f * (1.0f - 0.5f * t); }
        geo_col(0.95f, 0.35f + 0.45f * ((s + v) & 1), 0.3f + 0.5f * (s & 1), MAT_GLASS_SPONGE); add_tube_ex(bv, pts, rads, 8, 6, 0.05f, 0);
        float br = 0.1f + 0.05f * (s & 1);
        add_blob(bv, pts[21], pts[22] + 0.1f, pts[23], br, 0.2f + 0.05f * ((s + v) & 1), br, 10, 6, 0.3f);
      }
      geo_end_mesh(bids[v], 1);
    }

    static const uint8_t kids[4] = { MESH_KELP0, MESH_KELP1, MESH_KELP2, MESH_KELP3 };
    for (int k = 0; k < 4; k++) {
      mg_seed = 0x4E1B0010u + (uint32_t)k * 7919u; uint32_t bv = geo_begin_mesh(kids[k]);
      float H = 19.0f + 1.8f * k, ph = k * 1.5f + 0.35f, pts[33 * 3], rads[33];
      for (int i = 0; i <= 32; i++) {
        float y = -2.4f + (i / 32.0f) * (H + 2.4f), t = fmaxf(y / H, 0), sw = mg_smooth(0.15f, 3.0f, y) * (0.3f * t + 0.7f * t * t);
        pts[3 * i] = (1.4f * sinf(t * 3.5f + ph) + 0.8f * t) * sw; pts[3 * i + 1] = y; pts[3 * i + 2] = 0.9f * cosf(t * 3.0f + ph) * sw; rads[i] = 0.05f * (1.0f - 0.5f * t);
      }
      geo_col(0.35f, 0, 0, MAT_KELP_STALK); add_tube_ex(bv, pts, rads, 33, 7, 0.08f, 0); add_mesh_blobs(bv, MESH_KELP0);
      for (int b = 0; b < 20; b++) {
        float tb = 0.25f + 0.75f * b / 20.0f, can = mg_smooth(0.75f, 0.95f, tb), a = b * 2.4f + k * 1.5f, bph = mg_rnd(), sp_ = sinf(tb * MG_PI);
        const float *o = pts + 3 * (int)(tb * 32.0f); float dx = cosf(a) * 0.8f + 0.4f, dz = sinf(a) * 0.8f, rl = mg_len2(dx, dz) + 1e-6f; dx /= rl; dz /= rl;
        float cl = (1.6f + 1.3f * sp_) * (1.0f + 0.5f * can), cw = 0.25f + 0.1f * sp_;
        geo_col(tb, bph, 1, MAT_KELP_STALK); add_blob(bv, o[0] + dx * 0.1f, o[1] + 0.05f, o[2] + dz * 0.1f, 0.05f, 0.1f, 0.05f, 6, 4, 0);
        uint32_t st = g_geo.nv - bv; geo_col(tb, bph, can, MAT_KELP_BLADE);
        for (int j = 0; j <= 12; j++) {
          float u = j / 12.0f, su = sinf(u * MG_PI), fw = 0.1f + cl * u, r = ((b & 1) ? 0.4f : -0.4f) + u, cr = cosf(r), sr = sinf(r);
          float w = fmaxf(su * cw, 0.01f), lat = 0.3f * sinf(u * 3.5f + b) * u;
          float cx = o[0] + dx * fw - dz * lat, cy = o[1] + 0.08f + 0.3f * cl * (su - 0.55f * u * u) * (1.0f - 0.5f * can), cz = o[2] + dz * fw + dx * lat, rip = cr * 0.05f * sinf(u * 22.0f + b) * su;
          for (int iw = 0; iw <= 4; iw++) { float vf = iw * 0.25f, sw = (vf * 2.0f - 1.0f) * w; geo_v(cx - dz * cr * sw, cy + sr * sw + rip, cz + dx * cr * sw, u, vf); }
        }
        geo_grid(st, 4, 12, 0, 0);
      }
      geo_end_mesh(kids[k], 1);
    }

    uint32_t bv = geo_begin_mesh(MESH_KARST_ARCH); float pts[101 * 3], rads[101];
    for (int i = 0; i <= 100; i++) { float t = i / 100.0f, a = t * MG_PI, u = fabsf(t - 0.5f) * 2.0f; pts[3 * i] = -24.0f * cosf(a); pts[3 * i + 1] = -5.5f + 20.0f * sinf(a); pts[3 * i + 2] = 3.0f * sinf(a * 2.0f); rads[i] = 1.5f + 2.65f * u * u; }
    geo_col(0.45f, 0.5f, 0.55f, MAT_BRINE_CARBONATE); add_tube_ex(bv, pts, rads, 101, 32, 0.3f, 1); geo_end_mesh(MESH_KARST_ARCH, 1);

    /* Organic Softly-Curved Hanging Mayan Cenote Roots & Draped Tendrils (unified b=-1..8 loop!) */
    bv = geo_begin_mesh(MESH_CENOTE_ROOTS); float rp[24 * 3], tp[24 * 3], tr[24];
    for (int b = -1; b < 9; b++) {
      int main = b < 0, fil = b >= 3, np = main ? 24 : 12, ia = main ? 0 : 4 + b * 2;
      float a = b * 2.4f, ca = cosf(a), sa = sinf(a), drop = main ? 14.0f : (fil ? (3.5f + 1.5f * (b & 1)) : (7.5f - b * 1.2f));
      for (int i = 0; i < np; i++) {
        float u = (float)i / (np - 1), sw = mg_smooth(0, main ? 0.45f : 0.3f, u);
        if (main) { tp[3 * i] = (0.45f * sinf(u * 5.0f) + 0.25f * u) * sw; tp[3 * i + 1] = 2.2f - u * drop; tp[3 * i + 2] = 0.4f * cosf(u * 4.5f + 0.7f) * sw; }
        else { float sp = (fil ? 0.35f : 0.75f) * sinf(u * 1.5f) * sw; tp[3 * i] = rp[3 * ia] + ca * sp + 0.15f * sinf(u * 6.0f + b) * u; tp[3 * i + 1] = rp[3 * ia + 1] - u * drop; tp[3 * i + 2] = rp[3 * ia + 2] + sa * sp + 0.15f * cosf(u * 5.5f + b) * u; }
        tr[i] = (main ? 0.15f : (fil ? 0.02f : 0.05f)) * (1.0f - 0.8f * u) + 0.005f;
      }
      if (main) memcpy(rp, tp, sizeof rp);
      geo_col(fil ? 1.0f : 0, main ? 0.25f : 0.6f, main ? 0.1f : 0.25f, MAT_CENOTE_ROOT); add_tube_ex(bv, tp, tr, np, main ? 7 : 5, main ? 0.15f : 0.1f, 0);
    }
    geo_end_mesh(MESH_CENOTE_ROOTS, 1);

    geo_begin_mesh(MESH_ICE_CEILING); const int NC = 640;
    for (int iz = 0; iz <= NC; iz++) {
      float z = -36.0f + ((float)iz / NC) * 100.0f, cx = zone_cx(3, z), lw = ice_lead_halfw(z);
      for (int ix = 0; ix <= NC; ix++) {
        float u = ((float)ix / NC) * 2.0f - 1.0f, au = fabsf(u), x = cx + (u < 0 ? -1.0f : 1.0f) * (au < 0.08f ? au / 0.08f * lw : lw + (au - 0.08f) / 0.92f * 70.0f);
        float y = ice_ceiling_height(x, z), dp = mg_clamp(-y / 18.0f, 0, 1);
        geo_col(0.25f + 0.5f * (1.0f - dp), 0.7f + 0.25f * (1.0f - dp), 0.95f, MAT_GLACIAL_ICE); geo_v(x, y, z, x * 0.1f, z * 0.1f);
      }
    }
    for (int iz = 0; iz < NC; iz++) for (int ix = 0; ix < NC; ix++) if (abs(2 * ix + 1 - NC) >= 52) {
      uint32_t a = (uint32_t)(iz * (NC + 1) + ix), b = a + 1u, c = a + (uint32_t)(NC + 1), d = c + 1u; geo_add_tri(a, b, c); geo_add_tri(b, d, c);
    }
    geo_end_mesh(MESH_ICE_CEILING, 1);
  }

  /* 6. ACT 3 STRICTLY DOWNHILL LAVA NETWORK & HERO DYNAMIC FAUNA */
  {
    uint32_t bv = geo_begin_mesh(MESH_LAVAFALL); const int NUR = 32, NZR = 360; uint32_t str = g_geo.nv - bv;
    for (int iz = 0; iz <= NZR; iz++) {
      float z = -20.0f + ((float)iz / NZR) * 150.0f, rx = lava_river_x(z), rw = lava_river_w(z), ry = lava_river_y(z);
      float dr = (lava_river_x(z + 0.25f) - lava_river_x(z - 0.25f)) * 2.0f, it = 1.0f / mg_len2(dr, 1.0f);
      for (int iu = 0; iu <= NUR; iu++) {
        float u = (float)iu / NUR, s = u * 2.0f - 1.0f, ab = fabsf(s), af = ab / 0.75f, lat = (s < 0 ? -1.0f : 1.0f) * (ab <= 0.75f ? af * rw : rw + (ab - 0.75f) * 7.5f);
        float wx = rx + it * lat, wz = z - dr * it * lat, bed = sample_tg(&g_tg[2], wx, wz), cb = 0;
        for (int c = 0; c < N_LAVA_TRIBS; c++) { float d2 = (wx - g_tx[c][78]) * (wx - g_tx[c][78]) + (wz - g_tz[c][78]) * (wz - g_tz[c][78]); if (d2 < 36.0f) cb += expf(-d2 * 0.12f); }
        cb = mg_clamp(cb, 0, 1);
        float wy = ab <= 0.75f ? fmaxf(ry + 0.12f * (1.0f - af * af), bed + 0.2f) : (ab <= 0.9f ? (fmaxf(ry, bed) + 0.15f) * (1.0f - cb) + (ry - 0.1f) * cb : bed - 0.5f);
        geo_col(0.95f, 0.95f, cb, MAT_MAGMA_CRUST); geo_v(wx, wy, wz, u, z + 20.0f);
      }
    }
    geo_grid(str, NUR, NZR, 0, 1);
    for (int c = 0; c < N_LAVA_TRIBS; c++) {
      geo_col(0.05f, 0.05f, 0.08f, MAT_MAGMA_CRUST);
      add_blob(bv, g_tx[c][2], fmaxf(sample_tg(&g_tg[2], g_tx[c][2], g_tz[c][2]), g_ty[c][2]) + 0.08f, g_tz[c][2], 0.9f, 0.7f, 0.9f, 8, 5, 0.3f);
      uint32_t stt = g_geo.nv - bv;
      for (int iv = 0; iv <= NV_TRIB; iv++) {
        float v = (float)iv / NV_TRIB, wxc = g_tx[c][iv], wzc = g_tz[c][iv], hw = g_thw[c][iv] * 1.5f, yc = g_ty[c][iv];
        int i0 = iv ? iv - 1 : 0, i1 = iv < NV_TRIB ? iv + 1 : NV_TRIB;
        float tx = g_tx[c][i1] - g_tx[c][i0], tz = g_tz[c][i1] - g_tz[c][i0], tl = mg_len2(tx, tz) + 1e-6f;
        float nx = -tz / tl * hw, nz = tx / tl * hw, sin_ = mg_smooth(0, 0.08f, v);
        for (int iu = 0; iu <= 16; iu++) {
          float u = iu / 16.0f, s = u * 2.0f - 1.0f, ab = fabsf(s), wx = wxc + nx * s, wz = wzc + nz * s;
          float lh = ab <= 0.6f ? (0.08f + 0.1f * (1.0f - (ab / 0.6f) * (ab / 0.6f))) : (0.08f - 1.8f * (ab - 0.6f));
          float ys = yc + (-0.35f * (1.0f - sin_) + lh * sin_), dr = fabsf(wx - lava_river_x(wz)), rwz = lava_river_w(wz), ryz = lava_river_y(wz);
          float inr = mg_smooth(rwz + 1.5f, rwz * 0.55f, dr) * mg_smooth(0.55f, 0.8f, v), sub = fmaxf(mg_smooth(rwz * 0.9f, rwz * 0.35f, dr), mg_smooth(0.85f, 1, v));
          float ycf = ryz + 0.12f * (1.0f - mg_clamp(dr / rwz, 0, 1)) - 0.25f * fmaxf(sub, mg_smooth(0.55f, 0.85f, ab));
          geo_col(0.95f, 0.2f, inr, MAT_MAGMA_CRUST); geo_v(wx, ys + (fminf(ys, ycf) - ys) * inr, wz, u, v * 15.0f);
        }
      }
      geo_grid(stt, 16, NV_TRIB, 0, 0);
    }
    geo_end_mesh(MESH_LAVAFALL, 1);

    bv = geo_begin_mesh(MESH_DYN_FISH);
    for (int i = 0; i < 20; i++) {
      float u = i / 19.0f, bd = sinf(mg_clamp(u * 1.4f, 0, 1) * MG_PI), tl = mg_smooth(0.75f, 1, u);
      float rx = 0.03f * bd + 0.005f, ry = 0.05f * bd + 0.08f * tl * tl + 0.005f;
      for (int s = 0; s < 14; s++) { float a = s * (MG_TAU / 14.0f), sa = sinf(a), bl = sa < 0 ? 1.0f : 0.5f; geo_col(0.8f * bl, 0.9f * bl, 0.95f, MAT_FISH_SILVER); geo_v(cosf(a) * rx, sa * ry, 0.25f - u * 0.55f, u, s / 14.0f); }
    }
    geo_grid(0, 14, 19, 1, 1); geo_end_mesh(MESH_DYN_FISH, 1);

    bv = geo_begin_mesh(MESH_DYN_MANTA);
    for (int p = 0; p < 2; p++) {
      geo_col(p ? 0.9f : 0.08f, p ? 0.9f : 0.12f, p ? 0.92f : 0.15f, MAT_MANTA);
      for (int iz = 0; iz <= 48; iz++) {
        float vz = iz / 48.0f, cp = iz < 48 ? sinf(vz * MG_PI) : 0, ped = 0.35f * sqrtf(cp) * vz;
        for (int ix = 0; ix <= 64; ix++) {
          float vx = ix / 32.0f - 1.0f, ax = fabsf(vx), sa = sinf(ax * MG_PI), lz = 1.3f - 1.8f * ax + 0.4f * sa, tz = -1.4f + 0.9f * ax * ax;
          float e = expf(-ax * ax * 7.5f), e2 = e * e, th = ((p ? 0.25f : 0.35f) * e + 0.05f * (1.0f - ax)) * (cp + ped * e2 * e2);
          geo_v(vx * 3.0f, 0.25f * sa - 0.15f * ax * ax + (p ? -th : th), lz + (tz - lz) * vz, vx * 0.5f + 0.5f, vz);
        }
      }
    }
    geo_grid(0, 64, 48, 0, 0); geo_grid(65u * 49u, 64, 48, 0, 1);
    geo_col(0.1f, 0.15f, 0.2f, MAT_MANTA);
    for (int s = -1; s <= 1; s += 2) add_hex_prism(bv, s * 0.45f, 0, 0.7f, -s * 0.15f, 0, 1, 0.7f, 0.08f, 0.08f, 0.5f, 0.25f);
    float tpts[60], trads[20];
    for (int i = 0; i < 20; i++) { float u = i / 19.0f; tpts[3 * i] = 0; tpts[3 * i + 1] = -0.05f * u; tpts[3 * i + 2] = -0.9f - 2.5f * u; trads[i] = 0.05f * (1.0f - u) * (1.0f - 0.5f * u) + 0.01f; }
    add_tube_ex(bv, tpts, trads, 20, 16, 0, 0);
    geo_end_mesh(MESH_DYN_MANTA, 1);

    bv = geo_begin_mesh(MESH_DYN_VSQUID); add_mesh_blobs(bv, MESH_DYN_VSQUID);
    geo_col(0.1f, 0.35f, 0.8f, MAT_VSQUID); add_eyes(bv, 0.2f, 0.03f, 0.05f, 0.08f, -2.0f);
    for (int p = 0; p < 2; p++) {
      uint32_t st = g_geo.nv - bv; geo_col(p ? 0.08f : 0.25f, 0.03f, p ? 0.05f : 0.1f, MAT_VSQUID);
      for (int iu = 0; iu <= 18; iu++) {
        float u = iu / 18.0f;
        for (int ia = 0; ia < 32; ia++) { float a = ia * (MG_TAU / 32.0f), c8 = 0.5f + 0.5f * cosf(a * 8.0f), aw = c8 * c8 * c8 * c8, ue = u * (1.0f - (1.0f - aw) * 0.35f * mg_smooth(0.3f, 1, u)), r = fmaxf(0.2f + 0.35f * sinf(ue * 2.5f) - 0.15f * ue * ue + (p ? -0.015f : 0.025f * aw), 0.025f); geo_v(cosf(a) * r, sinf(a) * r - 0.1f * ue * ue, -0.08f - 2.4f * ue, ue, aw); }
      }
      geo_grid(st, 32, 18, 1, p);
    }
    geo_end_mesh(MESH_DYN_VSQUID, 1);

    bv = geo_begin_mesh(MESH_DYN_NARWHAL); add_narwhal_mesh(bv); geo_end_mesh(MESH_DYN_NARWHAL, 2);
    bv = geo_begin_mesh(MESH_DYN_BIRD); add_arctic_tern_mesh(bv); geo_end_mesh(MESH_DYN_BIRD, 2);

    static const uint8_t cl[10][2] = { {MESH_GLASS_SPONGE1,MESH_GLASS_SPONGE},{MESH_TUBEWORM1,MESH_TUBEWORM0},{MESH_DYN_NARWHAL1,MESH_DYN_NARWHAL},{MESH_DYN_NARWHAL2,MESH_DYN_NARWHAL},{MESH_DYN_BIRD1,MESH_DYN_BIRD},{MESH_DYN_BIRD2,MESH_DYN_BIRD},{MESH_DYN_BIRD3,MESH_DYN_BIRD},{MESH_DYN_MANTA1,MESH_DYN_MANTA},{MESH_DYN_MANTA2,MESH_DYN_MANTA},{0,MESH_DYN_NARWHAL} };
    for (int i = 0; i < 10; i++) {
      MeshRange mr = g_geo.ranges[cl[i][1]];
      if (i == 9) g_narwhal_rest_voff = g_geo.nv; else geo_begin_mesh(cl[i][0]);
      geo_reserve_v(mr.v_cnt);
      memcpy(g_geo.verts + g_geo.nv, g_geo.verts + mr.v_off, (size_t)mr.v_cnt * sizeof(GeoVert)); g_geo.nv += mr.v_cnt;
      if (i < 9) { geo_reserve_i(mr.i_cnt); memcpy(g_geo.idx + g_geo.ni, g_geo.idx + mr.i_off, (size_t)mr.i_cnt * 4u); g_geo.ni += mr.i_cnt; geo_end_mesh(cl[i][0], 0); }
    }
    g_act2_phys_v_total = g_geo.ranges[MESH_SEA_FAN].v_cnt + g_geo.ranges[MESH_SEA_FAN1].v_cnt + g_geo.ranges[MESH_GLASS_SPONGE].v_cnt * 2u;
  }

  /* 7. UNIFIED COMPACT STATIC WORLD INSTANCE PLACEMENT (ALL 5 ZONES!) */
  static const struct { uint8_t bid, zone, sx, sy; int8_t tx, ty, dz, ry; } hf[] = {
    { MESH_REEF_TERRAIN,0,100,100,   0, 0,  0,  0 }, { MESH_SEA_ARCH,   0,105,105,  3, 0,  7,  7 }, { MESH_SEA_ARCH,   0,140,125, -3, 2, 22,-11 },
    { MESH_ABYSS_CANYON,1,100,100,   0, 0,  0,  0 }, { MESH_MAGMA_VALLEY,2,100,100, 0, 0,  0,  0 }, { MESH_LAVAFALL,   2,100,100,  0, 0,  0,  0 },
    { MESH_BRINE_BASIN, 3,100,100,   0, 0,  0,  0 }, { MESH_CENOTE_VAULT,3,100,100, 0, 0,  0,  0 },
    { MESH_KARST_ARCH,  3,138,124,   0, 9,  0, 14 }, { MESH_KARST_ARCH, 3,144,130,  0,11,  0, 66 }, { MESH_KARST_ARCH, 3,134,120,  0, 8,  0,119 },
    { MESH_ICE_CEILING, 4,100,100,   0, 0,  0,  0 }, { MESH_ICE_FLOOR,  4,100,100,  0, 0,  0,  0 },
    { MESH_ICEBERG,     4,115,106, -56,-1, 73,  9 }, { MESH_ICEBERG2,   4,114,105, 58,-1, 69,-22 },
    { MESH_ICEBERG3,    4,162,149, -96,-1, 89, 16 }, { MESH_ICEBERG,    4,158,145, 92,-1, 87,-52 },
    { MESH_ICEBERG3,    4,130,120, -46,-1,107,-11 }, { MESH_ICEBERG2,   4,132,121, 54,-1,109, 41 },
    { MESH_ICEBERG3,    4,130,120,-112,-1, 59, 20 }, { MESH_ICEBERG2,   4,132,121,110,-1, 61,-40 },
    { MESH_ICEBERG,     4,185,170, -86,-1,124,120 }, { MESH_ICEBERG3,   4,180,166, 88,-1,126,-78 },
    { MESH_ICEBERG2,    4, 96, 90, -18,-1,118, 32 }, { MESH_ICEBERG,    4,108,100, 22,-1,125,-45 }
  };
  for (size_t i = 0; i < sizeof(hf) / sizeof(hf[0]); i++)
    geo_add_inst(hf[i].bid, hf[i].tx, hf[i].ty * 0.2f, hf[i].zone * 1000.0f + hf[i].dz * 2.0f, 0, hf[i].ry * 0.02f, 0, hf[i].sx * 0.01f, hf[i].sy * 0.01f, (uint32_t)i);

  static const int8_t az[6][3] = { {21,12,104},{44,-14,110},{66,10,115},{16,14,105},{31,-18,112},{45,10,108} };
  for (int i = 0; i < 6; i++) { int ice = i >= 3; float z = az[i][0]; geo_add_inst(ice ? MESH_ICE_ARCH : MESH_ABYSS_ARCH, zone_cx(ice ? 3 : 1, z), ice ? 0 : 0.3f * i, (ice ? WZ_ICE : WZ_ABYSS) + z, 0, az[i][1] * 0.01f, 0, az[i][2] * 0.01f, 1, (uint32_t)(500 + i)); }

  static const ScatterCfg scat[] = {
    { {MESH_CORAL_STAG0,MESH_CORAL_STAG1,MESH_CORAL_TABLE,MESH_CORAL_BRAIN}, 4,0,  0,200,  1, 78,120,35,18, 16, -2,-104, -10,-220, 820,260 },
    { {MESH_REEF_SEAFAN,MESH_REEF_SEAFAN1,0,0},                              2,0,197, 64, 82, 88,102, 0,22, 25, -1, -96, -12,-100, 740,195 },
    { {MESH_REEF_SEAFAN,MESH_CORAL_TABLE,MESH_CORAL_STAG0,MESH_REEF_SEAFAN1},4,0,141, 76, 92, 96, 95, 0,18, 79, -4,-104, -13, 580, 340,125 },
    { {MESH_SAND_BOULDER,MESH_REEF_COBBLE,MESH_REEF_RUBBLE,0},               3,0,  3,160,102, 66, 82,38,14,  0, -1, -88, -42,-150, 790, 78 },
    { {MESH_SAND_BOULDER,MESH_REEF_RUBBLE,0,0},                              2,0,  5,140,145, 72, 80,38,14, 10, -1, -88, -42,-150, 770, 70 },
    { {MESH_KELP0,MESH_KELP1,MESH_KELP2,MESH_KELP3},                         4,0, 69,250, 10, 84, 52,34, 8, 29, -1, -88, -14,  50, 590,210 },
    { {MESH_BASALT_PILLAR,0,0,0},                                            1,1,  5, 34, 12, 78, 68,45, 6, 57,-10,-128, 127,  40, 740, 80 },
    { {MESH_GLASS_SPONGE,MESH_GLASS_SPONGE1,0,0},                            2,1,132, 64, 15, 72, 90, 0,24, 42, -3,-128, 127,   0, 840,110 },
    { {MESH_SEA_FAN,MESH_SEA_FAN1,0,0},                                      2,1,132, 92, 20, 78,105,30,20, 32, -2,-128, 127,  20, 820,125 },
    { {MESH_STALACTITE_CURTAIN,0,0,0},                                       1,3, 32, 20, 45, 78, 42,30, 6, 13,105,-128, 127, 120,  85,  0 },
    { {MESH_KARST_PILLAR,MESH_KARST_PILLAR2,0,0},                            2,3, 32, 22, 42, 58, 66,44, 8, 20,  0,-128, 127, 230,  24, 22 },
    { {MESH_BRINE_CRYSTALS,0,0,0},                                           1,3, 32, 30, 48, 75, 78, 0,10,  0, -1,-128,  -9,  58, 135,  0 },
    { {MESH_CENOTE_ROOTS,0,0,0},                                             1,3, 32, 24,160, 92, 54,32, 6, 10,102,-128, 127, 112,  95, 13 },
    { {MESH_POLAR_SEASTAR,0,0,0},                                            1,4,  3, 74,120, 55, 62, 0,16,  0,  0,-128, 127,  70, 440,110 },
    { {MESH_ANCHOR_ICE_FLOWER,MESH_POLAR_SPONGE,0,0},                        2,4,  5,114,126, 62, 75,38,18, 10, -1,-128, 127,  70, 460,125 },
    { {MESH_ANCHOR_ICE_FLOWER,MESH_POLAR_SEASTAR,MESH_POLAR_SEASTAR,0},      3,4,133, 24,138, 75, 55, 0,25, 55,  0,-128, 127, 110, 380, 55 },
    { {MESH_ICE_STALACTITE0,MESH_ICE_STALACTITE1,0,0},                       2,4, 20,110, 52, 68,118,40, 9, 21,  0,-128, -15,-150, 720,230 },
    { {MESH_ICE_FLOE,MESH_BRASH_ICE,0,0},                                    2,5,  5, 56, 70, 55, 95, 0, 0, 70,  0,-128, 127, 780,1450,800 }
  };
  for (size_t i = 0; i < sizeof(scat) / sizeof(scat[0]); i++) run_scatter(&scat[i], i == 0 ? 3 : 1);

  /* Act 3 Chimneys + Strict >= 2.65m Lava-Cleared Tube Worms & Crystals */
  {
    static const int8_t hv[14][4] = {
      {-44,12,94,94},{47,20,98,96},{-46,28,102,96},{48,36,96,98},{-48,44,102,100},{47,52,98,98},{-48,60,104,104},{51,68,100,102},
      {79,15,90,80},{-82,23,92,82},{83,32,94,82},{-84,41,92,84},{84,50,96,84},{-85,59,94,86}
    };
    mg_seed = 0x33C51234u;
    for (int i = 0; i < 14; i++) {
      float vz = hv[i][1], sc_ = hv[i][2] * 0.01f, sy = hv[i][3] * 0.01f, sd = hv[i][0] > 0 ? 1.0f : -1.0f;
      float vx = lava_river_x(vz) + sd * fmaxf(fabsf(hv[i][0] * 0.2f), lava_river_w(vz) + 6.0f); int pr = i % 3;
      for (int st = 0; st < 16 && trib_nearest(vx, vz, 0, 0, 1) < 3.5f; st++) { vx += sd * 0.85f; if (st >= 8) vz += (st & 1) ? 1.3f : -1.3f; }
      geo_add_inst((uint32_t)(MESH_CHIMNEY0 + pr), vx, sample_tg(&g_tg[2], vx, vz) - 2.0f, WZ_MAGMA + vz, 0, i * 1.4f, 0, sc_, sy, (uint32_t)(300 + i));
      const float *m = g_geo.insts[g_geo.ninst - 1].m, *cm = chimney_mouths[pr];
      for (int k = 0; k < 3; k++) g_vent_mouths[i][k] = m[k * 4] * cm[0] + m[k * 4 + 1] * cm[1] + m[k * 4 + 2] * cm[2] + m[k * 4 + 3];
      g_vent_mouths[i][3] = cm[3] * sc_;
    }
    memcpy(g_vent_mouths + 14, g_vent_mouths, 10 * 16);
    for (int i = 0; i < 140; i++) {
      int bg = i < 48, cry = i >= 84; float sd = (i & 1) ? 1.0f : -1.0f;
      float z = bg ? (-6.0f + mg_rnd() * 150.0f) : (4.0f + (i % 46) * 1.5f + (mg_rnd() - 0.5f) * 3.0f);
      float x = lava_river_x(z) + sd * (bg ? (16.0f + mg_rnd() * 24.0f) : (lava_river_w(z) + 4.0f + mg_rnd() * 8.0f));
      float sc_ = (bg ? (z > 80.0f ? 1.2f : 0.75f) : 0.55f) + 0.7f * mg_rnd();
      if (trib_nearest(x, z, 0, 0, 1) >= (bg ? 3.0f : 2.65f))
        geo_add_inst((uint32_t)(bg ? MESH_CHIMNEY0 + i % 3 : (cry ? MESH_VENT_CRYSTAL : MESH_TUBEWORM0 + (i & 1))), x, sample_tg(&g_tg[2], x, z) - (bg ? 2.0f : 0.15f), WZ_MAGMA + z, 0, mg_rnd() * MG_TAU, bg ? 0 : -sd * 0.2f, sc_, sc_, (uint32_t)(bg && z > 80.0f ? 320 : 350 + i * 5));
    }
  }

  /* Act 4 Hero Sunken Naica Crystals & Travertine Ribs + Act 5 Cleared Brinicles */
  static const int8_t hc[12][5] = { {0,-12,38,9,69},{0,-10,-2,-16,67},{0,-39,13,23,77},{0,-56,27,44,74},{0,-54,-3,-39,71},{0,2,18,16,42},{1,-29,14,28,52},{1,-16,-49,6,48},{1,49,-32,-12,47},{1,-64,-26,18,46},{1,-57,47,-16,47},{1,4,63,4,46} };
  for (int i = 0; i < 12; i++) {
    int rib = hc[i][0]; float x = hc[i][1] * 0.2f, z = hc[i][2] * 0.2f, sc_ = hc[i][4] * 0.02f, fy = sample_tg(&g_tg[3], x, z) - (rib ? 0.35f : 0.15f), sy = fminf(sc_, ((rib ? -0.85f : -0.45f) - fy) / (rib ? 6.0f : 5.0f));
    if (sy >= 0.3f) geo_add_inst(rib ? MESH_BRINE_RIBS : MESH_BRINE_CRYSTALS, x, fy, WZ_BRINE + z, 0, hc[i][3] * 0.05f, 0, sc_, sy, (uint32_t)(470 + i));
  }
  mg_seed = 0xC12705EAu;
  for (int i = 0; i < 8; i++) {
    float bz = 10.0f + i * 4.5f, bx = zone_cx(3, bz) + ((i & 1) ? 1.0f : -1.0f) * fmaxf(ice_lead_halfw(bz) + 3.0f, 8.0f + 2.4f * (i % 3));
    float fy = sample_tg(&g_tg[4], bx, bz), sy = mg_clamp(fmaxf((ice_ceiling_height(bx, bz) + 1.4f) - fy, 5.5f) / 16.0f, 0.4f, 1.3f), sc_ = 0.85f + 0.15f * (i % 3);
    geo_add_inst(MESH_BRINICLE, bx, fy, WZ_ICE + bz, 0, mg_rnd() * MG_TAU, 0, sc_, sy, (uint32_t)(510 + i));
  }
  for (int i = 0; i < 5; i++) SHIP_FREE(g_tg[i].H);
}
