/* mesh_gen.h — High-Detail Precomputed Procedural 3D Sculpture Engine for HALOCLINE (~1.4M triangles).
 * Leverages multi-threaded CPU precomputation (OpenMP) + RTX 4080 SUPER hardware BVH to build
 * lifelike, organic, cinema-grade 3D forms across all 7 Acts (zero low-poly game shapes!):
 *   - 400x400 Reef Canyon with 3D sand ripples, 160x56 stratified Sea-Arch with buttresses
 *   - 5-tier ruffled Acropora rosette table corals, 4-level noduled staghorn antlers, 96x64 3D labyrinth brain corals
 *   - California Giant Kelp with 3D pneumatocyst gas bladders & undulating ruffled blade margins
 *   - 300x300 Hexagonal Columnar Abyssal Basalt Canyon & fluted lacy Venus' Flower Basket glass sponges
 *   - 360x360 Pillow-Basalt Magma Rift & 5-spire pagoda-flanged Hydrothermal Black-Smoker cathedrals
 *   - 280x280 Rimstone Brine Basin, stalactite-draped Cenote Arches & asymmetric flowstone Travertine Hoodoos
 *   - 384x384 Ablation-Scalloped Sub-Ice Glacier Vault & 4-icicle fluted crystal chandelier clusters
 *   - True 3D Volumetric Undercut Cleaved Arctic Icebergs (tabular & twin-spire glaciers — zero pyramids!)
 *   - Anatomically finned 3D Sardines & cephalic-horned Giant Manta Rays */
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
  MAT_SAND            = 0,
  MAT_REEF_ROCK       = 1,
  MAT_CORAL_BRANCH    = 2,
  MAT_CORAL_BRAIN     = 3,
  MAT_KELP_STALK      = 4,
  MAT_KELP_BLADE      = 5,
  MAT_FISH_SILVER     = 6,
  MAT_MANTA           = 7,
  MAT_ABYSS_BASALT    = 8,
  MAT_GLASS_SPONGE    = 9,
  MAT_SULFIDE_CHIMNEY = 10,
  MAT_MAGMA_CRUST     = 11,
  MAT_BRINE_CARBONATE = 12,
  MAT_GLACIAL_ICE     = 13,
  MAT_ICE_CRYSTAL     = 14
};

#define WZ_REEF  0.0f
#define WZ_ABYSS 1000.0f
#define WZ_MAGMA 2000.0f
#define WZ_BRINE 3000.0f
#define WZ_ICE   4000.0f

typedef struct {
  float px, py, pz, uvx;
  float nx, ny, nz, uvy;
  float r, g, b, mat;
} GeoVert;

typedef struct { uint32_t v_off, i_off, v_cnt, i_cnt; } MeshRange;
typedef struct { float m[12]; uint32_t blas_id, custom_idx; } StaticInst;

enum {
  MESH_REEF_TERRAIN = 0,
  MESH_SEA_ARCH,
  MESH_CORAL_STAG0,
  MESH_CORAL_STAG1,
  MESH_CORAL_TABLE,
  MESH_CORAL_BRAIN,
  MESH_KELP0,
  MESH_KELP1,
  MESH_KELP2,
  MESH_ABYSS_CANYON,
  MESH_GLASS_SPONGE,
  MESH_MAGMA_VALLEY,
  MESH_CHIMNEY0,
  MESH_CHIMNEY1,
  MESH_CHIMNEY2,
  MESH_BRINE_BASIN,
  MESH_KARST_ARCH,
  MESH_KARST_PILLAR,
  MESH_ICE_CEILING,
  MESH_ICE_STALACTITE0,
  MESH_ICE_STALACTITE1,
  MESH_ICEBERG,
  /* Dynamic BLAS prototypes: FIXED indices 22, 23, 24 (matches sim_boids.comp!) */
  MESH_DYN_FISH,
  MESH_DYN_MANTA,
  MESH_DYN_CRYSTAL,
  /* Additional static sculptural prototypes (indices 25, 26) */
  MESH_KARST_PILLAR2,
  MESH_ICEBERG2,
  MESH_COUNT
};

static uint32_t mg_seed = 0x13579BDFu;
MG_NOINL float mg_rnd(void) {
  mg_seed = mg_seed * 1664525u + 1013904223u;
  return (float)(mg_seed >> 8) * (1.0f / 16777216.0f);
}
MG_NOINL float mg_hash2(int x, int z) {
  uint32_t h = (uint32_t)(x * 374761393 + z * 668265263);
  h = (h ^ (h >> 13)) * 1274126177u;
  return (float)((h ^ (h >> 16)) & 0xFFFFFFu) * (1.0f / 16777216.0f);
}
MG_NOINL float mg_noise2(float x, float z) {
  int ix = (int)floorf(x), iz = (int)floorf(z);
  float fx = x - ix, fz = z - iz;
  fx = fx * fx * (3.0f - 2.0f * fx); fz = fz * fz * (3.0f - 2.0f * fz);
  float a = mg_hash2(ix, iz), b = mg_hash2(ix + 1, iz);
  float c = mg_hash2(ix, iz + 1), d = mg_hash2(ix + 1, iz + 1);
  return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fz;
}
MG_NOINL float mg_fbm(float x, float z, int oct) {
  float s = 0, a = 0.5f, f = 1.0f;
  for (int i = 0; i < oct; i++) { s += a * (mg_noise2(x * f, z * f) * 2.0f - 1.0f); f *= 2.07f; a *= 0.5f; }
  return s;
}
MG_NOINL float mg_ridge(float x, float z, int oct) {
  float s = 0, a = 0.5f, f = 1.0f;
  for (int i = 0; i < oct; i++) {
    float n = 1.0f - fabsf(mg_noise2(x * f, z * f) * 2.0f - 1.0f);
    s += a * n * n; f *= 2.13f; a *= 0.5f;
  }
  return s;
}
/* 2D Voronoi returning F1 distance (plus optional cell ID hash & F2-F1 edge distance) */
MG_NOINL float mg_voro2(float x, float z, float *out_edge, float *out_id) {
  int ix = (int)floorf(x), iz = (int)floorf(z);
  float fx = x - ix, fz = z - iz;
  float d1 = 9.0f, d2 = 9.0f, cid = 0.0f;
  for (int dz = -1; dz <= 1; dz++)
    for (int dx = -1; dx <= 1; dx++) {
      float rx = (float)dx + mg_hash2(ix + dx, iz + dz) - fx;
      float rz = (float)dz + mg_hash2(ix + dx + 31, iz + dz + 17) - fz;
      float d = rx * rx + rz * rz;
      if (d < d1) { d2 = d1; d1 = d; cid = mg_hash2(ix + dx + 71, iz + dz + 53); }
      else if (d < d2) d2 = d;
    }
  float f1 = sqrtf(d1);
  if (out_edge) *out_edge = sqrtf(d2) - f1;
  if (out_id)   *out_id = cid;
  return f1;
}
MG_NOINL float mg_clamp(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
MG_NOINL float mg_smooth(float e0, float e1, float x) {
  float t = mg_clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

typedef struct {
  GeoVert *verts; uint32_t nv, cap_v;
  uint32_t *idx;  uint32_t ni, cap_i;
  MeshRange ranges[MESH_COUNT];
  StaticInst *insts; uint32_t ninst, cap_inst;
} GeoData;

static GeoData g_geo;
/* Exact 3D world-space orifice centers & radii (wx, wy, wz, radius) for all 24 hero chimney spires! */
static float g_vent_mouths[24][4];
static uint32_t g_n_vents = 0;

MG_NOINL void geo_reserve_v(uint32_t extra) {
  if (g_geo.nv + extra <= g_geo.cap_v) return;
  uint32_t nc = g_geo.cap_v ? g_geo.cap_v : (1u << 20);
  while (nc < g_geo.nv + extra) nc *= 2;
  g_geo.cap_v = nc;
  g_geo.verts = (GeoVert *)realloc(g_geo.verts, (size_t)nc * sizeof(GeoVert));
}
MG_NOINL void geo_reserve_i(uint32_t extra) {
  if (g_geo.ni + extra <= g_geo.cap_i) return;
  uint32_t nc = g_geo.cap_i ? g_geo.cap_i : (1u << 21);
  while (nc < g_geo.ni + extra) nc *= 2;
  g_geo.cap_i = nc;
  g_geo.idx = (uint32_t *)realloc(g_geo.idx, (size_t)nc * sizeof(uint32_t));
}
static float g_cr, g_cg, g_cb, g_cmat;
MG_NOINL void geo_col(float r, float g, float b, float mat) { g_cr = r; g_cg = g; g_cb = b; g_cmat = mat; }
MG_NOINL void geo_v(float x, float y, float z, float u, float v) {
  geo_reserve_v(1);
  GeoVert *p = &g_geo.verts[g_geo.nv++];
  p->px = x; p->py = y; p->pz = z; p->uvx = u;
  p->nx = 0; p->ny = 1; p->nz = 0; p->uvy = v;
  p->r = g_cr; p->g = g_cg; p->b = g_cb; p->mat = g_cmat;
}
MG_NOINL void geo_add_tri(uint32_t a, uint32_t b, uint32_t c) {
  geo_reserve_i(3);
  g_geo.idx[g_geo.ni++] = a; g_geo.idx[g_geo.ni++] = b; g_geo.idx[g_geo.ni++] = c;
}
/* Compact shared triangulation helpers (open grid & wrapped cylinder/lathe) */
MG_NOINL void geo_add_grid_tris(uint32_t st, int nx, int nz, int flip) {
  geo_reserve_i((uint32_t)(nx * nz * 6));
  for (int iz = 0; iz < nz; iz++)
    for (int ix = 0; ix < nx; ix++) {
      uint32_t a = st + (uint32_t)(iz * (nx + 1) + ix), b = a + 1, c = a + (uint32_t)(nx + 1), d = c + 1;
      if (!flip) { geo_add_tri(a, c, b); geo_add_tri(b, c, d); }
      else       { geo_add_tri(a, b, c); geo_add_tri(b, d, c); }
    }
}
MG_NOINL void geo_add_lathe_tris(uint32_t st, int ny, int na, int flip) {
  geo_reserve_i((uint32_t)(ny * na * 6));
  for (int iy = 0; iy < ny; iy++)
    for (int ia = 0; ia < na; ia++) {
      uint32_t ia2 = (uint32_t)((ia + 1) % na);
      uint32_t a = st + (uint32_t)(iy * na + ia), b = st + (uint32_t)(iy * na + ia2);
      uint32_t c = st + (uint32_t)((iy + 1) * na + ia), d = st + (uint32_t)((iy + 1) * na + ia2);
      if (!flip) { geo_add_tri(a, b, d); geo_add_tri(a, d, c); }
      else       { geo_add_tri(a, d, b); geo_add_tri(a, c, d); }
    }
}
MG_NOINL void geo_add_inst(uint32_t blas_id, float tx, float ty, float tz,
                         float rx, float ry, float rz, float sx, float sy, float sz, uint32_t seed) {
  if (g_geo.ninst >= g_geo.cap_inst) {
    g_geo.cap_inst = g_geo.cap_inst ? g_geo.cap_inst * 2 : 4096;
    g_geo.insts = (StaticInst *)realloc(g_geo.insts, (size_t)g_geo.cap_inst * sizeof(StaticInst));
  }
  float cx = cosf(rx), sxr = sinf(rx), cy = cosf(ry), syr = sinf(ry), cz = cosf(rz), szr = sinf(rz);
  StaticInst s;
  s.m[0] = (cy * cz + syr * sxr * szr) * sx;  s.m[1] = (-cy * szr + syr * sxr * cz) * sy; s.m[2]  = (syr * cx) * sz; s.m[3]  = tx;
  s.m[4] = (cx * szr) * sx;                   s.m[5] = (cx * cz) * sy;                    s.m[6]  = (-sxr) * sz;     s.m[7]  = ty;
  s.m[8] = (-syr * cz + cy * sxr * szr) * sx; s.m[9] = (syr * szr + cy * sxr * cz) * sy;  s.m[10] = (cy * cx) * sz;  s.m[11] = tz;
  s.blas_id = blas_id;
  s.custom_idx = (blas_id & 0xFFFu) | ((seed & 0xFFFu) << 12);
  g_geo.insts[g_geo.ninst++] = s;
}

static void geo_begin_mesh(int id) { g_geo.ranges[id].v_off = g_geo.nv; g_geo.ranges[id].i_off = g_geo.ni; }
static void geo_end_mesh(int id, int recompute_normals) {
  MeshRange *r = &g_geo.ranges[id];
  r->v_cnt = g_geo.nv - r->v_off;
  r->i_cnt = g_geo.ni - r->i_off;
  if (!recompute_normals) return;
  GeoVert *V = g_geo.verts + r->v_off;
  uint32_t *I = g_geo.idx + r->i_off;
  for (uint32_t i = 0; i < r->v_cnt; i++) V[i].nx = V[i].ny = V[i].nz = 0.0f;
  for (uint32_t i = 0; i < r->i_cnt; i += 3) {
    GeoVert *a = &V[I[i]], *b = &V[I[i + 1]], *c = &V[I[i + 2]];
    float e1x = b->px - a->px, e1y = b->py - a->py, e1z = b->pz - a->pz;
    float e2x = c->px - a->px, e2y = c->py - a->py, e2z = c->pz - a->pz;
    float nx = e1y * e2z - e1z * e2y, ny = e1z * e2x - e1x * e2z, nz = e1x * e2y - e1y * e2x;
    a->nx += nx; a->ny += ny; a->nz += nz;
    b->nx += nx; b->ny += ny; b->nz += nz;
    c->nx += nx; c->ny += ny; c->nz += nz;
  }
  for (uint32_t i = 0; i < r->v_cnt; i++) {
    float l = sqrtf(V[i].nx * V[i].nx + V[i].ny * V[i].ny + V[i].nz * V[i].nz) + 1e-8f;
    V[i].nx /= l; V[i].ny /= l; V[i].nz /= l;
  }
}

/* High-detail sculpted tube builder (supports organic limestone strata, dripstone curtains, or coral nodules!) */
static void add_tube_ex(uint32_t base_v, const float *pts, const float *rads, int npts, int segs,
                        float r, float g, float b, float mat, float crag, int style) {
  uint32_t st = g_geo.nv - base_v;
  float tx = 0, ty = 1, tz = 0;
  for (int i = 0; i < npts; i++) {
    float px = pts[3 * i], py = pts[3 * i + 1], pz = pts[3 * i + 2];
    if (i < npts - 1) { tx = pts[3 * (i + 1)] - px; ty = pts[3 * (i + 1) + 1] - py; tz = pts[3 * (i + 1) + 2] - pz; }
    float tl = sqrtf(tx * tx + ty * ty + tz * tz) + 1e-6f;
    tx /= tl; ty /= tl; tz /= tl;
    float ux = fabsf(ty) < 0.9f ? -tz : 0.0f, uy = fabsf(ty) < 0.9f ? 0.0f : -tz, uz = fabsf(ty) < 0.9f ? tx : ty;
    float ul = sqrtf(ux * ux + uy * uy + uz * uz) + 1e-6f;
    ux /= ul; uy /= ul; uz /= ul;
    float vx = ty * uz - tz * uy, vy = tz * ux - tx * uz, vz = tx * uy - ty * ux;
    float vf = (float)i / (float)(npts - 1);
    for (int s = 0; s < segs; s++) {
      float ang = (float)s * MG_TAU / (float)segs;
      float ca = cosf(ang), sa = sinf(ang);
      float rad = rads[i];
      if (crag > 0.0f) {
        float disp = mg_fbm(ca * 2.2f + px * 0.25f, vf * 7.0f + sa * 2.2f + pz * 0.25f, 4);
        float rdg  = mg_ridge(ca * 1.8f + py * 0.22f, vf * 5.0f + sa * 1.8f, 3) - 0.35f;
        rad *= 1.0f + crag * (0.62f * disp + 0.55f * rdg);
      }
      if (style == 1) {
        /* Eroded volcanic sea-arch limestone strata + carved bottom ledges */
        float strata = sinf((py + sa * rad) * 2.4f + mg_fbm(px * 0.2f, pz * 0.2f, 2) * 2.2f) * 0.14f;
        rad *= (1.0f + strata);
      } else if (style == 2) {
        /* Cenote Karst Arch: hanging stalactite dripstone curtains along underside! */
        float under = mg_smooth(0.15f, -0.85f, uy * ca + vy * sa);
        float drip = powf(0.5f + 0.5f * sinf(vf * 74.0f + sinf(ang * 5.0f) * 1.4f), 2.5f);
        rad += under * drip * (1.15f + 0.95f * mg_noise2(vf * 26.0f, ang * 4.0f)) * sinf(vf * MG_PI);
      } else if (style == 3) {
        /* Acropora coral branch: raised 3D bumpy corallite polyp nodules! */
        float nod = powf(mg_clamp(1.0f - mg_voro2(ang * 2.2f, vf * 9.5f, 0, 0), 0.0f, 1.0f), 2.4f);
        rad *= 1.0f + 0.24f * nod * (1.0f - 0.4f * vf);
      }
      float dx = (ux * ca + vx * sa) * rad, dy = (uy * ca + vy * sa) * rad, dz = (uz * ca + vz * sa) * rad;
      geo_col(r, g, b, mat);
      geo_v(px + dx, py + dy, pz + dz, (float)s / (float)segs, vf);
    }
  }
  geo_add_lathe_tris(st, npts - 1, segs, 0);
}

/* Helper: small organic 3D boulder / pneumatocyst gas bladder / nodule ellipsoid */
static void add_blob(uint32_t base_v, float ox, float oy, float oz, float rx, float ry, float rz,
                     int nu, int nv, float crag, float r, float g, float b, float mat) {
  uint32_t st = g_geo.nv - base_v;
  geo_col(r, g, b, mat);
  for (int iv = 0; iv <= nv; iv++) {
    float th = (float)iv / (float)nv * MG_PI;
    float sth = sinf(th), cth = cosf(th);
    for (int iu = 0; iu < nu; iu++) {
      float ph = (float)iu / (float)nu * MG_TAU;
      float sx = sth * cosf(ph), sy = cth, sz = sth * sinf(ph);
      float k = 1.0f + crag * (mg_fbm(sx * 2.5f + ox, sz * 2.5f + oz, 3) + 0.5f * mg_ridge(sy * 2.5f, ph, 2));
      geo_v(ox + sx * rx * k, oy + sy * ry * k, oz + sz * rz * k, (float)iu / (float)nu, (float)iv / (float)nv);
    }
  }
  geo_add_lathe_tris(st, nv, nu, 1);
}

/* Deep 3-4 level Organic Acropora Staghorn Antler Coral with curved branches & 3D corallite nodules */
static void add_coral_branch(uint32_t base_v, float ox, float oy, float oz,
                             float dx, float dy, float dz, float len, float rad, int depth,
                             float r, float g, float b, float mat) {
  const int n_pts = 9;
  float pts[9 * 3], rads[9];
  float cx = ox, cy = oy, cz = oz;
  float bendx = (mg_rnd() - 0.5f) * 0.48f, bendz = (mg_rnd() - 0.5f) * 0.48f;
  for (int i = 0; i < n_pts; i++) {
    float t = (float)i / (float)(n_pts - 1);
    pts[3 * i] = cx; pts[3 * i + 1] = cy; pts[3 * i + 2] = cz;
    /* Smooth rounded dome cap on last 2 rings + slight swelling at branch base */
    float cap = (i == n_pts - 1) ? 0.06f : ((i == n_pts - 2) ? 0.72f : 1.0f);
    float swell = 1.0f + 0.16f * expf(-t * 6.0f);
    rads[i] = rad * (1.0f - 0.34f * t) * swell * cap;
    float step = (i == n_pts - 2) ? (rad * 0.65f) : (len / (float)(n_pts - 1));
    dx += bendx * 0.14f; dy += 0.15f; dz += bendz * 0.14f;
    float dl = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-6f;
    dx /= dl; dy /= dl; dz /= dl;
    cx += dx * step; cy += dy * step; cz += dz * step;
  }
  add_tube_ex(base_v, pts, rads, n_pts, depth >= 2 ? 12 : 8, r, g, b, mat, 0.12f, 3);
  if (depth <= 0) return;
  int nchild = (depth >= 2) ? 3 : 2;
  for (int c = 0; c < nchild; c++) {
    int attach = 2 + (c * 2) % (n_pts - 3);
    float phi = mg_rnd() * MG_TAU, sp = 0.52f + 0.42f * mg_rnd();
    float ndx = dx + cosf(phi) * sp, ndy = dy + 0.26f + 0.28f * mg_rnd(), ndz = dz + sinf(phi) * sp;
    float nl = sqrtf(ndx * ndx + ndy * ndy + ndz * ndz) + 1e-6f;
    add_coral_branch(base_v, pts[3 * attach], pts[3 * attach + 1], pts[3 * attach + 2],
                     ndx / nl, ndy / nl, ndz / nl, len * (0.58f + 0.20f * mg_rnd()), rad * 0.68f, depth - 1,
                     mg_clamp(r * 1.05f, 0, 1), mg_clamp(g * 1.05f, 0, 1), mg_clamp(b * 1.05f, 0, 1), mat);
  }
}

/* ---- Terrain Heightfields (shared with instance placement!) ---- */
static float reef_height(float x, float z) {
  float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
  float d = fabsf(x - cx);
  float ridge = mg_smooth(5.0f, 20.0f, d) * 10.5f;
  float shelf = floorf(ridge * 0.55f) * 1.4f + (ridge - floorf(ridge * 0.55f) * 1.8f) * 0.5f;
  float base = -14.8f + ridge * 0.72f + shelf * 0.28f;
  base += mg_fbm(x * 0.055f, z * 0.055f, 5) * 2.5f;
  base += mg_ridge(x * 0.14f, z * 0.14f, 4) * (0.40f + 2.15f * mg_smooth(5.2f, 15.0f, d));
  /* Fine 3D asymmetric sand-dune ripples carved directly into high-res seafloor! */
  float sand_m = 1.0f - mg_smooth(4.8f, 11.5f, d);
  float ph = z * 3.1f + x * 0.95f + mg_fbm(x * 0.28f, z * 0.28f, 3) * 2.6f;
  base += sand_m * (0.20f * sinf(ph + 0.35f * sinf(ph)) + 0.05f * sinf(ph * 2.7f));
  /* Eroded karst boulders & reef steps on canyon slopes */
  float rock_m = mg_smooth(6.0f, 14.0f, d);
  base += rock_m * (0.55f * mg_ridge(x * 0.36f, z * 0.36f, 3) - 0.18f);
  base -= mg_smooth(64.0f, 96.0f, z) * 34.0f;
  return base;
}

static float magma_height(float x, float z) {
  float cx = 4.2f * sinf(z * 0.068f);
  float d = fabsf(x - cx);
  float fissure = -3.8f * (1.0f - mg_smooth(1.4f, 5.2f, d));
  float walls = mg_smooth(6.8f, 34.0f, d) * 20.0f;
  /* 3D bulbous pillow-basalt domes + sharp stepped fault ledges */
  float v_edge = 0.0f;
  float pv = mg_voro2(x * 0.35f + mg_fbm(x * 0.1f, z * 0.1f, 2), z * 0.35f, &v_edge, 0);
  float pillows = (1.0f - mg_clamp(pv, 0.0f, 1.0f)) * 1.15f * mg_smooth(0.03f, 0.18f, v_edge);
  float crags = mg_ridge(x * 0.17f, z * 0.17f, 4) * 2.4f + mg_fbm(x * 0.06f, z * 0.06f, 4) * 3.0f;
  return -12.0f + fissure + walls + crags + pillows * mg_smooth(2.5f, 10.0f, d);
}

static float brine_height(float x, float z) {
  float r = sqrtf(x * x + z * z);
  float ang = atan2f(z, x);
  float rim_r = 24.0f + 4.0f * sinf(ang * 3.0f + 0.6f) + 2.2f * cosf(ang * 5.0f);
  float basin = -7.5f * (1.0f - mg_smooth(rim_r - 9.0f, rim_r + 1.5f, r));
  float shore = mg_smooth(rim_r - 1.5f, rim_r + 14.0f, r) * 15.0f;
  /* Stepped Pamukkale-like travertine rimstone terrace shelves along the shoreline! */
  float tr_raw = r * 1.55f + mg_fbm(x * 0.14f, z * 0.14f, 3) * 3.2f;
  float terr = (sinf(tr_raw) + 0.35f * sinf(tr_raw * 2.0f)) * 0.52f * mg_smooth(rim_r - 5.5f, rim_r + 4.5f, r);
  float crag = mg_ridge(x * 0.12f, z * 0.12f, 4) * 2.6f + mg_fbm(x * 0.05f, z * 0.05f, 4) * 2.1f;
  return basin + shore + terr + crag * (0.25f + 0.85f * mg_smooth(rim_r - 6.0f, rim_r + 6.0f, r));
}

static float ice_lead_halfw(float z) {
  return 4.8f + 6.2f * expf(-powf((z - 52.0f) / 14.0f, 2.0f));
}

static float ice_ceiling_height(float x, float z) {
  float cx = 4.5f * sinf(z * 0.048f) - 1.5f * cosf(z * 0.09f);
  float lw = ice_lead_halfw(z);
  float d = fabsf(x - cx) - (lw - 4.8f);
  if (d < 0.0f) d = 0.0f;
  float keel = mg_smooth(5.2f, 24.0f, d) * 15.5f;
  /* 3D concave glacial ablation melt-scallops carved right into the ceiling! */
  float scal = mg_voro2(x * 0.24f + mg_fbm(x * 0.08f, z * 0.08f, 2) * 0.8f, z * 0.24f, 0, 0);
  float dimples = (powf(mg_clamp(scal, 0.0f, 1.0f), 1.3f) - 0.45f) * 1.65f;
  float scallops = mg_ridge(x * 0.13f, z * 0.13f, 4) * 4.8f + mg_fbm(x * 0.055f, z * 0.055f, 4) * 3.0f + dimples;
  float rim = mg_smooth(4.6f, 8.8f, d);
  return -0.35f - rim * (2.6f + keel + scallops);
}

/* Baroque Hydrothermal Black-Smoker Spire with 3D Overhanging Mineral Pagoda Flanges & Eroded Hollow Crater! */
static void add_chimney_spire(uint32_t base_v, float ox, float oz, float H, float R0, int seed_k, float out_mouth[4]) {
  const int NY = 76, NA = 40;
  uint32_t st = g_geo.nv - base_v;
  for (int iy = 0; iy <= NY; iy++) {
    float t = (float)iy / (float)NY;
    float leanx = ox + 0.90f * sinf(t * 2.5f + seed_k * 1.9f) * t + 0.25f * sinf(t * 6.0f + seed_k);
    float leanz = oz + 0.70f * cosf(t * 2.1f + seed_k * 1.3f) * t;
    float taper = R0 * powf(1.0f - 0.66f * t, 0.82f);
    if (iy == NY - 2 && out_mouth) {
      out_mouth[0] = leanx;
      out_mouth[1] = -4.0f + t * (H + 4.0f);
      out_mouth[2] = leanz;
      out_mouth[3] = taper * 0.86f;
    }
    /* Dramatic asymmetric overhanging hydrothermal pagoda mineral flanges (real Loki's Castle diffusers!) */
    float f_wave = sinf(t * (17.0f + (seed_k % 5) * 2.5f) + seed_k * 1.4f);
    float flange_t = powf(mg_clamp(f_wave, 0.0f, 1.0f), 4.0f) * (1.0f - 0.35f * t) * mg_smooth(0.12f, 0.28f, t) * (1.0f - mg_smooth(0.86f, 0.96f, t));
    for (int ia = 0; ia < NA; ia++) {
      float ang = (float)ia * MG_TAU / (float)NA;
      float ca = cosf(ang), sa = sinf(ang);
      float crag  = mg_ridge(ca * 2.1f + seed_k * 3.1f, t * 5.2f + sa * 1.8f, 4);
      float flute = 0.12f * sinf(ang * 7.0f + t * 4.0f + seed_k) + 0.07f * cosf(ang * 13.0f - t * 6.0f);
      /* Pagoda flange juts out asymmetrically like real mineral beehive shelves */
      float f_ang = mg_smooth(0.28f, 0.75f, mg_noise2(ca * 1.6f + seed_k, t * 4.5f + sa * 1.6f));
      float shelf = flange_t * f_ang * (0.95f + 0.65f * crag) * R0 * 0.52f;
      float r = taper * (0.68f + 0.44f * crag + flute) + shelf;
      float y_drop = 0.0f;
      if (iy == NY - 1) { r *= 0.65f; y_drop = -0.30f; }
      else if (iy == NY) { r *= 0.22f; y_drop = -1.60f; }
      /* Slightly drooping outer underside on pagoda shelves */
      float shelf_droop = -shelf * 0.32f;
      /* Soft natural uneven eroded mineral rim (never pointy zigzag sawteeth!) */
      float rimJag = (0.34f * mg_fbm(ca * 1.6f + seed_k * 1.7f, sa * 1.6f - seed_k, 3) + 0.16f * sinf(ang * 3.0f + seed_k)) * powf(t, 3.0f);
      float y = -4.0f + t * (H + 4.0f) + rimJag + shelf_droop + y_drop;
      /* Only primary venting spires (out_mouth != 0) get throat-glow uv.y -> 1.0! */
      float uvy = out_mouth ? t : (t * 0.80f);
      geo_col(0.12f, 0.10f, 0.09f, (float)MAT_SULFIDE_CHIMNEY);
      geo_v(leanx + ca * r, y, leanz + sa * r, ang, uvy);
    }
  }
  geo_add_lathe_tris(st, NY, NA, 0);
}

/* Sculpted Baroque Fluted Glacial Icicle (smoothly rounded top root, never flat open cap!) */
static void add_ice_icicle(uint32_t base_v, float ox, float oz, float y_top, float H, float R0, int seed_k) {
  const int NY = 56, NA = 32;
  uint32_t st = g_geo.nv - base_v;
  geo_col(0.35f, 0.78f, 1.0f, (float)MAT_GLACIAL_ICE);
  for (int iy = 0; iy <= NY; iy++) {
    float t = (float)iy / (float)NY;
    float swayx = ox + 0.28f * sinf(t * 2.4f + seed_k * 1.7f) * t;
    float swayz = oz + 0.24f * cosf(t * 2.1f + seed_k * 2.3f) * t;
    /* Smooth concave Gothic vault root flare -> slender scalloped icicle -> needle crystal tip */
    float flare = R0 * 1.05f * expf(-t * 5.8f);
    float rad = R0 * powf(1.0f - t, 1.18f) + flare;
    float drip = 1.0f + 0.10f * sinf(t * (26.0f + (seed_k & 3) * 5.0f) + seed_k) * (1.0f - t) * mg_smooth(0.15f, 0.35f, t);
    rad *= drip;
    if (iy == 0) rad = 0.02f; /* close top dome cleanly inside ceiling so zero flat edge can ever show! */
    else if (iy == NY) rad = 0.008f;
    for (int ia = 0; ia < NA; ia++) {
      float ang = (float)ia * MG_TAU / (float)NA;
      float ca = cosf(ang), sa = sinf(ang);
      float flute = 0.84f + 0.14f * cosf(ang * 6.0f + t * 2.6f + seed_k) + 0.10f * sinf(ang * 11.0f - t * 3.5f);
      float sc = mg_voro2(ca * 2.2f + seed_k, t * 5.5f + sa * 2.2f, 0, 0);
      float r = rad * (flute + 0.14f * (sc - 0.45f));
      geo_v(swayx + ca * r, y_top - t * H, swayz + sa * r, ang, t);
    }
  }
  geo_add_lathe_tris(st, NY, NA, 1);
}

/* Sculpted Asymmetric Stepped Cenote Travertine Flowstone Hoodoo Pillar (ZERO cones!) */
static void add_travertine_hoodoo(uint32_t base_v, int variant) {
  const int NY = 76, NA = 40;
  uint32_t st = g_geo.nv - base_v;
  float H_top = variant == 0 ? 9.5f : 12.0f;
  geo_col(0.46f, 0.54f, 0.58f, (float)MAT_BRINE_CARBONATE);
  for (int iy = 0; iy <= NY; iy++) {
    float t = (float)iy / (float)NY;
    float y = -9.0f + t * (H_top + 9.0f);
    float leanx = (variant == 0 ? 0.85f : -1.10f) * sinf(t * 2.8f + variant * 1.4f) * t;
    float leanz = (variant == 0 ? -0.65f : 0.75f) * cosf(t * 2.3f + variant * 2.1f) * t;
    float waterline_shelf = 1.05f * expf(-fabsf(y) * 0.95f);
    float tiers = 0.36f * powf(0.5f + 0.5f * sinf(y * 1.35f + variant * 1.9f), 2.2f);
    float taper = (variant == 0 ? 2.15f : 1.95f) * powf(1.0f - 0.72f * t, 0.72f);
    float cap = (iy == NY) ? 0.02f : ((iy == NY - 1) ? 0.52f : 1.0f);
    for (int ia = 0; ia < NA; ia++) {
      float ang = (float)ia * MG_TAU / (float)NA;
      float ca = cosf(ang), sa = sinf(ang);
      float lobe = 0.84f + 0.24f * cosf(ang * 2.0f + variant * 1.2f + t * 1.5f) + 0.14f * sinf(ang * 3.0f - t * 2.0f);
      float drape = 0.14f * sinf(ang * 9.0f + mg_fbm(ca * 2.0f, t * 4.0f, 2) * 2.5f);
      float crag = mg_ridge(ca * 2.2f + variant * 4.0f, t * 5.5f + sa * 2.2f, 3);
      float r = ((taper + tiers) * (lobe + drape + 0.24f * (crag - 0.4f)) + waterline_shelf * (0.75f + 0.45f * crag)) * cap;
      float y_top_jag = (0.75f * mg_ridge(ca * 2.0f + variant, sa * 2.0f, 3) - 0.25f) * powf(t, 4.0f);
      geo_v(leanx + ca * r, y + y_top_jag, leanz + sa * r, ang, t);
    }
  }
  geo_add_lathe_tris(st, NY, NA, 0);
  const int NY2 = 44, NA2 = 24;
  uint32_t st2 = g_geo.nv - base_v;
  float bx = variant == 0 ? 1.45f : -1.35f, bz = variant == 0 ? 0.85f : -1.10f;
  for (int iy = 0; iy <= NY2; iy++) {
    float t = (float)iy / (float)NY2;
    float y = -8.5f + t * 13.0f;
    float rad = (1.25f * powf(1.0f - 0.82f * t, 0.8f) + 0.55f * expf(-fabsf(y) * 1.1f)) * (iy == NY2 ? 0.02f : 1.0f);
    for (int ia = 0; ia < NA2; ia++) {
      float ang = (float)ia * MG_TAU / (float)NA2;
      float ca = cosf(ang), sa = sinf(ang);
      float cr = 0.80f + 0.36f * mg_ridge(ca * 2.0f + 7.0f + variant, t * 4.8f + sa * 2.0f, 3);
      geo_v(bx + ca * rad * cr, y, bz + sa * rad * cr, ang, t);
    }
  }
  geo_add_lathe_tris(st2, NY2, NA2, 0);
}

/* TRUE 3D VOLUMETRIC SCULPTED ARCTIC ICEBERG (with real undercut waterline wave-notch & cleaved sheer cliffs!) */
static void add_volumetric_iceberg(uint32_t base_v, int variant) {
  const int NV = 72, NU = 128;
  uint32_t st = g_geo.nv - base_v;
  geo_col(0.74f, 0.89f, 0.98f, (float)MAT_GLACIAL_ICE);
  for (int iv = 0; iv <= NV; iv++) {
    float v = (float)iv / (float)NV;
    for (int iu = 0; iu < NU; iu++) {
      float ang = (float)iu / (float)NU * MG_TAU;
      float ca = cosf(ang), sa = sinf(ang);
      float f_ang = 1.0f + (variant == 0 ? 0.28f : -0.24f) * cosf(ang * 2.0f + 0.5f)
                         + 0.20f * sinf(ang * 3.0f - variant * 1.1f)
                         + 0.12f * cosf(ang * 5.0f + 0.8f);
      float R_base = (variant == 0 ? 21.0f : 18.5f) * f_ang;
      float r_prof, y;
      if (v < 0.18f) {
        float u = v / 0.18f;
        r_prof = 0.85f + 0.22f * u;
        y = -6.5f + u * 6.2f;
      } else if (v < 0.30f) {
        float u = (v - 0.18f) / 0.12f;
        r_prof = 1.07f - 0.17f * sinf(u * MG_PI) - 0.05f * u;
        y = -0.3f + u * 2.8f;
      } else if (v < 0.68f) {
        float u = (v - 0.30f) / 0.38f;
        float step = floorf(u * 3.5f) * 0.03f;
        r_prof = 1.02f - 0.10f * u - step;
        float tilt = (variant == 0) ? (11.5f + 7.5f * ca + 3.2f * sa) : (9.5f - 6.5f * ca + 5.8f * sa);
        y = 2.5f + u * tilt;
      } else {
        float u = (v - 0.68f) / 0.32f;
        r_prof = 0.82f * (1.0f - u);
        float tilt = (variant == 0) ? (11.5f + 7.5f * ca + 3.2f * sa) : (9.5f - 6.5f * ca + 5.8f * sa);
        float y_rim = 2.5f + tilt;
        float sx = ca * r_prof, sz = sa * r_prof;
        float pk1 = expf(-((sx - 0.25f) * (sx - 0.25f) + (sz + 0.10f) * (sz + 0.10f)) * 4.5f) * (variant == 0 ? 11.0f : 15.5f);
        float pk2 = expf(-((sx + 0.32f) * (sx + 0.32f) + (sz - 0.20f) * (sz - 0.20f)) * 6.0f) * (variant == 0 ? 7.5f : 5.5f);
        y = y_rim * (1.0f - u * 0.18f) + (pk1 + pk2) * mg_smooth(0.0f, 0.45f, u) + 2.8f * sinf(u * MG_PI * 0.85f);
      }

      float edge = 0.0f, cid = 0.0f;
      float vf1 = mg_voro2(ca * 3.2f + variant * 5.0f, v * 5.2f + sa * 3.2f, &edge, &cid);
      float cleave = (cid - 0.5f) * 0.16f + (mg_ridge(ca * 3.8f + v * 2.0f, sa * 3.8f + variant * 3.0f, 4) - 0.4f) * 0.20f;
      float crev = -0.10f * (1.0f - mg_smooth(0.02f, 0.12f, edge)) * mg_smooth(0.24f, 0.45f, v);
      float r = R_base * r_prof * (1.0f + (cleave + crev + 0.08f * (vf1 - 0.4f)) * (1.0f - mg_smooth(0.92f, 1.0f, v)));
      if (iv == NV) r = 0.0f;
      float y_cleave = (mg_ridge(ca * r_prof * 3.2f + variant, sa * r_prof * 3.2f, 4) - 0.35f) * 3.2f * mg_smooth(0.32f, 0.72f, v);
      geo_v(ca * r, y + y_cleave, sa * r, ang, v);
    }
  }
  geo_add_lathe_tris(st, NV, NU, 1);
}

static void generate_all_geometry(void) {
  memset(&g_geo, 0, sizeof g_geo);
  memset(g_vent_mouths, 0, sizeof g_vent_mouths);
  g_n_vents = 0;
  mg_seed = 0x5A17C0DEu;
  float chimney_mouths[3][3][4];

  /* ==== 1. MESH_REEF_TERRAIN (400x400 = 320,000 triangles) ==== */
  {
    geo_begin_mesh(MESH_REEF_TERRAIN);
    const int N = 400;
    geo_reserve_v((uint32_t)((N + 1) * (N + 1)));
    for (int iz = 0; iz <= N; iz++) {
      float z = -45.0f + ((float)iz / (float)N) * 160.0f;
      float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
      for (int ix = 0; ix <= N; ix++) {
        float x = -80.0f + ((float)ix / (float)N) * 160.0f;
        float d = fabsf(x - cx);
        int is_sand = (d < 7.8f + 2.0f * mg_fbm(x * 0.15f, z * 0.15f, 2)) && (z < 68.0f);
        float n = mg_fbm(x * 0.2f, z * 0.2f, 2) * 0.5f + 0.5f;
        geo_col(is_sand ? (0.86f - 0.10f * n) : (0.28f + 0.14f * n),
                is_sand ? (0.78f - 0.10f * n) : (0.25f + 0.11f * n),
                is_sand ? (0.60f - 0.08f * n) : (0.23f + 0.10f * n),
                (float)(is_sand ? MAT_SAND : MAT_REEF_ROCK));
        geo_v(x, reef_height(x, z), z, x * 0.15f, z * 0.15f);
      }
    }
    geo_add_grid_tris(0, N, N, 0);
    geo_end_mesh(MESH_REEF_TERRAIN, 1);
  }

  /* ==== 2. MESH_SEA_ARCH (160x56 stratified eroded volcanic sea-arch + fused rocky foot buttresses!) ==== */
  {
    geo_begin_mesh(MESH_SEA_ARCH);
    uint32_t bv = g_geo.ranges[MESH_SEA_ARCH].v_off;
    const int n_pts = 160, n_seg = 56;
    float pts[160 * 3], rads[160];
    for (int i = 0; i < n_pts; i++) {
      float t = (float)i / (float)(n_pts - 1), a = t * MG_PI;
      pts[3 * i]     = -21.0f * cosf(a) + 0.65f * sinf(t * 7.0f);
      pts[3 * i + 1] = -18.5f + 16.0f * sinf(a) + 0.55f * sinf(t * 11.0f);
      pts[3 * i + 2] = 2.6f * sinf(a * 2.0f) + 0.45f * cosf(t * 9.0f);
      rads[i] = 1.90f + 3.8f * powf(fabsf(t - 0.5f) * 2.0f, 2.1f) + 0.52f * sinf(t * 19.0f) + 0.26f * cosf(t * 31.0f);
    }
    add_tube_ex(bv, pts, rads, n_pts, n_seg, 0.32f, 0.28f, 0.25f, (float)MAT_REEF_ROCK, 0.38f, 1);
    /* Fused eroded rock buttresses anchoring both arch legs naturally into the reef slope */
    add_blob(bv, -17.5f, -12.5f,  2.2f, 5.2f, 6.2f, 4.4f, 28, 18, 0.36f, 0.30f, 0.27f, 0.24f, (float)MAT_REEF_ROCK);
    add_blob(bv,  17.5f, -12.2f, -2.0f, 5.4f, 6.5f, 4.6f, 28, 18, 0.36f, 0.30f, 0.27f, 0.24f, (float)MAT_REEF_ROCK);
    geo_end_mesh(MESH_SEA_ARCH, 1);
  }

  /* ==== 3-6. CORALS (4-level Noduled Staghorn, 5-Tier Ruffled Rosette Table, 96x64 3D Labyrinth Brain Coral) ==== */
  for (int k = 0; k < 2; k++) {
    int id = MESH_CORAL_STAG0 + k;
    geo_begin_mesh(id);
    uint32_t bv = g_geo.ranges[id].v_off;
    float r = k == 0 ? 0.94f : 0.88f, g = k == 0 ? 0.34f : 0.24f, b = k == 0 ? 0.20f : 0.48f;
    /* Encrusted basal coral mound */
    add_blob(bv, 0.0f, -0.05f, 0.0f, 0.45f, 0.28f, 0.45f, 16, 10, 0.25f, r * 0.75f, g * 0.75f, b * 0.75f, (float)MAT_CORAL_BRANCH);
    for (int s = 0; s < 7; s++) {
      float phi = s * (float)(2.0 * M_PI / 7.0) + 0.35f * k;
      float tilt = 0.38f + 0.25f * (s & 1);
      add_coral_branch(bv, cosf(phi) * 0.16f, 0.0f, sinf(phi) * 0.16f,
                       cosf(phi) * tilt, 0.86f, sinf(phi) * tilt,
                       1.00f + 0.26f * (s % 2) + 0.16f * k, 0.135f, 2, r, g, b, (float)MAT_CORAL_BRANCH);
    }
    geo_end_mesh(id, 1);
  }
  {
    /* Authentic 5-Tier Ruffled Acropora/Montipora Whorl Rosette Table Coral (real 3D thickness & corrugated ruffled rims!) */
    geo_begin_mesh(MESH_CORAL_TABLE);
    uint32_t bv = g_geo.ranges[MESH_CORAL_TABLE].v_off;
    /* Sculpted gnarled limestone coral pedestal */
    float spts[6 * 3] = { 0,-0.4f,0, 0.05f,-0.1f,0.03f, -0.04f,0.25f,-0.02f, 0.02f,0.60f,0.04f, -0.02f,0.95f,-0.03f, 0,1.25f,0 };
    float srads[6] = { 0.42f, 0.34f, 0.28f, 0.24f, 0.20f, 0.12f };
    add_tube_ex(bv, spts, srads, 6, 14, 0.46f, 0.36f, 0.24f, (float)MAT_CORAL_BRANCH, 0.28f, 0);
    for (int tier = 0; tier < 5; tier++) {
      float ft = (float)tier / 4.0f;
      float cy = 0.22f + tier * 0.28f;
      float rx = 1.85f * (1.0f - 0.56f * ft);
      float ang_o = tier * 2.39996f;
      float ox = cosf(ang_o) * (0.28f * sinf(ft * MG_PI));
      float oz = sinf(ang_o) * (0.28f * sinf(ft * MG_PI));
      const int NR = 14, NA = 72;
      /* Build top & underside folded continuously around the delicate ruffled outer rim! */
      uint32_t st = g_geo.nv - bv;
      for (int ir = 0; ir <= NR * 2; ir++) {
        int is_bot = (ir > NR);
        float fr = is_bot ? (float)(NR * 2 - ir) / (float)NR : (float)ir / (float)NR;
        for (int ia = 0; ia < NA; ia++) {
          float ang = (float)ia * MG_TAU / (float)NA;
          float petal = 1.0f + 0.12f * sinf(ang * 7.0f + tier * 1.3f) + 0.065f * cosf(ang * 13.0f - tier) + 0.03f * sinf(ang * 23.0f);
          float rr = fr * rx * petal;
          float x = ox + cosf(ang) * rr, z = oz + sinf(ang) * rr;
          /* Delicate fluted radiating skeletal ribs + graceful upturned flower-petal ruffles at outer margin! */
          float ruffle = (0.095f * sinf(ang * 9.0f + tier * 1.7f) + 0.042f * cosf(ang * 19.0f)) * fr * fr;
          float rib = 0.028f * cosf(ang * 32.0f) * fr;
          float thick = (0.045f * (1.0f - 0.65f * fr) + 0.014f) * (is_bot ? -1.0f : 1.0f);
          if (ir == NR) thick = 0.0f;
          float cup = cy + 0.34f * fr * fr + ruffle + rib + thick - (fr < 0.08f ? 0.16f : 0.0f);
          float rim = mg_smooth(0.62f, 1.0f, fr);
          geo_col(0.72f + 0.26f * rim, 0.44f + 0.32f * rim, 0.20f + 0.18f * rim, (float)MAT_CORAL_BRANCH);
          geo_v(x, cup, z, x, z);
        }
      }
      geo_add_lathe_tris(st, NR * 2, NA, 0);
    }
    geo_end_mesh(MESH_CORAL_TABLE, 1);
  }
  {
    /* TRUE 96x64 3D-Carved Labyrinth Brain Coral (Diploria) — real 3D cerebral gyri & meandering valleys! */
    geo_begin_mesh(MESH_CORAL_BRAIN);
    const int NU = 96, NV = 64;
    geo_col(0.78f, 0.62f, 0.26f, (float)MAT_CORAL_BRAIN);
    for (int iv = 0; iv <= NV; iv++) {
      float theta = (float)iv / (float)NV * (0.62f * MG_PI);
      for (int iu = 0; iu < NU; iu++) {
        float phi = (float)iu / (float)NU * MG_TAU;
        float sx = sinf(theta) * cosf(phi), sy = cosf(theta), sz = sinf(theta) * sinf(phi);
        float wx = sx * 3.4f + mg_fbm(sx * 2.6f, sz * 2.6f + sy * 1.8f, 3) * 1.45f;
        float wz = sz * 3.4f + mg_fbm(sz * 2.6f + 5.1f, sx * 2.6f - sy * 1.8f, 3) * 1.45f;
        float gyri = 0.5f + 0.5f * sinf(wx * 5.2f + sinf(wz * 5.2f + sy * 4.5f) * 2.1f);
        float ridge3d = powf(gyri, 0.65f) * 0.135f * mg_smooth(0.05f, 0.25f, theta);
        float lobe = 1.0f + 0.14f * mg_fbm(sx * 2.2f, sz * 2.2f, 3) + ridge3d;
        geo_v(sx * 1.32f * lobe, sy * 1.12f * lobe + 0.08f, sz * 1.32f * lobe, phi, theta);
      }
    }
    geo_add_lathe_tris(0, NV, NU, 0);
    geo_end_mesh(MESH_CORAL_BRAIN, 1);
  }

  /* ==== 7-9. GIANT KELP CATHEDRAL (3D Pneumatocyst Gas Bladders + 22x5 Ruffled Undulating Macrocystis Fronds!) ==== */
  for (int k = 0; k < 3; k++) {
    int id = MESH_KELP0 + k;
    geo_begin_mesh(id);
    uint32_t bv = g_geo.ranges[id].v_off;
    float height = 19.5f + k * 3.5f;
    const int n_pts = 48;
    float pts[48 * 3], rads[48];
    float ph = k * 2.1f;
    for (int i = 0; i < n_pts; i++) {
      float t = (float)i / (float)(n_pts - 1);
      pts[3 * i]     = 0.95f * sinf(t * 4.2f + ph) * t + 0.28f * sinf(t * 8.4f + k);
      pts[3 * i + 1] = t * height;
      pts[3 * i + 2] = 0.72f * cosf(t * 3.3f + ph) * t;
      rads[i] = 0.062f * (1.0f - 0.50f * t);
    }
    add_tube_ex(bv, pts, rads, n_pts, 8, 0.16f, 0.20f, 0.05f, (float)MAT_KELP_STALK, 0.0f, 0);
    int nblades = 26 + k * 3;
    for (int b = 0; b < nblades; b++) {
      float tb = 0.10f + 0.88f * ((float)b / (float)nblades);
      int idx_p = (int)(tb * (n_pts - 2));
      float ox = pts[3 * idx_p], oy = pts[3 * idx_p + 1], oz = pts[3 * idx_p + 2];
      float ang = b * 2.39996f + k * 1.1f;
      float blen = (1.65f + 1.35f * sinf(tb * MG_PI)) * (0.84f + 0.34f * mg_rnd());
      float bwid = 0.20f + 0.10f * sinf(tb * MG_PI);
      float dx = cosf(ang), dz = sinf(ang), px = -dz, pz = dx;
      /* Real 3D pear-shaped gas-filled pneumatocyst bladder right where the frond leaves the stipe! */
      add_blob(bv, ox + dx * 0.12f, oy + 0.06f, oz + dz * 0.12f, 0.065f, 0.088f, 0.065f, 10, 7, 0.06f,
               0.28f, 0.30f, 0.06f, (float)MAT_KELP_STALK);
      uint32_t st = g_geo.nv - bv;
      const int NB = 20, NW = 4; /* 5 vertices across width -> true curved ruffled lasagna-ribbon margins! */
      for (int j = 0; j <= NB; j++) {
        float u = (float)j / (float)NB;
        /* Organic lanceolate Macrocystis taper with non-degenerate rounded tip */
        float w = fmaxf(powf(sinf(powf(u, 0.54f) * MG_PI), 0.86f) * bwid, 0.014f);
        float cy = oy + 0.06f + blen * (0.28f * sinf(u * 2.2f) - 0.54f * u * u);
        float sway = 0.28f * sinf(u * 5.6f + b * 0.7f) * u;
        float cx = ox + dx * (0.14f + u * blen) + px * sway;
        float cz = oz + dz * (0.14f + u * blen) + pz * sway;
        float cr = 0.24f + 0.14f * tb, cg = 0.28f + 0.14f * tb, cb = 0.05f;
        for (int iw = 0; iw <= NW; iw++) {
          float s = (float)iw / (float)NW * 2.0f - 1.0f; /* -1..+1 across leaf width */
          float edge = s * s;
          /* Authentic ruffled wavy kelp margins + central vaulted midrib arch + serrated tooth ripple! */
          float ruff = (0.065f * sinf(u * 26.0f + b * 1.3f + s * 1.8f) + 0.025f * cosf(u * 48.0f - b)) * edge * (0.3f + 0.7f * sinf(u * MG_PI));
          float w_serr = w * (1.0f + 0.12f * sinf(u * 38.0f + b) * edge);
          float arch = 0.032f * (1.0f - edge) * w;
          geo_col(cr * (0.90f + 0.15f * edge), cg * (0.92f + 0.12f * edge), cb, (float)MAT_KELP_BLADE);
          geo_v(cx + px * (s * w_serr), cy + arch + ruff, cz + pz * (s * w_serr), u, (float)iw / (float)NW);
        }
      }
      geo_add_grid_tris(st, NW, NB, 1);
    }
    geo_end_mesh(id, 1);
  }

  /* ==== 10-11. ABYSSAL COLUMNAR BASALT CANYON (300x300) & FLUTED VENUS' FLOWER BASKET GLASS SPONGE ==== */
  {
    geo_begin_mesh(MESH_ABYSS_CANYON);
    const int NX = 300, NZ = 300;
    geo_reserve_v((uint32_t)((NX + 1) * (NZ + 1)));
    for (int iz = 0; iz <= NZ; iz++) {
      float z = -25.0f + ((float)iz / (float)NZ) * 130.0f;
      float cx = 5.0f * sinf(z * 0.055f);
      for (int ix = 0; ix <= NX; ix++) {
        float x = -52.0f + ((float)ix / (float)NX) * 104.0f;
        float d = fabsf(x - cx);
        float wall = mg_smooth(7.5f, 22.0f, d) * 44.0f;
        float cid = 0.0f, edge = 0.0f;
        mg_voro2(x * 0.42f, z * 0.42f, &edge, &cid);
        float col_step = floorf((wall * 0.30f + cid * 2.8f)) * 1.65f * mg_smooth(0.02f, 0.10f, edge);
        float y = -19.0f + wall * 0.68f + col_step * 0.32f;
        y += mg_ridge(x * 0.14f, z * 0.14f, 4) * 4.8f + mg_fbm(x * 0.06f, z * 0.06f, 4) * 3.2f;
        float col = 0.09f + 0.07f * mg_noise2(x * 0.25f, z * 0.25f);
        geo_col(col, col * 1.15f, col * 1.45f, (float)MAT_ABYSS_BASALT);
        geo_v(x, y, z, x * 0.1f, z * 0.1f);
      }
    }
    geo_add_grid_tris(0, NX, NZ, 0);
    geo_end_mesh(MESH_ABYSS_CANYON, 1);
  }
  {
    /* Sculpted Deep-Sea Venus' Flower Basket (Euplectella) — curved fluted helical lattice trumpet vases! */
    geo_begin_mesh(MESH_GLASS_SPONGE);
    uint32_t bv = g_geo.ranges[MESH_GLASS_SPONGE].v_off;
    geo_col(0.32f, 0.78f, 0.98f, (float)MAT_GLASS_SPONGE);
    for (int s = 0; s < 3; s++) {
      float phi = s * 2.094f;
      const int NY = 36, NA = 24;
      uint32_t st = g_geo.nv - bv;
      float H = 1.65f + 0.42f * (s == 0);
      for (int iy = 0; iy <= NY; iy++) {
        float t = (float)iy / (float)NY;
        float bx = cosf(phi) * (0.14f + 0.55f * t * t), bz = sinf(phi) * (0.14f + 0.55f * t * t);
        float by = t * H;
        float rad = (0.09f + 0.26f * powf(t, 0.72f) + 0.14f * powf(t, 5.0f)) * (iy == NY ? 0.65f : 1.0f);
        for (int ia = 0; ia < NA; ia++) {
          float ang = (float)ia * MG_TAU / (float)NA;
          float spiral = 0.16f * sinf(ang * 8.0f + t * 18.0f) + 0.16f * sinf(ang * 8.0f - t * 18.0f);
          float r = rad * (1.0f + spiral * mg_smooth(0.1f, 0.4f, t));
          geo_v(bx + cosf(ang) * r, by, bz + sinf(ang) * r, ang, t);
        }
      }
      geo_add_lathe_tris(st, NY, NA, 0);
    }
    geo_end_mesh(MESH_GLASS_SPONGE, 1);
  }

  /* ==== 12-15. MAGMA VALLEY (360x360) & 5-SPIRE PAGODA-FLANGED BLACK-SMOKER CATHEDRALS ==== */
  {
    geo_begin_mesh(MESH_MAGMA_VALLEY);
    const int N = 360;
    geo_reserve_v((uint32_t)((N + 1) * (N + 1)));
    geo_col(0.08f, 0.08f, 0.09f, (float)MAT_MAGMA_CRUST);
    for (int iz = 0; iz <= N; iz++) {
      float z = -45.0f + ((float)iz / (float)N) * 140.0f;
      for (int ix = 0; ix <= N; ix++) {
        float x = -65.0f + ((float)ix / (float)N) * 130.0f;
        geo_v(x, magma_height(x, z), z, x * 0.12f, z * 0.12f);
      }
    }
    geo_add_grid_tris(0, N, N, 0);
    geo_end_mesh(MESH_MAGMA_VALLEY, 1);
  }
  for (int k = 0; k < 3; k++) {
    int id = MESH_CHIMNEY0 + k;
    geo_begin_mesh(id);
    uint32_t bv = g_geo.ranges[id].v_off;
    /* Baroque 5-spire fused hydrothermal mineral cathedral (3 primary venting spires + 2 sculptural side turrets!) */
    float H0 = 13.0f + k * 3.8f;
    add_chimney_spire(bv,  0.0f,  0.0f, H0,          2.25f, k * 10 + 1, chimney_mouths[k][0]);
    add_chimney_spire(bv,  1.7f,  0.9f, H0 * 0.68f,  1.50f, k * 10 + 2, chimney_mouths[k][1]);
    add_chimney_spire(bv, -1.5f, -1.1f, H0 * 0.54f,  1.35f, k * 10 + 3, chimney_mouths[k][2]);
    add_chimney_spire(bv, -1.9f,  1.4f, H0 * 0.38f,  1.15f, k * 10 + 4, 0);
    add_chimney_spire(bv,  1.1f, -1.8f, H0 * 0.32f,  1.05f, k * 10 + 5, 0);
    geo_end_mesh(id, 1);
  }

  /* ==== 16-18. ACT V BRINE CRATER (280x280), STALACTITE-DRAPED CENOTE ARCH & TRAVERTINE HOODOOS ==== */
  {
    geo_begin_mesh(MESH_BRINE_BASIN);
    const int N = 280;
    geo_reserve_v((uint32_t)((N + 1) * (N + 1)));
    for (int iz = 0; iz <= N; iz++) {
      float z = -55.0f + ((float)iz / (float)N) * 110.0f;
      for (int ix = 0; ix <= N; ix++) {
        float x = -55.0f + ((float)ix / (float)N) * 110.0f;
        float y = brine_height(x, z);
        float shore = expf(-fabsf(y) * 1.1f);
        geo_col(0.32f + 0.42f * shore, 0.38f + 0.40f * shore, 0.40f + 0.36f * shore, (float)MAT_BRINE_CARBONATE);
        geo_v(x, y, z, x * 0.15f, z * 0.15f);
      }
    }
    geo_add_grid_tris(0, N, N, 0);
    geo_end_mesh(MESH_BRINE_BASIN, 1);
  }
  {
    geo_begin_mesh(MESH_KARST_ARCH);
    uint32_t bv = g_geo.ranges[MESH_KARST_ARCH].v_off;
    const int n_pts = 136, n_seg = 44;
    float pts[136 * 3], rads[136];
    for (int i = 0; i < n_pts; i++) {
      float t = (float)i / (float)(n_pts - 1), a = t * MG_PI;
      pts[3 * i]     = -24.0f * cosf(a);
      pts[3 * i + 1] = -5.5f + 20.0f * sinf(a) + 0.45f * sinf(t * 9.0f);
      pts[3 * i + 2] = 3.0f * sinf(a * 2.0f);
      rads[i] = 1.60f + 2.65f * powf(fabsf(t - 0.5f) * 2.0f, 1.8f) + 0.38f * sinf(t * 17.0f);
    }
    add_tube_ex(bv, pts, rads, n_pts, n_seg, 0.45f, 0.52f, 0.56f, (float)MAT_BRINE_CARBONATE, 0.34f, 2);
    geo_end_mesh(MESH_KARST_ARCH, 1);
  }
  {
    geo_begin_mesh(MESH_KARST_PILLAR);
    add_travertine_hoodoo(g_geo.ranges[MESH_KARST_PILLAR].v_off, 0);
    geo_end_mesh(MESH_KARST_PILLAR, 1);
  }

  /* ==== 19-22. SUB-ICE CATHEDRAL (384x384 Curve+Lead-Width-Aligned Vault — ZERO staircase edge!) ==== */
  {
    geo_begin_mesh(MESH_ICE_CEILING);
    const int N = 384;
    geo_reserve_v((uint32_t)((N + 1) * (N + 1)));
    for (int iz = 0; iz <= N; iz++) {
      float z = -45.0f + ((float)iz / (float)N) * 165.0f;
      float cx = 4.5f * sinf(z * 0.048f) - 1.5f * cosf(z * 0.09f);
      float lw = ice_lead_halfw(z);
      for (int ix = 0; ix <= N; ix++) {
        float u = ((float)ix / (float)N) * 2.0f - 1.0f;
        float sgn = u < 0.0f ? -1.0f : 1.0f;
        float au = fabsf(u);
        float lx = sgn * (au < 0.08f ? (au / 0.08f) * lw : (lw + ((au - 0.08f) / 0.92f) * 68.0f));
        float x = cx + lx;
        float y = ice_ceiling_height(x, z);
        float depth = mg_clamp(-y / 18.0f, 0.0f, 1.0f);
        geo_col(0.26f + 0.50f * (1.0f - depth), 0.70f + 0.24f * (1.0f - depth), 0.98f, (float)MAT_GLACIAL_ICE);
        geo_v(x, y, z, x * 0.1f, z * 0.1f);
      }
    }
    for (int iz = 0; iz < N; iz++)
      for (int ix = 0; ix < N; ix++) {
        float u = (((float)ix + 0.5f) / (float)N) * 2.0f - 1.0f;
        if (fabsf(u) < 0.08f) continue;
        uint32_t a = (uint32_t)(iz * (N + 1) + ix), b = a + 1, c = a + (uint32_t)(N + 1), d = c + 1;
        geo_add_tri(a, b, c); geo_add_tri(b, d, c);
      }
    geo_end_mesh(MESH_ICE_CEILING, 1);
  }
  /* Baroque 4-Icicle Fused Glacial Crystal Chandeliers (deeply rooted inside thick ice vault!) */
  for (int k = 0; k < 2; k++) {
    int id = MESH_ICE_STALACTITE0 + k;
    geo_begin_mesh(id);
    uint32_t bv = g_geo.ranges[id].v_off;
    float H = k == 0 ? 15.8f : 11.4f;
    add_ice_icicle(bv,  0.0f,  0.0f, 3.6f, H + 1.0f,  1.15f - 0.16f * k, k * 10 + 1);
    add_ice_icicle(bv,  0.90f, 0.50f, 3.4f, H * 0.74f, 0.70f,             k * 10 + 2);
    add_ice_icicle(bv, -0.82f, 0.62f, 3.4f, H * 0.60f, 0.60f,             k * 10 + 3);
    add_ice_icicle(bv,  0.14f,-0.88f, 3.3f, H * 0.48f, 0.52f,             k * 10 + 4);
    geo_end_mesh(id, 1);
  }
  {
    /* Monumental Volumetric 3D Undercut Cleaved Arctic Iceberg #1 (Tabular Cathedral Glacier!) */
    geo_begin_mesh(MESH_ICEBERG);
    add_volumetric_iceberg(g_geo.ranges[MESH_ICEBERG].v_off, 0);
    geo_end_mesh(MESH_ICEBERG, 1);
  }

  /* ==== 23-25. ANATOMICAL DYNAMIC PROTOTYPES (Finned 3D Sardine, Cephalic-Horned Manta Ray, Beveled Crystal) ==== */
  {
    geo_begin_mesh(MESH_DYN_FISH);
    uint32_t bv = g_geo.ranges[MESH_DYN_FISH].v_off;
    const int n_len = 20, n_seg = 18;
    /* Sleek hydrodynamic Pacific Sardine profile with deeply forked crescent caudal tail & dorsal fin! */
    for (int i = 0; i < n_len; i++) {
      float u = (float)i / (float)(n_len - 1); /* 0 = nose (+0.23) -> 1 = fork tip (-0.27) */
      float zz = 0.23f - u * 0.50f;
      float body = sinf(powf(mg_clamp(u / 0.76f, 0.0f, 1.0f), 0.68f) * MG_PI);
      float tail = mg_smooth(0.72f, 1.0f, u);
      float rx = fmaxf(0.024f * body + 0.002f * (1.0f - tail), 0.0012f);
      float ry = fmaxf(0.044f * body + 0.056f * tail * tail, 0.003f);
      for (int s = 0; s < n_seg; s++) {
        float ang = (float)s * MG_TAU / (float)n_seg, ca = cosf(ang), sa = sinf(ang);
        /* Deep crescent fork cutout right in the middle of the tail! */
        float fork = (u > 0.80f) ? (0.048f * mg_smooth(0.80f, 1.0f, u) * expf(-sa * sa * 7.0f)) : 0.0f;
        /* Swept dorsal fin crest around u=0.34..0.54 on top (sa > 0.88) */
        float d_fin = expf(-powf((u - 0.42f) / 0.09f, 2.0f)) * powf(mg_clamp(sa, 0.0f, 1.0f), 8.0f) * 0.026f;
        float belly = sa < 0.0f ? 1.0f : 0.52f;
        geo_col(0.82f * belly, 0.90f * belly, 0.98f, (float)MAT_FISH_SILVER);
        geo_v(ca * rx, sa * ry + d_fin, zz + fork, u, (float)s / (float)n_seg);
      }
    }
    geo_add_lathe_tris(0, n_len - 1, n_seg, 1);
    geo_col(0.78f, 0.88f, 0.96f, (float)MAT_FISH_SILVER);
    for (int side = -1; side <= 1; side += 2) {
      uint32_t st = g_geo.nv - bv;
      geo_v(side * 0.018f, -0.014f,  0.09f, 0.3f, 0.5f);
      geo_v(side * 0.016f, -0.018f,  0.03f, 0.4f, 0.5f);
      geo_v(side * 0.068f, -0.028f, -0.01f, 0.5f, 0.5f);
      geo_add_tri(st, st + 1, st + 2);
    }
    geo_end_mesh(MESH_DYN_FISH, 1);
  }
  {
    /* High-Res Giant Oceanic Manta Ray (44x32) with Iconic Twin Forward Cephalic Feeding Horns! */
    geo_begin_mesh(MESH_DYN_MANTA);
    uint32_t bv = g_geo.ranges[MESH_DYN_MANTA].v_off;
    const int NX = 44, NZ = 32;
    for (int pass = 0; pass < 2; pass++) {
      float sgn = (pass == 0) ? 1.0f : -1.0f;
      geo_col(pass == 0 ? 0.08f : 0.85f, pass == 0 ? 0.12f : 0.88f, pass == 0 ? 0.17f : 0.90f, (float)MAT_MANTA);
      for (int iz = 0; iz <= NZ; iz++) {
        float vz = (float)iz / (float)NZ;
        for (int ix = 0; ix <= NX; ix++) {
          float vx = (float)ix / (float)NX * 2.0f - 1.0f, ax = fabsf(vx);
          float lead_z = 1.25f - 1.65f * ax + 0.32f * sinf(ax * MG_PI);
          float trail_z = -1.35f + 0.85f * powf(ax, 1.38f) - 0.14f * sinf(ax * MG_PI * 2.0f);
          float z = lead_z + (trail_z - lead_z) * vz, x = vx * 2.75f;
          float cp = sinf(vz * MG_PI);
          float thick = ((pass == 0 ? 0.30f : 0.21f) * expf(-ax * ax * 8.5f) + 0.045f * (1.0f - ax)) * cp;
          float arch = 0.24f * sinf(ax * MG_PI) - 0.16f * ax * ax + 0.05f * sinf(ax * 6.0f) * vz;
          geo_v(x, arch + sgn * thick, z, vx * 0.5f + 0.5f, vz);
        }
      }
    }
    uint32_t bot_off = (uint32_t)((NX + 1) * (NZ + 1));
    geo_add_grid_tris(0, NX, NZ, 1);
    geo_add_grid_tris(bot_off, NX, NZ, 0);
    for (int side = -1; side <= 1; side += 2) {
      float hpts[7 * 3], hrads[7];
      for (int i = 0; i < 7; i++) {
        float u = (float)i / 6.0f;
        hpts[3 * i]     = side * (0.44f - 0.10f * u * u);
        hpts[3 * i + 1] = -0.02f - 0.06f * sinf(u * MG_PI);
        hpts[3 * i + 2] = 1.05f + u * 0.68f;
        hrads[i] = 0.095f * (1.0f - 0.72f * u) * (i == 6 ? 0.25f : 1.0f);
      }
      add_tube_ex(bv, hpts, hrads, 7, 10, 0.12f, 0.16f, 0.22f, (float)MAT_MANTA, 0.0f, 0);
    }
    float tpts[10 * 3], trads[10];
    for (int i = 0; i < 10; i++) {
      float u = (float)i / 9.0f;
      tpts[3 * i] = 0.0f; tpts[3 * i + 1] = -0.04f - 0.22f * u * u; tpts[3 * i + 2] = -1.25f - u * 2.65f;
      trads[i] = 0.048f * (1.0f - 0.88f * u);
    }
    add_tube_ex(bv, tpts, trads, 10, 7, 0.10f, 0.14f, 0.18f, (float)MAT_MANTA, 0.0f, 0);
    geo_end_mesh(MESH_DYN_MANTA, 1);
  }
  {
    /* Beveled Hexagonal Ice/Mineral Crystal Prism */
    geo_begin_mesh(MESH_DYN_CRYSTAL);
    geo_col(0.78f, 0.95f, 1.0f, (float)MAT_ICE_CRYSTAL);
    geo_v(0,  0.060f, 0, 0.5f, 1);
    geo_v(0, -0.060f, 0, 0.5f, 0);
    for (int r = 0; r < 2; r++) {
      float yy = r == 0 ? 0.025f : -0.025f;
      for (int i = 0; i < 6; i++) {
        float a = i * (MG_PI / 3.0f);
        geo_v(cosf(a) * 0.024f, yy, sinf(a) * 0.024f, (float)i / 6.0f, r == 0 ? 0.7f : 0.3f);
      }
    }
    for (int i = 0; i < 6; i++) {
      uint32_t i2 = (uint32_t)((i + 1) % 6);
      uint32_t t0 = 2u + (uint32_t)i, t1 = 2u + i2, b0 = 8u + (uint32_t)i, b1 = 8u + i2;
      geo_add_tri(0, t1, t0); geo_add_tri(1, b0, b1);
      geo_add_tri(t0, t1, b1); geo_add_tri(t0, b1, b0);
    }
    geo_end_mesh(MESH_DYN_CRYSTAL, 1);
  }

  /* ==== 26-27. SECOND SCULPTURAL VARIANTS (Travertine Hoodoo #2 & Tilted Spire Volumetric Iceberg #2) ==== */
  {
    geo_begin_mesh(MESH_KARST_PILLAR2);
    add_travertine_hoodoo(g_geo.ranges[MESH_KARST_PILLAR2].v_off, 1);
    geo_end_mesh(MESH_KARST_PILLAR2, 1);
  }
  {
    geo_begin_mesh(MESH_ICEBERG2);
    add_volumetric_iceberg(g_geo.ranges[MESH_ICEBERG2].v_off, 1);
    geo_end_mesh(MESH_ICEBERG2, 1);
  }

  /* ============================================================================
   * STATIC WORLD INSTANCES ACROSS ALL 5 ZONES (7 ACTS)
   * ============================================================================ */
  geo_add_inst(MESH_REEF_TERRAIN, 0, 0, WZ_REEF, 0, 0, 0, 1, 1, 1, 0);
  geo_add_inst(MESH_SEA_ARCH, 3.0f, 0.0f, WZ_REEF + 14.0f, 0, 0.14f, 0, 1.05f, 1.05f, 1.15f, 1);
  geo_add_inst(MESH_SEA_ARCH, -2.5f, 0.4f, WZ_REEF + 44.0f, 0, -0.22f, 0, 1.40f, 1.25f, 1.35f, 2);

  for (int i = 0; i < 620; i++) {
    float z = -22.0f + mg_rnd() * 82.0f;
    float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
    float side = mg_rnd() > 0.5f ? 1.0f : -1.0f;
    float dist = 3.2f + powf(mg_rnd(), 0.78f) * 26.0f;
    float x = cx + side * dist, y = reef_height(x, z) - 0.15f;
    if (y > -2.5f) continue;
    uint32_t bid = (uint32_t)(MESH_CORAL_STAG0 + (i % 4));
    float sc = (bid == MESH_CORAL_TABLE ? 0.95f : 0.72f) + mg_rnd() * 1.20f;
    geo_add_inst(bid, x, y, WZ_REEF + z,
                 (mg_rnd() - 0.5f) * 0.22f, mg_rnd() * 6.283f, (mg_rnd() - 0.5f) * 0.22f,
                 sc, sc * (0.85f + 0.35f * mg_rnd()), sc, (uint32_t)(i * 17 + 3));
  }
  for (int i = 0; i < 200; i++) {
    float z = 19.0f + mg_rnd() * 56.0f;
    float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
    float side = (i & 1) ? 1.0f : -1.0f;
    float dist = 4.6f + powf(mg_rnd(), 0.85f) * 24.0f;
    float x = cx + side * dist, y = reef_height(x, z) - 0.6f;
    if (y < -28.0f) continue;
    uint32_t bid = (uint32_t)(MESH_KELP0 + (i % 3));
    float sc = 0.75f + mg_rnd() * 0.55f;
    geo_add_inst(bid, x, y, WZ_REEF + z,
                 (mg_rnd() - 0.5f) * 0.10f, mg_rnd() * 6.283f, (mg_rnd() - 0.5f) * 0.10f,
                 sc, sc * (0.90f + 0.32f * mg_rnd()), sc, (uint32_t)(i * 31 + 7));
  }

  /* ZONE 1: ABYSSAL TWILIGHT CANYON */
  geo_add_inst(MESH_ABYSS_CANYON, 0, 0, WZ_ABYSS, 0, 0, 0, 1, 1, 1, 100);
  for (int i = 0; i < 72; i++) {
    float z = -5.0f + mg_rnd() * 95.0f;
    float cx = 5.0f * sinf(z * 0.055f), side = (i & 1) ? 1.0f : -1.0f;
    float x = cx + side * (9.0f + mg_rnd() * 14.0f);
    float wall = mg_smooth(7.5f, 22.0f, fabsf(x - cx)) * 44.0f;
    float y = -18.0f + wall * 0.72f + mg_fbm(x * 0.06f, z * 0.06f, 3) * 2.5f;
    float sc = 0.65f + mg_rnd() * 1.05f;
    geo_add_inst(MESH_GLASS_SPONGE, x, y, WZ_ABYSS + z,
                 (mg_rnd() - 0.5f) * 0.4f, mg_rnd() * 6.283f, -side * 0.55f, sc, sc, sc, (uint32_t)(i * 23));
  }

  /* ZONE 2: HYDROTHERMAL VENT FIELD */
  geo_add_inst(MESH_MAGMA_VALLEY, 0, 0, WZ_MAGMA, 0, 0, 0, 1, 1, 1, 200);
  static const float hero_vents[8][3] = {
    { -7.8f,  12.0f, 1.15f }, {  8.6f,  20.0f, 1.30f }, { -8.2f,  28.0f, 1.38f }, {  8.4f,  36.0f, 1.18f },
    { -8.6f,  44.0f, 1.44f }, {  8.0f,  52.0f, 1.25f }, { -7.8f,  60.0f, 1.35f }, {  9.0f,  68.0f, 1.22f }
  };
  for (int i = 0; i < 8; i++) {
    float vz = hero_vents[i][1], sc = hero_vents[i][2];
    float vx = 4.2f * sinf(vz * 0.068f) + hero_vents[i][0];
    float vy = magma_height(vx, vz) - 1.8f;
    int proto = i % 3;
    geo_add_inst((uint32_t)(MESH_CHIMNEY0 + proto), vx, vy, WZ_MAGMA + vz, 0, (float)i * 1.3f, 0, sc, sc, sc, (uint32_t)(300 + i));
    /* Record exact transformed 3D world-space orifice mouths for the 3 primary spires of this cluster! */
    const StaticInst *inst = &g_geo.insts[g_geo.ninst - 1];
    for (int s = 0; s < 3; s++) {
      float lx = chimney_mouths[proto][s][0], ly = chimney_mouths[proto][s][1], lz = chimney_mouths[proto][s][2];
      float lr = chimney_mouths[proto][s][3];
      g_vent_mouths[g_n_vents][0] = inst->m[0] * lx + inst->m[1] * ly + inst->m[2]  * lz + inst->m[3];
      g_vent_mouths[g_n_vents][1] = inst->m[4] * lx + inst->m[5] * ly + inst->m[6]  * lz + inst->m[7];
      g_vent_mouths[g_n_vents][2] = inst->m[8] * lx + inst->m[9] * ly + inst->m[10] * lz + inst->m[11];
      g_vent_mouths[g_n_vents][3] = lr * sc;
      g_n_vents++;
    }
  }
  for (int i = 0; i < 34; i++) {
    float z = -10.0f + mg_rnd() * 96.0f, cx = 4.2f * sinf(z * 0.068f), side = (i & 1) ? 1.0f : -1.0f;
    float x = cx + side * (12.5f + mg_rnd() * 22.0f), y = magma_height(x, z) - 2.0f;
    float sc = 0.70f + mg_rnd() * 1.15f;
    geo_add_inst((uint32_t)(MESH_CHIMNEY0 + (i % 3)), x, y, WZ_MAGMA + z,
                 (mg_rnd() - 0.5f) * 0.12f, mg_rnd() * 6.283f, (mg_rnd() - 0.5f) * 0.12f,
                 sc, sc * (0.88f + 0.42f * mg_rnd()), sc, (uint32_t)(350 + i));
  }

  /* ZONE 3: HALOCLINE BRINE MIRROR POOL (Asymmetric sculpted travertine hoodoos strictly along mirror rim!) */
  geo_add_inst(MESH_BRINE_BASIN, 0, 0, WZ_BRINE, 0, 0, 0, 1, 1, 1, 400);
  geo_add_inst(MESH_KARST_ARCH,  0.0f, 1.5f, WZ_BRINE + 9.0f,  0,  0.32f, 0, 1.25f, 1.15f, 1.25f, 401);
  geo_add_inst(MESH_KARST_ARCH, -2.0f, 2.0f, WZ_BRINE - 12.0f, 0, -0.52f, 0, 1.40f, 1.25f, 1.35f, 402);
  geo_add_inst(MESH_KARST_ARCH,  4.0f, 1.0f, WZ_BRINE + 20.0f, 0,  1.15f, 0, 1.15f, 1.05f, 1.15f, 403);
  for (int i = 0; i < 22; i++) {
    float ang = (float)i * MG_TAU / 22.0f + mg_rnd() * 0.16f;
    float rim_r = 24.0f + 4.0f * sinf(ang * 3.0f + 0.6f) + 2.2f * cosf(ang * 5.0f);
    float r = rim_r - 3.6f + mg_rnd() * 2.6f;
    float x = cosf(ang) * r, z = sinf(ang) * r;
    float sc = 0.55f + mg_rnd() * 0.72f;
    uint32_t pid = (i & 1) ? MESH_KARST_PILLAR2 : MESH_KARST_PILLAR;
    geo_add_inst(pid, x, 0.0f, WZ_BRINE + z,
                 (mg_rnd() - 0.5f) * 0.09f, mg_rnd() * 6.283f, (mg_rnd() - 0.5f) * 0.09f,
                 sc, sc * (0.72f + 0.48f * mg_rnd()), sc, (uint32_t)(420 + i));
  }

  /* ZONE 4: POLAR SUB-ICE CATHEDRAL & VOLUMETRIC 3D CLEAVED ARCTIC ICEBERGS */
  geo_add_inst(MESH_ICE_CEILING, 0, 0, WZ_ICE, 0, 0, 0, 1, 1, 1, 500);
  for (int i = 0; i < 110; i++) {
    float z = -18.0f + mg_rnd() * 114.0f;
    float cx = 4.5f * sinf(z * 0.048f) - 1.5f * cosf(z * 0.09f);
    float lw = ice_lead_halfw(z);
    float side = (i & 1) ? 1.0f : -1.0f;
    /* Keep chandelier roots strictly >= 2.8m outside open lead edge so all 4 icicles root inside solid ice! */
    float dist = lw + 2.8f + powf(mg_rnd(), 0.78f) * 23.0f;
    float x = cx + side * dist, y = ice_ceiling_height(x, z);
    if (y > -3.8f) continue;
    float sc = 0.68f + mg_rnd() * 1.25f;
    geo_add_inst((uint32_t)(MESH_ICE_STALACTITE0 + (i & 1)), x, y, WZ_ICE + z,
                 (mg_rnd() - 0.5f) * 0.09f, mg_rnd() * 6.283f, (mg_rnd() - 0.5f) * 0.09f,
                 sc, sc * (0.90f + 0.45f * mg_rnd()), sc, (uint32_t)(520 + i));
  }
  /* Monumental 3D Undercut Tabular & Cleaved Cathedral Arctic Icebergs flanking the open golden-hour fjord! */
  static const float bergs[10][5] = {
    { -48.0f, -0.4f, 134.0f, 1.25f,  0.4f },
    {  46.0f, -0.4f, 128.0f, 1.18f, -1.1f },
    { -84.0f, -0.4f, 162.0f, 1.85f,  2.1f },
    {  78.0f, -0.4f, 158.0f, 1.78f,  0.9f },
    { -36.0f, -0.4f, 192.0f, 1.48f, -2.2f },
    {  38.0f, -0.4f, 198.0f, 1.55f,  1.6f },
    { -98.0f, -0.4f, 114.0f, 1.42f,  0.2f },
    {  96.0f, -0.4f, 118.0f, 1.45f, -0.8f },
    { -64.0f, -0.4f, 224.0f, 2.15f,  2.8f },
    {  68.0f, -0.4f, 230.0f, 2.05f, -1.7f }
  };
  for (int i = 0; i < 10; i++) {
    uint32_t bid = (i & 1) ? MESH_ICEBERG2 : MESH_ICEBERG;
    geo_add_inst(bid, bergs[i][0], bergs[i][1], WZ_ICE + bergs[i][2],
                 0, bergs[i][4], 0, bergs[i][3], bergs[i][3] * 0.88f, bergs[i][3], (uint32_t)(650 + i));
  }
}
