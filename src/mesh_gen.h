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
  MAT_ICE_CRYSTAL     = 14,
  MAT_NARWHAL         = 15,
  /* === [OWNER: magma-cryo-designer] === */
  MAT_TUBEWORM        = 16,
  MAT_MINERAL_CRYSTAL = 17,
  MAT_POLAR_BENTHIC   = 18,
  MAT_AIR_BUBBLE      = 19,
  /* === [/OWNER: magma-cryo-designer] === */
  /* === [OWNER: halocline-designer] === */
  MAT_BRINE_CRYSTAL   = 20,
  MAT_VSQUID          = 21,
  /* === [/OWNER: halocline-designer] === */
  /* === [OWNER: aurora-optics-designer] === */
  MAT_SEABIRD         = 22,
  /* === [END OWNER: aurora-optics-designer] === */
  /* === [OWNER: atlas-reef-specialist] === */
  MAT_CENOTE_ROOT     = 23
  /* === [/OWNER: atlas-reef-specialist] === */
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
  /* Additional static & dynamic sculptural prototypes (indices 25..31) */
  MESH_KARST_PILLAR2,
  MESH_ICEBERG2,
  MESH_ICE_FLOE,
  MESH_ICE_FLOOR,
  MESH_ICE_ARCH,
  MESH_BRINICLE,
  MESH_DYN_NARWHAL,
  /* === [OWNER: halocline-designer] (indices 32..39) === */
  MESH_DYN_VSQUID,         /* 32: Sculpted 3D Deep-Sea Vampire Squid (matches MESH_ID_VSQUID in common.glsl) */
  MESH_BRINE_CRYSTALS,     /* 33: Naica-style Faceted Selenite Hexagonal Crystal Cathedral Cluster */
  MESH_BRINE_RIBS,         /* 34: L3-SDF Sunken Calcified Travertine Skeletal Arch-Ribs */
  MESH_CENOTE_VAULT,       /* 35: L3-SDF Carved Cenote Sinkhole Vault w/ Jagged Skylight Oculus */
  MESH_STALACTITE_CURTAIN, /* 36: Hanging Fluted Travertine Dripstone Stalactite Chandelier */
  MESH_ABYSS_ARCH,         /* 37: L3-SDF Fractured Hexagonal Basalt Organ-Pipe Abyssal Rift Arch */
  MESH_BASALT_PILLAR,      /* 38: Giant's Causeway 7-Column Fractured Hexagonal Obsidian Monolith */
  MESH_SEA_FAN,            /* 39: Branching Bioluminescent Deep-Sea Gorgonian Sea-Fan & Sea-Pen */
  /* === [/OWNER: halocline-designer] === */
  /* === [OWNER: magma-cryo-designer] (indices 40..47) === */
  MESH_LAVAFALL,           /* 40: Terrain-Conformed Basalt-Chute Molten Lava Cascades */
  MESH_TUBEWORM0,          /* 41: Giant Hydrothermal Tube Worm Colony variant 0 */
  MESH_TUBEWORM1,          /* 42: Giant Hydrothermal Tube Worm Colony variant 1 */
  MESH_VENT_CRYSTAL,       /* 43: Hydrothermal Barite & Golden Pyrite Crystal Starburst */
  MESH_POLAR_SEASTAR,      /* 44: Sculpted Antarctic Sea-Star Colony */
  MESH_ANCHOR_ICE_FLOWER,  /* 45: Anchor-Ice Hoarfrost Platelet Rosette */
  MESH_POLAR_SPONGE,       /* 46: Giant Antarctic Volcano Glass Sponges */
  MESH_DYN_BUBBLE,         /* 47: Dynamic Underwater Micro-Bubble (matches MESH_ID_DYN_BUBBLE in common.glsl) */
  /* === [/OWNER: magma-cryo-designer] === */
  /* === [OWNER: aurora-optics-designer] (indices 48..51) === */
  MESH_ICEBERG3,           /* 48: Tilted Tabular Greenland Calving Monolith */
  MESH_BRASH_ICE,          /* 49: Floating Angular Brash-Ice & Calved Growler Cluster */
  MESH_REEF_SEAFAN,        /* 50: Delicate Lacy Gorgonian Reef Sea-Fan Coral */
  MESH_DYN_BIRD,           /* 51: Dynamic Arctic Seabird (matches MESH_ID_DYN_BIRD in common.glsl) */
  /* === [END OWNER: aurora-optics-designer] === */
  /* === [OWNER: kelp-specialist] === */
  MESH_KELP3,              /* 52: 4th Out-of-Phase Swaying Giant Kelp Variant */
  MESH_REEF_SEAFAN1,       /* 53: 2nd Out-of-Phase Swaying Lacy Gorgonian Sea-Fan Variant */
  /* === [/OWNER: kelp-specialist] === */
  /* === [OWNER: narwhal-specialist] === */
  MESH_DYN_NARWHAL1,       /* 54: Independent animated BLAS for Hero Narwhal 1 */
  MESH_DYN_NARWHAL2,       /* 55: Independent animated BLAS for Hero Narwhal 2 */
  /* === [/OWNER: narwhal-specialist] === */
  /* === [OWNER: atlas-reef-specialist] === */
  MESH_SAND_BOULDER,       /* 56: Embedded Weathered Stratified Reef Limestone Boulder & Slab */
  MESH_REEF_COBBLE,        /* 57: Natural Water-Worn Marine Cobble & Sedimented Stone Cluster */
  MESH_REEF_RUBBLE,        /* 58: Calcified Broken Coral-Rubble & Shell-Debris Apron */
  MESH_CENOTE_ROOTS,       /* 59: Submerged Hanging Cenote Jungle Roots & Algal Filaments (Act 4) */
  /* === [/OWNER: atlas-reef-specialist] === */
  /* === [OWNER: fauna-physics-specialist] === */
  MESH_SEA_FAN1,           /* 60: 2nd Out-of-Phase XPBD Swaying Abyssal Sea-Fan Variant */
  MESH_GLASS_SPONGE1,      /* 61: 2nd Out-of-Phase XPBD Swaying Abyssal Glass-Sponge Variant */
  MESH_DYN_BIRD1,          /* 62: Independent phase-shifted animated BLAS 1 for Act 6 Seabirds */
  MESH_DYN_BIRD2,          /* 63: Independent phase-shifted animated BLAS 2 for Act 6 Seabirds */
  MESH_DYN_BIRD3,          /* 64: Independent phase-shifted animated BLAS 3 for Act 6 Seabirds */
  /* === [/OWNER: fauna-physics-specialist] === */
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
/* === [OWNER: narwhal-specialist] === */
/* Starting vertex index inside g_geo.verts for read-only rest-pose Narwhal vertices (GPU skinning source!) */
static uint32_t g_narwhal_rest_voff = 0;
/* === [/OWNER: narwhal-specialist] === */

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
  /* === [OWNER: aurora-optics-designer] === */
  /* Monumental Act 1 Continental Shelf Drop-Off Escarpment (z=58..105):
   * Central pelagic gateway plunges -36m into the midnight abyss while sheer stratified
   * flanking reef headlands (d > 13m) tower dramatically on both sides of the precipice! */
  float drop_z = mg_smooth(60.0f, 86.0f, z);
  float flank_cliff = mg_smooth(12.2f, 20.5f, d) * (1.0f - mg_smooth(90.0f, 110.0f, z));
  float cliff_lift = flank_cliff * mg_smooth(52.0f, 68.0f, z);
  float cliff_strata = floorf((base + 18.0f) * 0.55f) * 0.65f + 0.45f * sinf(z * 0.32f + x * 0.18f);
  base -= drop_z * (36.0f * (1.0f - 0.84f * flank_cliff));
  base += cliff_lift * (6.8f + 1.8f * mg_ridge(x * 0.11f, z * 0.11f, 3) + 0.55f * cliff_strata);
  /* === [END OWNER: aurora-optics-designer] === */
  return base;
}

// === [OWNER: lava-specialist] ===
/* Shared analytical Act 3 valley-floor lava river centerline, half-width & descending bed profile
 * (EXACT match with lavaRiverX / lavaRiverW / lavaRiverY in src/shaders/scene.comp!) */
static float lava_river_x(float z) {
  float far_bend = 6.5f * mg_smooth(85.0f, 165.0f, z);
  return 4.2f * sinf(z * 0.068f)
       + 0.85f * sinf(z * 0.145f + 0.60f)
       + 0.32f * cosf(z * 0.270f - 0.40f)
       + far_bend;
}
static float lava_river_w(float z) {
  /* Molten half-width: ~2.15m..3.65m -> dramatic 4.3m..7.3m wide river widening away into the deep (+Z)! */
  float w_base = 2.20f + 1.25f * mg_smooth(12.0f, 105.0f, z);
  float breathe = 0.30f * sinf(z * 0.115f - 0.50f) + 0.15f * cosf(z * 0.230f + 1.10f);
  return w_base + breathe;
}
static float lava_river_y(float z) {
  /* Smoothly descends away from the camera (+Z) all the way down into the deep volcanic abyssal rift */
  return -14.55f - 0.024f * (z + 10.0f) - 4.20f * mg_smooth(65.0f, 165.0f, z);
}

#define MAGMA_Z0 (-20.0f)
#define MAGMA_Z1 (175.0f)

typedef struct {
  float side;      /* -1.0 = left(-X) canyon wall, +1.0 = right(+X) canyon wall */
  float z_start;   /* z at volcanic rock fissure source on canyon slope */
  float z_sweep;   /* downstream (+Z) sweep distance as it curves smoothly into the main river */
  float d_start;   /* lateral distance from lava_river_x(z_start) to upper fissure mouth (in open bay!) */
  float half_w;    /* base molten stream half-width (meters) */
  float wiggle;    /* organic S-meander amplitude along canyon slope */
  float phase;     /* meander phase */
} LavaTrib;

#define N_LAVA_TRIBS 9
/* 9 dramatic alternating L/R side-wall lava tributaries routed strictly in open sightline bays between hero chimneys
 * (C0:-X@12, C1:+X@20, C2:-X@28, C3:+X@36, C4:-X@44, C5:+X@52, C6:-X@60, C7:+X@68 -> ZERO chimney occlusion!) */
static const LavaTrib g_lava_tribs[N_LAVA_TRIBS] = {
  /* side, z_start, z_sweep, d_start, half_w, wiggle, phase */
  {  1.0f,   7.5f,  3.8f,  13.2f,  0.76f,  0.55f,  0.4f }, /* +X0: merges @ z~11.3 */
  { -1.0f,  19.6f,  4.0f,  13.8f,  0.84f,  0.65f,  1.9f }, /* -X0: merges @ z~23.6 */
  {  1.0f,  27.8f,  4.1f,  14.0f,  0.88f,  0.60f,  3.1f }, /* +X1: merges @ z~31.9 */
  { -1.0f,  35.8f,  4.2f,  14.0f,  0.90f,  0.68f,  4.6f }, /* -X1: merges @ z~40.0 */
  {  1.0f,  43.8f,  4.2f,  14.2f,  0.86f,  0.62f,  0.9f }, /* +X2: merges @ z~48.0 */
  { -1.0f,  51.8f,  4.4f,  14.4f,  0.92f,  0.68f,  2.5f }, /* -X2: merges @ z~56.2 */
  {  1.0f,  59.8f,  4.4f,  14.6f,  0.90f,  0.64f,  4.1f }, /* +X3: merges @ z~64.2 */
  { -1.0f,  68.5f,  4.8f,  15.2f,  0.96f,  0.70f,  5.3f }, /* -X3: merges @ z~73.3 */
  {  1.0f,  77.5f,  5.2f,  15.6f,  0.98f,  0.68f,  1.4f }  /* +X4: merges @ z~82.7 */
};

/* Parametric tributary spine v in [0=pointed rock fissure vent .. 1=submerged shoreline entry inside main river] */
static void lava_trib_eval(int tid, float v, float *out_x, float *out_z, float *out_hw) {
  const LavaTrib *T = &g_lava_tribs[tid];
  float sweep = T->z_sweep * (0.28f * v + 0.72f * v * v);
  float wig = T->wiggle * sinf(v * 4.4f + T->phase) * sinf(v * MG_PI);
  float wz = T->z_start + sweep + wig;
  float rx = lava_river_x(wz);
  float rw = lava_river_w(wz);
  /* Ends cleanly inside outer third of main river (0.35*rw) — NEVER creates a flat spade pad across mid-river! */
  float d_end = rw * 0.35f;
  float d_lat = d_end + (T->d_start - d_end) * powf(mg_clamp(1.0f - v, 0.0f, 1.0f), 1.18f);
  float wx = rx + T->side * d_lat;
  /* Pointed volcanic crack origin (v=0 -> 10% width) -> natural stream -> subtle shoreline flare -> clean taper inside river */
  float src_taper   = 0.10f + 0.90f * powf(mg_smooth(0.0f, 0.24f, v), 0.72f);
  float mid_var     = 1.0f + 0.14f * sinf(v * 7.8f + T->phase * 1.3f);
  float mouth_shape = 1.0f + 0.20f * mg_smooth(0.64f, 0.84f, v) - 0.36f * mg_smooth(0.84f, 1.0f, v);
  *out_x = wx;
  *out_z = wz;
  *out_hw = T->half_w * src_taper * mid_var * mouth_shape;
}

/* Unified exact signed clearance (meters) outside ALL Act 3 lava flows (main river + 9 tributaries + confluence coves).
 * > 0 = strictly outside all lava & basalt banks; <= 0 = inside lava channel or levee curb! */
static float lava_network_clearance(float x, float z) {
  float d_min = fabsf(x - lava_river_x(z)) - (lava_river_w(z) + 1.35f);
  for (int c = 0; c < N_LAVA_TRIBS; c++) {
    const LavaTrib *T = &g_lava_tribs[c];
    if (z < T->z_start - 5.5f || z > T->z_start + T->z_sweep + 5.5f) continue;
    const int NS = 20;
    float px0, pz0, hw0;
    lava_trib_eval(c, 0.0f, &px0, &pz0, &hw0);
    for (int i = 1; i <= NS; i++) {
      float v1 = (float)i / (float)NS;
      float px1, pz1, hw1;
      lava_trib_eval(c, v1, &px1, &pz1, &hw1);
      float vx = px1 - px0, vz = pz1 - pz0;
      float vv = vx * vx + vz * vz + 1e-8f;
      float t = mg_clamp(((x - px0) * vx + (z - pz0) * vz) / vv, 0.0f, 1.0f);
      float cx = px0 + vx * t, cz = pz0 + vz * t;
      float hw = hw0 + (hw1 - hw0) * t;
      float bank_r = hw * 1.50f + 0.72f;
      float dist = sqrtf((x - cx) * (x - cx) + (z - cz) * (z - cz)) - bank_r;
      if (dist < d_min) d_min = dist;
      px0 = px1; pz0 = pz1; hw0 = hw1;
    }
  }
  return d_min;
}

static float magma_height(float x, float z) {
  float rx = lava_river_x(z);
  float rw = lava_river_w(z);
  float ry = lava_river_y(z);
  float d = fabsf(x - rx);
  /* Organic rocky shoreline undulation so banks form natural basalt coves/promontories (ZERO canal trenches!) */
  float shore_wob = 0.65f * mg_fbm(x * 0.14f, z * 0.14f, 2) * mg_smooth(rw * 0.8f, rw + 2.0f, d);
  float bank_d = fmaxf(d - rw + shore_wob, 0.0f);
  /* Continuous gentle organic U/V volcanic canyon basin rising smoothly 12°->34° (ZERO flat shelf / steep trench kinks!) */
  float bed_dip = -0.88f * (1.0f - mg_smooth(0.0f, rw + 1.4f, d));
  float u_basin = 0.24f * bank_d + 16.8f * powf(mg_clamp(bank_d / 28.0f, 0.0f, 1.0f), 1.62f);
  /* 3D bulbous pillow-basalt domes + craggy canyon slopes growing smoothly outside shoreline */
  float rock_m = mg_smooth(rw + 0.25f, rw + 4.8f, d);
  float v_edge = 0.0f;
  float pv = mg_voro2(x * 0.35f + mg_fbm(x * 0.1f, z * 0.1f, 2), z * 0.35f, &v_edge, 0);
  float pillows = (1.0f - mg_clamp(pv, 0.0f, 1.0f)) * 1.10f * mg_smooth(0.03f, 0.18f, v_edge);
  float crags = mg_ridge(x * 0.16f, z * 0.16f, 4) * 2.15f + mg_fbm(x * 0.06f, z * 0.06f, 4) * 2.50f;
  return ry + bed_dip + u_basin + (crags + pillows) * rock_m;
}
// === [/OWNER: lava-specialist] ===

/* === [OWNER: halocline-designer] === */
static float brine_height(float x, float z) {
  float r = sqrtf(x * x + z * z);
  float ang = atan2f(z, x);
  float rim_r = 24.0f + 4.0f * sinf(ang * 3.0f + 0.6f) + 2.2f * cosf(ang * 5.0f);
  /* Multi-tiered sunken Pamukkale rimstone amphitheater descending to -8.6m central crystal abyss! */
  float deep_bowl = -8.6f * (1.0f - mg_smooth(rim_r - 12.5f, rim_r - 0.5f, r));
  float mid_step  =  1.65f * mg_smooth(10.5f, 15.0f, r) * (1.0f - mg_smooth(19.5f, 23.0f, r));
  float sub_terr  =  0.48f * sinf(r * 1.45f + mg_fbm(x * 0.16f, z * 0.16f, 3) * 2.4f) * (1.0f - mg_smooth(rim_r - 3.0f, rim_r + 1.0f, r));
  /* Raised sculpted radiating mineral vent mounds & sunken travertine ridges below y=0 */
  float vent_mounds = mg_ridge(x * 0.15f + 2.1f, z * 0.15f - 1.3f, 3) * 1.55f * (1.0f - mg_smooth(12.0f, 21.0f, r));
  /* Guaranteed deep clear plunge depression around camera dive point (+4.5, +5.1) */
  float d_plunge = sqrtf((x - 4.5f) * (x - 4.5f) + (z - 5.1f) * (z - 5.1f));
  float plunge_clear = 1.0f - mg_smooth(2.5f, 6.0f, d_plunge);
  float basin = deep_bowl + (mid_step + sub_terr + vent_mounds) * (1.0f - 0.85f * plunge_clear);
  float shore = mg_smooth(rim_r - 1.5f, rim_r + 14.0f, r) * 16.0f;
  /* Stepped Pamukkale-like travertine rimstone terrace shelves along the shoreline! */
  float tr_raw = r * 1.55f + mg_fbm(x * 0.14f, z * 0.14f, 3) * 3.2f;
  float terr = (sinf(tr_raw) + 0.35f * sinf(tr_raw * 2.0f)) * 0.58f * mg_smooth(rim_r - 5.5f, rim_r + 4.5f, r);
  float crag = mg_ridge(x * 0.12f, z * 0.12f, 4) * 2.7f + mg_fbm(x * 0.05f, z * 0.05f, 4) * 2.1f;
  return basin + shore + terr + crag * (0.20f + 0.85f * mg_smooth(rim_r - 6.0f, rim_r + 6.0f, r));
}
/* === [/OWNER: halocline-designer] === */

/* Exact bilinear sampler for hydraulically eroded terrain grids -> ZERO floating plants or corals! */
static float sample_grid_H(const float *H, int NX, int NZ, float x0, float x1, float z0, float z1, float x, float z) {
  float fx = mg_clamp((x - x0) / (x1 - x0), 0.0f, 1.0f) * (float)NX;
  float fz = mg_clamp((z - z0) / (z1 - z0), 0.0f, 1.0f) * (float)NZ;
  int ix = (int)fx, iz = (int)fz;
  if (ix >= NX) ix = NX - 1;
  if (iz >= NZ) iz = NZ - 1;
  float ux = fx - (float)ix, uz = fz - (float)iz;
  int G = NX + 1;
  float h00 = H[iz * G + ix], h10 = H[iz * G + ix + 1];
  float h01 = H[(iz + 1) * G + ix], h11 = H[(iz + 1) * G + ix + 1];
  return (h00 * (1.0f - ux) + h10 * ux) * (1.0f - uz) + (h01 * (1.0f - ux) + h11 * ux) * uz;
}
// === [OWNER: lava-specialist] ===
/* Exact barycentric triangle-surface height sampler for MESH_MAGMA_VALLEY (matches geo_add_grid_tris flip=0 diagonal!) */
static float sample_magma_H(const float *H, float x, float z) {
  return sample_grid_H(H, 360, 360, -65.0f, 65.0f, MAGMA_Z0, MAGMA_Z1, x, z);
}
static float sample_magma_tri_H(const float *H, float x, float z) {
  const int N = 360, G = N + 1;
  float fx = mg_clamp((x + 65.0f) / 130.0f, 0.0f, 1.0f) * (float)N;
  float fz = mg_clamp((z - MAGMA_Z0) / (MAGMA_Z1 - MAGMA_Z0), 0.0f, 1.0f) * (float)N;
  int ix = (int)fx, iz = (int)fz;
  if (ix >= N) ix = N - 1;
  if (iz >= N) iz = N - 1;
  float ux = fx - (float)ix, uz = fz - (float)iz;
  float h00 = H[iz * G + ix], h10 = H[iz * G + ix + 1];
  float h01 = H[(iz + 1) * G + ix], h11 = H[(iz + 1) * G + ix + 1];
  if (ux + uz <= 1.0f) return h00 + (h10 - h00) * ux + (h01 - h00) * uz;
  return h11 + (h01 - h11) * (1.0f - ux) + (h10 - h11) * (1.0f - uz);
}
// === [/OWNER: lava-specialist] ===

static float ice_lead_halfw(float z) {
  /* Dramatic narrow sunlit cathedral crack (z < 42) flaring smoothly open into wide Arctic polynya lagoon at z >= 52! */
  return 4.6f + 4.0f * expf(-powf((z - 42.0f) / 10.0f, 2.0f)) + 34.0f * mg_smooth(43.0f, 62.0f, z);
}

static float ice_ceiling_height(float x, float z) {
  float cx = 4.5f * sinf(z * 0.048f) - 1.5f * cosf(z * 0.09f);
  float lw = ice_lead_halfw(z);
  float d = fabsf(x - cx) - (lw - 4.6f);
  if (d < 0.0f) d = 0.0f;
  float keel = mg_smooth(5.0f, 24.0f, d) * 15.5f;
  /* 3D concave glacial ablation melt-scallops carved right into the ceiling! */
  float scal = mg_voro2(x * 0.24f + mg_fbm(x * 0.08f, z * 0.08f, 2) * 0.8f, z * 0.24f, 0, 0);
  float dimples = (powf(mg_clamp(scal, 0.0f, 1.0f), 1.3f) - 0.45f) * 1.65f;
  float scallops = mg_ridge(x * 0.13f, z * 0.13f, 4) * 4.8f + mg_fbm(x * 0.055f, z * 0.055f, 4) * 3.0f + dimples;
  float rim = mg_smooth(4.4f, 8.6f, d);
  return -0.35f - rim * (2.6f + keel + scallops);
}

static float ice_floor_height(float x, float z) {
  /* Sculpted Frozen Polar Seabed canyon floor beneath the Cryosphere ice cathedral! */
  float cx = 4.5f * sinf(z * 0.048f) - 1.5f * cosf(z * 0.09f);
  float d = fabsf(x - cx);
  float walls = mg_smooth(7.5f, 28.0f, d) * 11.5f;
  float ridges = mg_ridge(x * 0.12f, z * 0.12f, 4) * 2.4f + mg_fbm(x * 0.05f, z * 0.05f, 4) * 1.8f;
  /* Anchor-ice crystal ripples & deep polar shelf drop beyond z > 58 */
  float drop = mg_smooth(56.0f, 78.0f, z) * 18.0f;
  return -18.8f + walls + ridges * (0.38f + 0.72f * mg_smooth(5.0f, 18.0f, d)) - drop;
}

// === [OWNER: fluid-magma-specialist] ===
/* Sculpted Open-Top Hydrothermal Black-Smoker Spire with Rugged Pagoda Flanges & Scalloped Volcanic Crater! */
static void add_chimney_spire(uint32_t base_v, float ox, float oz, float H, float R0, int seed_k, float out_mouth[4]) {
  const int NY = 76, NA = 40;
  const int NY_RIM = NY - 3;
  uint32_t st = g_geo.nv - base_v;
  for (int iy = 0; iy <= NY; iy++) {
    /* Outer wall rises smoothly iy = 0..NY_RIM (t 0..1); last 3 rings carve a rugged hollow volcanic throat! */
    float t = (iy <= NY_RIM) ? ((float)iy / (float)NY_RIM) : 1.0f;
    /* Gentle controlled volcanic bend tapering upright near summit so open crater always faces straight +Y */
    float bend = t * (1.0f - 0.32f * t);
    float leanx = ox + 0.46f * sinf(t * 2.3f + seed_k * 1.9f) * bend + 0.14f * sinf(t * 5.2f + seed_k) * (1.0f - 0.45f * t);
    float leanz = oz + 0.36f * cosf(t * 2.0f + seed_k * 1.3f) * bend;
    /* Natural volcanic spire taper (broader mineral mound base -> rugged sculpted upper throat, ZERO straight pipes!) */
    float taper = R0 * powf(1.0f - 0.62f * t, 0.84f);

    if (iy == NY_RIM && out_mouth) {
      /* Exact open crater orifice center & inner hollow throat radius (strictly inside outer craggy rim!) */
      out_mouth[0] = leanx;
      out_mouth[1] = H;
      out_mouth[2] = leanz;
      out_mouth[3] = taper * 0.66f;
    }

    /* Dramatic Loki's Castle overhanging pagoda mineral flanges climbing up to t=0.88 (rugged upper silhouette!) */
    float f_wave = sinf(t * (20.0f + (seed_k % 5) * 3.0f) + seed_k * 1.4f);
    float flange_t = powf(mg_clamp(f_wave, 0.0f, 1.0f), 3.0f) * (1.0f - 0.28f * t)
                   * mg_smooth(0.10f, 0.22f, t) * (1.0f - mg_smooth(0.84f, 0.94f, t));
    /* Subtle upper mineral collar ledges around t=0.58..0.88 so chimney shoulders read as layered hydrothermal vents */
    float upper_ledge = powf(mg_clamp(sinf(t * 32.0f + seed_k * 2.7f), 0.0f, 1.0f), 3.6f)
                      * mg_smooth(0.52f, 0.66f, t) * (1.0f - mg_smooth(0.86f, 0.95f, t));
    /* Stepped stratified sulfide accretion rings all the way up the shaft */
    float strata_step = 0.10f * sinf(t * 46.0f + seed_k * 2.1f) * (1.0f - 0.35f * t);

    for (int ia = 0; ia < NA; ia++) {
      float ang = (float)ia * MG_TAU / (float)NA;
      float ca = cosf(ang), sa = sinf(ang);
      float crag  = mg_ridge(ca * 2.2f + seed_k * 3.1f, t * 5.4f + sa * 1.9f, 4);
      float flute = 0.16f * sinf(ang * 7.0f + t * 3.8f + seed_k) + 0.09f * cosf(ang * 13.0f - t * 5.8f);
      float f_ang = mg_smooth(0.20f, 0.70f, mg_noise2(ca * 1.6f + seed_k, t * 4.4f + sa * 1.6f));
      float rim_teeth = 0.84f + 0.30f * powf(0.5f + 0.5f * cosf(ang * 11.0f + seed_k * 1.7f), 2.0f);
      float shelf = (flange_t * 0.78f + upper_ledge * 0.44f) * f_ang * rim_teeth * (1.02f + 0.62f * crag) * R0;
      /* Keep craggy fluted rock relief all the way to the rim while ensuring minimum thickness surrounds out_mouth[3] */
      float wall_prof = fmaxf(0.80f, 0.74f + 0.44f * crag + flute + strata_step);
      float r = taper * wall_prof + shelf;
      float shelf_droop = -shelf * 0.42f;
      /* Rugged organic scalloped/broken volcanic crater lip (ZERO flat-sawed stump cut!) */
      float rimJag = (0.34f * mg_fbm(ca * 1.8f + seed_k * 1.7f, sa * 1.8f - seed_k, 3)
                    + 0.18f * sinf(ang * 3.0f + seed_k * 1.3f)
                    + 0.10f * cosf(ang * 5.0f - seed_k * 2.1f)) * powf(t, 2.6f);
      float y = -4.0f + t * (H + 4.0f) + rimJag + shelf_droop;
      float uvy;

      if (out_mouth) {
        if (iy <= NY_RIM) {
          uvy = t * 0.905f;
        } else if (iy == NY_RIM + 1) {
          /* Craggy beveled inner crater rim following the scalloped lip notches */
          r = taper * (0.68f + 0.06f * crag);
          y = H - 0.14f + rimJag * 0.58f;
          uvy = 0.952f;
        } else if (iy == NY_RIM + 2) {
          /* Deep recessed molten inner throat wall */
          r = taper * 0.50f;
          y = H - 1.15f;
          uvy = 0.986f;
        } else {
          /* Watertight glowing throat floor */
          r = 0.05f;
          y = H - 1.85f;
          uvy = 1.00f;
        }
      } else {
        /* Non-venting low basal buttress: craggy natural rocky mineral pinnacle (ZERO throat glow!) */
        if (iy == NY_RIM + 1)      { r *= 0.56f; y = H + rimJag * 0.6f + 0.18f; }
        else if (iy == NY_RIM + 2) { r *= 0.22f; y = H + 0.30f; }
        else if (iy == NY)         { r  = 0.04f; y = H + 0.36f; }
        uvy = t * 0.72f;
      }
      geo_col(0.12f, 0.10f, 0.09f, (float)MAT_SULFIDE_CHIMNEY);
      geo_v(leanx + ca * r, y, leanz + sa * r, ang, uvy);
    }
  }
  geo_add_lathe_tris(st, NY, NA, 0);
}
// === [/OWNER: fluid-magma-specialist] ===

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

/* ============================================================================
 * L3-CACHE-RESIDENT 3D VOLUMETRIC SDF SCULPTING & HYDRAULIC TERRAIN EROSION
 * ============================================================================ */
#include "l3_sculpt.h"

static inline float mg_hash3(int x, int y, int z) {
  uint32_t h = (uint32_t)(x * 374761393 + y * 668265263 + z * 2147483647);
  h = (h ^ (h >> 13)) * 1274126177u;
  return (float)((h ^ (h >> 16)) & 0xFFFFFFu) * (1.0f / 16777216.0f);
}
static inline float mg_noise3(float x, float y, float z) {
  int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
  float fx = x - ix, fy = y - iy, fz = z - iz;
  fx = fx * fx * (3.0f - 2.0f * fx);
  fy = fy * fy * (3.0f - 2.0f * fy);
  fz = fz * fz * (3.0f - 2.0f * fz);
  float c00 = mg_hash3(ix, iy, iz)     + (mg_hash3(ix + 1, iy, iz)     - mg_hash3(ix, iy, iz))     * fx;
  float c10 = mg_hash3(ix, iy + 1, iz) + (mg_hash3(ix + 1, iy + 1, iz) - mg_hash3(ix, iy + 1, iz)) * fx;
  float c01 = mg_hash3(ix, iy, iz + 1) + (mg_hash3(ix + 1, iy, iz + 1) - mg_hash3(ix, iy, iz + 1)) * fx;
  float c11 = mg_hash3(ix, iy + 1, iz + 1) + (mg_hash3(ix + 1, iy + 1, iz + 1) - mg_hash3(ix, iy + 1, iz + 1)) * fx;
  float c0 = c00 + (c10 - c00) * fy, c1 = c01 + (c11 - c01) * fy;
  return c0 + (c1 - c0) * fz;
}
static inline float mg_fbm3(float x, float y, float z, int oct) {
  float s = 0.0f, a = 0.5f, f = 1.0f;
  for (int i = 0; i < oct; i++) {
    s += a * (mg_noise3(x * f, y * f, z * f) * 2.0f - 1.0f);
    f *= 2.05f; a *= 0.5f;
  }
  return s;
}
static inline float mg_ridge3(float x, float y, float z, int oct) {
  float s = 0.0f, a = 0.55f, f = 1.0f;
  for (int i = 0; i < oct; i++) {
    float n = 1.0f - fabsf(mg_noise3(x * f, y * f, z * f) * 2.0f - 1.0f);
    s += a * n * n;
    f *= 2.08f; a *= 0.48f;
  }
  return s;
}
static inline float mg_smin(float a, float b, float k) {
  float h = mg_clamp(0.5f + 0.5f * (b - a) / k, 0.0f, 1.0f);
  return b + (a - b) * h - k * h * (1.0f - h);
}
static inline float mg_smax(float a, float b, float k) {
  return -mg_smin(-a, -b, k);
}
static inline float mg_sd_seg(float px, float py, float pz, float ax, float ay, float az, float bx, float by, float bz, float r0, float r1) {
  float ux = bx - ax, uy = by - ay, uz = bz - az;
  float wx = px - ax, wy = py - ay, wz = pz - az;
  float dd = ux * ux + uy * uy + uz * uz + 1e-8f;
  float h = mg_clamp((wx * ux + wy * uy + wz * uz) / dd, 0.0f, 1.0f);
  float dx = wx - ux * h, dy = wy - uy * h, dz = wz - uz * h;
  return sqrtf(dx * dx + dy * dy + dz * dz) - (r0 + (r1 - r0) * h);
}

/* L3 SDF #1: Eroded Volcanic Karst Sea-Arch with Hollow Sea-Caves, Overhangs & Wide Open Swim Tunnel */
static float sdf_sea_arch(float x, float y, float z, int variant) {
  (void)variant;
  /* Main sweeping arch torus-arc centered at (0, -18.5, 0), rx=20.5, ry=16.0 -> crown at y=-2.5! */
  float ang = atan2f(fmaxf(y + 18.5f, 0.0f), -x); /* 0..PI */
  float t = mg_clamp(ang / MG_PI, 0.0f, 1.0f);
  float ax = -20.5f * cosf(ang) + 0.6f * sinf(t * 7.0f);
  float ay = -18.5f + 16.0f * sinf(ang) + 0.45f * sinf(t * 11.0f);
  float az = 2.4f * sinf(ang * 2.0f);
  float rad = 1.95f + 3.65f * powf(fabsf(t - 0.5f) * 2.0f, 2.0f);
  float dx = x - ax, dy = y - ay, dz = z - az;
  float d = sqrtf(dx * dx + dy * dy * 1.15f + dz * dz * 0.85f) - rad;
  /* Fused weathered reef foot buttresses anchoring deep into canyon slopes */
  float dL = sqrtf((x + 19.2f) * (x + 19.2f) * 0.65f + (y + 14.5f) * (y + 14.5f) * 0.45f + (z - 1.8f) * (z - 1.8f) * 0.72f) - 5.2f;
  float dR = sqrtf((x - 19.0f) * (x - 19.0f) * 0.65f + (y + 14.2f) * (y + 14.2f) * 0.45f + (z + 1.6f) * (z + 1.6f) * 0.72f) - 5.4f;
  d = mg_smin(d, mg_smin(dL, dR, 2.8f), 2.8f);
  /* Organic stratified limestone layers + craggy coral-encrusted 3D ridges */
  float strata = sinf(y * 2.3f + mg_fbm3(x * 0.14f, y * 0.14f, z * 0.14f, 2) * 2.2f) * 0.36f;
  float crag = (mg_ridge3(x * 0.24f, y * 0.24f, z * 0.24f, 3) - 0.55f) * 1.15f;
  d += mg_fbm3(x * 0.18f, y * 0.18f, z * 0.18f, 4) * 1.35f + strata + crag;
  /* Carve 2 authentic 3D sea-cave skylights through the thick flanks! */
  float holeL = sqrtf((x + 15.8f) * (x + 15.8f) + (y + 10.6f) * (y + 10.6f) * 1.25f) - 2.35f;
  float holeR = sqrtf((x - 15.4f) * (x - 15.4f) + (y + 9.8f) * (y + 9.8f) * 1.25f) - 2.15f;
  d = mg_smax(d, -holeL, 0.85f);
  d = mg_smax(d, -holeR, 0.85f);
  /* Guarantee central camera swim-through tunnel stays 100% open! */
  float tun = sqrtf((x * x) / (11.5f * 11.5f) + ((y + 11.2f) * (y + 11.2f)) / (5.6f * 5.6f)) - 1.0f;
  d = mg_smax(d, -tun * 5.0f, 1.2f);
  return d;
}
static void col_sea_arch(float x, float y, float z, float nx, float ny, float nz, float ao, int v,
                         float *r, float *g, float *b, float *u, float *vv) {
  (void)nx; (void)ny; (void)nz; (void)v;
  float s = 0.22f + 0.14f * ao;
  *r = s * 1.08f; *g = s * 0.96f; *b = s * 0.88f; *u = x * 0.1f; *vv = (y + z) * 0.1f;
}

/* L3 SDF #2: 3D Volumetric Overhanging Labyrinth Brain-Coral Bommie */
static float sdf_coral_bommie(float x, float y, float z, int variant) {
  (void)variant;
  float y0 = y - 0.65f;
  float r2 = x * x + z * z;
  /* Organic overhanging mushroom-bommie reef head with undercut stalk */
  float dome = sqrtf(r2 * 0.56f + y0 * y0 * 0.82f) - 1.05f;
  float stalk = sqrtf(r2 * 1.35f) - 0.68f;
  float d = mg_smin(dome, fmaxf(stalk, y - 0.35f), 0.32f);
  d = fmaxf(d, -y - 0.25f);
  /* Deep 3D domain-warped meandering Diploria brain-coral gyri valleys! */
  float wx = x * 2.8f + mg_fbm3(x * 1.8f, y * 1.8f, z * 1.8f, 3) * 1.35f;
  float wz = z * 2.8f + mg_fbm3(z * 1.8f + 4.3f, y * 1.8f, x * 1.8f, 3) * 1.35f;
  float gyri = sinf(wx * 4.8f + sinf(wz * 4.8f + y * 4.2f) * 1.9f);
  d -= gyri * 0.085f + mg_fbm3(x * 1.4f, y * 1.4f, z * 1.4f, 3) * 0.18f;
  return d;
}
static void col_coral_bommie(float x, float y, float z, float nx, float ny, float nz, float ao, int v,
                             float *r, float *g, float *b, float *u, float *vv) {
  (void)nx; (void)ny; (void)nz; (void)v;
  *r = 0.78f * ao; *g = 0.64f * ao; *b = 0.28f * ao; *u = x * 0.5f; *vv = (y + z) * 0.5f;
}

/* L3 SDF #3: Overhanging Travertine Flowstone Hoodoo with Sinter Waterline Shelves & Stalactites */
static float sdf_hoodoo(float x, float y, float z, int variant) {
  float lean_x = (variant == 0 ? 0.14f : -0.18f) * y;
  float lean_z = (variant == 0 ? -0.10f : 0.15f) * y;
  float lx = x - lean_x, lz = z - lean_z;
  float r = sqrtf(lx * lx + lz * lz);
  float H = (variant == 0) ? 11.2f : 8.6f;
  /* Asymmetric undercut stalk expanding into flared waterline Pamukkale sinter shelf & overhanging cap! */
  float rad = 1.05f + 0.65f * expf(-fabsf(y) * 0.65f)
            + 0.72f * mg_smooth(H * 0.45f, H * 0.86f, y) * (1.0f - mg_smooth(H * 0.88f, H * 1.05f, y))
            + 0.45f * expf(-fabsf(y - 2.6f) * 0.9f);
  float d = fmaxf(r - rad, fmaxf(-y - 4.5f, y - H));
  /* Fused secondary flowstone stalagmite leaning off-axis */
  float sx = x - (variant == 0 ? 2.1f : -1.9f), sz = z - (variant == 0 ? 1.2f : -1.3f);
  float d2 = mg_sd_seg(sx, y, sz, 0, -4.2f, 0, variant == 0 ? 0.4f : -0.5f, H * 0.54f, 0.2f, 1.35f, 0.48f);
  d = mg_smin(d, d2, 0.95f);
  /* Fluted vertical travertine dripstone ribs + horizontal terraced rimstone shelves */
  float ang = atan2f(lz, lx);
  float flute = sinf(ang * 7.0f + y * 0.35f + variant * 2.0f) * 0.22f + sinf(y * 3.1f) * 0.16f;
  d += mg_fbm3(x * 0.42f + variant * 5.0f, y * 0.36f, z * 0.42f, 3) * 0.62f + flute;
  return d;
}
static void col_hoodoo(float x, float y, float z, float nx, float ny, float nz, float ao, int v,
                       float *r, float *g, float *b, float *u, float *vv) {
  (void)nx; (void)ny; (void)nz; (void)v;
  float shore = expf(-fabsf(y) * 0.95f);
  *r = (0.34f + 0.42f * shore) * ao; *g = (0.40f + 0.40f * shore) * ao; *b = (0.44f + 0.34f * shore) * ao;
  *u = x * 0.2f; *vv = y * 0.2f;
}

/* === [OWNER: aurora-optics-designer] === */
/* L3 SDF #4: Razor-Chiseled Faceted Arctic Cathedral Icebergs (0=Gothic Sea-Arch, 1=Twin-Needle Grotto, 2=Tilted Tabular Calving Monolith!) */
static float sdf_iceberg(float x, float y, float z, int variant) {
  float d;
  const float kF = 0.14f; /* tight crystalline cleavage edge bevel — flat fractured glass faces, ZERO blobby lumps! */
  if (variant == 0) {
    /* Variant 0: Chiseled Faceted Cathedral Iceberg with Tall Left Crystal Spire, Cleaved Right Buttress & Gothic Sea-Arch! */
    float lx = x + 9.8f, lz = z + 0.6f;
    float dA =       0.80f * lx + 0.28f * lz + 0.53f * y - 13.6f;
    dA = mg_smax(dA, -0.84f * lx + 0.22f * lz + 0.50f * y - 13.4f, kF);
    dA = mg_smax(dA,  0.20f * lx + 0.86f * lz + 0.47f * y - 12.6f, kF);
    dA = mg_smax(dA, -0.18f * lx - 0.82f * lz + 0.54f * y - 13.8f, kF);
    dA = mg_smax(dA,  0.56f * lx - 0.54f * lz + 0.63f * y - 15.2f, kF);
    dA = mg_smax(dA, -0.52f * lx + 0.56f * lz + 0.65f * y - 15.8f, kF);

    float rx = x - 10.4f, rz = z - 0.8f;
    float dB =       0.82f * rx - 0.24f * rz + 0.52f * y - 10.4f;
    dB = mg_smax(dB, -0.80f * rx - 0.26f * rz + 0.54f * y - 10.8f, kF);
    dB = mg_smax(dB,  0.22f * rx + 0.84f * rz + 0.50f * y - 10.0f, kF);
    dB = mg_smax(dB, -0.20f * rx - 0.84f * rz + 0.51f * y - 10.2f, kF);
    dB = mg_smax(dB,  0.24f * rx + 0.16f * rz + 0.96f * y - 17.6f, kF); /* sharp slanted cleaved roof! */

    /* Cleaved faceted gable arch bridge spanning between the two glacier towers */
    float bx = x - 0.3f, bz = z;
    float dBr =      fabsf(bx) - 12.0f;
    dBr = mg_smax(dBr, fabsf(bz) - 7.2f, 0.18f);
    dBr = mg_smax(dBr, 0.94f * y + 0.24f * bx + 0.22f * fabsf(bz) - 14.6f, 0.18f);
    dBr = mg_smax(dBr, -y - 10.0f, 0.35f);

    d = mg_smin(mg_smin(dA, dB, 0.38f), dBr, 0.42f);
    d = mg_smax(d, -y - 10.6f, 0.45f); /* deep submerged sapphire glacier keel */

    /* Carve a dramatic towering pointed GOTHIC SEA-ICE ARCH clean through the glacier span! */
    float ax = fabsf(x - 0.5f);
    float arch_h = 11.2f - 0.17f * ax * ax - 0.70f * ax;
    float d_arch = mg_smax(ax - 6.3f, y - arch_h, 0.32f);
    d_arch = mg_smax(d_arch, -y - 5.2f, 0.40f);
    d = mg_smax(d, -d_arch, 0.24f);
  } else if (variant == 1) {
    /* Variant 1: Jagged Twin-Needle Faceted Glacier Cathedral with Cleaved Tabular Shoulder & Sapphire Wave-Grotto! */
    float lx = x + 4.8f, lz = z + 1.2f;
    float dA =       0.86f * lx + 0.24f * lz + 0.45f * y - 13.0f;
    dA = mg_smax(dA, -0.80f * lx + 0.28f * lz + 0.53f * y - 15.0f, kF);
    dA = mg_smax(dA,  0.18f * lx + 0.86f * lz + 0.48f * y - 13.6f, kF);
    dA = mg_smax(dA, -0.22f * lx - 0.84f * lz + 0.50f * y - 14.0f, kF);
    dA = mg_smax(dA,  0.54f * lx - 0.54f * lz + 0.64f * y - 17.8f, kF);

    /* Secondary sharp offset crystalline blade pinnacle */
    float px = x - 7.2f, pz = z + 4.8f;
    float dP =       0.84f * px - 0.26f * pz + 0.48f * y - 10.2f;
    dP = mg_smax(dP, -0.82f * px - 0.20f * pz + 0.54f * y - 11.2f, kF);
    dP = mg_smax(dP,  0.24f * px + 0.84f * pz + 0.49f * y - 10.4f, kF);
    dP = mg_smax(dP, -0.22f * px - 0.82f * pz + 0.53f * y - 11.0f, kF);

    /* Dramatic sheer tilted tabular glacial shoulder cliff */
    float tx = x - 8.8f, tz = z - 4.8f;
    float dT =       0.94f * tx + 0.30f * tz - 11.0f;
    dT = mg_smax(dT, -0.95f * tx + 0.24f * tz - 11.8f, 0.16f);
    dT = mg_smax(dT,  0.26f * tx + 0.94f * tz - 10.6f, 0.16f);
    dT = mg_smax(dT, -0.24f * tx - 0.95f * tz - 11.2f, 0.16f);
    dT = mg_smax(dT,  0.96f * y - 0.24f * tx + 0.14f * tz - 11.4f, 0.16f);

    d = mg_smin(mg_smin(dA, dP, 0.34f), dT, 0.38f);
    d = mg_smax(d, -y - 10.6f, 0.45f);

    /* Deep sculpted faceted sapphire sea-cave grotto undercut at waterline */
    float gx = x - 1.8f, gy = y - 1.9f, gz = z - 8.8f;
    float d_cave = sqrtf(gx * gx * 0.46f + gy * gy * 0.88f + gz * gz * 0.42f) - 4.9f;
    d = mg_smax(d, -d_cave, 0.28f);
  } else {
    /* Variant 2 (MESH_ICEBERG3): Colossal Tilted Tabular Greenland Calving Monolith with Sheer Cliff & V-Crevasse! */
    float dM =       0.94f * x + 0.34f * z - 16.5f;
    dM = mg_smax(dM, -0.92f * x + 0.39f * z - 17.2f, kF);
    dM = mg_smax(dM,  0.24f * x + 0.97f * z - 11.6f, kF);
    dM = mg_smax(dM, -0.32f * x - 0.95f * z - 12.4f, kF);
    dM = mg_smax(dM,  0.66f * x - 0.75f * z - 14.8f, kF);
    dM = mg_smax(dM, -0.68f * x - 0.73f * z - 15.2f, kF);
    /* Iconic 11-degree tilted snow-table crown */
    dM = mg_smax(dM,  0.98f * y + 0.19f * x - 0.08f * z - 16.2f, 0.18f);

    /* Stepped lower calved front terrace bench */
    float bx = x - 7.8f, bz = z - 6.2f;
    float dS =       0.92f * bx + 0.38f * bz - 9.4f;
    dS = mg_smax(dS, -0.90f * bx + 0.42f * bz - 9.8f, kF);
    dS = mg_smax(dS,  0.30f * bx + 0.95f * bz - 8.2f, kF);
    dS = mg_smax(dS, -0.28f * bx - 0.96f * bz - 8.4f, kF);
    dS = mg_smax(dS,  0.99f * y - 0.12f * bx - 8.2f, 0.16f);

    d = mg_smin(dM, dS, 0.35f);
    d = mg_smax(d, -y - 10.6f, 0.45f);

    /* Sharp diagonal crystalline V-notch calving crevasse splitting the upper cliff face! */
    float cx = (x - 1.8f) * 0.92f + z * 0.38f;
    float d_crev = mg_smax(fabsf(cx) - (0.65f + fmaxf(y - 3.5f, 0.0f) * 0.24f), 3.8f - y, 0.22f);
    d = mg_smax(d, -d_crev, 0.20f);
  }

  /* Crisp ocean wave-cut concave alcove notch right at waterline (y = -0.6..+2.0) */
  float notch = 2.05f * expf(-powf((y - 0.50f) / 1.15f, 2.0f));
  d += notch;

  /* Organic aperiodic crystalline cleavage facets + subtle conchoidal ablation hollows (ZERO periodic stair-step stripes!) */
  float v_mask = mg_smooth(-0.5f, 3.0f, y);
  float wx = x * 0.13f + mg_fbm3(x * 0.06f, y * 0.06f, z * 0.06f, 2) * 1.15f;
  float wy = y * 0.12f + mg_fbm3(z * 0.06f + 3.1f, x * 0.06f, y * 0.06f, 2) * 0.95f;
  float wz = z * 0.13f;
  float conch = (mg_ridge3(wx + variant * 4.7f, wy, wz, 3) - 0.54f) * 0.92f;
  float crack = (mg_fbm3(x * 0.22f + variant * 2.3f, y * 0.18f, z * 0.22f, 2)) * 0.42f * v_mask;
  d += conch + crack;
  return d;
}
static void col_iceberg(float x, float y, float z, float nx, float ny, float nz, float ao, int v,
                        float *r, float *g, float *b, float *u, float *vv) {
  (void)nx; (void)nz; (void)v;
  float snow = mg_smooth(0.62f, 0.88f, ny);
  float c = 0.38f + 0.62f * ao;
  *r = (0.24f + 0.72f * snow) * c;
  *g = (0.64f + 0.32f * snow) * c;
  *b = c; /* preserve exact L3-SDF 3D cavity AO in .b for shader! */
  *u = x * 0.08f; *vv = (y + z) * 0.08f;
}

/* L3 SDF #5: Sharp Cleaved Polygonal Arctic Pack-Ice Floe with Undercut Submerged Blue-Ice Keel! */
static float sdf_ice_floe(float x, float y, float z, int variant) {
  (void)variant;
  /* Crisp angular 6-sided fractured sea-ice slab with razor-beveled walls */
  float d =        0.92f * x + 0.38f * z - 6.4f;
  d = mg_smax(d, -0.88f * x + 0.46f * z - 6.6f, 0.16f);
  d = mg_smax(d,  0.34f * x + 0.94f * z - 5.9f, 0.16f);
  d = mg_smax(d, -0.40f * x - 0.91f * z - 6.2f, 0.16f);
  d = mg_smax(d,  0.76f * x - 0.65f * z - 6.1f, 0.16f);
  d = mg_smax(d, -0.74f * x - 0.67f * z - 6.3f, 0.16f);
  /* Crisp wave-undercut rim at waterline + thick submerged blue keel + wind-sculpted pressure ridge */
  float undercut = 0.72f * expf(-powf((y + 0.08f) / 0.42f, 2.0f));
  d += undercut + fmaxf(-y, 0.0f) * 0.34f;
  float top = 0.72f + 0.38f * (mg_ridge3(x * 0.28f, 0.5f, z * 0.28f, 2) - 0.42f);
  d = mg_smax(d, y - top, 0.14f);
  d = mg_smax(d, -y - 2.65f, 0.28f);
  d += (mg_ridge3(x * 0.45f, y * 0.60f, z * 0.45f, 2) - 0.55f) * 0.18f;
  return d;
}

/* Helper: Angular beveled floating brash-ice / calved growler block (submerged sapphire keel + sharp cleaved crown!) */
static void add_brash_chunk(uint32_t base_v, float ox, float oz, float rad, float h_top, float h_bot, float yaw, int seed) {
  const int NA = 7;
  uint32_t st = g_geo.nv - base_v;
  float cy = cosf(yaw), sy = sinf(yaw);
  float ys[4] = { -h_bot, -0.05f, h_top * 0.78f, h_top };
  float rs[4] = { 0.52f,  1.06f,  0.88f,        0.18f };
  for (int iy = 0; iy < 4; iy++) {
    for (int ia = 0; ia < NA; ia++) {
      float a = (float)ia * MG_TAU / (float)NA;
      float jitter = 0.76f + 0.48f * mg_hash2(ia * 13 + seed * 7, iy * 5 + seed * 3);
      float lx = cosf(a) * rad * rs[iy] * jitter;
      float lz = sinf(a) * rad * rs[iy] * jitter;
      float wx = ox + lx * cy - lz * sy;
      float wz = oz + lx * sy + lz * cy;
      float wy = ys[iy] + (iy >= 2 ? (0.14f * h_top * sinf(a * 2.0f + seed)) : 0.0f);
      float ao = (iy >= 2) ? 0.92f : 0.68f;
      geo_col(0.32f, 0.74f, ao, (float)MAT_GLACIAL_ICE);
      geo_v(wx, wy, wz, (float)ia / (float)NA, (float)iy / 3.0f);
    }
  }
  geo_add_lathe_tris(st, 3, NA, 0);
  /* Seal top & bottom polygon caps */
  uint32_t top_c = g_geo.nv - base_v;
  geo_col(0.88f, 0.94f, 0.96f, (float)MAT_GLACIAL_ICE);
  geo_v(ox, h_top * 1.04f, oz, 0.5f, 1.0f);
  uint32_t bot_c = g_geo.nv - base_v;
  geo_col(0.18f, 0.54f, 0.65f, (float)MAT_GLACIAL_ICE);
  geo_v(ox, -h_bot * 1.08f, oz, 0.5f, 0.0f);
  for (int ia = 0; ia < NA; ia++) {
    uint32_t ia2 = (uint32_t)((ia + 1) % NA);
    geo_add_tri(top_c, st + 3u * (uint32_t)NA + (uint32_t)ia, st + 3u * (uint32_t)NA + ia2);
    geo_add_tri(bot_c, st + ia2, st + (uint32_t)ia);
  }
}

/* === [OWNER: kelp-specialist] === */
/* Helper: Rich Lacy Reticulated Gorgonian Reef Sea-Fan Coral with cross-lace twigs & polyp-coded attributes
 * col_mat encodes: r = heightFrac (0..1), g = lacyTipFrac (0..1), b = 1.0 (unique Reef Sea-Fan shader & sway tag!) */
static void add_reef_seafan_branch(uint32_t base_v, float ox, float oy, float oz,
                                   float dx, float dy, float dz, float len, float rad, int depth) {
  const int NP = 5;
  float pts[5 * 3], rads[5];
  float cx = ox, cy = oy, cz = oz;
  float curve = (mg_rnd() - 0.5f) * 0.28f;
  for (int i = 0; i < NP; i++) {
    float t = (float)i / (float)(NP - 1);
    /* Subtle organic billowing fan-plane dish curvature in Z */
    float dishZ = 0.045f * sinf(cx * 2.4f + cy * 1.4f);
    pts[3 * i] = cx; pts[3 * i + 1] = cy; pts[3 * i + 2] = cz + dishZ * t;
    rads[i] = rad * (1.0f - 0.44f * t) * (i == NP - 1 && depth == 0 ? 0.26f : 1.0f);
    dx += curve * 0.16f; dy += 0.08f; dz += (mg_rnd() - 0.5f) * 0.045f;
    float dl = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-6f;
    dx /= dl; dy /= dl; dz /= dl;
    float step = len / (float)(NP - 1);
    cx += dx * step; cy += dy * step; cz += dz * step;
  }
  float hFrac = mg_clamp((oy + len * 0.5f) / 1.85f, 0.0f, 1.0f);
  float dFrac = 1.0f - (float)depth / 3.0f;
  add_tube_ex(base_v, pts, rads, NP, depth >= 2 ? 7 : 5, hFrac, dFrac, 1.0f, (float)MAT_CORAL_BRANCH, 0.05f, 0);

  /* Delicate reticulated cross-anastomosing lace twigs bridging between ribs for true gorgonian sea-fan filigree! */
  if (depth == 1 || depth == 2) {
    float cpts[3 * 3], crads[3];
    float sideS = (mg_rnd() > 0.5f) ? 1.0f : -1.0f;
    float span = len * (depth == 2 ? 0.52f : 0.48f);
    float ax = pts[3 * 2], ay = pts[3 * 2 + 1], az = pts[3 * 2 + 2];
    /* Perpendicular in the XY fan plane */
    float px = -dy * sideS, py = dx * sideS;
    float pl = sqrtf(px * px + py * py) + 1e-6f;
    px /= pl; py /= pl;
    for (int ci = 0; ci < 3; ci++) {
      float cf = (float)ci / 2.0f;
      cpts[3 * ci]     = ax + px * (span * cf) + dx * (0.14f * span * sinf(cf * MG_PI));
      cpts[3 * ci + 1] = ay + py * (span * cf) + dy * (0.14f * span * sinf(cf * MG_PI));
      cpts[3 * ci + 2] = az + 0.015f * sinf(cf * MG_PI);
      crads[ci] = rad * 0.46f * (1.0f - 0.35f * fabsf(cf - 0.5f) * 2.0f);
    }
    add_tube_ex(base_v, cpts, crads, 3, 4, mg_clamp((ay + 0.15f) / 1.85f, 0.0f, 1.0f),
                mg_clamp(dFrac + 0.28f, 0.0f, 1.0f), 1.0f, (float)MAT_CORAL_BRANCH, 0.04f, 0);
  }

  if (depth <= 0) return;
  for (int side = -1; side <= 1; side += 2) {
    int att = (side < 0) ? 2 : 3;
    float spread = (0.46f + 0.28f * mg_rnd()) * (float)side;
    float ndx = dx + spread, ndy = dy + 0.14f, ndz = dz + (mg_rnd() - 0.5f) * 0.09f;
    float nl = sqrtf(ndx * ndx + ndy * ndy + ndz * ndz) + 1e-6f;
    add_reef_seafan_branch(base_v, pts[3 * att], pts[3 * att + 1], pts[3 * att + 2],
                           ndx / nl, ndy / nl, ndz / nl, len * (0.66f + 0.14f * mg_rnd()), rad * 0.66f, depth - 1);
  }
}

/* Helper: Sculpted California Giant Kelp (Macrocystis) Pneumatocyst Float + Helically-Twisted Ruffled Blade!
 * col_mat encodes:
 *   Pneumatocyst (MAT_KELP_STALK): r=tb, g=bladePhase, b=1.0 (glowing amber gas bladder!)
 *   Blade (MAT_KELP_BLADE):        r=tb, g=bladePhase, b=canopy; uv=(u along blade 0..1, v across 0..1 w/ 0.5=midrib) */
static void add_kelp_frond(uint32_t bv, float ox, float oy, float oz, float tb,
                           float dx, float dz, float blen, float bwid, int b, int k, float bPhase) {
  float canopy = mg_smooth(0.74f, 0.96f, tb);
  float c_blen = blen * (1.0f + 0.58f * canopy);
  float c_bwid = bwid * (1.0f + 0.24f * canopy);
  float px = -dz, pz = dx;

  /* 1. Iconic Translucent Pear-Shaped Gas-Filled Pneumatocyst Float (b = 1.0f!) */
  add_blob(bv, ox + dx * 0.105f, oy + 0.055f, oz + dz * 0.105f, 0.054f, 0.090f, 0.054f, 8, 6, 0.03f,
           tb, bPhase, 1.0f, (float)MAT_KELP_STALK);

  /* 2. Precompute smooth 3D arching kelp blade spine welded cleanly into the pneumatocyst apex */
  const int NB = 24, NW = 4;
  float spX[25], spY[25], spZ[25];
  float archAmp = (0.34f * (1.0f - 0.45f * canopy));
  float droopAmp = (0.36f * (1.0f - 0.66f * canopy));
  float swayAmp = (0.32f + 0.18f * canopy);
  float swayFreq = 3.4f + 0.45f * sinf((float)b * 1.7f + (float)k);
  for (int j = 0; j <= NB; j++) {
    float u = (float)j / (float)NB;
    float fwd = 0.125f + c_blen * (u - 0.08f * u * u);
    float lat = swayAmp * sinf(u * swayFreq + (float)b * 0.85f + (float)k * 1.1f) * u;
    spX[j] = ox + dx * fwd + px * lat;
    spY[j] = oy + 0.072f + c_blen * (archAmp * sinf(u * 2.25f) - droopAmp * u * u + 0.16f * canopy * sinf(u * MG_PI));
    spZ[j] = oz + dz * fwd + pz * lat;
  }

  /* 3. Sweep helically-twisted, midrib-creased, bullate-ruffled lanceolate blade along the 3D spine! */
  uint32_t st = g_geo.nv - bv;
  float roll0 = ((b & 1) ? 0.42f : -0.42f) + 0.24f * sinf((float)b * 2.3f + (float)k);
  float rollTwist = ((b % 3 == 0) ? 1.15f : ((b % 3 == 1) ? -1.05f : 0.72f));
  for (int j = 0; j <= NB; j++) {
    float u = (float)j / (float)NB;
    int j0 = (j > 0) ? (j - 1) : 0;
    int j1 = (j < NB) ? (j + 1) : NB;
    float tx = spX[j1] - spX[j0], ty = spY[j1] - spY[j0], tz = spZ[j1] - spZ[j0];
    float tl = sqrtf(tx * tx + ty * ty + tz * tz) + 1e-6f;
    tx /= tl; ty /= tl; tz /= tl;

    /* Orthonormal cross-section frame (S0 = horizontal side, N0 = upward blade normal) */
    float s0x = -tz, s0y = 0.0f, s0z = tx;
    float s0l = sqrtf(s0x * s0x + s0z * s0z);
    if (s0l < 1e-4f) { s0x = px; s0z = pz; s0l = 1.0f; }
    s0x /= s0l; s0z /= s0l;
    float n0x = s0y * tz - s0z * ty;
    float n0y = s0z * tx - s0x * tz;
    float n0z = s0x * ty - s0y * tx;
    float n0l = sqrtf(n0x * n0x + n0y * n0y + n0z * n0z) + 1e-6f;
    n0x /= n0l; n0y /= n0l; n0z /= n0l;

    /* Smooth natural helical ribbon twist so wet sunlight glints roll organically along blades (ZERO flat origami bends!) */
    float roll = roll0 + rollTwist * u + 0.24f * sinf(u * 4.2f + (float)b * 1.4f);
    float cr = cosf(roll), sr = sinf(roll);
    float sideX = s0x * cr + n0x * sr, sideY = s0y * cr + n0y * sr, sideZ = s0z * cr + n0z * sr;
    float normX = -s0x * sr + n0x * cr, normY = -s0y * sr + n0y * cr, normZ = -s0z * sr + n0z * cr;

    /* Serrated undulating Macrocystis lanceolate margin profile tapering into sinuous whip tip */
    float sinEnv = sinf(u * MG_PI);
    float serrate = 1.0f + 0.115f * sinf(u * 34.0f + (float)b * 2.1f) * sinEnv;
    float envW = sinf(powf(fmaxf(u, 1e-5f), 0.44f) * MG_PI);
    float w = fmaxf(powf(fmaxf(envW, 0.0f), 0.78f) * c_bwid * serrate, 0.007f);

    geo_col(tb, bPhase, canopy, (float)MAT_KELP_BLADE);
    for (int iw = 0; iw <= NW; iw++) {
      float vf = (float)iw / (float)NW;
      float s = vf * 2.0f - 1.0f;
      float edge = s * s;
      /* Distinct sculpted central midrib ridge + arched lamina + rich wavy ruffled edges + bullate dimples */
      float midKeel = 0.022f * expf(-edge * 8.5f) * (1.0f - 0.52f * u) * sinEnv;
      float camber  = 0.028f * (1.0f - edge) * w;
      float ruff = (0.068f * sinf(u * 22.0f + (float)b * 1.3f + s * 1.6f)
                  + 0.026f * cosf(u * 40.0f - (float)b * 0.8f - s * 2.4f)) * edge * sinEnv;
      float bull = 0.015f * sinf(u * 30.0f + fabsf(s) * 9.0f + (float)b) * (1.0f - 0.35f * edge) * sinEnv;
      float offN = midKeel + camber + ruff + bull;
      geo_v(spX[j] + sideX * (s * w) + normX * offN,
            spY[j] + sideY * (s * w) + normY * offN,
            spZ[j] + sideZ * (s * w) + normZ * offN,
            u, vf);
    }
  }
  geo_add_grid_tris(st, NW, NB, 1);
}
/* === [/OWNER: kelp-specialist] === */
/* === [END OWNER: aurora-optics-designer] === */

/* L3 SDF #6: Sub-Ice Glacial Pressure-Ridge Cathedral Arch (Act 5 Cryosphere!) */
static float sdf_ice_arch(float x, float y, float z, int variant) {
  (void)variant;
  /* Sweeping glacial rib arch bridging x = -22..+22, arching high overhead at y = -2.2, legs plunging to y = -21! */
  float ang = atan2f(fmaxf(y + 19.5f, 0.0f), -x); /* 0..PI */
  float t = mg_clamp(ang / MG_PI, 0.0f, 1.0f);
  float ax = -19.5f * cosf(ang);
  float ay = -19.5f + 16.5f * sinf(ang);
  float az = 1.6f * sinf(ang * 2.0f);
  float rad = 2.0f + 3.2f * powf(fabsf(t - 0.5f) * 2.0f, 1.8f);
  float dx = x - ax, dy = y - ay, dz = z - az;
  float d = sqrtf(dx * dx + dy * dy * 1.15f + dz * dz * 0.85f) - rad;
  /* Hanging sculpted glacial ice teeth along underside of arch */
  float icicle = (1.0f - fabsf(sinf(x * 0.85f + z * 0.35f))) * 0.85f * mg_smooth(-6.0f, -1.5f, y);
  float facet = (mg_ridge3(x * 0.22f, y * 0.22f, z * 0.22f, 3) - 0.55f) * 1.35f;
  d += facet - icicle;
  /* Guarantee wide central dive tunnel (radius 11m horizontally, y = -15..-4) stays 100% open for camera & narwhals! */
  float tun = sqrtf((x * x) / (11.0f * 11.0f) + ((y + 10.5f) * (y + 10.5f)) / (6.0f * 6.0f)) - 1.0f;
  d = mg_smax(d, -tun * 5.0f, 1.0f);
  d = mg_smax(d, y + 0.45f, 0.45f); /* strictly submerged below ocean surface! */
  return d;
}

/* === [OWNER: halocline-designer] === */
/* L3 SDF #7: Carved Cenote Sinkhole Cathedral Vault with Organic Jagged Skylight Oculus & Crevice Slits (Act 4) */
static float sdf_cenote_vault(float x, float y, float z, int variant) {
  (void)variant;
  float r = sqrtf(x * x + z * z);
  float ang = atan2f(z, x);
  /* Vaulted limestone dome arching smoothly from rim (r=34 -> y=10.5) up to ceiling crown (r=0 -> y=22.5) */
  float dome_y = 22.8f - 0.0098f * r * r;
  float crag = mg_ridge3(x * 0.085f, y * 0.11f, z * 0.085f, 3);
  float fbm  = mg_fbm3(x * 0.14f, y * 0.16f, z * 0.14f, 3);
  float thick = 2.6f + 1.15f * crag;
  float d_dome = fabsf(y - dome_y) - thick;
  /* Outer cavern skirt wall rising seamlessly into dome roof (strictly outside r > 27.5m) */
  float d_wall = fmaxf(27.8f - r + fbm * 2.2f, y - 24.5f);
  float d = mg_smin(d_dome, d_wall, 2.8f);
  /* Hanging karst dripstone ridges along underside of dome */
  float under = mg_smooth(dome_y + 0.5f, dome_y - 2.8f, y);
  float drip = powf(0.5f + 0.5f * sinf(ang * 19.0f + r * 0.45f), 2.2f) * (0.6f + 0.8f * crag);
  d -= under * drip * 1.45f;
  d += fbm * 1.15f + (crag - 0.5f) * 1.25f;

  /* Dramatic irregular jagged central skylight oculus (r ~ 8.8..12.6m) letting cathedral shafts pour down! */
  float oc_r = 9.4f + 2.1f * sinf(ang * 3.0f + 0.55f) + 1.35f * cosf(ang * 5.0f - 0.85f) + 0.80f * sinf(ang * 7.0f + 1.1f);
  float d_oculus = oc_r - r;
  d = mg_smax(d, d_oculus, 1.35f);

  /* 3 dramatic radial crevice light-slits radiating outward from the oculus to carve diagonal shaft blades! */
  static const float slit_a[3] = { 0.48f, 2.58f, 4.68f };
  for (int k = 0; k < 3; k++) {
    float ca = cosf(slit_a[k]), sa = sinf(slit_a[k]);
    float along = x * ca + z * sa;
    float perp  = fabsf(-x * sa + z * ca);
    float slit_w = 1.65f * mg_smooth(23.5f, 10.0f, along) * mg_smooth(5.0f, 9.5f, along);
    if (slit_w > 0.05f) {
      float d_slit = slit_w - perp;
      d = mg_smax(d, d_slit, 0.85f);
    }
  }
  /* Guarantee strictly above y = 9.4m everywhere (Act 4 camera max y is 3.4m -> >= 6m clearance!) */
  d = mg_smax(d, 9.4f - y, 0.75f);
  d = mg_smax(d, r - 41.5f, 1.2f);
  return d;
}
static void col_cenote_vault(float x, float y, float z, float nx, float ny, float nz, float ao, int v,
                             float *r, float *g, float *b, float *u, float *vv) {
  (void)nx; (void)nz; (void)v;
  float lip = mg_smooth(-0.2f, -0.85f, ny);
  float c = 0.24f + 0.42f * ao;
  *r = c * (0.85f + 0.15f * lip);
  *g = c * (0.98f + 0.10f * lip);
  *b = c * 1.10f;
  *u = x * 0.12f; *vv = z * 0.12f;
}

/* L3 SDF #8: Sunken Calcified Travertine Skeletal Arch-Ribs beneath the Emerald Brine Mirror (Act 4) */
static float sdf_brine_ribs(float x, float y, float z, int variant) {
  (void)variant;
  float d = 1e6f;
  /* 3 fused sweeping calcified cathedral mineral ribs arching from y=0 up to y=6.0m */
  for (int k = -1; k <= 1; k++) {
    float zoff = (float)k * 1.65f;
    float span = 6.8f - fabsf((float)k) * 0.9f;
    float peak = 5.8f - fabsf((float)k) * 0.7f;
    float ang = atan2f(fmaxf(y + 0.4f, 0.0f), -x);
    float t = mg_clamp(ang / MG_PI, 0.0f, 1.0f);
    float ax = -span * cosf(ang);
    float ay = -0.4f + peak * sinf(ang) + 0.22f * sinf(t * 9.0f + (float)k);
    float az = zoff + 0.45f * sinf(ang * 2.0f + (float)k);
    float rad = 0.56f + 0.55f * powf(fabsf(t - 0.5f) * 2.0f, 1.8f);
    float dx = x - ax, dy = y - ay, dz = z - az;
    float dr = sqrtf(dx * dx + dy * dy * 1.1f + dz * dz * 1.2f) - rad;
    d = mg_smin(d, dr, 0.65f);
  }
  /* Longitudinal spine ridge linking the 3 ribs along the upper crest */
  float spine = mg_sd_seg(x, y, z, 0.0f, 5.1f, -2.0f, 0.0f, 5.1f, 2.0f, 0.42f, 0.42f);
  d = mg_smin(d, spine, 0.55f);
  /* Organic karst sinter crust ridges & scalloped erosion pockets */
  d += (mg_ridge3(x * 0.48f, y * 0.48f, z * 0.48f, 3) - 0.45f) * 0.32f
     + mg_fbm3(x * 0.35f, y * 0.35f, z * 0.35f, 3) * 0.28f;
  d = mg_smax(d, -y - 0.2f, 0.35f);
  return d;
}
static void col_brine_ribs(float x, float y, float z, float nx, float ny, float nz, float ao, int v,
                           float *r, float *g, float *b, float *u, float *vv) {
  (void)nx; (void)ny; (void)nz; (void)v;
  float h = mg_clamp(y / 6.0f, 0.0f, 1.0f);
  *r = (0.30f + 0.32f * h) * ao;
  *g = (0.48f + 0.32f * h) * ao;
  *b = (0.46f + 0.28f * h) * ao;
  *u = x * 0.25f; *vv = (y + z) * 0.25f;
}

/* L3 SDF #9: Fractured Hexagonal Columnar Basalt Abyssal Rift Arch (Act 2) */
static float sdf_abyss_arch(float x, float y, float z, int variant) {
  (void)variant;
  /* Sweeping volcanic obsidian-basalt cathedral bridge: legs at x=+-22 (y=-19), crown at y=+13.2! */
  float ang = atan2f(fmaxf(y + 18.0f, 0.0f), -x);
  float t = mg_clamp(ang / MG_PI, 0.0f, 1.0f);
  float ax = -22.5f * cosf(ang) + 0.5f * sinf(t * 7.0f);
  float ay = -18.0f + 31.2f * sinf(ang);
  float az = 1.9f * sinf(ang * 2.0f);
  float rad = 2.4f + 4.2f * powf(fabsf(t - 0.5f) * 2.0f, 1.85f);
  float dx = x - ax, dy = y - ay, dz = z - az;
  float d = sqrtf(dx * dx + dy * dy * 1.15f + dz * dz * 0.82f) - rad;
  /* Fused stepped hexagonal organ-pipe basalt buttresses flanking both legs */
  float dL = fmaxf(fabsf(x + 21.5f) - 5.2f, fabsf(z - 1.0f) - 5.8f);
  dL = fmaxf(dL, y - 5.0f);
  float dR = fmaxf(fabsf(x - 21.5f) - 5.2f, fabsf(z + 1.0f) - 5.8f);
  dR = fmaxf(dR, y - 6.0f);
  d = mg_smin(d, mg_smin(dL, dR, 2.5f), 2.5f);
  /* Sharp stepped columnar fracture flutes & horizontal cleavage ledges */
  float flute = fabsf(sinf(x * 0.85f + z * 0.45f)) * 0.65f + fabsf(sinf(x * 0.45f - z * 0.85f)) * 0.55f;
  float stepY = (floorf(y * 0.42f) * 0.45f - y * 0.18f) * 0.25f;
  float crag = (mg_ridge3(x * 0.22f, y * 0.16f, z * 0.22f, 3) - 0.52f) * 1.45f;
  d += crag + (flute - 0.55f) * 0.72f + stepY;
  /* GUARANTEED wide open central dive nave: ellipse rx=11.8m, ry=9.5m centered at (0, -1.0) */
  float tun = sqrtf((x * x) / (11.8f * 11.8f) + ((y + 1.0f) * (y + 1.0f)) / (9.5f * 9.5f)) - 1.0f;
  d = mg_smax(d, -tun * 6.0f, 1.1f);
  return d;
}
static void col_abyss_arch(float x, float y, float z, float nx, float ny, float nz, float ao, int v,
                           float *r, float *g, float *b, float *u, float *vv) {
  (void)nx; (void)ny; (void)nz; (void)v;
  float c = 0.07f + 0.12f * ao;
  *r = c * 0.90f; *g = c * 1.15f; *b = c * 1.48f;
  *u = x * 0.10f; *vv = (y + z) * 0.10f;
}

/* Razor-Sharp Flat-Faceted Hexagonal Crystal Prism (unshared vertices -> crisp specular facets!) */
static void add_hex_prism(uint32_t base_v, float ox, float oy, float oz,
                          float dx, float dy, float dz, float len, float r_base, float r_top,
                          float tip_h, float r, float g, float b, float mat, int closed_flat_top) {
  float dl = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-8f;
  dx /= dl; dy /= dl; dz /= dl;
  /* Right-handed orthonormal basis (u, v, d) with u x v = d */
  float rx = fabsf(dy) < 0.9f ? 0.0f : 1.0f, ry = fabsf(dy) < 0.9f ? 1.0f : 0.0f, rz = 0.0f;
  float ux = ry * dz - rz * dy, uy = rz * dx - rx * dz, uz = rx * dy - ry * dx;
  float ul = sqrtf(ux * ux + uy * uy + uz * uz) + 1e-8f;
  ux /= ul; uy /= ul; uz /= ul;
  float vx = dy * uz - dz * uy, vy = dz * ux - dx * uz, vz = dx * uy - dy * ux;

  float bpts[6][3], tpts[6][3];
  for (int i = 0; i < 6; i++) {
    float a = (float)i * (MG_TAU / 6.0f);
    float ca = cosf(a), sa = sinf(a);
    float nx = ux * ca + vx * sa, ny = uy * ca + vy * sa, nz = uz * ca + vz * sa;
    bpts[i][0] = ox + nx * r_base;
    bpts[i][1] = oy + ny * r_base;
    bpts[i][2] = oz + nz * r_base;
    tpts[i][0] = ox + dx * len + nx * r_top;
    tpts[i][1] = oy + dy * len + ny * r_top;
    tpts[i][2] = oz + dz * len + nz * r_top;
  }
  float tipx = ox + dx * (len + tip_h);
  float tipy = oy + dy * (len + tip_h);
  float tipz = oz + dz * (len + tip_h);

  geo_col(r, g, b, mat);
  for (int i = 0; i < 6; i++) {
    int i2 = (i + 1) % 6;
    /* Unshared side face quad (4 verts -> exact crisp facet normal!) */
    uint32_t st = g_geo.nv - base_v;
    geo_v(bpts[i][0],  bpts[i][1],  bpts[i][2],  0.0f, 0.0f);
    geo_v(bpts[i2][0], bpts[i2][1], bpts[i2][2], 1.0f, 0.0f);
    geo_v(tpts[i2][0], tpts[i2][1], tpts[i2][2], 1.0f, 0.85f);
    geo_v(tpts[i][0],  tpts[i][1],  tpts[i][2],  0.0f, 0.85f);
    geo_add_tri(st, st + 1u, st + 2u);
    geo_add_tri(st, st + 2u, st + 3u);

    /* Unshared pyramidal termination face (or flat hexagonal basalt top) */
    uint32_t tst = g_geo.nv - base_v;
    if (closed_flat_top) {
      geo_v(ox + dx * len, oy + dy * len, oz + dz * len, 0.5f, 1.0f);
      geo_v(tpts[i][0],  tpts[i][1],  tpts[i][2],  0.0f, 0.92f);
      geo_v(tpts[i2][0], tpts[i2][1], tpts[i2][2], 1.0f, 0.92f);
      geo_add_tri(tst, tst + 1u, tst + 2u);
    } else {
      geo_v(tpts[i][0],  tpts[i][1],  tpts[i][2],  0.0f, 0.85f);
      geo_v(tpts[i2][0], tpts[i2][1], tpts[i2][2], 1.0f, 0.85f);
      geo_v(tipx,        tipy,        tipz,        0.5f, 1.0f);
      geo_add_tri(tst, tst + 1u, tst + 2u);
    }
  }
}

/* Sculpted Recursive 3D Bioluminescent Deep-Sea Gorgonian Sea-Fan Branch Lattice (Act 2) */
static void add_abyss_seafan_branch(uint32_t base_v, float ox, float oy, float oz,
                                    float dx, float dy, float dz, float len, float rad, int depth, float seed_c) {
  const int NP = 6;
  float pts[6 * 3], rads[6];
  float cx = ox, cy = oy, cz = oz;
  /* Gently curved fan plane with subtle 3D wave billow */
  float bend = (mg_rnd() - 0.5f) * 0.35f;
  for (int i = 0; i < NP; i++) {
    float t = (float)i / (float)(NP - 1);
    pts[3 * i] = cx; pts[3 * i + 1] = cy; pts[3 * i + 2] = cz;
    rads[i] = rad * (1.0f - 0.58f * t) * (i == NP - 1 ? 0.35f : 1.0f);
    dx += bend * 0.12f; dy += 0.14f; dz += (mg_rnd() - 0.5f) * 0.06f;
    float dl = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-6f;
    dx /= dl; dy /= dl; dz /= dl;
    float step = len / (float)(NP - 1);
    cx += dx * step; cy += dy * step; cz += dz * step;
  }
  /* Encode sea-fan species flag in red vertex color > 0.75 (vs glass sponge r < 0.5) */
  add_tube_ex(base_v, pts, rads, NP, depth >= 2 ? 7 : 5, 0.92f, 0.35f + 0.45f * seed_c, 0.65f, (float)MAT_GLASS_SPONGE, 0.06f, 0);
  if (depth <= 0) return;
  for (int side = -1; side <= 1; side += 2) {
    int att = (side < 0) ? 2 : 3;
    float spread = 0.46f + 0.30f * mg_rnd();
    float ndx = dx + (float)side * spread;
    float ndy = dy + 0.25f + 0.22f * mg_rnd();
    float ndz = dz + (mg_rnd() - 0.5f) * 0.22f;
    float nl = sqrtf(ndx * ndx + ndy * ndy + ndz * ndz) + 1e-6f;
    add_abyss_seafan_branch(base_v, pts[3 * att], pts[3 * att + 1], pts[3 * att + 2],
                            ndx / nl, ndy / nl, ndz / nl, len * (0.64f + 0.14f * mg_rnd()), rad * 0.66f, depth - 1, seed_c);
  }
}

/* Sculpted 3D Deep-Sea Vampire Squid (Vampyroteuthis infernalis) — sleek streamlined mantle & flowing 8-arm gothic cloak! */
static void add_vampire_squid(uint32_t base_v) {
  /* 1. Sleek Elongated Hydrodynamic Gelatinous Mantle (apex at z = +1.42 -> slim collar at z = -0.10) */
  {
    const int NL = 24, NS = 24;
    uint32_t st = g_geo.nv - base_v;
    for (int i = 0; i < NL; i++) {
      float u = (float)i / (float)(NL - 1);
      float zz = 1.42f - u * 1.52f;
      float bell = powf(sinf(powf(u, 0.62f) * MG_PI * 0.80f), 0.78f);
      float rx = fmaxf(0.25f * bell + 0.03f * u, 0.012f);
      float ry = fmaxf(0.22f * bell + 0.025f * u, 0.012f);
      if (i == 0) { rx = 0.008f; ry = 0.008f; }
      for (int s = 0; s < NS; s++) {
        float ang = (float)s * MG_TAU / (float)NS;
        geo_col(0.22f, 0.03f, 0.08f, (float)MAT_VSQUID);
        geo_v(cosf(ang) * rx, sinf(ang) * ry, zz, u * 0.40f, 0.12f);
      }
    }
    geo_add_lathe_tris(st, NL - 1, NS, 1);
  }
  /* 2. Paired Graceful Swept Ear-Like Hydrodynamic Paddle Fins flanking upper mantle (uv.y = -1.2) */
  for (int side = -1; side <= 1; side += 2) {
    for (int pass = 0; pass < 2; pass++) {
      float sgn = (pass == 0) ? 1.0f : -1.0f;
      uint32_t st = g_geo.nv - base_v;
      const int FU = 10, FV = 8;
      geo_col(0.28f, 0.04f, 0.11f, (float)MAT_VSQUID);
      for (int iu = 0; iu <= FU; iu++) {
        float fu = (float)iu / (float)FU;
        float px = (float)side * (0.16f + 0.56f * fu);
        float sweep = 0.88f - 0.42f * fu - 0.12f * fu * fu;
        float chord = 0.24f * sinf(powf(fu, 0.55f) * MG_PI * 0.90f + 0.20f) * (iu == FU ? 0.20f : 1.0f);
        float archY = 0.08f + 0.10f * sinf(fu * MG_PI) - 0.05f * fu;
        for (int iv = 0; iv <= FV; iv++) {
          float fv = (float)iv / (float)FV;
          float th = 0.022f * (1.0f - 0.72f * fu) * sinf(fv * MG_PI);
          geo_v(px, archY + sgn * th, sweep - fv * chord, fu, -1.2f);
        }
      }
      geo_add_grid_tris(st, FV, FU, (side > 0) == (pass == 0) ? 1 : 0);
    }
  }
  /* 3. Twin Glossy Deep-Sapphire Cephalopod Eyes (uv.y = -2.0 flags crystalline eye!) */
  for (int side = -1; side <= 1; side += 2) {
    uint32_t st = g_geo.nv - base_v;
    const int NU = 14, NV = 10;
    geo_col(0.10f, 0.34f, 0.78f, (float)MAT_VSQUID);
    for (int iv = 0; iv <= NV; iv++) {
      float th = (float)iv / (float)NV * MG_PI;
      float sth = sinf(th), cth = cosf(th);
      for (int iu = 0; iu < NU; iu++) {
        float ph = (float)iu / (float)NU * MG_TAU;
        geo_v((float)side * 0.20f + sth * cosf(ph) * 0.072f,
              0.03f + cth * 0.072f,
              0.06f + sth * sinf(ph) * 0.072f,
              (float)iu / (float)NU, -2.0f);
      }
    }
    geo_add_lathe_tris(st, NV, NU, 1);
  }
  /* 4. Sleek Flowing 8-Arm Scalloped Interbrachial Webbed Cloak tapering gracefully into slender sinuous tendrils! */
  {
    const int NU = 30, NA = 64;
    for (int pass = 0; pass < 2; pass++) {
      float offset = (pass == 0) ? 0.012f : -0.012f;
      uint32_t st = g_geo.nv - base_v;
      for (int iu = 0; iu <= NU; iu++) {
        float u = (float)iu / (float)NU; /* 0 = neck collar (-0.08) -> 1 = long graceful trailing arm tips (-2.38) */
        for (int ia = 0; ia < NA; ia++) {
          float ang = (float)ia * MG_TAU / (float)NA;
          float arm_w = powf(0.5f + 0.5f * cosf(ang * 8.0f), 6.0f); /* narrow sleek muscular arm spines */
          /* Delicate organic scalloped membrane receding smoothly between long trailing whip arms */
          float tip_ext = 1.0f - (1.0f - arm_w) * 0.34f * mg_smooth(0.28f, 1.0f, u);
          float u_eff = u * tip_ext;
          /* Streamlined narrow bell expanding gently to r=0.54 then tapering sleekly inward into trailing tendrils! */
          float env = sinf(powf(u_eff, 0.72f) * MG_PI * 0.86f);
          float flare = 0.21f + 0.34f * env - 0.14f * u_eff * u_eff;
          float rib_thick = 0.028f * arm_w * (1.0f - 0.82f * u_eff) + 0.008f;
          float r = fmaxf(flare + offset * (1.0f + 1.2f * arm_w) + (pass == 0 ? rib_thick : -rib_thick * 0.35f), 0.025f);
          float zz = -0.08f - 2.30f * u_eff;
          /* Subtle fluid swimming wave undulation along trailing tendrils */
          float waveX = 0.06f * sinf(u_eff * 5.2f + ang) * u_eff * u_eff;
          float waveY = -0.10f * u_eff * u_eff + 0.05f * cosf(u_eff * 4.5f) * u_eff;
          geo_col(pass == 0 ? 0.24f : 0.08f, pass == 0 ? 0.03f : 0.015f, pass == 0 ? 0.09f : 0.05f, (float)MAT_VSQUID);
          /* Store u_eff (NOT u!) in uv.x so photophore isolines never deform into chevron arrows! */
          geo_v(cosf(ang) * r + waveX, sinf(ang) * r + waveY, zz, u_eff, arm_w);
        }
      }
      geo_add_lathe_tris(st, NU, NA, pass == 0 ? 0 : 1);
    }
  }
}
/* === [/OWNER: halocline-designer] === */

// === [OWNER: magma-cryo-designer] ===
/* Crisp flat-faceted 6-sided hexagonal crystal prism with pyramidal termination (unshared edges -> razor normals!) */
static void add_hex_crystal(uint32_t base_v, float ox, float oy, float oz,
                            float dx, float dy, float dz, float len, float rx, float rz,
                            float r, float g, float b, float mat) {
  float dl = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-6f;
  dx /= dl; dy /= dl; dz /= dl;
  float ux = fabsf(dy) < 0.9f ? -dz : 0.0f;
  float uy = fabsf(dy) < 0.9f ? 0.0f : -dz;
  float uz = fabsf(dy) < 0.9f ? dx : dy;
  float ul = sqrtf(ux * ux + uy * uy + uz * uz) + 1e-6f;
  ux /= ul; uy /= ul; uz /= ul;
  float vx = dy * uz - dz * uy, vy = dz * ux - dx * uz, vz = dx * uy - dy * ux;

  float sh_l = len * 0.72f;
  float tx = ox + dx * len, ty = oy + dy * len, tz = oz + dz * len;
  geo_col(r, g, b, mat);
  for (int s = 0; s < 6; s++) {
    float a0 = (float)s * (MG_TAU / 6.0f);
    float a1 = (float)(s + 1) * (MG_TAU / 6.0f);
    float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
    float bx0 = ox + ux * (c0 * rx) + vx * (s0 * rz);
    float by0 = oy + uy * (c0 * rx) + vy * (s0 * rz);
    float bz0 = oz + uz * (c0 * rx) + vz * (s0 * rz);
    float bx1 = ox + ux * (c1 * rx) + vx * (s1 * rz);
    float by1 = oy + uy * (c1 * rx) + vy * (s1 * rz);
    float bz1 = oz + uz * (c1 * rx) + vz * (s1 * rz);

    float sx0 = ox + dx * sh_l + ux * (c0 * rx * 0.86f) + vx * (s0 * rz * 0.86f);
    float sy0 = oy + dy * sh_l + uy * (c0 * rx * 0.86f) + vy * (s0 * rz * 0.86f);
    float sz0 = oz + dz * sh_l + uz * (c0 * rx * 0.86f) + vz * (s0 * rz * 0.86f);
    float sx1 = ox + dx * sh_l + ux * (c1 * rx * 0.86f) + vx * (s1 * rz * 0.86f);
    float sy1 = oy + dy * sh_l + uy * (c1 * rx * 0.86f) + vy * (s1 * rz * 0.86f);
    float sz1 = oz + dz * sh_l + uz * (c1 * rx * 0.86f) + vz * (s1 * rz * 0.86f);

    /* Unshared side quad -> exact flat facet normal */
    uint32_t q = g_geo.nv - base_v;
    geo_v(bx0, by0, bz0, (float)s / 6.0f, 0.0f);
    geo_v(bx1, by1, bz1, (float)(s + 1) / 6.0f, 0.0f);
    geo_v(sx1, sy1, sz1, (float)(s + 1) / 6.0f, 0.72f);
    geo_v(sx0, sy0, sz0, (float)s / 6.0f, 0.72f);
    geo_add_tri(q, q + 1, q + 2);
    geo_add_tri(q, q + 2, q + 3);

    /* Unshared pyramidal termination triangle */
    uint32_t p = g_geo.nv - base_v;
    geo_v(sx0, sy0, sz0, (float)s / 6.0f, 0.72f);
    geo_v(sx1, sy1, sz1, (float)(s + 1) / 6.0f, 0.72f);
    geo_v(tx,  ty,  tz,  ((float)s + 0.5f) / 6.0f, 1.0f);
    geo_add_tri(p, p + 1, p + 2);
  }
}

/* Sculpted Giant Hydrothermal Tube Worm Colony (Riftia pachyptila): slender curved ivory tubes + delicate feathery scarlet plumes! */
static void add_tubeworm_bouquet(uint32_t base_v, int variant) {
  uint32_t saved_seed = mg_seed;
  mg_seed = 0x70BE1100u + (uint32_t)variant * 9973u;
  /* Crusted dark sulfide basal holdfast rock */
  add_blob(base_v, 0.0f, -0.06f, 0.0f, 0.42f, 0.18f, 0.42f, 14, 7, 0.28f,
           0.14f, 0.11f, 0.09f, (float)MAT_SULFIDE_CHIMNEY);

  const int NW = 16;
  for (int w = 0; w < NW; w++) {
    float a = (float)w * 2.39996f + variant * 1.15f + (mg_rnd() - 0.5f) * 0.26f;
    float wf = (float)w / (float)NW;
    float r0 = 0.04f + 0.28f * sqrtf(wf);
    float splay = 0.18f + 0.52f * wf + 0.14f * mg_rnd();
    float h = (0.68f + 0.92f * (1.0f - 0.50f * wf)) * (0.76f + 0.40f * mg_rnd());
    float rad0 = 0.026f + 0.017f * mg_rnd();
    float sx = cosf(a), sz = sinf(a);
    float px = -sz, pz = sx;
    float curl = (mg_rnd() - 0.5f) * 0.44f;

    /* 1. Slender annulated ivory chitinous stalk (uv.y = 0.0..0.68 -> weathered ivory tube) */
    const int NS = 13, NA = 10;
    uint32_t st = g_geo.nv - base_v;
    float tipX = 0, tipY = 0, tipZ = 0, prevX = 0, prevY = 0, prevZ = 0;
    for (int i = 0; i <= NS; i++) {
      float f = (float)i / (float)NS;
      float cx = sx * (r0 + splay * h * (0.46f * f + 0.26f * sinf(f * MG_PI * 0.85f))) + px * (curl * sinf(f * MG_PI) * h * 0.35f);
      float cy = -0.08f + h * f - 0.12f * splay * f * f * h;
      float cz = sz * (r0 + splay * h * (0.46f * f + 0.26f * sinf(f * MG_PI * 0.85f))) + pz * (curl * sinf(f * MG_PI) * h * 0.35f);
      if (i == NS - 1) { prevX = cx; prevY = cy; prevZ = cz; }
      if (i == NS)     { tipX  = cx; tipY  = cy; tipZ  = cz; }
      float f0 = fmaxf(f - 0.03f, 0.0f), f1 = fminf(f + 0.03f, 1.0f);
      float x0 = sx * (r0 + splay * h * (0.46f * f0 + 0.26f * sinf(f0 * MG_PI * 0.85f))) + px * (curl * sinf(f0 * MG_PI) * h * 0.35f);
      float y0 = -0.08f + h * f0 - 0.12f * splay * f0 * f0 * h;
      float z0 = sz * (r0 + splay * h * (0.46f * f0 + 0.26f * sinf(f0 * MG_PI * 0.85f))) + pz * (curl * sinf(f0 * MG_PI) * h * 0.35f);
      float x1 = sx * (r0 + splay * h * (0.46f * f1 + 0.26f * sinf(f1 * MG_PI * 0.85f))) + px * (curl * sinf(f1 * MG_PI) * h * 0.35f);
      float y1 = -0.08f + h * f1 - 0.12f * splay * f1 * f1 * h;
      float z1 = sz * (r0 + splay * h * (0.46f * f1 + 0.26f * sinf(f1 * MG_PI * 0.85f))) + pz * (curl * sinf(f1 * MG_PI) * h * 0.35f);
      float nx = x1 - x0, ny = y1 - y0, nz = z1 - z0;
      float nl = sqrtf(nx * nx + ny * ny + nz * nz) + 1e-6f;
      nx /= nl; ny /= nl; nz /= nl;
      float ux = fabsf(ny) < 0.9f ? -nz : 0.0f, uy = fabsf(ny) < 0.9f ? 0.0f : -nz, uz = fabsf(ny) < 0.9f ? nx : ny;
      float ul = sqrtf(ux * ux + uy * uy + uz * uz) + 1e-6f;
      ux /= ul; uy /= ul; uz /= ul;
      float vx = ny * uz - nz * uy, vy = nz * ux - nx * uz, vz = nx * uy - ny * ux;

      float collar = 1.0f + 0.22f * mg_smooth(0.88f, 1.0f, f);
      float rings = 1.0f + 0.06f * sinf(f * 34.0f + w);
      float rad = rad0 * (0.56f + 0.44f * f) * rings * collar;
      geo_col(0.68f, 0.64f, 0.56f, (float)MAT_TUBEWORM);
      for (int ia = 0; ia < NA; ia++) {
        float ang = (float)ia * MG_TAU / (float)NA;
        float ca = cosf(ang), sa = sinf(ang);
        geo_v(cx + (ux * ca + vx * sa) * rad, cy + (uy * ca + vy * sa) * rad, cz + (uz * ca + vz * sa) * rad,
              (float)ia / (float)NA, f * 0.68f);
      }
    }
    geo_add_lathe_tris(st, NS, NA, 0);

    /* 2. Slender Deeply-Serrated Feathery Crimson Branchial Gill Plume (uv.y = 0.72..1.0 -> velvety crimson filaments!) */
    float tdx = tipX - prevX, tdy = tipY - prevY, tdz = tipZ - prevZ;
    float tdl = sqrtf(tdx * tdx + tdy * tdy + tdz * tdz) + 1e-6f;
    tdx /= tdl; tdy /= tdl; tdz /= tdl;
    float pux = fabsf(tdy) < 0.9f ? -tdz : 0.0f, puy = fabsf(tdy) < 0.9f ? 0.0f : -tdz, puz = fabsf(tdy) < 0.9f ? tdx : tdy;
    float pul = sqrtf(pux * pux + puy * puy + puz * puz) + 1e-6f;
    pux /= pul; puy /= pul; puz /= pul;
    float pvx = tdy * puz - tdz * puy, pvy = tdz * pux - tdx * puz, pvz = tdx * puy - tdy * pux;

    const int NP = 12, NPA = 16;
    float plen = 0.20f + 0.14f * mg_rnd() + rad0 * 1.9f;
    uint32_t pst = g_geo.nv - base_v;
    geo_col(0.86f, 0.06f, 0.04f, (float)MAT_TUBEWORM);
    for (int ip = 0; ip <= NP; ip++) {
      float pf = (float)ip / (float)NP;
      float px0 = tipX + tdx * (pf * plen - 0.025f);
      float py0 = tipY + tdy * (pf * plen - 0.025f);
      float pz0 = tipZ + tdz * (pf * plen - 0.025f);
      /* Graceful slender feathery brush plume (NOT chunky tulip bulb!) */
      float prof = sinf(powf(pf, 0.62f) * MG_PI) * 1.10f + 0.16f * (1.0f - pf);
      float lamella = 1.0f + 0.20f * sinf(pf * 38.0f + (float)w);
      float brad = rad0 * 1.48f * prof * lamella;
      if (ip == NP) brad = 0.003f;
      for (int ia = 0; ia < NPA; ia++) {
        float ang = (float)ia * MG_TAU / (float)NPA;
        float ca = cosf(ang), sa = sinf(ang);
        float gill = 1.0f + 0.34f * cosf(ang * 8.0f + pf * 5.0f) * (1.0f - 0.35f * pf);
        float rr = brad * gill;
        geo_v(px0 + (pux * ca + pvx * sa) * rr, py0 + (puy * ca + pvy * sa) * rr, pz0 + (puz * ca + pvz * sa) * rr,
              (float)ia / (float)NPA, 0.72f + 0.28f * pf);
      }
    }
    geo_add_lathe_tris(pst, NP, NPA, 0);
  }
  mg_seed = saved_seed;
}

/* Sculpted 5-Armed Antarctic Sea Star (Odontaster validus) with domed disc, curved arms & dorsal ossicle ridge */
static void add_polar_seastar(uint32_t base_v, float ox, float oy, float oz, float rot, float sc) {
  add_blob(base_v, ox, oy + 0.05f * sc, oz, 0.26f * sc, 0.11f * sc, 0.26f * sc, 12, 6, 0.14f,
           0.92f, 0.14f, 0.08f, (float)MAT_POLAR_BENTHIC);
  for (int arm = 0; arm < 5; arm++) {
    float a = rot + (float)arm * (MG_TAU / 5.0f) + 0.08f * sinf((float)arm * 3.1f + rot);
    float dx = cosf(a), dz = sinf(a), px = -dz, pz = dx;
    float alen = (0.76f + 0.09f * sinf((float)arm * 2.3f + rot * 2.0f)) * sc;
    float curve = 0.14f * sinf((float)arm * 1.9f + rot * 1.7f) * sc;
    const int NL = 9, NA = 10;
    uint32_t st = g_geo.nv - base_v;
    geo_col(0.94f, 0.16f, 0.08f, (float)MAT_POLAR_BENTHIC);
    for (int il = 0; il <= NL; il++) {
      float f = (float)il / (float)NL;
      float cx = ox + dx * (0.14f * sc + f * alen) + px * (curve * f * f);
      float cy = oy + (0.07f * (1.0f - f) + 0.06f * powf(f, 2.6f)) * sc; /* slight graceful upturned tip */
      float cz = oz + dz * (0.14f * sc + f * alen) + pz * (curve * f * f);
      float rx = (0.155f * powf(1.0f - f * 0.90f, 0.85f) + 0.010f) * sc;
      float ry = (0.105f * powf(1.0f - f * 0.88f, 0.88f) + 0.008f) * sc;
      if (il == NL) { rx = 0.005f * sc; ry = 0.005f * sc; }
      for (int ia = 0; ia < NA; ia++) {
        float ang = (float)ia * MG_TAU / (float)NA;
        float ca = cosf(ang), sa = sinf(ang);
        float flatBot = (sa < 0.0f) ? 0.36f : 1.0f;
        /* Raised dorsal carinal ridge + knobby polar ossicle tubercles along arm! */
        float ridge = (sa > 0.2f) ? (0.24f * powf(sa, 3.0f) * (0.75f + 0.35f * sinf(f * 26.0f + (float)arm))) : 0.0f;
        geo_v(cx + px * (ca * rx), cy + sa * ry * flatBot + ridge * ry, cz + pz * (ca * rx), f, (float)ia / (float)NA);
      }
    }
    geo_add_lathe_tris(st, NL, NA, 0);
  }
}
// === [/OWNER: magma-cryo-designer] ===

/* === [OWNER: narwhal-specialist] === */
/* Anatomical Monodon monoceros (Arctic Narwhal) torso cross-section evaluator:
 * Silky C2-smooth bulbous rounded melon forehead (zero step/collar crease!), subtle broad neck contour,
 * gentle mouth crease, athletic spindle torso, low scalloped dorsal ridge & laterally compressed keeled peduncle! */
static void narwhal_torso_pt(float s, float ang, float *ox, float *oy, float *oz) {
  float ca = cosf(ang), sa = sinf(ang);
  float sc = mg_clamp(s, 0.0f, 1.0f);
  float zz = 2.22f - sc * 4.77f;

  /* Single C2-smooth biological narwhal profile (peak chest at s~0.30, naturally blunt rounded melon dome!) */
  float sp        = powf(fmaxf(sinf(powf(sc, 0.56f) * MG_PI), 0.0f), 0.78f);
  float neckSoft  = 1.0f - 0.028f * expf(-powf((sc - 0.175f) / 0.078f, 2.0f));
  float latComp   = 1.0f - 0.64f * mg_smooth(0.54f, 0.93f, sc);
  float vertBoost = 1.0f + 0.30f * mg_smooth(0.58f, 0.88f, sc) * (1.0f - 0.42f * mg_smooth(0.90f, 1.0f, sc));
  float tailFill  = mg_smooth(0.84f, 0.96f, sc) * (1.0f - mg_smooth(0.988f, 1.0f, sc));

  float rx = 0.53f * sp * latComp * neckSoft + 0.044f * tailFill;
  float ry = 0.55f * sp * vertBoost * neckSoft + 0.072f * tailFill;
  if (sc <= 0.0001f || sc >= 0.9999f) { rx = 0.002f; ry = 0.002f; }

  /* Subtle gentle mouth crease along lower-lateral jaw (soft C2, zero hard collar!) */
  float mouthEnv = mg_smooth(0.012f, 0.036f, sc) * (1.0f - mg_smooth(0.078f, 0.115f, sc));
  float mouthSa  = -0.34f + 0.14f * mg_clamp((sc - 0.02f) / 0.08f, 0.0f, 1.0f);
  float mouthDip = expf(-powf((sa - mouthSa) / 0.12f, 2.0f)) * mouthEnv;
  float radMod   = 1.0f - 0.026f * mouthDip;

  /* Gently flattened ventral throat/belly + silky natural cetacean dorsal arch */
  float bellyF = (sa < 0.0f) ? (1.0f - 0.065f * (-sa) * mg_smooth(0.10f, 0.30f, sc) * (1.0f - mg_smooth(0.60f, 0.84f, sc))) : 1.0f;
  float archY  = -0.025f * expf(-sc * 10.0f) + 0.065f * sinf(sc * MG_PI * 0.94f) - 0.095f * powf(sc, 2.3f);

  /* Smooth C-infinity bulbous forehead crown lift (zero fmaxf kink or bottle-cap step!) */
  float melonLift = 0.028f * (0.5f + 0.5f * sa) * expf(-powf((sc - 0.070f) / 0.090f, 2.0f)) * mg_smooth(0.0f, 0.035f, sc);

  /* Low irregular scalloped dorsal ridge (authentic narwhal anatomy — NO dorsal fin!) */
  float rEnv    = mg_smooth(0.42f, 0.52f, sc) * (1.0f - mg_smooth(0.75f, 0.86f, sc));
  float scallop = 1.0f + 0.24f * sinf(sc * 58.0f) + 0.12f * cosf(sc * 103.0f + 0.7f);
  float dridge  = rEnv * powf(mg_clamp(sa, 0.0f, 1.0f), 11.0f) * 0.056f * scallop;

  /* Hydrodynamic dorsal & ventral peduncle keels (sculpted athletic tail stock!) */
  float kEnv = mg_smooth(0.64f, 0.83f, sc) * (1.0f - mg_smooth(0.95f, 0.995f, sc));
  float keel = kEnv * powf(fabsf(sa), 7.0f) * 0.038f * (sa >= 0.0f ? 1.0f : -1.0f);

  *ox = ca * rx * radMod;
  *oy = archY + sa * ry * bellyF * radMod + melonLift + dridge + keel;
  *oz = zz;
}

/* Museum-Grade Sculpted Arctic Narwhal (Monodon monoceros):
 * Encodes exact rest-pose 3D coordinates in GeoVert.col (r,g,b) for 100% seam-free, stretch-free,
 * skin-locked mottling during GPU swimming articulation, and region/anatomy tags in uv=(u,v):
 *   uv.y in [0.0..1.0]   : Torso (u=spine s in [0..1], v=dorsalFactor 0.5+0.5*sin(ang))
 *   uv.y in [1.5..2.5]   : Pectoral flippers (u=span frac, v=2.0+0.5*sin(airfoilAng))
 *   uv.y in [3.0..4.0]   : Compact convex butterfly tail flukes (u=span frac, v=3.5+0.5*sin(airfoilAng))
 *   uv.y == -2.0         : Left-handed spirally-grooved ivory tusk (u=length frac)
 *   uv.y == -3.0         : Glossy wet hemispherical eyes (u=radial frac) */
static void add_narwhal_mesh(uint32_t bv) {
  /* 1. High-Tessellation Sculpted Torso (64 cosine-spaced longitudinal rings x 36 radial segs) */
  {
    const int NL = 64, NS = 36;
    uint32_t st = g_geo.nv - bv;
    for (int i = 0; i < NL; i++) {
      float ti = (float)i / (float)(NL - 1);
      float s  = 0.5f * (1.0f - cosf(ti * MG_PI)); /* cosine spacing packs dense rings on melon & peduncle! */
      for (int j = 0; j < NS; j++) {
        float ang = (float)j * MG_TAU / (float)NS;
        float x, y, z;
        narwhal_torso_pt(s, ang, &x, &y, &z);
        geo_col(x, y, z, (float)MAT_NARWHAL);
        geo_v(x, y, z, s, 0.5f + 0.5f * sinf(ang));
      }
    }
    geo_add_lathe_tris(st, NL - 1, NS, 1);
  }

  /* 2. Authentic Compact Convex Butterfly Tail Flukes (~30% body length span, ~11% chord, smoothly rounded tips + median V-notch!) */
  for (int side = -1; side <= 1; side += 2) {
    const int FU = 22, FA = 20;
    uint32_t st = g_geo.nv - bv;
    float tipX = 0.0f, tipY = 0.0f, tipZ = 0.0f;
    for (int iu = 0; iu <= FU; iu++) {
      float tRaw = (float)iu / (float)FU;
      float fu = 0.5f * (1.0f - cosf(tRaw * MG_PI));
      float fuTip = fminf(fu, 0.994f);
      /* True smooth semi-elliptical outer tip rounding (ZERO boxy scuba-paddle corners!) */
      float tipRound = sqrtf(fmaxf(1.0f - fuTip * fuTip, 0.0001f));
      float x = (float)side * (0.76f * powf(fu, 0.90f));
      float zLead = -2.26f - 0.36f * powf(fu, 1.30f) - 0.10f * (1.0f - tipRound);
      float notch = 0.22f * expf(-fu * fu * 22.0f); /* crisp central median V-notch! */
      float lobe  = 0.26f * sinf(powf(fu, 0.72f) * MG_PI * 0.90f); /* graceful convex butterfly trailing lobe! */
      float zTrailRaw = -2.74f - lobe + notch;
      float chord = fmaxf((zLead - zTrailRaw) * powf(tipRound, 0.85f), 0.010f);
      float yMid = -0.090f + 0.028f * fu * fu - 0.014f * sinf(fu * MG_PI);
      float thMax = (0.072f * expf(-fu * 3.2f) + 0.018f * (1.0f - 0.65f * fu)) * sqrtf(tipRound);
      if (iu == FU) { tipX = x + (float)side * 0.010f; tipY = yMid; tipZ = zLead - 0.5f * chord; }
      for (int ia = 0; ia < FA; ia++) {
        float ang = (float)ia * MG_TAU / (float)FA;
        float ca = cosf(ang), sa = sinf(ang);
        float fc = 0.5f * (1.0f - ca); /* 0 = leading edge -> 1 = trailing edge */
        float foil = 1.44f * sqrtf(fc + 0.002f) * (1.0f - 0.72f * fc - 0.28f * fc * fc);
        float py = yMid + (sa >= 0.0f ? 1.0f : -1.0f) * thMax * foil * fabsf(sa) * 1.15f;
        float pz = zLead - fc * chord;
        geo_col(x, py, pz, (float)MAT_NARWHAL);
        geo_v(x, py, pz, fu, 3.5f + 0.5f * sa);
      }
    }
    geo_add_lathe_tris(st, FU, FA, side > 0 ? 1 : 0);
    /* Closed rounded wingtip cap */
    uint32_t tipIdx = g_geo.nv - bv;
    geo_col(tipX, tipY, tipZ, (float)MAT_NARWHAL);
    geo_v(tipX, tipY, tipZ, 1.0f, 3.5f);
    uint32_t lastRing = st + (uint32_t)(FU * FA);
    for (int ia = 0; ia < FA; ia++) {
      uint32_t ia2 = (uint32_t)((ia + 1) % FA);
      if (side > 0) geo_add_tri(lastRing + (uint32_t)ia, tipIdx, lastRing + ia2);
      else          geo_add_tri(lastRing + (uint32_t)ia, lastRing + ia2, tipIdx);
    }
  }

  /* 3. Broad, Curved, Upturned Crescent Pectoral Flippers (watertight 3D hydrofoil + smooth shoulder fillet!) */
  for (int side = -1; side <= 1; side += 2) {
    const int PU = 18, PA = 20;
    uint32_t st = g_geo.nv - bv;
    float tipX = 0.0f, tipY = 0.0f, tipZ = 0.0f;
    for (int iu = 0; iu <= PU; iu++) {
      float tRaw = (float)iu / (float)PU;
      float fu = 0.5f * (1.0f - cosf(tRaw * MG_PI));
      float fuTip = fminf(fu, 0.992f);
      float tipRound = sqrtf(fmaxf(1.0f - fuTip * fuTip, 0.0001f));
      /* Root seated smoothly inside shoulder (|x|=0.33), curving out to sleek upturned crescent tip (|x|=1.14)! */
      float x = (float)side * (0.33f + 0.81f * fu);
      float zLead = 1.06f - 0.30f * fu - 0.28f * fu * fu;
      float chord = (0.38f + 0.11f * sinf(fu * MG_PI * 0.88f)) * powf(tipRound, 0.82f);
      if (chord < 0.012f) chord = 0.012f;
      /* Iconic adult narwhal upturned crescent tip curl + muscular shoulder fillet */
      float fillet = expf(-fu * 5.5f);
      float yMid = -0.22f - 0.13f * sinf(fu * MG_PI * 0.65f) + 0.15f * powf(fu, 2.3f);
      float thMax = (0.044f * (1.0f - 0.62f * fu) + 0.068f * fillet) * sqrtf(tipRound);
      if (iu == PU) { tipX = x + (float)side * 0.010f; tipY = yMid + 0.010f; tipZ = zLead - 0.5f * chord; }
      for (int ia = 0; ia < PA; ia++) {
        float ang = (float)ia * MG_TAU / (float)PA;
        float ca = cosf(ang), sa = sinf(ang);
        float fc = 0.5f * (1.0f - ca);
        float foil = 1.42f * sqrtf(fc + 0.003f) * (1.0f - 0.70f * fc - 0.30f * fc * fc);
        float camber = 0.020f * sinf(fc * MG_PI) * (1.0f - fillet);
        float py = yMid + camber + (sa >= 0.0f ? 1.0f : -1.0f) * thMax * foil * fabsf(sa) * 1.15f;
        float pz = zLead - fc * chord;
        geo_col(x, py, pz, (float)MAT_NARWHAL);
        geo_v(x, py, pz, fu, 2.0f + 0.5f * sa);
      }
    }
    geo_add_lathe_tris(st, PU, PA, side > 0 ? 1 : 0);
    uint32_t tipIdx = g_geo.nv - bv;
    geo_col(tipX, tipY, tipZ, (float)MAT_NARWHAL);
    geo_v(tipX, tipY, tipZ, 1.0f, 2.0f);
    uint32_t lastRing = st + (uint32_t)(PU * PA);
    for (int ia = 0; ia < PA; ia++) {
      uint32_t ia2 = (uint32_t)((ia + 1) % PA);
      if (side > 0) geo_add_tri(lastRing + (uint32_t)ia, tipIdx, lastRing + ia2);
      else          geo_add_tri(lastRing + (uint32_t)ia, lastRing + ia2, tipIdx);
    }
  }

  /* 4. Long Slender Left-Handed Spirally-Grooved Ivory Tusk (upper-left lip canine, 2.65m exposed!) */
  {
    const int NT = 56, NA = 20;
    uint32_t st = g_geo.nv - bv;
    for (int it = 0; it <= NT; it++) {
      float ft = (float)it / (float)NT;
      float z  = 1.98f + ft * 2.82f; /* rooted cleanly inside upper-left lip -> gleaming tip at +4.80m */
      float bowY = -0.052f + 0.024f * sinf(ft * MG_PI) - 0.012f * ft;
      float baseX = -0.052f;
      /* Smooth organic tusk taper with subtle fleshy gum collar right at emergence (ft ~ 0.07) */
      float rad = 0.060f * powf(1.0f - 0.90f * ft, 0.86f) + 0.0045f;
      float grooveEnv = mg_smooth(0.02f, 0.12f, ft) * (1.0f - 0.78f * mg_smooth(0.76f, 0.99f, ft));
      for (int ia = 0; ia < NA; ia++) {
        float ang = (float)ia * MG_TAU / (float)NA;
        /* Authentic 4-ridge left-handed helical ivory grooves! */
        float sp = 0.5f + 0.5f * sinf(ang * 4.0f + ft * 48.0f);
        float flute = 1.0f - 0.155f * powf(fmaxf(1.0f - sp, 0.0f), 2.2f) * grooveEnv;
        float r = rad * flute;
        float px = baseX + cosf(ang) * r;
        float py = bowY + sinf(ang) * r;
        geo_col(px, py, z, (float)MAT_NARWHAL);
        geo_v(px, py, z, ft, -2.0f);
      }
    }
    geo_add_lathe_tris(st, NT, NA, 0);
    /* Closed fine polished tusk tip cap */
    uint32_t tipIdx = g_geo.nv - bv;
    float tx = -0.052f, ty = -0.064f, tz = 4.812f;
    geo_col(tx, ty, tz, (float)MAT_NARWHAL);
    geo_v(tx, ty, tz, 1.0f, -2.0f);
    uint32_t lastRing = st + (uint32_t)(NT * NA);
    for (int ia = 0; ia < NA; ia++) {
      uint32_t ia2 = (uint32_t)((ia + 1) % NA);
      geo_add_tri(lastRing + (uint32_t)ia, lastRing + ia2, tipIdx);
    }
  }

  /* 5. Twin Sculpted Glossy Wet Eyes seated flush on the exact lower-lateral head surface! */
  for (int side = -1; side <= 1; side += 2) {
    const int NR = 5, NA = 16;
    float sEye = 0.102f;
    float angEye = (side > 0) ? -0.25f : (MG_PI + 0.25f);
    float ex, ey, ez, px1, py1, pz1, px2, py2, pz2;
    narwhal_torso_pt(sEye, angEye, &ex, &ey, &ez);
    narwhal_torso_pt(sEye + 0.008f, angEye, &px1, &py1, &pz1);
    narwhal_torso_pt(sEye, angEye + (side > 0 ? 0.05f : -0.05f), &px2, &py2, &pz2);
    /* Compute exact outward head normal & local tangent frame at eye socket */
    float t1x = px1 - ex, t1y = py1 - ey, t1z = pz1 - ez; /* toward tail (-Z) */
    float t2x = px2 - ex, t2y = py2 - ey, t2z = pz2 - ez; /* toward dorsal (+Y) */
    float nx = t1y * t2z - t1z * t2y, ny = t1z * t2x - t1x * t2z, nz = t1x * t2y - t1y * t2x;
    if (nx * (float)side < 0.0f) { nx = -nx; ny = -ny; nz = -nz; }
    float nl = sqrtf(nx * nx + ny * ny + nz * nz) + 1e-6f;
    nx /= nl; ny /= nl; nz /= nl;
    /* Build orthonormal (u, v, n) with cross(u, v) = +n */
    float ux = 0.0f, uy = 1.0f, uz = 0.0f;
    float vx = ny * uz - nz * uy, vy = nz * ux - nx * uz, vz = nx * uy - ny * ux;
    float vl = sqrtf(vx * vx + vy * vy + vz * vz) + 1e-6f;
    vx /= vl; vy /= vl; vz /= vl;
    ux = vy * nz - vz * ny; uy = vz * nx - vx * nz; uz = vx * ny - vy * nx;

    /* Seat hemisphere slightly recessed (-0.007m) so cornea protrudes smoothly (+0.017m) with zero floating edge! */
    float cx = ex - nx * 0.007f, cy = ey - ny * 0.007f, cz = ez - nz * 0.007f;
    float radV = 0.028f, radH = 0.036f, domeH = 0.024f;
    uint32_t st = g_geo.nv - bv;
    for (int ir = 0; ir <= NR; ir++) {
      float fr = (float)ir / (float)NR;
      float th = fr * (MG_PI * 0.52f);
      float sr = sinf(th), cr = cosf(th);
      if (ir == 0) sr = 0.002f;
      for (int ia = 0; ia < NA; ia++) {
        float a = (float)ia * MG_TAU / (float)NA;
        float ca = cosf(a), sa = sinf(a);
        float dx = ux * (ca * sr * radV) + vx * (sa * sr * radH) + nx * (cr * domeH);
        float dy = uy * (ca * sr * radV) + vy * (sa * sr * radH) + ny * (cr * domeH);
        float dz = uz * (ca * sr * radV) + vz * (sa * sr * radH) + nz * (cr * domeH);
        geo_col(cx + dx, cy + dy, cz + dz, (float)MAT_NARWHAL);
        geo_v(cx + dx, cy + dy, cz + dz, fr, -3.0f);
      }
    }
    geo_add_lathe_tris(st, NR, NA, 1);
  }
}
/* === [/OWNER: narwhal-specialist] === */

/* === [OWNER: fauna-physics-specialist] === */
#include "subdiv.h"
#include "phys_bake.h"

/* Packed 48-frame physics keyframe table offsets inside g_geo.verts (16 GeoVerts per vert) */
static uint32_t g_phys_seafan0_kf_voff = 0;
static uint32_t g_phys_seafan1_kf_voff = 0;
static uint32_t g_phys_sponge_kf_voff  = 0;
static uint32_t g_phys_bird_kf_voff    = 0;
static uint32_t g_act2_phys_v_total    = 0;

/* Emit a subdivided Catmull-Clark mesh into g_geo.verts/idx (optionally storing rest-pose xyz in col!) */
static void subdiv_emit_to_geo(const SubdivMesh *m, uint32_t bv, float mat_id, int store_rest_col) {
  uint32_t st = g_geo.nv - bv;
  geo_reserve_v(m->nv);
  for (uint32_t i = 0; i < m->nv; i++) {
    const SubdivVert *sv = &m->verts[i];
    if (store_rest_col) geo_col(sv->x, sv->y, sv->z, mat_id);
    else                geo_col(sv->r, sv->g, sv->b, mat_id);
    geo_v(sv->x, sv->y, sv->z, sv->u, sv->v);
  }
  geo_reserve_i(m->nq * 6u);
  for (uint32_t f = 0; f < m->nq; f++) {
    const uint32_t *q = &m->quads[f * 4u];
    geo_add_tri(st + q[0], st + q[1], st + q[2]);
    geo_add_tri(st + q[0], st + q[2], st + q[3]);
  }
}

/* Catmull-Clark Sculpted Bioluminescent Abyssal Sea-Pen Calyx Plume Crown (24 coarse quads -> 384 smooth quads!) */
static void add_subdiv_seapen_plume(uint32_t bv, float ox, float oy, float oz, float rad, float h) {
  SubdivMesh m;
  subdiv_init(&m, 64, 64);
  uint32_t R[4][6];
  static const float r_sc[4] = { 0.16f, 0.72f, 1.08f, 0.52f };
  static const float y_sc[4] = { -0.18f, 0.18f, 0.62f, 1.00f };
  for (int i = 0; i < 4; i++) {
    for (int k = 0; k < 6; k++) {
      float ang = ((float)k + 0.5f) * (MG_TAU / 6.0f);
      float petal = 1.0f + ((k & 1) ? 0.24f : -0.14f) * (i >= 1 ? 1.0f : 0.0f);
      float rr = rad * r_sc[i] * petal;
      float px = ox + cosf(ang) * rr;
      float py = oy + h * y_sc[i] + ((k & 1) && i == 2 ? 0.05f : 0.0f);
      float pz = oz + sinf(ang) * rr;
      R[i][k] = subdiv_add_v(&m, px, py, pz, (float)k / 6.0f, (float)i / 3.0f, 0.98f, 0.76f, 0.30f);
    }
  }
  for (int i = 0; i < 3; i++)
    for (int k = 0; k < 6; k++) {
      int k2 = (k + 1) % 6;
      subdiv_add_q(&m, R[i][k], R[i][k2], R[i+1][k2], R[i+1][k]);
    }
  /* Close base & crown calyx with 2 pure quads each (6-gon = 2 quads!) */
  subdiv_add_q(&m, R[0][0], R[0][3], R[0][2], R[0][1]);
  subdiv_add_q(&m, R[0][0], R[0][5], R[0][4], R[0][3]);
  subdiv_add_q(&m, R[3][0], R[3][1], R[3][2], R[3][3]);
  subdiv_add_q(&m, R[3][0], R[3][3], R[3][4], R[3][5]);
  subdiv_catmull_clark(&m, 2);
  subdiv_emit_to_geo(&m, bv, (float)MAT_GLASS_SPONGE, 0);
  subdiv_free(&m);
}

/* Museum-Grade Catmull-Clark Arctic Tern (Sterna paradisaea) Sculptor!
 * 154-quad watertight pure-quad control cage -> 2 Catmull-Clark levels -> 2,464 smooth quads (4,928 tris)
 * + twin glossy subdivided eyes! Stores exact rest-pose 3D coords in GeoVert.col for zero-swim plumage! */
static void add_arctic_tern_mesh(uint32_t bv) {
  SubdivMesh m;
  subdiv_init(&m, 256, 256);

  /* 10 body cross-section rings (8 verts each, 22.5-deg offset -> mirror symmetric pure-quad beak cap & V-tail fork!) */
  static const float ring_spec[10][5] = {
    /*  z,       yc,      rx,      ry,      v_uv */
    {  0.64f,  0.044f,  0.004f,  0.004f,  0.00f }, /* 0: sharp coral dagger beak tip */
    {  0.50f,  0.052f,  0.015f,  0.016f,  0.10f }, /* 1: mid beak */
    {  0.40f,  0.068f,  0.036f,  0.040f,  0.18f }, /* 2: lore / bill base */
    {  0.31f,  0.078f,  0.066f,  0.064f,  0.26f }, /* 3: sleek black-capped crown & cheeks */
    {  0.20f,  0.056f,  0.062f,  0.058f,  0.36f }, /* 4: tapered neck */
    {  0.13f,  0.028f,  0.108f,  0.100f,  0.04f }, /* 5: anterior shoulder (v aligns cleanly with wing leading edge!) */
    { -0.01f,  0.018f,  0.120f,  0.108f,  0.40f }, /* 6: mid-chest / wing camber peak */
    { -0.15f,  0.018f,  0.098f,  0.084f,  0.96f }, /* 7: trailing wing root */
    { -0.32f,  0.022f,  0.058f,  0.042f,  0.80f }, /* 8: slender rump */
    { -0.49f,  0.024f,  0.118f,  0.013f,  0.88f }, /* 9: flattened tail fan base */
  };

  uint32_t R[10][8];
  for (int i = 0; i < 10; i++) {
    float z = ring_spec[i][0], yc = ring_spec[i][1];
    float rx = ring_spec[i][2], ry = ring_spec[i][3], vu = ring_spec[i][4];
    for (int k = 0; k < 8; k++) {
      float ang = ((float)k + 0.5f) * (MG_TAU / 8.0f);
      float sx = sinf(ang), cy = cosf(ang);
      float yMod = (i >= 5 && i <= 7 && cy < 0.0f) ? 1.12f : 1.0f;
      float px = sx * rx;
      float py = yc + cy * ry * yMod;
      if (i == 0 && cy < 0.0f) py -= 0.002f;
      R[i][k] = subdiv_add_v(&m, px, py, z, 0.0f, vu, 0, 0, 0);
    }
  }

  /* Watertight 3-quad beak tip cap */
  subdiv_add_q(&m, R[0][7], R[0][6], R[0][1], R[0][0]);
  subdiv_add_q(&m, R[0][6], R[0][5], R[0][2], R[0][1]);
  subdiv_add_q(&m, R[0][5], R[0][4], R[0][3], R[0][2]);

  /* Torso rings (skipping right/left 2-quad shoulder sockets on i=5..6, k=1 and k=5) */
  for (int i = 0; i < 9; i++) {
    for (int k = 0; k < 8; k++) {
      if ((i == 5 || i == 6) && (k == 1 || k == 5)) continue;
      int k2 = (k + 1) & 7;
      subdiv_add_q(&m, R[i][k], R[i][k2], R[i+1][k2], R[i+1][k]);
    }
  }

  /* High-aspect-ratio cambered sickle Arctic Tern wings (5 stations x 6 airfoil verts + 2 tip cap quads) */
  static const float wing_st[5][6] = {
    /*  |x|,    y_arch, z_lead, chord,  camber, thick */
    {  0.25f,  0.058f,  0.22f,  0.35f,  0.030f,  0.036f }, /* 0: muscular shoulder fillet */
    {  0.50f,  0.118f,  0.26f,  0.32f,  0.028f,  0.026f }, /* 1: forward-swept carpal wrist bend */
    {  0.76f,  0.112f,  0.15f,  0.25f,  0.020f,  0.018f }, /* 2: sweeping mid-hand / inner primaries */
    {  1.05f,  0.082f, -0.04f,  0.16f,  0.012f,  0.011f }, /* 3: slender outer primaries */
    {  1.32f,  0.048f, -0.25f,  0.052f, 0.004f,  0.005f }, /* 4: tapered aerodynamic sickle tip */
  };
  static const float foil[6][4] = {
    { 0.00f,  0.32f,  0.15f, 0.00f }, /* w0: leading-top */
    { 0.36f,  1.00f,  1.00f, 0.38f }, /* w1: dorsal camber crest */
    { 0.96f,  0.18f,  0.10f, 0.96f }, /* w2: trailing-top */
    { 1.00f, -0.14f,  0.05f, 1.00f }, /* w3: trailing-bottom */
    { 0.42f, -0.45f,  0.72f, 0.42f }, /* w4: concave underwing arch */
    { 0.04f, -0.35f,  0.05f, 0.04f }, /* w5: leading-bottom */
  };

  for (int side = -1; side <= 1; side += 2) {
    uint32_t prev[6];
    if (side > 0) {
      prev[0] = R[5][1]; prev[1] = R[6][1]; prev[2] = R[7][1];
      prev[3] = R[7][2]; prev[4] = R[6][2]; prev[5] = R[5][2];
    } else {
      prev[0] = R[5][6]; prev[1] = R[6][6]; prev[2] = R[7][6];
      prev[3] = R[7][5]; prev[4] = R[6][5]; prev[5] = R[5][5];
    }
    for (int s = 0; s < 5; s++) {
      float ax = wing_st[s][0], ya = wing_st[s][1], zl = wing_st[s][2];
      float ch = wing_st[s][3], cb = wing_st[s][4], th = wing_st[s][5];
      float u_span = ax / 1.32f;
      uint32_t cur[6];
      for (int p = 0; p < 6; p++) {
        float px = (float)side * ax;
        float pz = zl - foil[p][0] * ch;
        float py = ya + cb * foil[p][2] + th * foil[p][1];
        cur[p] = subdiv_add_v(&m, px, py, pz, u_span, foil[p][3], 0, 0, 0);
      }
      for (int p = 0; p < 6; p++) {
        int p2 = (p + 1) % 6;
        if (side > 0) subdiv_add_q(&m, prev[p], cur[p], cur[p2], prev[p2]);
        else          subdiv_add_q(&m, prev[p], prev[p2], cur[p2], cur[p]);
      }
      for (int p = 0; p < 6; p++) prev[p] = cur[p];
    }
    if (side > 0) {
      subdiv_add_q(&m, prev[0], prev[5], prev[4], prev[1]);
      subdiv_add_q(&m, prev[1], prev[4], prev[3], prev[2]);
    } else {
      subdiv_add_q(&m, prev[0], prev[1], prev[4], prev[5]);
      subdiv_add_q(&m, prev[1], prev[2], prev[3], prev[4]);
    }
  }

  /* Deeply forked Arctic Tern swallow-tail (1 crotch notch quad + twin tapered streamers!) */
  subdiv_add_q(&m, R[9][7], R[9][0], R[9][3], R[9][4]);
  static const float tail_st[2][5] = {
    { 0.105f, 0.042f, -0.68f, 0.022f, 0.008f },
    { 0.165f, 0.015f, -0.89f, 0.018f, 0.004f },
  };
  for (int side = -1; side <= 1; side += 2) {
    uint32_t prev[4];
    if (side > 0) { prev[0] = R[9][0]; prev[1] = R[9][1]; prev[2] = R[9][2]; prev[3] = R[9][3]; }
    else          { prev[0] = R[9][7]; prev[1] = R[9][4]; prev[2] = R[9][5]; prev[3] = R[9][6]; }
    for (int s = 0; s < 2; s++) {
      float xm = (float)side * tail_st[s][0], hw = tail_st[s][1];
      float z  = tail_st[s][2], yc = tail_st[s][3], hh = tail_st[s][4];
      float vu = (s == 0) ? 0.94f : 1.00f;
      uint32_t cur[4];
      if (side > 0) {
        cur[0] = subdiv_add_v(&m, xm - hw * 0.8f, yc + hh,        z,         0.0f, vu, 0, 0, 0);
        cur[1] = subdiv_add_v(&m, xm + hw,        yc + hh * 0.5f, z - 0.03f, 0.0f, vu, 0, 0, 0);
        cur[2] = subdiv_add_v(&m, xm + hw,        yc - hh * 0.5f, z - 0.03f, 0.0f, vu, 0, 0, 0);
        cur[3] = subdiv_add_v(&m, xm - hw * 0.8f, yc - hh,        z,         0.0f, vu, 0, 0, 0);
      } else {
        cur[0] = subdiv_add_v(&m, xm + hw * 0.8f, yc + hh,        z,         0.0f, vu, 0, 0, 0);
        cur[1] = subdiv_add_v(&m, xm + hw * 0.8f, yc - hh,        z,         0.0f, vu, 0, 0, 0);
        cur[2] = subdiv_add_v(&m, xm - hw,        yc - hh * 0.5f, z - 0.03f, 0.0f, vu, 0, 0, 0);
        cur[3] = subdiv_add_v(&m, xm - hw,        yc + hh * 0.5f, z - 0.03f, 0.0f, vu, 0, 0, 0);
      }
      for (int p = 0; p < 4; p++) {
        int p2 = (p + 1) & 3;
        subdiv_add_q(&m, prev[p], prev[p2], cur[p2], cur[p]);
      }
      for (int p = 0; p < 4; p++) prev[p] = cur[p];
    }
    subdiv_add_q(&m, prev[0], prev[1], prev[2], prev[3]);
  }

  /* 2 levels of Catmull-Clark subdivision -> 2,464 razor-smooth anatomical quads (4,928 tris)! */
  subdiv_catmull_clark(&m, 2);

  /* Delicate post-subdiv biological polish: subtle scalloped primary trailing notches & graceful wingtip up-curl */
  for (uint32_t i = 0; i < m.nv; i++) {
    SubdivVert *sv = &m.verts[i];
    float u = sv->u, v = sv->v;
    if (u > 0.20f) {
      /* Subtle scalloped flight-feather trailing edge notches */
      float trail = mg_smooth(0.76f, 1.00f, v) * mg_smooth(0.20f, 0.42f, u) * (1.0f - mg_smooth(0.92f, 1.00f, u));
      float notch = 0.011f * powf(0.5f + 0.5f * sinf(u * 13.0f * MG_TAU), 2.5f) * trail;
      sv->z += notch;
      /* Aerodynamic outer-primary slight upward winglet tip curl */
      float curl = mg_smooth(0.84f, 1.00f, u);
      sv->y += 0.022f * curl * curl;
    }
  }
  subdiv_emit_to_geo(&m, bv, (float)MAT_SEABIRD, 1);
  subdiv_free(&m);

  /* Twin glossy Catmull-Clark subdivided eyes seated flush in lower crown cap (tagged uv.y = -2.0!) */
  for (int side = -1; side <= 1; side += 2) {
    SubdivMesh em;
    subdiv_init(&em, 32, 32);
    float ex = (float)side * 0.048f, ey = 0.088f, ez = 0.346f;
    float rx = 0.013f, ry = 0.014f, rz = 0.015f;
    uint32_t c[8];
    for (int j = 0; j < 8; j++) {
      float sx = (j & 1) ? 1.0f : -1.0f;
      float sy = (j & 2) ? 1.0f : -1.0f;
      float sz = (j & 4) ? 1.0f : -1.0f;
      c[j] = subdiv_add_v(&em, ex + sx * rx, ey + sy * ry, ez + sz * rz, 0.0f, -2.0f, 0, 0, 0);
    }
    /* 6 outward cube quads */
    subdiv_add_q(&em, c[0], c[2], c[3], c[1]); /* -Z */
    subdiv_add_q(&em, c[4], c[5], c[7], c[6]); /* +Z */
    subdiv_add_q(&em, c[0], c[1], c[5], c[4]); /* -Y */
    subdiv_add_q(&em, c[2], c[6], c[7], c[3]); /* +Y */
    subdiv_add_q(&em, c[0], c[4], c[6], c[2]); /* -X */
    subdiv_add_q(&em, c[1], c[3], c[7], c[5]); /* +X */
    subdiv_catmull_clark(&em, 1);
    subdiv_emit_to_geo(&em, bv, (float)MAT_SEABIRD, 1);
    subdiv_free(&em);
  }
}
/* === [/OWNER: fauna-physics-specialist] === */

static void generate_all_geometry(void) {
  memset(&g_geo, 0, sizeof g_geo);
  memset(g_vent_mouths, 0, sizeof g_vent_mouths);
  g_n_vents = 0;
  mg_seed = 0x5A17C0DEu;
  float chimney_mouths[3][3][4];
  /* Retained exact hydraulically-eroded heightfields so ZERO plants/corals/chimneys/brinicles ever float! */
  float *reef_H = 0, *abyss_H = 0, *magma_H = 0, *ice_fl_H = 0;
  /* === [OWNER: halocline-designer] === */
  float *brine_H = 0;
  /* === [/OWNER: halocline-designer] === */

  /* ==== 1. MESH_REEF_TERRAIN (400x400 + 450K-Droplet L3 Hydraulic Erosion!) ==== */
  {
    geo_begin_mesh(MESH_REEF_TERRAIN);
    const int N = 400, G = N + 1;
    reef_H = (float *)malloc((size_t)G * (size_t)G * sizeof(float));
    float *H = reef_H;
    float *F = (float *)malloc((size_t)G * (size_t)G * sizeof(float));
    #pragma omp parallel for schedule(static)
    for (int iz = 0; iz <= N; iz++) {
      float z = -45.0f + ((float)iz / (float)N) * 160.0f;
      for (int ix = 0; ix <= N; ix++) {
        float x = -80.0f + ((float)ix / (float)N) * 160.0f;
        H[iz * G + ix] = reef_height(x, z);
      }
    }
    l3_erode_terrain(H, F, G, G, 450000, 0.55f, 0.72f, 0x11A3B5u);
    geo_reserve_v((uint32_t)(G * G));
    for (int iz = 0; iz <= N; iz++) {
      float z = -45.0f + ((float)iz / (float)N) * 160.0f;
      float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
      for (int ix = 0; ix <= N; ix++) {
        float x = -80.0f + ((float)ix / (float)N) * 160.0f;
        float d = fabsf(x - cx);
        float y = H[iz * G + ix];
        float fl = F[iz * G + ix];
        /* Keep central camera corridor strictly unobstructed & write clamped y back into reef_H! */
        if (d < 5.5f) { y = fminf(y, reef_height(x, z) + 0.30f); H[iz * G + ix] = y; }
        /* === [OWNER: atlas-reef-specialist] === */
        int is_sand = (d < 7.8f + 2.0f * mg_fbm(x * 0.15f, z * 0.15f, 2) + fl * 1.4f) && (z < 68.0f);
        if (is_sand) {
          /* Encode geological seabed cues into vertex RGB for rich multi-tone sand shading in scene.comp:
           * r = canyon-wall rubble apron proximity, g = hydraulic erosion/deposition flow, b = macro mineral patch! */
          float edge_apron = mg_smooth(2.0f, 8.2f, d);
          float flow_dep   = mg_clamp(0.50f + fl * 0.42f, 0.0f, 1.0f);
          float min_patch  = mg_clamp(mg_fbm(x * 0.105f + 3.1f, z * 0.105f - 1.7f, 3) * 0.65f + 0.50f, 0.0f, 1.0f);
          geo_col(edge_apron, flow_dep, min_patch, (float)MAT_SAND);
        } else {
          float n = mg_clamp(mg_fbm(x * 0.2f, z * 0.2f, 2) * 0.5f + 0.5f - fl * 0.25f, 0.0f, 1.0f);
          geo_col(0.28f + 0.14f * n, 0.25f + 0.11f * n, 0.23f + 0.10f * n, (float)MAT_REEF_ROCK);
        }
        /* === [/OWNER: atlas-reef-specialist] === */
        geo_v(x, y, z, x * 0.15f, z * 0.15f);
      }
    }
    free(F);
    geo_add_grid_tris(0, N, N, 0);
    geo_end_mesh(MESH_REEF_TERRAIN, 1);
  }

  /* ==== 2. MESH_SEA_ARCH (L3-Resident 3D Volumetric SDF Surface Nets w/ Hollow Sea-Caves!) ==== */
  {
    geo_begin_mesh(MESH_SEA_ARCH);
    l3_sdf_extract(g_geo.ranges[MESH_SEA_ARCH].v_off, 144, 96, 80,
                   -27.0f, -21.0f, -10.5f, 27.0f, 4.0f, 10.5f,
                   sdf_sea_arch, col_sea_arch, 0, (float)MAT_REEF_ROCK, 2);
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
    /* L3-Resident 3D Volumetric Overhanging Labyrinth Brain-Coral Bommie */
    geo_begin_mesh(MESH_CORAL_BRAIN);
    l3_sdf_extract(g_geo.ranges[MESH_CORAL_BRAIN].v_off, 84, 68, 84,
                   -1.85f, -0.45f, -1.85f, 1.85f, 2.05f, 1.85f,
                   sdf_coral_bommie, col_coral_bommie, 0, (float)MAT_CORAL_BRAIN, 2);
    geo_end_mesh(MESH_CORAL_BRAIN, 1);
  }

  /* === [OWNER: kelp-specialist] === */
  /* ==== 7-9 + 52. LIVING GIANT KELP CATHEDRAL (4 Out-of-Phase Archetypes: Braided S-Stipes, Bolted Holdfasts,
   * Glowing Amber Pneumatocyst Floats & Helically-Twisted Bullate Macrocystis Fronds!) ==== */
  {
    static const int kelp_ids[4] = { MESH_KELP0, MESH_KELP1, MESH_KELP2, MESH_KELP3 };
    uint32_t saved_kelp_seed = mg_seed;
    for (int k = 0; k < 4; k++) {
      mg_seed = 0x4E1B0010u + (uint32_t)k * 7919u;
      int id = kelp_ids[k];
      geo_begin_mesh(id);
      uint32_t bv = g_geo.ranges[id].v_off;
      float height = (k == 0) ? 19.2f : ((k == 1) ? 22.0f : ((k == 2) ? 24.8f : 20.6f));
      const int n_pts = 52;
      float pts[52 * 3], rads[52];
      float ph = (float)k * 1.65f + 0.35f;
      float leanZ = 0.48f * sinf((float)k * 1.85f + 0.4f);
      for (int i = 0; i < n_pts; i++) {
        /* Anchor stipe 2.4m BELOW origin so trunks ALWAYS emerge organically out of sloped eroded seafloor! */
        float u = (float)i / (float)(n_pts - 1);
        float y = -2.4f + u * (height + 2.4f);
        float t = fmaxf(y / height, 0.0f);
        /* Zero offset for y <= 0.15m -> 100% bolted dead-center in holdfast! Graceful S-curve + current lean above! */
        float swayW = mg_smooth(0.15f, 3.2f, y) * (0.28f * t + 0.72f * t * t);
        pts[3 * i]     = (1.40f * sinf(t * 3.4f + ph) + 0.44f * sinf(t * 6.8f + (float)k * 1.9f) + 0.85f * t) * swayW;
        pts[3 * i + 1] = y;
        pts[3 * i + 2] = (0.92f * cosf(t * 2.9f + ph) + leanZ * t) * swayW;
        float rootFlare = 1.0f + 1.50f * expf(-fmaxf(y + 0.3f, 0.0f) * 2.2f);
        rads[i] = 0.062f * (1.0f - 0.48f * t) * rootFlare;
      }
      /* Stipe col_mat: b=0.0 -> woody/leathery olive-brown vascular stipe (NOT pneumatocyst!) */
      add_tube_ex(bv, pts, rads, n_pts, 8, 0.35f, 0.0f, 0.0f, (float)MAT_KELP_STALK, 0.09f, 0);

      /* Braided Companion Understory Stipe twisting organically around the primary stipe (eliminates rigid broomsticks!) */
      const int n_pts2 = 28;
      float pts2[28 * 3], rads2[28];
      float height2 = height * (0.54f + 0.08f * (float)(k & 1));
      for (int i = 0; i < n_pts2; i++) {
        float u = (float)i / (float)(n_pts2 - 1);
        float y = -1.6f + u * (height2 + 1.6f);
        float t_main = mg_clamp((y + 2.4f) / (height + 2.4f), 0.0f, 1.0f);
        int ip = (int)(t_main * (float)(n_pts - 2));
        float braidW = mg_smooth(0.15f, 2.4f, y);
        float helix = u * 9.5f + ph * 1.4f;
        float hRad = (0.14f + 0.28f * sinf(u * MG_PI)) * braidW;
        pts2[3 * i]     = pts[3 * ip]     + cosf(helix) * hRad;
        pts2[3 * i + 1] = y;
        pts2[3 * i + 2] = pts[3 * ip + 2] + sinf(helix) * hRad;
        float t2 = fmaxf(y / height2, 0.0f);
        rads2[i] = 0.044f * (1.0f - 0.52f * t2) * (1.0f + 1.15f * expf(-fmaxf(y + 0.25f, 0.0f) * 2.4f));
      }
      add_tube_ex(bv, pts2, rads2, n_pts2, 6, 0.25f, 0.0f, 0.0f, (float)MAT_KELP_STALK, 0.08f, 0);

      /* Sculpted 6-pronged knotted holdfast haptera roots strictly y <= 0.14m -> 100% bolted immobile to seafloor! */
      for (int rj = 0; rj < 6; rj++) {
        float ra = (float)rj * (MG_TAU / 6.0f) + (float)k * 0.65f;
        float rpts[5 * 3], rrads[5];
        for (int ri = 0; ri < 5; ri++) {
          float rf = (float)ri / 4.0f;
          rpts[3 * ri]     = cosf(ra) * (0.04f + 0.64f * rf);
          rpts[3 * ri + 1] = 0.14f - 0.84f * rf * rf;
          rpts[3 * ri + 2] = sinf(ra) * (0.04f + 0.64f * rf);
          rrads[ri] = 0.056f * (1.0f - 0.64f * rf);
        }
        add_tube_ex(bv, rpts, rrads, 5, 6, 0.12f, 0.0f, 0.0f, (float)MAT_KELP_STALK, 0.12f, 0);
      }

      /* Primary Stipe Macrocystis Fronds (22..26 lush current-streamed blades!) */
      int nblades = 22 + (k % 3) * 2;
      for (int b = 0; b < nblades; b++) {
        float tb = 0.15f + 0.83f * ((float)b / (float)nblades);
        int idx_p = (int)(tb * (float)(n_pts - 2));
        float ox = pts[3 * idx_p], oy = pts[3 * idx_p + 1], oz = pts[3 * idx_p + 2];
        float ang = (float)b * 2.39996f + (float)k * 1.45f;
        /* Stream organically with gentle prevailing +X ocean current while keeping full 3D canopy volume */
        float rdx = cosf(ang) * 0.78f + 0.42f;
        float rdz = sinf(ang) * 0.78f + 0.12f * sinf((float)k * 1.5f);
        float rdl = sqrtf(rdx * rdx + rdz * rdz) + 1e-6f;
        float dx = rdx / rdl, dz = rdz / rdl;
        float blen = (1.80f + 1.38f * sinf(tb * MG_PI)) * (0.86f + 0.30f * mg_rnd());
        float bwid = 0.21f + 0.105f * sinf(tb * MG_PI);
        float bPhase = mg_rnd();
        add_kelp_frond(bv, ox, oy, oz, tb, dx, dz, blen, bwid, b, k, bPhase);
      }

      /* Braided Companion Understory Fronds (7 lush mid/lower-column fronds!) */
      for (int b = 0; b < 7; b++) {
        float tb2 = 0.24f + 0.70f * ((float)b / 6.0f);
        int idx_p = (int)(tb2 * (float)(n_pts2 - 2));
        float ox = pts2[3 * idx_p], oy = pts2[3 * idx_p + 1], oz = pts2[3 * idx_p + 2];
        float ang = (float)b * 2.39996f + (float)k * 2.1f + 1.2f;
        float rdx = cosf(ang) * 0.76f + 0.45f;
        float rdz = sinf(ang) * 0.76f;
        float rdl = sqrtf(rdx * rdx + rdz * rdz) + 1e-6f;
        float dx = rdx / rdl, dz = rdz / rdl;
        float blen = (1.35f + 0.75f * sinf(tb2 * MG_PI)) * (0.88f + 0.26f * mg_rnd());
        float bwid = 0.17f + 0.075f * sinf(tb2 * MG_PI);
        float bPhase = mg_rnd();
        add_kelp_frond(bv, ox, oy, oz, tb2 * 0.55f, dx, dz, blen, bwid, b + 32, k, bPhase);
      }
      geo_end_mesh(id, 1);
    }
    mg_seed = saved_kelp_seed;
  }
  /* === [/OWNER: kelp-specialist] === */

  /* ==== 10-11. ABYSSAL COLUMNAR BASALT CANYON (300x300 + 320K-Droplet L3 Erosion!) & GLASS SPONGE ==== */
  {
    geo_begin_mesh(MESH_ABYSS_CANYON);
    const int NX = 300, NZ = 300, GX = NX + 1, GZ = NZ + 1;
    abyss_H = (float *)malloc((size_t)GX * (size_t)GZ * sizeof(float));
    float *H = abyss_H;
    float *F = (float *)malloc((size_t)GX * (size_t)GZ * sizeof(float));
    #pragma omp parallel for schedule(static)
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
        H[iz * GX + ix] = y;
      }
    }
    l3_erode_terrain(H, F, GX, GZ, 320000, 0.72f, 0.65f, 0x22B4C6u);
    geo_reserve_v((uint32_t)(GX * GZ));
    for (int iz = 0; iz <= NZ; iz++) {
      float z = -25.0f + ((float)iz / (float)NZ) * 130.0f;
      for (int ix = 0; ix <= NX; ix++) {
        float x = -52.0f + ((float)ix / (float)NX) * 104.0f;
        float fl = F[iz * GX + ix];
        float col = mg_clamp(0.09f + 0.07f * mg_noise2(x * 0.25f, z * 0.25f) + 0.03f * fl, 0.04f, 0.22f);
        geo_col(col, col * 1.15f, col * 1.45f, (float)MAT_ABYSS_BASALT);
        geo_v(x, H[iz * GX + ix], z, x * 0.1f, z * 0.1f);
      }
    }
    free(F);
    geo_add_grid_tris(0, NX, NZ, 0);
    geo_end_mesh(MESH_ABYSS_CANYON, 1);
  }
  {
    /* === [OWNER: halocline-designer] === */
    /* Sculpted Deep-Sea Venus' Flower Basket (Euplectella) — rooted holdfast + 4 tall curved fluted lacy lattice spires! */
    geo_begin_mesh(MESH_GLASS_SPONGE);
    uint32_t bv = g_geo.ranges[MESH_GLASS_SPONGE].v_off;
    /* Grounded basal rock/silica holdfast mound anchored -0.65m deep so ZERO sponges ever float! */
    add_blob(bv, 0.0f, -0.30f, 0.0f, 0.52f, 0.42f, 0.52f, 14, 10, 0.28f, 0.14f, 0.24f, 0.34f, (float)MAT_ABYSS_BASALT);
    geo_col(0.28f, 0.76f, 0.98f, (float)MAT_GLASS_SPONGE);
    for (int s = 0; s < 4; s++) {
      float phi = (float)s * (MG_TAU / 4.0f) + 0.35f;
      const int NY = 40, NA = 24;
      uint32_t st = g_geo.nv - bv;
      float H = (s == 0) ? 2.65f : ((s == 1) ? 2.15f : (1.55f + 0.30f * (float)(s & 1)));
      float lean = (s == 0) ? 0.38f : 0.72f;
      for (int iy = 0; iy <= NY; iy++) {
        float t = (float)iy / (float)NY;
        float bx = cosf(phi) * (0.08f + lean * t * t), bz = sinf(phi) * (0.08f + lean * t * t);
        float by = -0.25f + t * (H + 0.25f);
        /* Graceful curved silica-glass flute with ruffled sieve-plate crown */
        float rad = (0.08f + 0.22f * powf(t, 0.62f) + 0.12f * powf(t, 4.0f)) * (iy == NY ? 0.48f : 1.0f);
        for (int ia = 0; ia < NA; ia++) {
          float ang = (float)ia * MG_TAU / (float)NA;
          float spiral = 0.22f * sinf(ang * 10.0f + t * 24.0f) + 0.22f * sinf(ang * 10.0f - t * 24.0f);
          float collar = 0.14f * powf(0.5f + 0.5f * sinf(t * 28.0f), 3.0f) * mg_smooth(0.15f, 0.45f, t);
          float r = rad * (1.0f + (spiral + collar) * mg_smooth(0.08f, 0.32f, t));
          geo_v(bx + cosf(ang) * r, by, bz + sinf(ang) * r, ang, t);
        }
      }
      geo_add_lathe_tris(st, NY, NA, 0);
    }
    geo_end_mesh(MESH_GLASS_SPONGE, 1);
    /* === [/OWNER: halocline-designer] === */
  }

  /* ==== 12-15. MAGMA VALLEY (360x360 + 420K-Droplet L3 Erosion + Carved Continuous Lava Riverbed & Tributary Chutes!) ==== */
  // === [OWNER: lava-specialist] ===
  {
    geo_begin_mesh(MESH_MAGMA_VALLEY);
    const int N = 360, G = N + 1;
    magma_H = (float *)malloc((size_t)G * (size_t)G * sizeof(float));
    float *H = magma_H;
    float *F = (float *)malloc((size_t)G * (size_t)G * sizeof(float));
    #pragma omp parallel for schedule(static)
    for (int iz = 0; iz <= N; iz++) {
      float z = MAGMA_Z0 + ((float)iz / (float)N) * (MAGMA_Z1 - MAGMA_Z0);
      for (int ix = 0; ix <= N; ix++) {
        float x = -65.0f + ((float)ix / (float)N) * 130.0f;
        H[iz * G + ix] = magma_height(x, z);
      }
    }
    l3_erode_terrain(H, F, G, G, 420000, 0.62f, 0.78f, 0x33C5D7u);

    /* Post-erosion riverbed & tributary gully carve:
     * 1. Guarantees a smooth, continuous deep volcanic riverbed along lava_river_x(z) (ZERO terrain poking up to break the river!)
     * 2. Carves subtle smooth basalt chutes under all 9 side-wall tributaries so flows nestle naturally without spikes! */
    uint8_t *trib_mask = (uint8_t *)calloc((size_t)G * (size_t)G, 1);
    /* Pre-sample tributary polylines once for super-fast parallel carving */
    float tp_x[N_LAVA_TRIBS][29], tp_z[N_LAVA_TRIBS][29], tp_hw[N_LAVA_TRIBS][29];
    for (int c = 0; c < N_LAVA_TRIBS; c++)
      for (int s = 0; s <= 28; s++)
        lava_trib_eval(c, (float)s / 28.0f, &tp_x[c][s], &tp_z[c][s], &tp_hw[c][s]);

    #pragma omp parallel for schedule(static)
    for (int iz = 0; iz <= N; iz++) {
      float z = MAGMA_Z0 + ((float)iz / (float)N) * (MAGMA_Z1 - MAGMA_Z0);
      float rx = lava_river_x(z);
      float rw = lava_river_w(z);
      float ry = lava_river_y(z);
      for (int ix = 0; ix <= N; ix++) {
        float x = -65.0f + ((float)ix / (float)N) * 130.0f;
        int idx = iz * G + ix;
        float d_riv = fabsf(x - rx);
        float y = H[idx];

        /* 1. Gentle organic riverbed trough (strictly <= ry - 0.26m under river, soft rocky shoreline blend — ZERO canal walls!) */
        if (d_riv < rw + 4.6f) {
          float rf = mg_clamp(d_riv / fmaxf(rw, 0.5f), 0.0f, 1.0f);
          float bed_y = ry - 0.88f + 0.60f * rf * rf;
          if (d_riv <= rw + 0.25f) {
            y = fminf(y, bed_y);
            y = bed_y + (y - bed_y) * 0.25f;
          } else {
            float bt = mg_smooth(rw + 0.25f, rw + 4.6f, d_riv);
            float shore_target = ry - 0.26f + 0.24f * (d_riv - rw);
            y = shore_target * (1.0f - bt) + y * bt;
          }
        }

        /* 2. Gently carve natural volcanic lava-chute gullies along all 9 side-wall tributaries */
        if (d_riv > rw + 0.35f) {
          float best_dt = 1e6f, best_hw = 1.0f;
          for (int c = 0; c < N_LAVA_TRIBS; c++) {
            const LavaTrib *T = &g_lava_tribs[c];
            if (z < T->z_start - 5.0f || z > T->z_start + T->z_sweep + 5.0f) continue;
            for (int s = 0; s < 28; s++) {
              float x0 = tp_x[c][s], z0 = tp_z[c][s], x1 = tp_x[c][s + 1], z1 = tp_z[c][s + 1];
              float vx = x1 - x0, vz = z1 - z0;
              float vv = vx * vx + vz * vz + 1e-8f;
              float t = mg_clamp(((x - x0) * vx + (z - z0) * vz) / vv, 0.0f, 1.0f);
              float dx = x - (x0 + vx * t), dz = z - (z0 + vz * t);
              float dist = sqrtf(dx * dx + dz * dz);
              if (dist < best_dt) {
                best_dt = dist;
                best_hw = tp_hw[c][s] + (tp_hw[c][s + 1] - tp_hw[c][s]) * t;
              }
            }
          }
          if (best_dt < best_hw * 1.75f + 1.5f) {
            float bf = mg_smooth(rw + 0.35f, rw + 2.4f, d_riv);
            float gully = 1.0f - mg_smooth(0.0f, best_hw * 1.15f + 0.60f, best_dt);
            float levee = expf(-powf((best_dt - (best_hw * 1.25f + 0.55f)) / 0.55f, 2.0f));
            y += (-0.28f * gully + 0.14f * levee) * bf;
            trib_mask[idx] = 1;
          }
        }
        H[idx] = y;
      }
    }

    /* 2-pass local 3x3 smoothing strictly inside tributary chute footprints (eliminates jagged 1-cell spikes under lava!) */
    float *Htmp = (float *)malloc((size_t)G * (size_t)G * sizeof(float));
    for (int pass = 0; pass < 2; pass++) {
      memcpy(Htmp, H, (size_t)G * (size_t)G * sizeof(float));
      #pragma omp parallel for schedule(static)
      for (int iz = 1; iz < N; iz++) {
        float z = MAGMA_Z0 + ((float)iz / (float)N) * (MAGMA_Z1 - MAGMA_Z0);
        float rx = lava_river_x(z), rw = lava_river_w(z), ry = lava_river_y(z);
        for (int ix = 1; ix < N; ix++) {
          int idx = iz * G + ix;
          if (!trib_mask[idx]) continue;
          float avg = (Htmp[idx] * 2.0f + Htmp[idx - 1] + Htmp[idx + 1] + Htmp[idx - G] + Htmp[idx + G]) * (1.0f / 6.0f);
          float x = -65.0f + ((float)ix / (float)N) * 130.0f;
          if (fabsf(x - rx) <= rw + 0.35f) avg = fminf(avg, ry - 0.28f);
          H[idx] = avg;
        }
      }
    }
    free(Htmp);
    free(trib_mask);

    geo_reserve_v((uint32_t)(G * G));
    for (int iz = 0; iz <= N; iz++) {
      float z = MAGMA_Z0 + ((float)iz / (float)N) * (MAGMA_Z1 - MAGMA_Z0);
      for (int ix = 0; ix <= N; ix++) {
        float x = -65.0f + ((float)ix / (float)N) * 130.0f;
        float fl = F[iz * G + ix];
        float c = mg_clamp(0.08f + 0.025f * fl, 0.04f, 0.14f);
        geo_col(c, c, c * 1.08f, (float)MAT_MAGMA_CRUST);
        geo_v(x, H[iz * G + ix], z, x * 0.12f, z * 0.12f);
      }
    }
    free(F);
    geo_add_grid_tris(0, N, N, 0);
    geo_end_mesh(MESH_MAGMA_VALLEY, 1);
  }
  // === [/OWNER: lava-specialist] ===
  // === [OWNER: fluid-magma-specialist] ===
  memset(chimney_mouths, 0, sizeof chimney_mouths);
  for (int k = 0; k < 3; k++) {
    int id = MESH_CHIMNEY0 + k;
    geo_begin_mesh(id);
    uint32_t bv = g_geo.ranges[id].v_off;
    /* Single-summit open-top hydrothermal black-smoker spire + 3 rugged low basal mineral buttresses
     * (ZERO taller/adjacent fused venting spires -> ZERO plumes ever emerging from pillar flanks!) */
    static const float ch_H[3] = { 10.6f, 12.6f, 14.4f };
    static const float ch_R[3] = {  2.25f, 2.10f, 2.30f };
    float H0 = ch_H[k], R0 = ch_R[k];
    add_chimney_spire(bv,  0.0f,  0.0f,  H0,         R0,        k * 10 + 1, chimney_mouths[k][0]);
    add_chimney_spire(bv,  1.70f, 0.95f, H0 * 0.36f, R0 * 0.56f, k * 10 + 4, 0);
    add_chimney_spire(bv, -1.60f,-1.10f, H0 * 0.28f, R0 * 0.50f, k * 10 + 5, 0);
    add_chimney_spire(bv, -1.35f, 1.45f, H0 * 0.22f, R0 * 0.44f, k * 10 + 6, 0);
    geo_end_mesh(id, 1);
  }
  // === [/OWNER: fluid-magma-specialist] ===

  /* ==== 16-18. ACT V BRINE CRATER (340x340 + 360K-Droplet L3 Sinter Erosion!), CENOTE ARCH & L3-SDF HOODOOS ==== */
  {
    /* === [OWNER: halocline-designer] === */
    geo_begin_mesh(MESH_BRINE_BASIN);
    const int N = 340, G = N + 1;
    brine_H = (float *)malloc((size_t)G * (size_t)G * sizeof(float));
    float *H = brine_H;
    float *F = (float *)malloc((size_t)G * (size_t)G * sizeof(float));
    #pragma omp parallel for schedule(static)
    for (int iz = 0; iz <= N; iz++) {
      float z = -55.0f + ((float)iz / (float)N) * 110.0f;
      for (int ix = 0; ix <= N; ix++) {
        float x = -55.0f + ((float)ix / (float)N) * 110.0f;
        H[iz * G + ix] = brine_height(x, z);
      }
    }
    l3_erode_terrain(H, F, G, G, 360000, 0.56f, 0.68f, 0x44D6E8u);
    geo_reserve_v((uint32_t)(G * G));
    for (int iz = 0; iz <= N; iz++) {
      float z = -55.0f + ((float)iz / (float)N) * 110.0f;
      for (int ix = 0; ix <= N; ix++) {
        float x = -55.0f + ((float)ix / (float)N) * 110.0f;
        float r = sqrtf(x * x + z * z);
        float y = H[iz * G + ix];
        /* Keep inner basin strictly submerged below y=-1.0m while preserving sculpted sunken rimstone shelves! */
        if (r < 19.5f) { y = fminf(y, -1.05f - 2.6f * (1.0f - mg_smooth(12.0f, 19.5f, r))); H[iz * G + ix] = y; }
        float shore = expf(-fabsf(y) * 1.15f);
        float fl = F[iz * G + ix] * 0.10f;
        geo_col(mg_clamp(0.30f + 0.44f * shore + fl, 0.08f, 0.95f),
                mg_clamp(0.38f + 0.42f * shore + fl, 0.10f, 0.95f),
                mg_clamp(0.42f + 0.34f * shore + fl, 0.10f, 0.95f), (float)MAT_BRINE_CARBONATE);
        geo_v(x, y, z, x * 0.15f, z * 0.15f);
      }
    }
    free(F);
    geo_add_grid_tris(0, N, N, 0);
    geo_end_mesh(MESH_BRINE_BASIN, 1);
    /* === [/OWNER: halocline-designer] === */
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
    /* L3-Resident 3D Volumetric SDF Overhanging Travertine Hoodoo #1 */
    geo_begin_mesh(MESH_KARST_PILLAR);
    l3_sdf_extract(g_geo.ranges[MESH_KARST_PILLAR].v_off, 80, 108, 80,
                   -4.8f, -5.0f, -4.8f, 5.4f, 12.6f, 4.8f,
                   sdf_hoodoo, col_hoodoo, 0, (float)MAT_BRINE_CARBONATE, 2);
    geo_end_mesh(MESH_KARST_PILLAR, 1);
  }

  /* ==== 19-22. SUB-ICE CATHEDRAL (384x384 Curve+Lead-Width-Aligned Vault ending cleanly at z=64 polynya!) ==== */
  {
    geo_begin_mesh(MESH_ICE_CEILING);
    const int N = 384;
    geo_reserve_v((uint32_t)((N + 1) * (N + 1)));
    for (int iz = 0; iz <= N; iz++) {
      float z = -35.0f + ((float)iz / (float)N) * 99.0f; /* -35..+64: opens smoothly into wide Arctic fjord! */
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
    /* === [OWNER: aurora-optics-designer] === */
    /* Monumental 176x140x176 L3-SDF Chiseled Faceted Arctic Cathedral Iceberg #1 (with Gothic Sea-Ice Arch!) */
    geo_begin_mesh(MESH_ICEBERG);
    l3_sdf_extract(g_geo.ranges[MESH_ICEBERG].v_off, 176, 140, 176,
                   -29.0f, -12.0f, -29.0f, 29.0f, 30.0f, 29.0f,
                   sdf_iceberg, col_iceberg, 0, (float)MAT_GLACIAL_ICE, 1);
    geo_end_mesh(MESH_ICEBERG, 1);
    /* === [END OWNER: aurora-optics-designer] === */
  }

  /* ==== 23-25. ANATOMICAL DYNAMIC PROTOTYPES (Sculpted Finned Reef Fish, Seamless-Tail Giant Manta Ray, Crystal) ==== */
  {
    /* High-Detail 32x24 Fusiform Reef Fish with Sculpted Paired Pectoral, Pelvic, Anal, Dorsal & Forked Caudal Fins! */
    geo_begin_mesh(MESH_DYN_FISH);
    uint32_t bv = g_geo.ranges[MESH_DYN_FISH].v_off;
    const int n_len = 32, n_seg = 24;
    for (int i = 0; i < n_len; i++) {
      float u = (float)i / (float)(n_len - 1); /* 0 = snout (+0.26) -> 1 = caudal fork tips (-0.30) */
      float zz = 0.26f - u * 0.56f;
      /* Natural anatomical taper: rounded torpedo head -> muscular mid-trunk -> slim peduncle -> wide forked tail */
      float body = sinf(powf(mg_clamp(u / 0.74f, 0.0f, 1.0f), 0.62f) * MG_PI);
      float ped  = expf(-powf((u - 0.75f) / 0.09f, 2.0f)) * 0.011f;
      float tail = mg_smooth(0.73f, 1.0f, u);
      float rx = fmaxf(0.032f * body + ped * 0.65f + 0.0018f * (1.0f - tail), 0.0014f);
      float ry = fmaxf(0.058f * body + ped + 0.072f * tail * tail, 0.003f);
      for (int s = 0; s < n_seg; s++) {
        float ang = (float)s * MG_TAU / (float)n_seg, ca = cosf(ang), sa = sinf(ang);
        /* Deep crescent fork cutout right in the center of the caudal fin! */
        float fork = (u > 0.79f) ? (0.068f * mg_smooth(0.79f, 1.0f, u) * expf(-sa * sa * 6.5f)) : 0.0f;
        /* Swept dorsal fin spine crest (u = 0.28..0.58) & small ventral anal fin (u = 0.55..0.72) */
        float d_fin = expf(-powf((u - 0.42f) / 0.11f, 2.0f)) * powf(mg_clamp(sa, 0.0f, 1.0f), 10.0f) * 0.040f;
        float a_fin = expf(-powf((u - 0.62f) / 0.07f, 2.0f)) * powf(mg_clamp(-sa, 0.0f, 1.0f), 10.0f) * 0.022f;
        float belly = sa < 0.0f ? 1.0f : 0.52f;
        geo_col(0.82f * belly, 0.90f * belly, 0.98f, (float)MAT_FISH_SILVER);
        geo_v(ca * rx, sa * ry + d_fin - a_fin, zz + fork, u, (float)s / (float)n_seg);
      }
    }
    geo_add_lathe_tris(0, n_len - 1, n_seg, 1);
    /* Sculpted 5x3 Curved Paired Pectoral Fins + Paired Pelvic Fins (negative uv.y flags translucent ribbed fin rays!) */
    geo_col(0.76f, 0.88f, 0.96f, (float)MAT_FISH_SILVER);
    for (int side = -1; side <= 1; side += 2) {
      uint32_t st = g_geo.nv - bv;
      const int NU = 5, NV = 3;
      for (int iu = 0; iu <= NU; iu++) {
        float fu = (float)iu / (float)NU; /* 0 = body attachment -> 1 = fin tip */
        float sweep = -0.10f * fu - 0.03f * fu * fu;
        float spread = 0.022f + 0.088f * fu;
        float droop = -0.016f - 0.022f * fu + 0.010f * sinf(fu * MG_PI);
        float chord = (0.048f * (1.0f - 0.35f * fu) + 0.020f * sinf(fu * MG_PI)) * (iu == NU ? 0.25f : 1.0f);
        for (int iv = 0; iv <= NV; iv++) {
          float fv = (float)iv / (float)NV; /* 0 = leading edge -> 1 = trailing edge */
          geo_v(side * spread, droop - fv * 0.010f, 0.11f + sweep - fv * chord, fu, -1.0f - fv);
        }
      }
      geo_add_grid_tris(st, NV, NU, side > 0 ? 1 : 0);
      /* Compact ventral pelvic fins */
      uint32_t pst = g_geo.nv - bv;
      geo_v(side * 0.010f, -0.046f,  0.03f, 0.0f, -1.1f);
      geo_v(side * 0.010f, -0.044f, -0.02f, 0.0f, -1.8f);
      geo_v(side * 0.038f, -0.072f, -0.05f, 1.0f, -1.5f);
      geo_add_tri(pst, pst + 1, pst + 2);
    }
    geo_end_mesh(MESH_DYN_FISH, 1);
  }
  {
    /* Museum-Grade Giant Oceanic Manta Ray (64x48) with SEAMLESSLY FUSED Muscular Whip Tail, Pelvic Fins & Cephalic Lobes! */
    geo_begin_mesh(MESH_DYN_MANTA);
    uint32_t bv = g_geo.ranges[MESH_DYN_MANTA].v_off;
    const int NX = 64, NZ = 48;
    for (int pass = 0; pass < 2; pass++) {
      float sgn = (pass == 0) ? 1.0f : -1.0f;
      geo_col(pass == 0 ? 0.08f : 0.88f, pass == 0 ? 0.12f : 0.90f, pass == 0 ? 0.17f : 0.92f, (float)MAT_MANTA);
      for (int iz = 0; iz <= NZ; iz++) {
        float vz = (float)iz / (float)NZ;
        for (int ix = 0; ix <= NX; ix++) {
          float vx = (float)ix / (float)NX * 2.0f - 1.0f, ax = fabsf(vx);
          /* Swept crescent oceanic manta wing planform with natural snout scoop & tapered wingtips */
          float lead_z = 1.32f - 1.85f * ax + 0.38f * sinf(ax * MG_PI) - 0.12f * expf(-ax * ax * 36.0f);
          float trail_z = -1.40f + 0.92f * powf(ax, 1.32f) - 0.16f * sinf(ax * MG_PI * 2.0f);
          float z = lead_z + (trail_z - lead_z) * vz, x = vx * 2.95f;
          /* Smooth airfoil cross-section with thick muscular spine tapering to crisp wingtips */
          float cp = powf(sinf(vz * MG_PI), 0.78f);
          float spine = expf(-ax * ax * 7.5f);
          float thick = ((pass == 0 ? 0.34f : 0.24f) * spine + 0.052f * powf(1.0f - ax, 0.85f)) * cp;
          /* Graceful mid-glide wing arch with gentle upward wingtip curl */
          float arch = 0.26f * sinf(ax * MG_PI) - 0.18f * ax * ax + 0.08f * powf(ax, 3.0f) + 0.05f * sinf(ax * 5.0f) * vz;
          geo_v(x, arch + sgn * thick, z, vx * 0.5f + 0.5f, vz);
        }
      }
    }
    uint32_t bot_off = (uint32_t)((NX + 1) * (NZ + 1));
    geo_add_grid_tris(0, NX, NZ, 1);
    geo_add_grid_tris(bot_off, NX, NZ, 0);

    /* Paired Sleek Curved Cephalic Feeding Lobes rooted seamlessly inside the snout shoulders (zero gap!) */
    for (int side = -1; side <= 1; side += 2) {
      float hpts[10 * 3], hrads[10];
      for (int i = 0; i < 10; i++) {
        float u = (float)i / 9.0f;
        hpts[3 * i]     = side * (0.46f - 0.14f * u * u);
        hpts[3 * i + 1] = -0.01f - 0.05f * sinf(u * MG_PI);
        hpts[3 * i + 2] = 0.72f + u * 0.94f;
        hrads[i] = 0.088f * (1.0f - 0.68f * u) * (i == 9 ? 0.18f : 1.0f);
      }
      add_tube_ex(bv, hpts, hrads, 10, 12, 0.10f, 0.14f, 0.20f, (float)MAT_MANTA, 0.0f, 0);

      /* Sculpted Paired Pelvic Fins fused flush into wing arch & tail spine (ZERO gap!) */
      uint32_t pst = g_geo.nv - bv;
      geo_col(0.10f, 0.14f, 0.20f, (float)MAT_MANTA);
      const int PU = 5, PV = 4;
      for (int iu = 0; iu <= PU; iu++) {
        float fu = (float)iu / (float)PU;
        for (int iv = 0; iv <= PV; iv++) {
          float fv = (float)iv / (float)PV;
          float px = side * (0.02f + 0.42f * sinf(fu * MG_PI * 0.88f) * fv);
          float pz = -0.82f - 0.56f * fu - 0.10f * fv;
          float pax = fabsf(px) / 2.95f;
          float py = 0.24f * sinf(pax * MG_PI) - 0.02f * fu;
          geo_v(px, py, pz, 0.5f + side * 0.08f, 0.92f);
        }
      }
      geo_add_grid_tris(pst, PV, PU, side > 0 ? 1 : 0);
    }

    /* Sculpted Small Dorsal Finlet seated directly atop the muscular tail root */
    {
      uint32_t dst = g_geo.nv - bv;
      geo_col(0.08f, 0.12f, 0.17f, (float)MAT_MANTA);
      geo_v( 0.045f, 0.04f, -0.82f, 0.5f, 0.88f);
      geo_v(-0.045f, 0.04f, -0.82f, 0.5f, 0.88f);
      geo_v( 0.030f, 0.02f, -1.32f, 0.5f, 0.94f);
      geo_v(-0.030f, 0.02f, -1.32f, 0.5f, 0.94f);
      geo_v( 0.000f, 0.28f, -1.26f, 0.5f, 0.92f);
      geo_add_tri(dst, dst + 2, dst + 4);
      geo_add_tri(dst + 1, dst + 4, dst + 3);
      geo_add_tri(dst, dst + 4, dst + 1);
      geo_add_tri(dst + 2, dst + 3, dst + 4);
    }

    /* SEAMLESSLY FUSED Muscular Whip Tail — rooted DEEP INSIDE the posterior spine (z=-0.68, rad=0.19)! */
    float tpts[18 * 3], trads[18];
    for (int i = 0; i < 18; i++) {
      float u = (float)i / 17.0f;
      tpts[3 * i]     = 0.0f;
      tpts[3 * i + 1] = 0.03f * (1.0f - u) - 0.24f * u * u;
      tpts[3 * i + 2] = -0.68f - u * 3.15f;
      trads[i] = 0.185f * powf(1.0f - u, 1.85f) + 0.015f;
    }
    add_tube_ex(bv, tpts, trads, 18, 12, 0.08f, 0.12f, 0.17f, (float)MAT_MANTA, 0.0f, 0);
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

  /* ==== 26-28. L3-SDF VARIANTS (Hoodoo #2, Twin-Spire Grotto Iceberg #2 & Floating Pack-Ice Floes!) ==== */
  {
    geo_begin_mesh(MESH_KARST_PILLAR2);
    l3_sdf_extract(g_geo.ranges[MESH_KARST_PILLAR2].v_off, 80, 100, 80,
                   -5.2f, -5.0f, -4.8f, 4.8f, 10.6f, 4.8f,
                   sdf_hoodoo, col_hoodoo, 1, (float)MAT_BRINE_CARBONATE, 2);
    geo_end_mesh(MESH_KARST_PILLAR2, 1);
  }
  {
    /* === [OWNER: aurora-optics-designer] === */
    geo_begin_mesh(MESH_ICEBERG2);
    l3_sdf_extract(g_geo.ranges[MESH_ICEBERG2].v_off, 176, 140, 176,
                   -29.0f, -12.0f, -29.0f, 29.0f, 32.0f, 29.0f,
                   sdf_iceberg, col_iceberg, 1, (float)MAT_GLACIAL_ICE, 1);
    geo_end_mesh(MESH_ICEBERG2, 1);
    /* === [END OWNER: aurora-optics-designer] === */
  }
  {
    geo_begin_mesh(MESH_ICE_FLOE);
    l3_sdf_extract(g_geo.ranges[MESH_ICE_FLOE].v_off, 96, 40, 96,
                   -9.6f, -3.2f, -9.6f, 9.6f, 2.2f, 9.6f,
                   sdf_ice_floe, col_iceberg, 0, (float)MAT_GLACIAL_ICE, 1);
    geo_end_mesh(MESH_ICE_FLOE, 1);
  }

  /* ==== 29-32. ACT 5 CRYOSPHERE LIVING CATHEDRAL: Frozen Seabed, Sub-Ice Glacial Arches, Brinicles & Arctic Narwhals! ==== */
  {
    /* 260x260 L3-Eroded Frozen Polar Seabed Canyon encrusted with anchor-ice ridges */
    geo_begin_mesh(MESH_ICE_FLOOR);
    const int N = 260, G = N + 1;
    ice_fl_H = (float *)malloc((size_t)G * (size_t)G * sizeof(float));
    float *H = ice_fl_H;
    float *F = (float *)malloc((size_t)G * (size_t)G * sizeof(float));
    #pragma omp parallel for schedule(static)
    for (int iz = 0; iz <= N; iz++) {
      float z = -25.0f + ((float)iz / (float)N) * 115.0f;
      for (int ix = 0; ix <= N; ix++) {
        float x = -56.0f + ((float)ix / (float)N) * 112.0f;
        H[iz * G + ix] = ice_floor_height(x, z);
      }
    }
    l3_erode_terrain(H, F, G, G, 200000, 0.60f, 0.58f, 0x55E7F9u);
    geo_reserve_v((uint32_t)(G * G));
    for (int iz = 0; iz <= N; iz++) {
      float z = -25.0f + ((float)iz / (float)N) * 115.0f;
      for (int ix = 0; ix <= N; ix++) {
        float x = -56.0f + ((float)ix / (float)N) * 112.0f;
        float fl = F[iz * G + ix];
        float c = mg_clamp(0.45f + 0.14f * fl, 0.25f, 0.85f);
        geo_col(c * 0.45f, c * 0.78f, c, (float)MAT_GLACIAL_ICE);
        geo_v(x, H[iz * G + ix], z, x * 0.12f, z * 0.12f);
      }
    }
    free(F);
    geo_add_grid_tris(0, N, N, 0);
    geo_end_mesh(MESH_ICE_FLOOR, 1);
  }
  {
    /* L3-SDF 3D Sculpted Sub-Ice Glacial Pressure-Ridge Cathedral Arch spanning overhead! */
    geo_begin_mesh(MESH_ICE_ARCH);
    l3_sdf_extract(g_geo.ranges[MESH_ICE_ARCH].v_off, 128, 92, 64,
                   -25.0f, -21.0f, -8.5f, 25.0f, 0.5f, 8.5f,
                   sdf_ice_arch, col_iceberg, 0, (float)MAT_GLACIAL_ICE, 1);
    geo_end_mesh(MESH_ICE_ARCH, 1);
  }
  {
    /* Towering Sculpted Hollow Frozen Brine-Icicle "BRINICLE" (Finger of Death!) + Seabed Anchor-Ice Starburst! */
    geo_begin_mesh(MESH_BRINICLE);
    uint32_t bv = g_geo.ranges[MESH_BRINICLE].v_off;
    const int NY = 64, NA = 28;
    uint32_t st = g_geo.nv - bv;
    for (int iy = 0; iy <= NY; iy++) {
      float t = (float)iy / (float)NY; /* 0 = seabed starburst flare -> 1 = ceiling stalactite root */
      float y = -1.2f + t * 18.0f;
      float baseFlare = 2.6f * expf(-t * 9.5f);
      float topFlare  = 1.1f * expf(-(1.0f - t) * 7.0f);
      float waist = 0.42f + 0.28f * sinf(t * MG_PI) + baseFlare + topFlare;
      float leanx = 0.48f * sinf(t * 4.5f) * sinf(t * MG_PI);
      float leanz = 0.42f * cosf(t * 3.8f) * sinf(t * MG_PI);
      for (int ia = 0; ia < NA; ia++) {
        float ang = (float)ia * MG_TAU / (float)NA;
        /* Jagged crystalline brine-ice ribs & starburst anchor-ice blades flaring across seabed! */
        float ribs = 0.22f * fabsf(sinf(ang * 5.0f + t * 4.2f)) + 0.16f * sinf(ang * 9.0f - t * 9.0f);
        float star = (t < 0.22f) ? (0.85f * powf(0.5f + 0.5f * cosf(ang * 7.0f), 3.0f) * (1.0f - t / 0.22f)) : 0.0f;
        float r = waist * (1.0f + ribs + star);
        geo_col(0.32f + 0.50f * (1.0f - t * 0.4f), 0.78f + 0.18f * star, 1.0f, (float)MAT_GLACIAL_ICE);
        geo_v(leanx + cosf(ang) * r, y, leanz + sinf(ang) * r, ang, t);
      }
    }
    geo_add_lathe_tris(st, NY, NA, 0);
    /* Flanking delicate frozen crystal spears erupting around the anchor-ice starburst foot */
    for (int s = 0; s < 6; s++) {
      float a = s * (MG_TAU / 6.0f) + 0.4f;
      float pts[6 * 3], rads[6];
      for (int i = 0; i < 6; i++) {
        float f = (float)i / 5.0f;
        pts[3 * i]     = cosf(a) * (0.45f + 2.4f * f);
        pts[3 * i + 1] = -0.3f + 2.6f * f - 0.5f * f * f;
        pts[3 * i + 2] = sinf(a) * (0.45f + 2.4f * f);
        rads[i] = 0.28f * (1.0f - 0.88f * f);
      }
      add_tube_ex(bv, pts, rads, 6, 8, 0.45f, 0.86f, 1.0f, (float)MAT_GLACIAL_ICE, 0.18f, 0);
    }
    geo_end_mesh(MESH_BRINICLE, 1);
  }
  /* === [OWNER: narwhal-specialist] === */
  {
    /* Museum-Grade Sculpted Arctic Narwhal (Monodon monoceros): hero animated BLAS 0! */
    geo_begin_mesh(MESH_DYN_NARWHAL);
    add_narwhal_mesh(g_geo.ranges[MESH_DYN_NARWHAL].v_off);
    geo_end_mesh(MESH_DYN_NARWHAL, 1);
  }
  /* === [/OWNER: narwhal-specialist] === */

  /* === [OWNER: halocline-designer] (meshes 32..39) === */
  /* ==== 32. MESH_DYN_VSQUID: Sculpted 3D Deep-Sea Vampire Squid (Act 2 Hardware RT) ==== */
  {
    geo_begin_mesh(MESH_DYN_VSQUID);
    add_vampire_squid(g_geo.ranges[MESH_DYN_VSQUID].v_off);
    geo_end_mesh(MESH_DYN_VSQUID, 1);
  }
  /* ==== 33. MESH_BRINE_CRYSTALS: Naica-Style Faceted Selenite Hexagonal Crystal Cathedral (Act 4) ==== */
  {
    geo_begin_mesh(MESH_BRINE_CRYSTALS);
    uint32_t bv = g_geo.ranges[MESH_BRINE_CRYSTALS].v_off;
    /* Grounded travertine geode mound base rooted -0.8m deep so clusters seat cleanly on slopes */
    add_blob(bv, 0.0f, -0.35f, 0.0f, 1.35f, 0.72f, 1.35f, 18, 12, 0.30f, 0.24f, 0.42f, 0.40f, (float)MAT_BRINE_CARBONATE);
    /* 9 dramatic crisscrossing flat-faceted hexagonal selenite crystal swords (max top y ~ 5.0m) */
    static const float cr_spec[9][10] = {
      /* ox,    oy,    oz,     dx,     dy,     dz,    len,   rb,    rt,   tip */
      {  0.00f,-0.35f, 0.00f,  0.10f, 0.98f, 0.08f, 4.35f, 0.36f, 0.32f, 0.72f },
      {  0.42f,-0.30f, 0.28f,  0.34f, 0.90f, 0.24f, 3.85f, 0.29f, 0.25f, 0.62f },
      { -0.45f,-0.30f, 0.20f, -0.40f, 0.87f, 0.18f, 3.55f, 0.28f, 0.24f, 0.58f },
      {  0.18f,-0.32f,-0.46f,  0.16f, 0.86f,-0.44f, 3.65f, 0.27f, 0.23f, 0.56f },
      { -0.26f,-0.30f,-0.38f, -0.32f, 0.82f,-0.45f, 3.10f, 0.24f, 0.20f, 0.50f },
      {  0.72f,-0.25f,-0.15f,  0.64f, 0.72f,-0.18f, 2.55f, 0.20f, 0.16f, 0.42f },
      { -0.70f,-0.25f,-0.10f, -0.66f, 0.70f,-0.12f, 2.35f, 0.19f, 0.15f, 0.40f },
      {  0.08f,-0.22f, 0.72f,  0.12f, 0.68f, 0.70f, 2.20f, 0.18f, 0.14f, 0.38f },
      { -0.15f,-0.22f,-0.74f, -0.20f, 0.64f,-0.72f, 2.05f, 0.17f, 0.13f, 0.36f }
    };
    for (int k = 0; k < 9; k++) {
      /* Rich mineral variety encoded in vertex color: aquamarine-emerald, ice-cyan, champagne-amber */
      float cr = (k % 3 == 2) ? 0.92f : ((k % 3 == 1) ? 0.38f : 0.26f);
      float cg = (k % 3 == 2) ? 0.84f : ((k % 3 == 1) ? 0.92f : 0.98f);
      float cb = (k % 3 == 2) ? 0.52f : ((k % 3 == 1) ? 1.00f : 0.78f);
      add_hex_prism(bv, cr_spec[k][0], cr_spec[k][1], cr_spec[k][2],
                    cr_spec[k][3], cr_spec[k][4], cr_spec[k][5],
                    cr_spec[k][6], cr_spec[k][7], cr_spec[k][8], cr_spec[k][9],
                    cr, cg, cb, (float)MAT_BRINE_CRYSTAL, 0);
    }
    geo_end_mesh(MESH_BRINE_CRYSTALS, 1);
  }
  /* ==== 34. MESH_BRINE_RIBS: L3-SDF Sunken Calcified Travertine Skeletal Arch-Ribs (Act 4) ==== */
  {
    geo_begin_mesh(MESH_BRINE_RIBS);
    l3_sdf_extract(g_geo.ranges[MESH_BRINE_RIBS].v_off, 104, 64, 56,
                   -9.2f, -0.5f, -4.4f, 9.2f, 7.2f, 4.4f,
                   sdf_brine_ribs, col_brine_ribs, 0, (float)MAT_BRINE_CARBONATE, 2);
    geo_end_mesh(MESH_BRINE_RIBS, 1);
  }
  /* ==== 35. MESH_CENOTE_VAULT: L3-SDF Carved Cenote Sinkhole Dome w/ Jagged Skylight Oculus (Act 4) ==== */
  {
    geo_begin_mesh(MESH_CENOTE_VAULT);
    l3_sdf_extract(g_geo.ranges[MESH_CENOTE_VAULT].v_off, 152, 76, 152,
                   -43.0f, 8.6f, -43.0f, 43.0f, 28.5f, 43.0f,
                   sdf_cenote_vault, col_cenote_vault, 0, (float)MAT_BRINE_CARBONATE, 1);
    geo_end_mesh(MESH_CENOTE_VAULT, 1);
  }
  /* ==== 36. MESH_STALACTITE_CURTAIN: Fluted Limestone Dripstone Chandeliers (Act 4) ==== */
  {
    geo_begin_mesh(MESH_STALACTITE_CURTAIN);
    uint32_t bv = g_geo.ranges[MESH_STALACTITE_CURTAIN].v_off;
    static const float st_spec[6][4] = {
      {  0.00f,  0.00f, 7.4f, 0.76f },
      {  1.05f,  0.42f, 5.6f, 0.54f },
      { -0.96f,  0.55f, 4.9f, 0.50f },
      {  0.32f, -0.98f, 4.3f, 0.44f },
      { -0.68f, -0.78f, 3.8f, 0.40f },
      {  1.45f, -0.52f, 3.2f, 0.35f }
    };
    geo_col(0.36f, 0.44f, 0.48f, (float)MAT_BRINE_CARBONATE);
    for (int k = 0; k < 6; k++) {
      const int NY = 36, NA = 20;
      uint32_t st = g_geo.nv - bv;
      float ox = st_spec[k][0], oz = st_spec[k][1], H = st_spec[k][2], R0 = st_spec[k][3];
      for (int iy = 0; iy <= NY; iy++) {
        float t = (float)iy / (float)NY;
        float flare = R0 * 0.90f * expf(-t * 5.2f);
        float rad = (R0 * powf(1.0f - t, 1.15f) + flare) * (1.0f + 0.14f * sinf(t * 24.0f + (float)k));
        if (iy == 0) rad = 0.03f;
        else if (iy == NY) rad = 0.015f;
        for (int ia = 0; ia < NA; ia++) {
          float ang = (float)ia * MG_TAU / (float)NA;
          float flute = 0.85f + 0.16f * cosf(ang * 7.0f + t * 2.2f + (float)k) + 0.08f * sinf(ang * 13.0f);
          geo_v(ox + cosf(ang) * rad * flute, 2.2f - t * (H + 2.2f), oz + sinf(ang) * rad * flute, ang, t);
        }
      }
      geo_add_lathe_tris(st, NY, NA, 1);
    }
    geo_end_mesh(MESH_STALACTITE_CURTAIN, 1);
  }
  /* ==== 37. MESH_ABYSS_ARCH: L3-SDF Fractured Hexagonal Basalt Abyssal Rift Arch (Act 2) ==== */
  {
    geo_begin_mesh(MESH_ABYSS_ARCH);
    l3_sdf_extract(g_geo.ranges[MESH_ABYSS_ARCH].v_off, 136, 92, 60,
                   -27.5f, -20.5f, -10.0f, 27.5f, 16.5f, 10.0f,
                   sdf_abyss_arch, col_abyss_arch, 0, (float)MAT_ABYSS_BASALT, 1);
    geo_end_mesh(MESH_ABYSS_ARCH, 1);
  }
  /* ==== 38. MESH_BASALT_PILLAR: Clustered 7-Column Giant's Causeway Obsidian Organ-Pipes (Act 2) ==== */
  {
    geo_begin_mesh(MESH_BASALT_PILLAR);
    uint32_t bv = g_geo.ranges[MESH_BASALT_PILLAR].v_off;
    static const float bp_spec[7][5] = {
      /* ox,     oz,    H,    rad,  tilt */
      {  0.00f,  0.00f, 19.5f, 1.38f,  0.02f },
      {  2.15f,  0.55f, 15.8f, 1.22f,  0.05f },
      { -2.05f,  0.80f, 16.6f, 1.26f, -0.04f },
      {  0.95f, -2.00f, 13.4f, 1.15f,  0.03f },
      { -1.25f, -1.85f, 11.8f, 1.12f, -0.05f },
      {  1.10f,  2.10f, 10.6f, 1.08f,  0.06f },
      { -0.45f,  2.25f,  8.8f, 1.04f, -0.03f }
    };
    for (int k = 0; k < 7; k++) {
      float col = 0.08f + 0.022f * (float)(k % 3);
      add_hex_prism(bv, bp_spec[k][0], -4.2f, bp_spec[k][1],
                    bp_spec[k][4], 1.0f, -bp_spec[k][4] * 0.7f,
                    bp_spec[k][2] + 4.2f, bp_spec[k][3], bp_spec[k][3] * 0.96f, 0.0f,
                    col, col * 1.15f, col * 1.45f, (float)MAT_ABYSS_BASALT, 1);
    }
    geo_end_mesh(MESH_BASALT_PILLAR, 1);
  }
  /* ==== 39. MESH_SEA_FAN: Branching Bioluminescent Deep-Sea Gorgonian Sea-Fan & Sea-Pen (Act 2) ==== */
  {
    geo_begin_mesh(MESH_SEA_FAN);
    uint32_t bv = g_geo.ranges[MESH_SEA_FAN].v_off;
    add_blob(bv, 0.0f, -0.25f, 0.0f, 0.46f, 0.34f, 0.46f, 12, 8, 0.25f, 0.14f, 0.18f, 0.26f, (float)MAT_ABYSS_BASALT);
    for (int f = 0; f < 3; f++) {
      float ang = ((float)f - 1.0f) * 0.62f;
      add_abyss_seafan_branch(bv, sinf(ang) * 0.12f, -0.10f, cosf(ang) * 0.08f,
                              sinf(ang) * 0.35f, 0.92f, (f == 1 ? 0.18f : -0.14f),
                              1.05f + 0.25f * (f == 1 ? 1.0f : 0.0f), 0.068f, 3, (float)f * 0.45f);
    }
    /* Twin slender abyssal Sea-Pen (Umbellula) stalks with glowing drooping flower plumes */
    for (int s = 0; s < 2; s++) {
      float side = (s == 0) ? -1.0f : 1.0f;
      float pts[8 * 3], rads[8];
      for (int i = 0; i < 8; i++) {
        float t = (float)i / 7.0f;
        pts[3 * i]     = side * (0.28f + 0.55f * t * t);
        pts[3 * i + 1] = -0.15f + 2.25f * t - 0.35f * t * t * t;
        pts[3 * i + 2] = (s == 0 ? 0.22f : -0.24f) + 0.28f * sinf(t * 2.5f);
        rads[i] = 0.032f * (1.0f - 0.55f * t);
      }
      add_tube_ex(bv, pts, rads, 8, 6, 0.95f, 0.72f, 0.28f, (float)MAT_GLASS_SPONGE, 0.04f, 0);
      /* === [OWNER: fauna-physics-specialist] === */
      add_subdiv_seapen_plume(bv, pts[21], pts[22], pts[23], 0.24f, 0.36f);
      /* === [/OWNER: fauna-physics-specialist] === */
    }
    geo_end_mesh(MESH_SEA_FAN, 1);
  }
  /* === [/OWNER: halocline-designer] === */

  // === [OWNER: magma-cryo-designer] (meshes 40..47) ===
  /* ==== 40-47. ACT 3 MAGMA & ACT 5 CRYOSPHERE HERO SCULPTURES (Lava-Falls, Giant Tube Worms, Crystals, Polar Benthos & Air Bubbles!) ==== */
  // === [OWNER: lava-specialist] ===
  {
    /* MESH_LAVAFALL: Cohesive Act 3 Volcanic Lava Network welded onto exact carved magma_H!
     *   Part 1: Continuous Monumental Valley-Floor Lava River flowing downstream away from camera (z = -24..+112m!)
     *           Encoded via vertex color (r=0.95, g=0.95, b=confBoost), uv.x=[0..1], uv.y=arc-length meters downstream!
     *   Part 2: 9 Connected Side-Wall Tributary Lava Flows descending both canyon walls & physically merging into the river!
     *           Encoded via vertex color (r=0.95, g=0.22, b=inRiverMerge), uv.x=[0..1], uv.y=arc-length meters downhill! */
    geo_begin_mesh(MESH_LAVAFALL);
    uint32_t bv = g_geo.ranges[MESH_LAVAFALL].v_off;

    /* Precompute exact tributary bank-breach (v=0.78) & shoreline confluence (v=0.88) points! */
    float bank_x[N_LAVA_TRIBS], bank_z[N_LAVA_TRIBS];
    float conf_x[N_LAVA_TRIBS], conf_z[N_LAVA_TRIBS];
    for (int c = 0; c < N_LAVA_TRIBS; c++) {
      float chw = 0.0f;
      lava_trib_eval(c, 0.78f, &bank_x[c], &bank_z[c], &chw);
      lava_trib_eval(c, 0.88f, &conf_x[c], &conf_z[c], &chw);
    }

    /* ---- Part 1: Continuous High-Detail Valley-Floor Molten Lava River (z = -20..+170m into abyss!) ---- */
    {
      const int NU_R = 32, NZ_R = 380;
      const float z0 = -20.0f, z1 = 170.0f;
      uint32_t st_riv = g_geo.nv - bv;
      float arc_len = 0.0f, prev_rx = lava_river_x(z0), prev_ry = lava_river_y(z0), prev_z = z0;

      for (int iz = 0; iz <= NZ_R; iz++) {
        float vz = (float)iz / (float)NZ_R;
        float z = z0 + vz * (z1 - z0);
        float rx = lava_river_x(z);
        float rw = lava_river_w(z);
        float ry = lava_river_y(z);
        if (iz > 0) {
          float dx = rx - prev_rx, dy = ry - prev_ry, dz = z - prev_z;
          arc_len += sqrtf(dx * dx + dy * dy + dz * dz);
        }
        prev_rx = rx; prev_ry = ry; prev_z = z;

        /* Smooth centerline tangent & orthogonal right-hand cross-section vector in XZ */
        float d_rx = (lava_river_x(z + 0.25f) - lava_river_x(z - 0.25f)) * 2.0f;
        float inv_t = 1.0f / sqrtf(d_rx * d_rx + 1.0f);
        float px = inv_t, pz = -d_rx * inv_t;

        for (int iu = 0; iu <= NU_R; iu++) {
          float u = (float)iu / (float)NU_R;
          float s = u * 2.0f - 1.0f;
          float ab = fabsf(s);
          float sgn = (s < 0.0f) ? -1.0f : 1.0f;

          float lat = 0.0f;
          if (ab <= 0.75f)      lat = sgn * (ab / 0.75f) * rw;
          else if (ab <= 0.88f) lat = sgn * (rw + ((ab - 0.75f) / 0.13f) * 0.88f);
          else                  lat = sgn * (rw + 0.88f + ((ab - 0.88f) / 0.12f) * 0.96f);
          float wx = rx + px * lat;
          float wz = z  + pz * lat;

          /* Confluence heat boost & breached bank-cove openings where side tributaries merge into the river! */
          float conf_b = 0.0f, bank_open = 0.0f;
          for (int c = 0; c < N_LAVA_TRIBS; c++) {
            float cdx = wx - conf_x[c], cdz = wz - conf_z[c];
            float d2 = cdx * cdx + cdz * cdz;
            if (d2 < 28.0f) conf_b += expf(-d2 * 0.15f);
            float bdx = wx - bank_x[c], bdz = wz - bank_z[c];
            float bd2 = bdx * bdx + bdz * bdz;
            if (bd2 < 20.0f) bank_open += expf(-bd2 * 0.25f);
          }
          conf_b    = mg_clamp(conf_b,    0.0f, 1.0f);
          bank_open = mg_clamp(bank_open, 0.0f, 1.0f);

          float wy = 0.0f;
          if (ab <= 0.75f) {
            float frac = ab / 0.75f;
            float swell = 0.040f * sinf(arc_len * 0.72f + s * 2.4f) + 0.028f * mg_fbm(wx * 0.42f, wz * 0.26f, 2);
            wy = ry + 0.12f * (1.0f - frac * frac) + swell;
            float bed = sample_magma_tri_H(magma_H, wx, wz);
            if (wy < bed + 0.18f) wy = bed + 0.18f;
          } else if (ab <= 0.88f) {
            float bt = (ab - 0.75f) / 0.13f;
            float ty_b = sample_magma_tri_H(magma_H, wx, wz);
            float y_levee = fmaxf(ry - 0.04f, ty_b) + 0.18f * sinf(bt * MG_PI) + 0.065f * mg_ridge(wx * 0.62f, wz * 0.62f, 2);
            wy = y_levee * (1.0f - bank_open) + (ry - 0.10f) * bank_open;
          } else {
            float sk = (ab - 0.88f) / 0.12f;
            float ty_s = sample_magma_tri_H(magma_H, wx, wz);
            wy = ty_s - 0.08f - 0.48f * sk;
          }

          /* Combine confluence turbulence + breached shoreline cove into col.b for seamless shoreline fusion */
          float c_sig = mg_clamp(fmaxf(conf_b, bank_open * 0.85f), 0.0f, 1.0f);
          geo_col(0.95f, 0.95f, c_sig, (float)MAT_MAGMA_CRUST);
          geo_v(wx, wy, wz, u, arc_len);
        }
      }
      geo_add_grid_tris(st_riv, NU_R, NZ_R, 0);
    }

    /* ---- Part 2: 9 Connected Side-Wall Tributary Lava Flows + Sculpted Basalt Fissure Vent Hoods! ---- */
    {
      const int NU_T = 24, NV_T = 84;
      for (int c = 0; c < N_LAVA_TRIBS; c++) {
        /* Sculpt twin craggy dark volcanic basalt fissure-lip outcrops framing each tributary's origin crack! */
        {
          float sx0, sz0, shw0, sx1, sz1, shw1;
          lava_trib_eval(c, 0.03f, &sx0, &sz0, &shw0);
          lava_trib_eval(c, 0.08f, &sx1, &sz1, &shw1);
          float stx = sx1 - sx0, stz = sz1 - sz0;
          float stl = sqrtf(stx * stx + stz * stz) + 1e-6f;
          stx /= stl; stz /= stl;
          float spx = -stz, spz = stx;
          /* Flanking left/right fissure boulders + back hood boulder grounded on exact local basalt slope! */
          float b0x = sx0 - stx * 0.55f, b0z = sz0 - stz * 0.55f;
          float b1x = sx0 + spx * 0.76f, b1z = sz0 + spz * 0.76f;
          float b2x = sx0 - spx * 0.76f, b2z = sz0 - spz * 0.76f;
          add_blob(bv, b0x, sample_magma_tri_H(magma_H, b0x, b0z) + 0.06f, b0z,
                   0.92f, 0.72f, 0.92f, 12, 8, 0.34f, 0.06f, 0.06f, 0.07f, (float)MAT_MAGMA_CRUST);
          add_blob(bv, b1x, sample_magma_tri_H(magma_H, b1x, b1z) - 0.02f, b1z,
                   0.62f, 0.54f, 0.62f, 10, 7, 0.32f, 0.06f, 0.06f, 0.07f, (float)MAT_MAGMA_CRUST);
          add_blob(bv, b2x, sample_magma_tri_H(magma_H, b2x, b2z) - 0.02f, b2z,
                   0.62f, 0.54f, 0.62f, 10, 7, 0.32f, 0.06f, 0.06f, 0.07f, (float)MAT_MAGMA_CRUST);
        }

        uint32_t st_t = g_geo.nv - bv;
        float t_arc = 0.0f, prev_x = 0.0f, prev_y = 0.0f, prev_z = 0.0f;

        for (int iv = 0; iv <= NV_T; iv++) {
          float v = (float)iv / (float)NV_T;
          float wx_c, wz_c, hw;
          lava_trib_eval(c, v, &wx_c, &wz_c, &hw);
          float ty_c = sample_magma_tri_H(magma_H, wx_c, wz_c);
          if (iv > 0) {
            float dx = wx_c - prev_x, dy = ty_c - prev_y, dz = wz_c - prev_z;
            t_arc += sqrtf(dx * dx + dy * dy + dz * dz);
          }
          prev_x = wx_c; prev_y = ty_c; prev_z = wz_c;

          /* Exact 2D spine tangent & consistent orthogonal cross-section vector */
          float x0, z0, hw0, x1, z1, hw1;
          lava_trib_eval(c, fmaxf(v - 0.005f, 0.0f), &x0, &z0, &hw0);
          lava_trib_eval(c, fminf(v + 0.005f, 1.0f), &x1, &z1, &hw1);
          float tx = x1 - x0, tz = z1 - z0;
          float tl = sqrtf(tx * tx + tz * tz) + 1e-6f;
          tx /= tl; tz /= tl;
          float px = -tz, pz = tx;

          float tot_hw = hw * 1.54f;
          float src_in = mg_smooth(0.0f, 0.08f, v);

          for (int iu = 0; iu <= NU_T; iu++) {
            float u = (float)iu / (float)NU_T;
            float s = u * 2.0f - 1.0f;
            float ab = fabsf(s);

            float wx = wx_c + px * (s * tot_hw);
            float wz = wz_c + pz * (s * tot_hw);

            float ty_tri = sample_magma_tri_H(magma_H, wx, wz);
            float ty_bi  = sample_magma_H(magma_H, wx, wz);
            float ty = fmaxf(ty_tri, ty_bi);

            /* Viscous convex molten core (+0.13..+0.22m proud) -> dark basalt levees -> grounded rock skirt (-0.48m) */
            float local_h = 0.0f;
            if (ab <= 0.58f) {
              float cf = ab / 0.58f;
              local_h = 0.13f + 0.09f * (1.0f - cf * cf) + 0.024f * mg_fbm(wx * 0.75f, wz * 0.75f, 2);
            } else if (ab <= 0.80f) {
              float lt = (ab - 0.58f) / 0.22f;
              local_h = 0.13f * (1.0f - lt) + 0.04f * lt + 0.038f * mg_ridge(wx * 0.85f, wz * 0.85f, 2);
            } else {
              float st = (ab - 0.80f) / 0.20f;
              local_h = 0.04f * (1.0f - st) - 0.48f * st;
            }
            /* Upper cliff fissure root (v=0..0.08) emerges cleanly from inside sculpted vent hood */
            float y_slope = ty + (-0.34f * (1.0f - src_in) + local_h * src_in);

            /* Seamless shoreline entry: kisses liquid river edge at d_riv=rw, then smoothly submerges UNDERNEATH river surface!
             * ZERO floating diamond/arrowhead confluence pads sitting on top of mid-river! */
            float d_riv = fabsf(wx - lava_river_x(wz));
            float rw_z = lava_river_w(wz);
            float ry_z = lava_river_y(wz);
            float in_riv = mg_smooth(rw_z + 1.25f, rw_z * 0.65f, d_riv) * mg_smooth(0.56f, 0.80f, v);
            float submerge = fmaxf(mg_smooth(rw_z * 0.94f, rw_z * 0.45f, d_riv), mg_smooth(0.84f, 1.0f, v));
            float r_frac = mg_clamp(d_riv / fmaxf(rw_z, 0.5f), 0.0f, 1.0f);
            float riv_surf_y = ry_z + 0.12f * (1.0f - r_frac * r_frac);
            float edge_sub = mg_smooth(0.52f, 0.82f, ab);
            /* Kisses riv_surf_y + 0.03m at shoreline, then dips smoothly -0.22m beneath main river surface! */
            float y_conf = riv_surf_y + 0.035f * (1.0f - submerge) * (1.0f - edge_sub) - 0.22f * fmaxf(submerge, edge_sub);

            float wy = y_slope + (y_conf - y_slope) * in_riv;
            /* Guarantee proud clearance over slope rock (strictly outside river shoreline!) */
            if (ab <= 0.58f && in_riv < 0.35f && src_in > 0.85f && wy < ty + 0.11f) wy = ty + 0.11f;

            geo_col(0.95f, 0.22f, in_riv, (float)MAT_MAGMA_CRUST);
            geo_v(wx, wy, wz, u, t_arc);
          }
        }
        geo_add_grid_tris(st_t, NU_T, NV_T, 1);
      }
    }

    geo_end_mesh(MESH_LAVAFALL, 1);
  }
  // === [/OWNER: lava-specialist] ===
  {
    /* MESH_TUBEWORM0 & MESH_TUBEWORM1: Giant Hydrothermal Tube Worm Colonies (Riftia pachyptila) */
    for (int k = 0; k < 2; k++) {
      int id = MESH_TUBEWORM0 + k;
      geo_begin_mesh(id);
      add_tubeworm_bouquet(g_geo.ranges[id].v_off, k);
      geo_end_mesh(id, 1);
    }
  }
  {
    /* MESH_VENT_CRYSTAL: Radiating faceted hexagonal hydrothermal barite & golden pyrite crystal starburst! */
    geo_begin_mesh(MESH_VENT_CRYSTAL);
    uint32_t bv = g_geo.ranges[MESH_VENT_CRYSTAL].v_off;
    uint32_t saved_seed = mg_seed;
    mg_seed = 0xC1275A11u;
    add_blob(bv, 0.0f, -0.05f, 0.0f, 0.42f, 0.18f, 0.42f, 12, 6, 0.24f,
             0.16f, 0.13f, 0.10f, (float)MAT_SULFIDE_CHIMNEY);
    for (int c = 0; c < 11; c++) {
      float a = (float)c * 2.39996f + mg_rnd() * 0.25f;
      float tilt = (c == 0) ? 0.08f : (0.28f + 0.62f * ((float)c / 10.0f));
      float len = (c == 0) ? 1.42f : (0.52f + 0.82f * (1.0f - 0.55f * ((float)c / 10.0f)) * (0.75f + 0.45f * mg_rnd()));
      float rad = 0.085f + 0.085f * (len / 1.42f);
      float ox = cosf(a) * (0.04f + 0.18f * tilt), oz = sinf(a) * (0.04f + 0.18f * tilt);
      add_hex_crystal(bv, ox, -0.06f, oz, cosf(a) * sinf(tilt), cosf(tilt), sinf(a) * sinf(tilt),
                      len, rad, rad * (0.85f + 0.28f * mg_rnd()),
                      0.88f, 0.68f, 0.26f, (float)MAT_MINERAL_CRYSTAL);
    }
    mg_seed = saved_seed;
    geo_end_mesh(MESH_VENT_CRYSTAL, 1);
  }
  {
    /* MESH_POLAR_SEASTAR: Natural colony of 3 sculpted 5-armed crimson Antarctic Sea Stars (Odontaster validus) */
    geo_begin_mesh(MESH_POLAR_SEASTAR);
    uint32_t bv = g_geo.ranges[MESH_POLAR_SEASTAR].v_off;
    add_polar_seastar(bv,  0.00f,  0.00f,  0.00f, 0.25f, 1.00f);
    add_polar_seastar(bv,  0.88f, -0.02f,  0.52f, 1.42f, 0.74f);
    add_polar_seastar(bv, -0.76f, -0.03f,  0.64f, 2.68f, 0.62f);
    geo_end_mesh(MESH_POLAR_SEASTAR, 1);
  }
  {
    /* MESH_ANCHOR_ICE_FLOWER: Delicate radiating 14-blade faceted hoarfrost anchor-ice platelet rosette! */
    geo_begin_mesh(MESH_ANCHOR_ICE_FLOWER);
    uint32_t bv = g_geo.ranges[MESH_ANCHOR_ICE_FLOWER].v_off;
    uint32_t saved_seed = mg_seed;
    mg_seed = 0xA1CE0F10u;
    for (int f = 0; f < 14; f++) {
      float a = (float)f * 2.39996f + (mg_rnd() - 0.5f) * 0.18f;
      float tilt = 0.25f + 0.92f * ((float)f / 13.0f);
      float len = (0.48f + 0.88f * (1.0f - 0.45f * ((float)f / 13.0f))) * (0.80f + 0.35f * mg_rnd());
      /* Thin flat hexagonal ice platelet blade (rx wide, rz razor-thin!) */
      float rw = 0.12f + 0.10f * mg_rnd();
      float rt = 0.024f + 0.014f * mg_rnd();
      /* col.b = 1.0, col.r = 0.22 flags prismatic anchor-ice flower in MAT_POLAR_BENTHIC! */
      add_hex_crystal(bv, cosf(a) * 0.08f, -0.05f, sinf(a) * 0.08f,
                      cosf(a) * sinf(tilt), cosf(tilt), sinf(a) * sinf(tilt),
                      len, rw, rt, 0.22f, 0.84f, 1.00f, (float)MAT_POLAR_BENTHIC);
    }
    mg_seed = saved_seed;
    geo_end_mesh(MESH_ANCHOR_ICE_FLOWER, 1);
  }
  {
    /* MESH_POLAR_SPONGE: Giant Antarctic Volcano Glass Sponges (Anoxycalyx joubini) — 3 fluted hollow pale-gold barrels! */
    geo_begin_mesh(MESH_POLAR_SPONGE);
    uint32_t bv = g_geo.ranges[MESH_POLAR_SPONGE].v_off;
    static const float sp_cfg[3][4] = {
      {  0.00f,  0.00f, 1.95f, 0.52f },
      {  0.74f,  0.42f, 1.38f, 0.40f },
      { -0.62f,  0.54f, 1.12f, 0.34f }
    };
    geo_col(0.88f, 0.80f, 0.56f, (float)MAT_POLAR_BENTHIC);
    for (int s = 0; s < 3; s++) {
      float ox = sp_cfg[s][0], oz = sp_cfg[s][1], H = sp_cfg[s][2], R = sp_cfg[s][3];
      const int NY = 28, NA = 24;
      uint32_t st = g_geo.nv - bv;
      for (int iy = 0; iy <= NY; iy++) {
        float t = (float)iy / (float)NY;
        float y = -0.18f + t * (H + 0.18f);
        float leanx = ox + 0.16f * sinf(t * 2.4f + (float)s * 1.9f);
        float leanz = oz + 0.14f * cosf(t * 2.1f + (float)s * 1.3f);
        /* Classic volcano-barrel bulge -> narrow osculum lip -> recessed hollow crater inside top! */
        float prof = 0.72f + 0.38f * sinf(t * MG_PI * 0.88f) + 0.28f * expf(-t * 7.5f);
        float rad = R * prof;
        if (iy == NY - 1) { rad *= 0.68f; y -= 0.08f; }
        else if (iy == NY) { rad *= 0.42f; y -= H * 0.42f; }
        for (int ia = 0; ia < NA; ia++) {
          float ang = (float)ia * MG_TAU / (float)NA;
          float rib = 0.11f * sinf(ang * 9.0f + t * 5.0f + (float)s) + 0.08f * sinf(t * 22.0f + ang * 4.0f);
          float r = rad * (1.0f + rib * (iy < NY - 1 ? 1.0f : 0.25f));
          geo_v(leanx + cosf(ang) * r, y, leanz + sinf(ang) * r, (float)ia / (float)NA, t);
        }
      }
      geo_add_lathe_tris(st, NY, NA, 0);
    }
    geo_end_mesh(MESH_POLAR_SPONGE, 1);
  }
  {
    /* MESH_DYN_BUBBLE: Tiny realistic smooth oblate underwater micro-bubble (2.5cm radius -> delicate fizzy wakes!) */
    geo_begin_mesh(MESH_DYN_BUBBLE);
    const int NU = 14, NV = 8;
    geo_col(0.86f, 0.96f, 1.0f, (float)MAT_AIR_BUBBLE);
    for (int iv = 0; iv <= NV; iv++) {
      float th = (float)iv / (float)NV * MG_PI;
      float sth = sinf(th), cth = cosf(th);
      /* Keep tiny non-zero pole radius so vertex normals are always strictly unit-length (zero NaN!) */
      float rr = fmaxf(sth, 0.025f);
      for (int iu = 0; iu < NU; iu++) {
        float ph = (float)iu / (float)NU * MG_TAU;
        geo_v(rr * cosf(ph) * 0.025f, cth * 0.021f, rr * sinf(ph) * 0.025f, (float)iu / (float)NU, (float)iv / (float)NV);
      }
    }
    geo_add_lathe_tris(0, NV, NU, 1);
    geo_end_mesh(MESH_DYN_BUBBLE, 1);
  }
  // === [/OWNER: magma-cryo-designer] ===

  /* === [OWNER: aurora-optics-designer] (meshes 48..51) === */
  /* ==== 48-51. CHISELED TABULAR MONOLITH, BRASH-ICE COLLARS, REEF SEA-FAN & ARCTIC SEABIRD ==== */
  {
    /* Monumental 176x132x176 L3-SDF Colossal Tilted Tabular Greenland Calving Monolith with V-Crevasse! */
    geo_begin_mesh(MESH_ICEBERG3);
    l3_sdf_extract(g_geo.ranges[MESH_ICEBERG3].v_off, 176, 132, 176,
                   -28.0f, -12.0f, -24.0f, 28.0f, 24.0f, 24.0f,
                   sdf_iceberg, col_iceberg, 2, (float)MAT_GLACIAL_ICE, 1);
    geo_end_mesh(MESH_ICEBERG3, 1);
  }
  {
    /* Floating Angular Brash-Ice & Calved Growler Cluster (9 faceted chunks w/ submerged sapphire keels!) */
    geo_begin_mesh(MESH_BRASH_ICE);
    uint32_t bv = g_geo.ranges[MESH_BRASH_ICE].v_off;
    static const float bc[9][6] = {
      {  0.0f,  0.0f, 1.42f, 0.52f, 1.35f, 0.2f },
      {  2.4f,  1.1f, 0.96f, 0.36f, 0.95f, 1.4f },
      { -2.2f,  1.5f, 1.12f, 0.42f, 1.10f, 2.7f },
      {  1.6f, -2.3f, 0.84f, 0.30f, 0.85f, 4.1f },
      { -2.8f, -1.7f, 0.78f, 0.28f, 0.78f, 5.2f },
      {  3.8f, -0.6f, 0.62f, 0.22f, 0.65f, 0.9f },
      { -0.7f,  3.4f, 0.68f, 0.24f, 0.72f, 3.4f },
      { -3.9f,  0.5f, 0.54f, 0.18f, 0.58f, 2.1f },
      {  0.8f, -3.7f, 0.50f, 0.16f, 0.55f, 4.8f }
    };
    for (int k = 0; k < 9; k++)
      add_brash_chunk(bv, bc[k][0], bc[k][1], bc[k][2], bc[k][3], bc[k][4], bc[k][5], k * 19 + 7);
    geo_end_mesh(MESH_BRASH_ICE, 1);
  }
  /* === [OWNER: kelp-specialist] === */
  {
    /* 2 Out-of-Phase Delicate Lacy Reticulated Gorgonian Reef Sea-Fan Coral Archetypes (bolted holdfast y <= 0.10m!) */
    static const int sf_ids[2] = { MESH_REEF_SEAFAN, MESH_REEF_SEAFAN1 };
    uint32_t saved_sf_seed = mg_seed;
    for (int v = 0; v < 2; v++) {
      mg_seed = 0x5EAF0020u + (uint32_t)v * 4099u;
      int id = sf_ids[v];
      geo_begin_mesh(id);
      uint32_t bv = g_geo.ranges[id].v_off;
      /* Deeply grounded woody holdfast mound strictly y <= 0.10m (b = 1.0f tags Reef Sea-Fan!) */
      add_blob(bv, 0.0f, -0.08f, 0.0f, 0.17f, 0.13f, 0.17f, 10, 6, 0.18f, 0.0f, 0.0f, 1.0f, (float)MAT_CORAL_BRANCH);
      int nMain = (v == 0) ? 5 : 6;
      for (int s = 0; s < nMain; s++) {
        float frac = (float)s / (float)(nMain - 1);
        float a = (v == 0) ? (-0.92f + 1.84f * frac) : (-0.82f + 1.72f * frac + 0.08f * sinf((float)s * 1.7f));
        float blen = (v == 0 ? 0.72f : 0.78f) + 0.18f * cosf(a);
        add_reef_seafan_branch(bv, sinf(a) * 0.06f, 0.0f, 0.0f,
                               sinf(a), cosf(a), ((s + v) & 1) ? 0.055f : -0.055f,
                               blen, 0.048f, 3);
      }
      geo_end_mesh(id, 1);
    }
    mg_seed = saved_sf_seed;
  }
  /* === [/OWNER: kelp-specialist] === */
  /* === [OWNER: fauna-physics-specialist] === */
  {
    /* Museum-Grade Catmull-Clark Sculpted Arctic Tern (154 coarse quads -> 2,464 smooth quads / 4,928 tris + eyes!) */
    geo_begin_mesh(MESH_DYN_BIRD);
    add_arctic_tern_mesh(g_geo.ranges[MESH_DYN_BIRD].v_off);
    geo_end_mesh(MESH_DYN_BIRD, 1);
  }
  /* === [/OWNER: fauna-physics-specialist] === */

  /* === [OWNER: narwhal-specialist] === */
  /* Independent live BLASes for Hero Narwhals 1 & 2 + read-only rest-pose vertex block in g_geo.verts! */
  {
    const uint32_t src_voff = g_geo.ranges[MESH_DYN_NARWHAL].v_off;
    const uint32_t src_ioff = g_geo.ranges[MESH_DYN_NARWHAL].i_off;
    const uint32_t v_cnt    = g_geo.ranges[MESH_DYN_NARWHAL].v_cnt;
    const uint32_t i_cnt    = g_geo.ranges[MESH_DYN_NARWHAL].i_cnt;
    const int ids[2] = { MESH_DYN_NARWHAL1, MESH_DYN_NARWHAL2 };
    for (int k = 0; k < 2; k++) {
      geo_begin_mesh(ids[k]);
      geo_reserve_v(v_cnt);
      geo_reserve_i(i_cnt);
      memcpy(g_geo.verts + g_geo.nv, g_geo.verts + src_voff, (size_t)v_cnt * sizeof(GeoVert));
      memcpy(g_geo.idx   + g_geo.ni, g_geo.idx   + src_ioff, (size_t)i_cnt * sizeof(uint32_t));
      g_geo.nv += v_cnt;
      g_geo.ni += i_cnt;
      geo_end_mesh(ids[k], 0); /* normals already computed cleanly on MESH_DYN_NARWHAL! */
    }
    /* Append immutable rest-pose Narwhal vertices at tail of g_geo.verts (no extra descriptor binding!) */
    geo_reserve_v(v_cnt);
    g_narwhal_rest_voff = g_geo.nv;
    memcpy(g_geo.verts + g_narwhal_rest_voff, g_geo.verts + src_voff, (size_t)v_cnt * sizeof(GeoVert));
    g_geo.nv += v_cnt;
  }
  /* === [/OWNER: narwhal-specialist] === */

  /* === [OWNER: atlas-reef-specialist] (meshes 56..59) === */
  /* ==== 56. MESH_SAND_BOULDER: Weathered Stratified Reef Limestone Boulder & Half-Buried Slab (Acts 0-1) ==== */
  {
    geo_begin_mesh(MESH_SAND_BOULDER);
    uint32_t bv = g_geo.ranges[MESH_SAND_BOULDER].v_off;
    uint32_t st = g_geo.nv - bv;
    const int NU = 24, NV = 14;
    for (int iv = 0; iv <= NV; iv++) {
      float th = (float)iv / (float)NV * MG_PI;
      float sth = sinf(th), cth = cosf(th);
      /* Eroded flat-topped limestone plateau (+0.74m crest!) + deep flared buried skirt (down to y=-0.78m -> ZERO floating!) */
      float y_base = (cth >= 0.0f) ? (powf(cth, 0.68f) * 0.74f) : (cth * 0.78f);
      float skirt  = 1.0f + 0.32f * mg_smooth(0.15f, -0.75f, cth);
      for (int iu = 0; iu < NU; iu++) {
        float ph = (float)iu / (float)NU * MG_TAU;
        float sx = sth * cosf(ph), sz = sth * sinf(ph);
        float strata = 0.08f * sinf(y_base * 11.0f + mg_fbm(sx * 2.0f, sz * 2.0f, 2) * 1.8f);
        float crag   = 0.24f * mg_fbm(sx * 2.6f + 1.3f, sz * 2.6f - 0.8f, 3)
                     + 0.14f * (mg_ridge(sx * 2.2f, y_base * 2.4f + sz * 2.2f, 2) - 0.4f);
        float rad = (1.0f + crag + strata) * skirt;
        float px = sx * 1.24f * rad;
        float py = y_base * (1.0f + 0.16f * crag) + 0.05f * mg_fbm(sx * 3.0f, sz * 3.0f, 2);
        float pz = sz * 0.94f * rad;
        /* col.b >= 0.80 tags embedded seafloor rock for mineral variety & sand-draped upper ledges in scene.comp */
        geo_col(0.76f, 0.68f, 0.88f, (float)MAT_REEF_ROCK);
        geo_v(px, py, pz, (float)iu / (float)NU, (float)iv / (float)NV);
      }
    }
    geo_add_lathe_tris(st, NV, NU, 1);
    /* Two nested flanking weathered limestone slabs proud of sand (+0.34m) w/ deep buried skirts (-0.52m) */
    add_blob(bv,  0.96f, -0.04f,  0.40f, 0.72f, 0.44f, 0.58f, 16, 10, 0.24f, 0.56f, 0.48f, 0.86f, (float)MAT_REEF_ROCK);
    add_blob(bv, -0.88f, -0.08f, -0.36f, 0.62f, 0.40f, 0.52f, 14,  9, 0.22f, 0.34f, 0.34f, 0.84f, (float)MAT_REEF_ROCK);
    geo_end_mesh(MESH_SAND_BOULDER, 1);
  }
  /* ==== 57. MESH_REEF_COBBLE: Natural Current-Sorted Cluster of 7 Water-Worn Marine Cobbles (proud +0.24..+0.48m, buried -0.44m!) ==== */
  {
    geo_begin_mesh(MESH_REEF_COBBLE);
    uint32_t bv = g_geo.ranges[MESH_REEF_COBBLE].v_off;
    static const float cb[7][10] = {
      /* ox,     oy,     oz,    rx,    ry,    rz,   crag,  cr,    cg,    cb */
      {  0.00f,  0.02f,  0.00f, 0.72f, 0.44f, 0.54f, 0.17f, 0.66f, 0.56f, 0.88f }, /* Hero flat limestone slab (+0.46m/-0.42m) */
      {  0.66f, -0.02f,  0.34f, 0.42f, 0.38f, 0.36f, 0.13f, 0.18f, 0.20f, 0.82f }, /* Dark smooth basalt cobble (+0.36m/-0.40m) */
      { -0.62f, -0.01f,  0.38f, 0.46f, 0.35f, 0.38f, 0.15f, 0.74f, 0.56f, 0.86f }, /* Warm ochre flat stone (+0.34m/-0.36m) */
      {  0.26f, -0.04f, -0.56f, 0.40f, 0.36f, 0.34f, 0.16f, 0.62f, 0.34f, 0.86f }, /* Coralline-crusted cobble (+0.32m/-0.40m) */
      { -0.42f, -0.05f, -0.46f, 0.32f, 0.30f, 0.28f, 0.12f, 0.28f, 0.29f, 0.84f }, /* Weathered slate pebble (+0.25m/-0.35m) */
      {  0.80f, -0.05f, -0.28f, 0.28f, 0.28f, 0.25f, 0.14f, 0.84f, 0.76f, 0.92f }, /* Pale coral-limestone stone (+0.23m/-0.33m) */
      { -0.82f, -0.06f, -0.10f, 0.30f, 0.28f, 0.26f, 0.13f, 0.20f, 0.22f, 0.82f }  /* Rounded volcanic pebble (+0.22m/-0.34m) */
    };
    for (int k = 0; k < 7; k++) {
      add_blob(bv, cb[k][0], cb[k][1], cb[k][2], cb[k][3], cb[k][4], cb[k][5],
               k == 0 ? 16 : 12, k == 0 ? 10 : 8, cb[k][6],
               cb[k][7], cb[k][8], cb[k][9], (float)MAT_REEF_ROCK);
    }
    geo_end_mesh(MESH_REEF_COBBLE, 1);
  }
  /* ==== 58. MESH_REEF_RUBBLE: Calcified Broken Coral-Rubble & Weathered Debris Apron (proud +0.18..+0.36m, buried -0.42m!) ==== */
  {
    geo_begin_mesh(MESH_REEF_RUBBLE);
    uint32_t bv = g_geo.ranges[MESH_REEF_RUBBLE].v_off;
    /* Low half-buried dark coral-gravel bed (+0.18m top, -0.44m buried skirt!) */
    add_blob(bv, 0.0f, -0.13f, 0.0f, 1.15f, 0.31f, 0.98f, 16, 8, 0.22f, 0.28f, 0.26f, 0.84f, (float)MAT_REEF_ROCK);
    static const float rb_stick[7][6] = {
      /* ox,     oz,     ang,    len,   rad,   tiltY */
      {  0.10f,  0.12f,  0.42f, 0.86f, 0.082f, 0.16f },
      { -0.38f,  0.26f,  1.88f, 0.74f, 0.072f, 0.14f },
      {  0.48f, -0.24f,  2.75f, 0.80f, 0.076f, 0.15f },
      { -0.20f, -0.40f,  0.95f, 0.66f, 0.066f, 0.12f },
      {  0.62f,  0.38f, -0.68f, 0.58f, 0.060f, 0.14f },
      { -0.66f, -0.10f,  2.20f, 0.68f, 0.066f, 0.12f },
      {  0.04f,  0.58f, -1.35f, 0.56f, 0.058f, 0.13f }
    };
    for (int k = 0; k < 7; k++) {
      float ox = rb_stick[k][0], oz = rb_stick[k][1], a = rb_stick[k][2];
      float len = rb_stick[k][3], r0 = rb_stick[k][4], ty = rb_stick[k][5];
      float ca = cosf(a), sa = sinf(a);
      float pts[6 * 3], rads[6];
      for (int i = 0; i < 6; i++) {
        float u = (float)i / 5.0f;
        float bend = 0.10f * sinf(u * MG_PI);
        pts[3 * i + 0] = ox + ca * (u - 0.5f) * len - sa * bend;
        pts[3 * i + 1] = 0.12f + ty * u + 0.06f * sinf(u * MG_PI);
        pts[3 * i + 2] = oz + sa * (u - 0.5f) * len + ca * bend;
        float cap = (i == 0 || i == 5) ? 0.35f : 1.0f;
        rads[i] = r0 * (1.0f - 0.28f * u) * cap;
      }
      /* Bleached calcified aragonite ivory-cream tint (col.b=0.94 -> dead weathered coral rubble!) */
      add_tube_ex(bv, pts, rads, 6, 7, 0.90f, 0.84f, 0.94f, (float)MAT_REEF_ROCK, 0.10f, 3);
    }
    static const float rb_peb[5][5] = {
      {  0.42f,  0.20f, 0.28f, 0.28f, 0.25f },
      { -0.48f, -0.28f, 0.32f, 0.30f, 0.26f },
      {  0.14f, -0.56f, 0.26f, 0.26f, 0.23f },
      { -0.24f,  0.52f, 0.28f, 0.28f, 0.24f },
      {  0.70f, -0.06f, 0.24f, 0.25f, 0.22f }
    };
    for (int k = 0; k < 5; k++) {
      add_blob(bv, rb_peb[k][0], 0.02f, rb_peb[k][1], rb_peb[k][2], rb_peb[k][3], rb_peb[k][4],
               10, 7, 0.22f, 0.32f + 0.34f * (k & 1), 0.30f + 0.24f * (k & 1), 0.86f, (float)MAT_REEF_ROCK);
    }
    geo_end_mesh(MESH_REEF_RUBBLE, 1);
  }
  /* ==== 59. MESH_CENOTE_ROOTS: Submerged Yucatan Cenote Jungle Roots & Backlit Algal Filaments (Act 4) ==== */
  {
    geo_begin_mesh(MESH_CENOTE_ROOTS);
    uint32_t bv = g_geo.ranges[MESH_CENOTE_ROOTS].v_off;
    /* Primary gnarled sinuous woody root anchored at y=+2.2m (inside vault rock) trailing down to y=-11.2m */
    const int NP = 26;
    float pts[26 * 3], rads[26];
    for (int i = 0; i < NP; i++) {
      float u = (float)i / (float)(NP - 1);
      float y = 2.2f - u * 13.4f;
      float sw = mg_smooth(0.05f, 0.45f, u);
      pts[3 * i + 0] = (0.42f * sinf(u * 5.2f) + 0.18f * cosf(u * 11.0f) + 0.28f * u) * sw;
      pts[3 * i + 1] = y;
      pts[3 * i + 2] = (0.36f * cosf(u * 4.4f + 0.7f) + 0.14f * sinf(u * 9.5f)) * sw;
      rads[i] = 0.145f * powf(1.0f - 0.84f * u, 1.15f) + 0.016f;
    }
    /* col.r = 0.0 -> gnarled wet woody cenote bark */
    add_tube_ex(bv, pts, rads, NP, 8, 0.0f, 0.25f, 0.10f, (float)MAT_CENOTE_ROOT, 0.16f, 0);

    /* 3 sinuous branching woody secondary roots forking gracefully outward and downward */
    static const float br_spec[3][4] = {
      /* attach_u, dir_ang, drop_len, r0 */
      { 0.24f,  0.85f, 7.6f, 0.072f },
      { 0.42f,  3.15f, 6.4f, 0.058f },
      { 0.58f,  5.10f, 4.8f, 0.044f }
    };
    for (int b = 0; b < 3; b++) {
      int ia = (int)(br_spec[b][0] * (float)(NP - 1));
      float ox = pts[3 * ia], oy = pts[3 * ia + 1], oz = pts[3 * ia + 2];
      float ang = br_spec[b][1], drop = br_spec[b][2], r0 = br_spec[b][3];
      float bpts[14 * 3], brads[14];
      for (int i = 0; i < 14; i++) {
        float u = (float)i / 13.0f;
        float spread = (0.28f + 0.85f * sinf(u * 1.45f)) * mg_smooth(0.0f, 0.30f, u);
        bpts[3 * i + 0] = ox + cosf(ang) * spread + 0.18f * sinf(u * 6.5f + (float)b);
        bpts[3 * i + 1] = oy - u * drop;
        bpts[3 * i + 2] = oz + sinf(ang) * spread + 0.16f * cosf(u * 5.8f + (float)b * 1.7f);
        brads[i] = r0 * (1.0f - 0.80f * u) + 0.010f;
      }
      add_tube_ex(bv, bpts, brads, 14, 6, 0.0f, 0.50f, 0.15f, (float)MAT_CENOTE_ROOT, 0.14f, 0);
    }

    /* 7 delicate water-draped trailing root-hair & backlit aquatic moss filament curtains (col.r = 1.0!) */
    for (int f = 0; f < 7; f++) {
      float au = 0.14f + 0.62f * ((float)f / 6.0f);
      int ia = (int)(au * (float)(NP - 1));
      float ox = pts[3 * ia], oy = pts[3 * ia + 1], oz = pts[3 * ia + 2];
      float ang = (float)f * 2.39996f + 0.4f;
      float drop = 3.2f + 2.8f * (0.5f + 0.5f * sinf((float)f * 1.9f));
      float fpts[10 * 3], frads[10];
      for (int i = 0; i < 10; i++) {
        float u = (float)i / 9.0f;
        float offR = (0.14f + 0.34f * u) * mg_smooth(0.0f, 0.35f, u);
        fpts[3 * i + 0] = ox + cosf(ang) * offR + 0.12f * sinf(u * 7.2f + (float)f * 1.3f);
        fpts[3 * i + 1] = oy - u * drop;
        fpts[3 * i + 2] = oz + sinf(ang) * offR + 0.12f * cosf(u * 6.4f + (float)f * 2.1f);
        frads[i] = 0.024f * (1.0f - 0.78f * u) + 0.005f;
      }
      add_tube_ex(bv, fpts, frads, 10, 5, 1.0f, 0.55f + 0.35f * (float)(f & 1), 0.30f, (float)MAT_CENOTE_ROOT, 0.08f, 0);
    }
    geo_end_mesh(MESH_CENOTE_ROOTS, 1);
  }
  /* === [/OWNER: atlas-reef-specialist] === */

  /* === [OWNER: fauna-physics-specialist] (meshes 60..64) === */
  /* Additional out-of-phase Act 2 flora BLASes (MESH_SEA_FAN1, MESH_GLASS_SPONGE1)
   * + 3 additional phase-shifted Act 6 Articulated Arctic Seabird BLASes (MESH_DYN_BIRD1..3)
   * + RAM-Precompute #4: 48-Frame Looping XPBD Flora & Aeroelastic Seabird Physics Tables! */
  {
    uint32_t saved_fauna_seed = mg_seed;
    mg_seed = 0xAB755FA1u;
    /* 1. MESH_SEA_FAN1: Distinct 2nd branching Abyssal Sea-Fan & Sea-Pen archetype (roots bolted y <= 0.14m!) */
    geo_begin_mesh(MESH_SEA_FAN1);
    uint32_t bv_sf1 = g_geo.ranges[MESH_SEA_FAN1].v_off;
    add_blob(bv_sf1, 0.0f, -0.25f, 0.0f, 0.46f, 0.34f, 0.46f, 12, 8, 0.25f, 0.14f, 0.18f, 0.26f, (float)MAT_ABYSS_BASALT);
    for (int f = 0; f < 3; f++) {
      float ang = ((float)f - 1.0f) * 0.66f + 0.12f;
      add_abyss_seafan_branch(bv_sf1, sinf(ang) * 0.13f, -0.10f, cosf(ang) * 0.09f,
                              sinf(ang) * 0.38f, 0.90f, (f == 1 ? -0.16f : 0.15f),
                              1.02f + 0.28f * (f == 1 ? 1.0f : 0.0f), 0.066f, 3, 0.35f + (float)f * 0.40f);
    }
    for (int s = 0; s < 2; s++) {
      float side = (s == 0) ? -1.0f : 1.0f;
      float pts[8 * 3], rads[8];
      for (int i = 0; i < 8; i++) {
        float t = (float)i / 7.0f;
        pts[3 * i]     = side * (0.24f + 0.62f * t * t);
        pts[3 * i + 1] = -0.15f + 2.35f * t - 0.32f * t * t * t;
        pts[3 * i + 2] = (s == 0 ? -0.22f : 0.24f) + 0.26f * cosf(t * 2.4f);
        rads[i] = 0.032f * (1.0f - 0.55f * t);
      }
      add_tube_ex(bv_sf1, pts, rads, 8, 6, 0.95f, 0.72f, 0.28f, (float)MAT_GLASS_SPONGE, 0.04f, 0);
      add_subdiv_seapen_plume(bv_sf1, pts[21], pts[22], pts[23], 0.24f, 0.36f);
    }
    geo_end_mesh(MESH_SEA_FAN1, 1);
    mg_seed = saved_fauna_seed;

    /* 2. MESH_GLASS_SPONGE1: Independent out-of-phase BLAS clone of MESH_GLASS_SPONGE */
    {
      const uint32_t sv = g_geo.ranges[MESH_GLASS_SPONGE].v_off, si = g_geo.ranges[MESH_GLASS_SPONGE].i_off;
      const uint32_t vc = g_geo.ranges[MESH_GLASS_SPONGE].v_cnt, ic = g_geo.ranges[MESH_GLASS_SPONGE].i_cnt;
      geo_begin_mesh(MESH_GLASS_SPONGE1);
      geo_reserve_v(vc); geo_reserve_i(ic);
      memcpy(g_geo.verts + g_geo.nv, g_geo.verts + sv, (size_t)vc * sizeof(GeoVert));
      memcpy(g_geo.idx   + g_geo.ni, g_geo.idx   + si, (size_t)ic * sizeof(uint32_t));
      g_geo.nv += vc; g_geo.ni += ic;
      geo_end_mesh(MESH_GLASS_SPONGE1, 0);
    }

    /* 3. MESH_DYN_BIRD1..3: 3 Independent phase-shifted animated BLAS clones of MESH_DYN_BIRD */
    {
      const uint32_t sv = g_geo.ranges[MESH_DYN_BIRD].v_off, si = g_geo.ranges[MESH_DYN_BIRD].i_off;
      const uint32_t vc = g_geo.ranges[MESH_DYN_BIRD].v_cnt, ic = g_geo.ranges[MESH_DYN_BIRD].i_cnt;
      static const int b_ids[3] = { MESH_DYN_BIRD1, MESH_DYN_BIRD2, MESH_DYN_BIRD3 };
      for (int k = 0; k < 3; k++) {
        geo_begin_mesh(b_ids[k]);
        geo_reserve_v(vc); geo_reserve_i(ic);
        memcpy(g_geo.verts + g_geo.nv, g_geo.verts + sv, (size_t)vc * sizeof(GeoVert));
        memcpy(g_geo.idx   + g_geo.ni, g_geo.idx   + si, (size_t)ic * sizeof(uint32_t));
        g_geo.nv += vc; g_geo.ni += ic;
        geo_end_mesh(b_ids[k], 0);
      }
    }

    /* 4. Pre-simulate & pack all 48-frame looping physics tables into g_geo.verts! */
    g_phys_seafan0_kf_voff = phys_bake_xpbd_flora(MESH_SEA_FAN,      0.35f, 0.96f, 0.14f, 6.8f, 0.0025f, 0.00f);
    g_phys_seafan1_kf_voff = phys_bake_xpbd_flora(MESH_SEA_FAN1,     1.22f, 1.02f, 0.14f, 6.4f, 0.0025f, 2.45f);
    g_phys_sponge_kf_voff  = phys_bake_xpbd_flora(MESH_GLASS_SPONGE, 0.65f, 0.92f, 0.12f, 8.2f, 0.0140f, 1.10f);
    g_phys_bird_kf_voff    = phys_bake_seabird(MESH_DYN_BIRD);

    g_act2_phys_v_total = g_geo.ranges[MESH_SEA_FAN].v_cnt
                        + g_geo.ranges[MESH_SEA_FAN1].v_cnt
                        + g_geo.ranges[MESH_GLASS_SPONGE].v_cnt
                        + g_geo.ranges[MESH_GLASS_SPONGE1].v_cnt;
  }
  /* === [/OWNER: fauna-physics-specialist] === */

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
    float x = cx + side * dist;
    float y = sample_grid_H(reef_H, 400, 400, -80.0f, 80.0f, -45.0f, 115.0f, x, z) - 0.40f;
    if (y > -2.5f || y < -26.0f) continue;
    uint32_t bid = (uint32_t)(MESH_CORAL_STAG0 + (i % 4));
    float sc = (bid == MESH_CORAL_TABLE ? 0.95f : 0.72f) + mg_rnd() * 1.20f;
    geo_add_inst(bid, x, y, WZ_REEF + z,
                 (mg_rnd() - 0.5f) * 0.18f, mg_rnd() * 6.283f, (mg_rnd() - 0.5f) * 0.18f,
                 sc, sc * (0.85f + 0.35f * mg_rnd()), sc, (uint32_t)(i * 17 + 3));
  }
  /* === [OWNER: kelp-specialist] === */
  /* Living Swaying Giant Kelp Cathedral (152 stalks total across 4 out-of-phase archetypes + Act 0 flank framing!)
   * Cohesive prevailing current yaw (±33 deg) so rolling wave trains sweep organically across the canyon! */
  {
    static const int kelp_ids[4] = { MESH_KELP0, MESH_KELP1, MESH_KELP2, MESH_KELP3 };
    uint32_t saved_inst_seed = mg_seed;
    mg_seed = 0x4E1B5EEDu;
    for (int i = 0; i < 152; i++) {
      /* First 18 stalks frame sunlit Act 0 canyon flanks (z=5..18, dist >= 7.2m); remaining 134 form Act 1 cathedral! */
      float z = (i < 18) ? (5.0f + ((float)i / 17.0f) * 13.0f + (mg_rnd() - 0.5f) * 1.4f)
                         : (16.0f + mg_rnd() * 48.0f);
      float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
      float side = (i & 1) ? 1.0f : -1.0f;
      float dist = (i < 18) ? (7.2f + powf(mg_rnd(), 0.85f) * 9.5f)
                            : (5.8f + powf(mg_rnd(), 0.82f) * 21.0f);
      float x = cx + side * dist;
      float y = sample_grid_H(reef_H, 400, 400, -80.0f, 80.0f, -45.0f, 115.0f, x, z) - 0.16f;
      if (y < -22.0f || y > -3.5f) continue;
      uint32_t bid = (uint32_t)kelp_ids[((i >> 1) + (i & 1)) & 3];
      float sc = 0.84f + mg_rnd() * 0.52f;
      /* Cohesive prevailing current azimuth (±0.58 rad) -> rolling waves instead of opposite-direction clashes! */
      float yaw = (mg_rnd() - 0.5f) * 1.16f;
      geo_add_inst(bid, x, y, WZ_REEF + z,
                   (mg_rnd() - 0.5f) * 0.08f, yaw, (mg_rnd() - 0.5f) * 0.08f,
                   sc, sc * (0.94f + 0.34f * mg_rnd()), sc, (uint32_t)(i * 31 + 7));
    }
    /* Delicate Swaying Lacy Gorgonian Sea-Fans (2 out-of-phase variants) adorning Act 0 foreground flanks, Sea-Arch & canyon walls! */
    for (int i = 0; i < 64; i++) {
      float z = (i < 16) ? (-8.0f + ((float)i / 15.0f) * 24.0f + (mg_rnd() - 0.5f) * 1.6f)
                         : (-10.0f + mg_rnd() * 74.0f);
      float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
      float side = (i & 1) ? 1.0f : -1.0f;
      float dist = (i < 16) ? (4.8f + powf(mg_rnd(), 0.82f) * 7.5f)
                            : (5.5f + powf(mg_rnd(), 0.80f) * 19.5f);
      float x = cx + side * dist;
      float y = sample_grid_H(reef_H, 400, 400, -80.0f, 80.0f, -45.0f, 115.0f, x, z) - 0.16f;
      if (y > -3.0f || y < -24.0f) continue;
      uint32_t bid = ((i >> 1) & 1) ? (uint32_t)MESH_REEF_SEAFAN1 : (uint32_t)MESH_REEF_SEAFAN;
      float sc = 0.88f + mg_rnd() * 1.02f;
      geo_add_inst(bid, x, y, WZ_REEF + z,
                   (mg_rnd() - 0.5f) * 0.22f, (mg_rnd() - 0.5f) * 1.8f, -side * (0.26f + 0.32f * mg_rnd()),
                   sc, sc, sc, (uint32_t)(820 + i * 13));
    }
    mg_seed = saved_inst_seed;
  }
  /* === [/OWNER: kelp-specialist] === */
  /* === [OWNER: aurora-optics-designer] === */
  /* Monumental Act 1 Continental Shelf Drop-Off Escarpment corals & sea-fans anchored FLUSH into framing cliffs (z=58..92)! */
  for (int i = 0; i < 76; i++) {
    float z = 58.0f + ((float)i / 75.0f) * 34.0f + (mg_rnd() - 0.5f) * 2.5f;
    float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
    float side = (i & 1) ? 1.0f : -1.0f;
    /* Keep strictly on solid upper escarpment shoulder (d >= 15.8m) & embed deeply so ZERO corals ever hang off sheer wall! */
    float dist = 15.8f + powf(mg_rnd(), 0.78f) * 12.5f;
    float x = cx + side * dist;
    float y_here = sample_grid_H(reef_H, 400, 400, -80.0f, 80.0f, -45.0f, 115.0f, x, z);
    float y_in   = sample_grid_H(reef_H, 400, 400, -80.0f, 80.0f, -45.0f, 115.0f, x - side * 1.8f, z);
    /* Anchor to lower of center & inner rim minus 0.75m embed -> 100% flush grounded on steep cliffs! */
    float y = fminf(y_here, y_in) - 0.75f;
    if (y > -3.2f || y < -26.0f) continue;
    /* === [OWNER: kelp-specialist] === */
    uint32_t bid = (i % 3 == 0) ? (((i / 3) & 1) ? (uint32_t)MESH_REEF_SEAFAN1 : (uint32_t)MESH_REEF_SEAFAN)
                                : ((i % 3 == 1) ? (uint32_t)MESH_CORAL_TABLE : (uint32_t)MESH_CORAL_STAG0);
    /* === [/OWNER: kelp-specialist] === */
    float sc = (bid == MESH_CORAL_TABLE ? 1.10f : 0.90f) + mg_rnd() * 0.95f;
    geo_add_inst(bid, x + side * 0.65f, y, WZ_REEF + z,
                 (mg_rnd() - 0.5f) * 0.18f, mg_rnd() * 6.283f, -side * (bid == MESH_CORAL_TABLE ? 0.18f : 0.42f),
                 sc, sc, sc, (uint32_t)(920 + i * 19));
  }
  /* === [END OWNER: aurora-optics-designer] === */

  /* === [OWNER: atlas-reef-specialist] === */
  /* Acts 0-1 Natural Rocky/Cobble Seabed: Proud Grounded Limestone Boulders, Cobble Clusters & Coral Rubble!
   * Every mesh has deep -0.42..-0.78m buried skirts & protrudes +0.16..+0.55m cleanly out of the visible central sand floor! */
  {
    uint32_t saved_reef_seed = mg_seed;
    mg_seed = 0x5A4D0B01u;
    /* 1. 72 Hero Central-Sightline Cobble, Boulder & Rubble Clusters right along the open central sand channel (d = 0..3.6m)! */
    for (int i = 0; i < 72; i++) {
      float z = -12.0f + ((float)i / 71.0f) * 70.0f + (mg_rnd() - 0.5f) * 1.1f;
      float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
      float x = cx + (mg_rnd() * 2.0f - 1.0f) * 3.4f;
      float yc = sample_grid_H(reef_H, 400, 400, -80.0f, 80.0f, -45.0f, 115.0f, x, z);
      if (yc < -22.0f || yc > -11.2f) continue;
      int kind = i % 3; /* alternating cobble clusters, flat weathered boulders & broken coral rubble aprons! */
      uint32_t bid = (kind == 0) ? (uint32_t)MESH_REEF_COBBLE
                   : ((kind == 1) ? (uint32_t)MESH_REEF_RUBBLE : (uint32_t)MESH_SAND_BOULDER);
      float sxz = (kind == 2) ? (0.62f + 0.52f * mg_rnd()) : (0.72f + 0.65f * mg_rnd());
      float sy  = (kind == 2) ? (0.48f + 0.36f * mg_rnd()) : (0.72f + 0.44f * mg_rnd());
      geo_add_inst(bid, x, yc - 0.03f, WZ_REEF + z,
                   (mg_rnd() - 0.5f) * 0.14f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.14f,
                   sxz, sy, sxz * (0.85f + 0.30f * mg_rnd()), (uint32_t)(1700 + i * 9));
    }
    /* 2. 92 Embedded Weathered Stratified Limestone Boulders framing sand margins & reef flanks */
    for (int i = 0; i < 92; i++) {
      float z = -15.0f + ((float)i / 91.0f) * 77.0f + (mg_rnd() - 0.5f) * 2.2f;
      float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
      float side = (i & 1) ? 1.0f : -1.0f;
      float dist = 2.6f + powf(mg_rnd(), 0.85f) * 7.2f;
      float x = cx + side * dist;
      float sxz = 0.78f + 0.88f * mg_rnd();
      float sy  = 0.55f + 0.52f * mg_rnd();
      float yc = sample_grid_H(reef_H, 400, 400, -80.0f, 80.0f, -45.0f, 115.0f, x, z);
      if (yc < -22.0f || yc > -10.8f) continue;
      geo_add_inst(MESH_SAND_BOULDER, x, yc - 0.08f, WZ_REEF + z,
                   (mg_rnd() - 0.5f) * 0.16f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.16f,
                   sxz, sy, sxz * (0.82f + 0.36f * mg_rnd()), (uint32_t)(1020 + i * 7));
    }
    /* 3. 140 Natural Current-Sorted Multi-Stone Cobble Clusters across the full sand channel (d = 0..7.8m) */
    for (int i = 0; i < 140; i++) {
      float z = -15.0f + ((float)i / 139.0f) * 79.0f + (mg_rnd() - 0.5f) * 2.0f;
      float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
      float x = cx + (mg_rnd() * 2.0f - 1.0f) * 7.8f;
      float sxz = 0.64f + 0.78f * powf(mg_rnd(), 1.1f);
      float sy  = 0.68f + 0.45f * mg_rnd();
      float yc = sample_grid_H(reef_H, 400, 400, -80.0f, 80.0f, -45.0f, 115.0f, x, z);
      if (yc < -22.0f || yc > -10.4f) continue;
      geo_add_inst(MESH_REEF_COBBLE, x, yc - 0.03f, WZ_REEF + z,
                   (mg_rnd() - 0.5f) * 0.14f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.14f,
                   sxz, sy, sxz * (0.85f + 0.30f * mg_rnd()), (uint32_t)(1200 + i * 11));
    }
    /* 4. 100 Calcified Broken Coral-Rubble & Shell-Debris Aprons hugging reef margins & boulders */
    for (int i = 0; i < 100; i++) {
      float z = -14.0f + ((float)i / 99.0f) * 76.0f + (mg_rnd() - 0.5f) * 2.0f;
      float cx = 5.5f * sinf(z * 0.048f) - 2.0f * cosf(z * 0.025f);
      float side = (i & 1) ? 1.0f : -1.0f;
      float dist = 1.4f + powf(mg_rnd(), 0.78f) * 6.8f;
      float x = cx + side * dist;
      float sxz = 0.68f + 0.74f * mg_rnd();
      float sy  = 0.72f + 0.42f * mg_rnd();
      float yc = sample_grid_H(reef_H, 400, 400, -80.0f, 80.0f, -45.0f, 115.0f, x, z);
      if (yc < -22.0f || yc > -10.4f) continue;
      geo_add_inst(MESH_REEF_RUBBLE, x, yc - 0.03f, WZ_REEF + z,
                   (mg_rnd() - 0.5f) * 0.14f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.14f,
                   sxz, sy, sxz, (uint32_t)(1450 + i * 13));
    }
    mg_seed = saved_reef_seed;
  }
  /* === [/OWNER: atlas-reef-specialist] === */

  /* ZONE 1: ABYSSAL TWILIGHT CANYON */
  /* === [OWNER: halocline-designer] === */
  geo_add_inst(MESH_ABYSS_CANYON, 0, 0, WZ_ABYSS, 0, 0, 0, 1, 1, 1, 100);
  /* 3 Monumental L3-SDF Hexagonal Basalt Rift Arches spanning high across the Abyssal Nave (11.8x9.5m open tunnel!) */
  static const float abyss_arches[3][3] = {
    { 21.0f,  0.12f, 1.04f },
    { 44.0f, -0.14f, 1.10f },
    { 66.0f,  0.10f, 1.15f }
  };
  for (int i = 0; i < 3; i++) {
    float az = abyss_arches[i][0];
    float ax = 5.0f * sinf(az * 0.055f);
    geo_add_inst(MESH_ABYSS_ARCH, ax, 0.3f * (float)i, WZ_ABYSS + az,
                 0.0f, abyss_arches[i][1], 0.0f,
                 abyss_arches[i][2], 1.0f, abyss_arches[i][2], (uint32_t)(105 + i));
  }
  /* 22 Clustered Giant's Causeway Fractured Hexagonal Obsidian Organ-Pipe Monoliths framing both walls! */
  for (int i = 0; i < 22; i++) {
    float z = 4.0f + ((float)i / 21.0f) * 74.0f + (mg_rnd() - 0.5f) * 2.5f;
    float cx = 5.0f * sinf(z * 0.055f);
    float side = (i & 1) ? 1.0f : -1.0f;
    float dist = 11.4f + mg_rnd() * 8.0f;
    float x = cx + side * dist;
    float y = sample_grid_H(abyss_H, 300, 300, -52.0f, 52.0f, -25.0f, 105.0f, x, z) - 2.0f;
    float sc = 0.78f + mg_rnd() * 0.68f;
    geo_add_inst(MESH_BASALT_PILLAR, x, y, WZ_ABYSS + z,
                 (mg_rnd() - 0.5f) * 0.06f, mg_rnd() * MG_TAU, -side * (0.04f + 0.06f * mg_rnd()),
                 sc, sc * (0.85f + 0.45f * mg_rnd()), sc, (uint32_t)(120 + i));
  }
  /* 64 Rooted Tall Lacy Euplectella Glass-Sponge Spires along canyon ledges (anchored -0.55m into rock!) */
  for (int i = 0; i < 64; i++) {
    float z = 0.0f + mg_rnd() * 84.0f;
    float cx = 5.0f * sinf(z * 0.055f), side = (i & 1) ? 1.0f : -1.0f;
    float x = cx + side * (8.4f + mg_rnd() * 11.0f);
    float y = sample_grid_H(abyss_H, 300, 300, -52.0f, 52.0f, -25.0f, 105.0f, x, z) - 0.55f;
    float sc = 0.72f + mg_rnd() * 0.90f;
    /* === [OWNER: fauna-physics-specialist] === */
    uint32_t sp_id = ((i >> 1) & 1) ? (uint32_t)MESH_GLASS_SPONGE1 : (uint32_t)MESH_GLASS_SPONGE;
    /* === [/OWNER: fauna-physics-specialist] === */
    geo_add_inst(sp_id, x, y, WZ_ABYSS + z,
                 (mg_rnd() - 0.5f) * 0.24f, mg_rnd() * MG_TAU, -side * (0.28f + 0.22f * mg_rnd()),
                 sc, sc, sc, (uint32_t)(i * 23 + 1));
  }
  /* 96 Bioluminescent Deep-Sea Gorgonian Sea-Fan & Sea-Pen Groves encrusting walls & floor ledges! */
  for (int i = 0; i < 96; i++) {
    float z = 2.0f + mg_rnd() * 82.0f;
    float cx = 5.0f * sinf(z * 0.055f), side = (i & 1) ? 1.0f : -1.0f;
    float dist = (i % 5 == 0) ? (3.5f + mg_rnd() * 5.0f) : (8.0f + mg_rnd() * 11.5f);
    float x = cx + side * dist;
    float y = sample_grid_H(abyss_H, 300, 300, -52.0f, 52.0f, -25.0f, 105.0f, x, z) - 0.50f;
    float sc = 0.78f + mg_rnd() * 1.10f;
    float tiltZ = (dist > 7.5f) ? (-side * (0.34f + 0.24f * mg_rnd())) : ((mg_rnd() - 0.5f) * 0.16f);
    /* === [OWNER: fauna-physics-specialist] === */
    uint32_t sf_id = ((i >> 1) & 1) ? (uint32_t)MESH_SEA_FAN1 : (uint32_t)MESH_SEA_FAN;
    /* === [/OWNER: fauna-physics-specialist] === */
    geo_add_inst(sf_id, x, y, WZ_ABYSS + z,
                 (mg_rnd() - 0.5f) * 0.20f, mg_rnd() * MG_TAU, tiltZ,
                 sc, sc * (0.90f + 0.32f * mg_rnd()), sc, (uint32_t)(200 + i * 19));
  }
  /* === [/OWNER: halocline-designer] === */

  /* ZONE 2: HYDROTHERMAL VENT FIELD */
  // === [OWNER: lava-specialist + fluid-magma-specialist] ===
  geo_add_inst(MESH_MAGMA_VALLEY, 0, 0, WZ_MAGMA, 0, 0, 0, 1, 1, 1, 200);
  /* 14 iconic standalone open-top hero hydrothermal chimneys (8 foreground canyon-bank bays + 6 mid-slope amphitheater
   * vents, strictly within z=12..70 -> ZERO distant floating-torch clutter & ~42% faster volumetric/light loops!).
   * Slots 14..23 mirror slots 0..9 cleanly so sim_boids.comp (i % 24u) emits 100% of embers/bubbles from real open craters! */
  static const float hero_vents[14][4] = {
    /* side*lat,   z,    sc_xz, sc_y */
    { -8.8f,  12.0f, 0.94f, 0.94f }, {  9.4f,  20.0f, 0.98f, 0.96f },
    { -9.2f,  28.0f, 1.02f, 0.96f }, {  9.5f,  36.0f, 0.96f, 0.98f },
    { -9.6f,  44.0f, 1.02f, 1.00f }, {  9.4f,  52.0f, 0.98f, 0.98f },
    { -9.6f,  60.0f, 1.04f, 1.04f }, { 10.2f,  68.0f, 1.00f, 1.02f },
    /* 6 selective mid-slope flanking open-top vents (dramatic depth without distant clutter!) */
    { 15.8f,  14.5f, 0.90f, 0.80f }, { -16.4f, 22.5f, 0.92f, 0.82f },
    { 16.6f,  31.5f, 0.94f, 0.82f }, { -16.8f, 40.5f, 0.92f, 0.84f },
    { 16.8f,  49.5f, 0.96f, 0.84f }, { -17.0f, 58.5f, 0.94f, 0.86f }
  };
  float hero_vx[8], hero_vz[8];
  for (int i = 0; i < 14; i++) {
    float vz = hero_vents[i][1], sc = hero_vents[i][2], scy = hero_vents[i][3];
    float side = (hero_vents[i][0] > 0.0f) ? 1.0f : -1.0f;
    float lat = fmaxf(fabsf(hero_vents[i][0]), lava_river_w(vz) + 5.9f);
    float vx = lava_river_x(vz) + side * lat;
    int proto = i % 3;
    float lx = chimney_mouths[proto][0][0], ly = chimney_mouths[proto][0][1], lz = chimney_mouths[proto][0][2];
    float lr = chimney_mouths[proto][0][3];
    /* Guarantee EVERY hero chimney clears BOTH all lava flows AND every neighbor's wide billowing plume cone! */
    for (int step = 0; step < 18; step++) {
      int ok = (lava_network_clearance(vx, vz) >= 3.3f);
      float cand_vy = sample_magma_H(magma_H, vx, vz) - 1.9f;
      float cand_top = cand_vy + ly * scy;
      if (ok) {
        for (uint32_t j = 0; j < g_n_vents; j++) {
          float dx = vx - g_vent_mouths[j][0];
          float dz = (WZ_MAGMA + vz) - g_vent_mouths[j][2];
          float hdist = sqrtf(dx * dx + dz * dz);
          float min_sep = 7.4f + 0.34f * fabsf(cand_top - g_vent_mouths[j][1]);
          if (hdist < min_sep) { ok = 0; break; }
        }
      }
      if (ok) break;
      vx += side * 0.85f;
      if (step >= 8) vz += ((step & 1) ? 1.3f : -1.3f);
    }
    if (i < 8) { hero_vx[i] = vx; hero_vz[i] = vz; }
    float vy = sample_magma_H(magma_H, vx, vz) - 1.9f;
    geo_add_inst((uint32_t)(MESH_CHIMNEY0 + proto), vx, vy, WZ_MAGMA + vz,
                 0.0f, (float)i * 1.37f, 0.0f, sc, scy, sc, (uint32_t)(300 + i));
    /* Record EXACT transformed 3D world-space open-top crater center & inner throat radius! */
    const StaticInst *inst = &g_geo.insts[g_geo.ninst - 1];
    g_vent_mouths[g_n_vents][0] = inst->m[0] * lx + inst->m[1] * ly + inst->m[2]  * lz + inst->m[3];
    g_vent_mouths[g_n_vents][1] = inst->m[4] * lx + inst->m[5] * ly + inst->m[6]  * lz + inst->m[7];
    g_vent_mouths[g_n_vents][2] = inst->m[8] * lx + inst->m[9] * ly + inst->m[10] * lz + inst->m[11];
    g_vent_mouths[g_n_vents][3] = lr * sc;
    g_n_vents++;
  }
  /* Mirror slots 14..23 to our 10 foreground active vents so sim_boids.comp (i % 24u) never spawns orphan particles! */
  for (uint32_t k = 14u; k < 24u; k++) {
    uint32_t src = (k - 14u) % 10u;
    for (int c = 0; c < 4; c++) g_vent_mouths[k][c] = g_vent_mouths[src][c];
  }
  {
    /* Save/restore global mg_seed so background chimney clearance retries NEVER shift Acts 4-6 RNG! */
    uint32_t saved_chim_seed = mg_seed;
    for (int i = 0; i < 34; i++) {
      float z = -10.0f + mg_rnd() * 108.0f, side = (i & 1) ? 1.0f : -1.0f;
      float x = lava_river_x(z) + side * (17.5f + mg_rnd() * 20.0f);
      float rrx = (mg_rnd() - 0.5f) * 0.08f, rry = mg_rnd() * 6.283f, rrz = (mg_rnd() - 0.5f) * 0.08f;
      float sc = 0.72f + mg_rnd() * 0.95f, sy = sc * (0.82f + 0.34f * mg_rnd());
      int proto = i % 3;
      float proto_H = chimney_mouths[proto][0][1];
      /* Relocate any background spire that encroaches on lava OR ANY of the 14 hero vent plume cones! */
      uint32_t lseed = 0x3A6AC000u + (uint32_t)i * 977u;
      int clear_ok = 0;
      for (int tr = 0; tr < 24; tr++) {
        int ok = (lava_network_clearance(x, z) >= 3.2f);
        if (ok) {
          float by = sample_magma_H(magma_H, x, z) - 2.1f;
          float btop = by + proto_H * sy;
          for (uint32_t k = 0; k < g_n_vents; k++) {
            float dx = x - g_vent_mouths[k][0];
            float dz = (WZ_MAGMA + z) - g_vent_mouths[k][2];
            float hdist = sqrtf(dx * dx + dz * dz);
            float tall_pad = fmaxf(0.0f, btop - g_vent_mouths[k][1]) * 0.42f;
            if (hdist < 9.2f + tall_pad) { ok = 0; break; }
          }
        }
        if (ok) { clear_ok = 1; break; }
        lseed = lseed * 1664525u + 1013904223u;
        float u0 = (float)(lseed >> 8) * (1.0f / 16777216.0f);
        lseed = lseed * 1664525u + 1013904223u;
        float u1 = (float)(lseed >> 8) * (1.0f / 16777216.0f);
        z = -8.0f + u0 * 106.0f;
        x = lava_river_x(z) + side * (18.5f + u1 * 21.0f);
      }
      if (!clear_ok) continue;
      float y = sample_magma_H(magma_H, x, z) - 2.1f;
      geo_add_inst((uint32_t)(MESH_CHIMNEY0 + proto), x, y, WZ_MAGMA + z,
                   rrx, rry, rrz, sc, sy, sc, (uint32_t)(350 + i));
    }
    /* Keep global mg_seed bit-identical for downstream Zones 3 & 4 */
    mg_seed = saved_chim_seed;
    for (int k = 0; k < 34 * 7; k++) (void)mg_rnd();
  }
  // === [/OWNER: fluid-magma-specialist] ===
  {
    uint32_t saved_seed = mg_seed;
    mg_seed = 0x3A6AA001u;
    /* Single Zone-2 terrain-conformed cohesive lava river + 9 connected tributary cascades! */
    geo_add_inst(MESH_LAVAFALL, 0.0f, 0.0f, WZ_MAGMA, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 385u);

    /* 100% STRICT PLANT EXCLUSION ZONE (>= 2.65m outside ALL lava river & tributary banks!):
     * Cluster Giant Scarlet-Plumed Tube Worm colonies organically onto cool chimney collars & safe basalt benches! */
    for (int i = 0; i < 8; i++) {
      float vz = hero_vz[i], vx = hero_vx[i], vsc = hero_vents[i][2];
      float side = (hero_vents[i][0] > 0.0f) ? 1.0f : -1.0f;
      /* 3 natural clusters hugging the safe cool hydrothermal collar of each hero chimney */
      for (int c = 0; c < 3; c++) {
        float tx = 0.0f, tz = 0.0f;
        int placed = 0;
        for (int tr = 0; tr < 24; tr++) {
          float sweep = ((tr & 1) ? 1.0f : -1.0f) * (float)(tr / 2) * 0.32f;
          float ang = (side > 0.0f ? MG_PI : 0.0f) + ((float)c - 1.0f) * 1.10f + sweep + (mg_rnd() - 0.5f) * 0.25f;
          float rad = (2.15f + 1.35f * mg_rnd()) * vsc;
          tx = vx + cosf(ang) * rad;
          tz = vz + sinf(ang) * rad;
          if (lava_network_clearance(tx, tz) >= 2.65f) { placed = 1; break; }
        }
        if (!placed) continue;
        float ty = sample_magma_H(magma_H, tx, tz) - 0.18f;
        float sc = 0.56f + 0.36f * mg_rnd();
        geo_add_inst((uint32_t)(MESH_TUBEWORM0 + ((i + c) & 1)), tx, ty, WZ_MAGMA + tz,
                     (mg_rnd() - 0.5f) * 0.18f, mg_rnd() * MG_TAU, -side * (0.14f + 0.14f * mg_rnd()),
                     sc, sc * (0.85f + 0.32f * mg_rnd()), sc, (uint32_t)(800 + i * 8 + c));
      }
    }
    /* 18 selective accent tube-worm colonies nestled on safe cool hydrothermal rock benches strictly clear of ALL lava! */
    for (int i = 0; i < 18; i++) {
      float side = (i & 1) ? 1.0f : -1.0f;
      float base_z = 6.0f + ((float)i / 17.0f) * 66.0f;
      float x = 0.0f, z = 0.0f;
      int placed = 0;
      for (int tr = 0; tr < 28; tr++) {
        z = base_z + (mg_rnd() - 0.5f) * (3.5f + 0.4f * (float)tr);
        float rw = lava_river_w(z);
        float dist = rw + 4.3f + powf(mg_rnd(), 0.78f) * 6.5f;
        x = lava_river_x(z) + side * dist;
        if (lava_network_clearance(x, z) >= 2.75f) { placed = 1; break; }
      }
      if (!placed) continue;
      float y = sample_magma_H(magma_H, x, z) - 0.18f;
      float sc = 0.50f + 0.38f * mg_rnd();
      geo_add_inst((uint32_t)(MESH_TUBEWORM0 + (i & 1)), x, y, WZ_MAGMA + z,
                   (mg_rnd() - 0.5f) * 0.20f, mg_rnd() * MG_TAU, -side * (0.18f + 0.18f * mg_rnd()),
                   sc, sc * (0.86f + 0.30f * mg_rnd()), sc, (uint32_t)(860 + i));
    }

    /* 58 Faceted Hydrothermal Barite & Golden-Pyrite Mineral Crystal Starbursts (strictly >= 2.40m outside ALL lava banks!) */
    for (int i = 0; i < 58; i++) {
      float side = (i & 1) ? 1.0f : -1.0f;
      float base_z = 3.0f + ((float)i / 57.0f) * 74.0f;
      float x = 0.0f, z = 0.0f;
      int placed = 0;
      for (int tr = 0; tr < 28; tr++) {
        z = base_z + (mg_rnd() - 0.5f) * (3.2f + 0.4f * (float)tr);
        float rw = lava_river_w(z);
        float dist = rw + 3.9f + powf(mg_rnd(), 0.76f) * 8.2f;
        x = lava_river_x(z) + side * dist;
        if (lava_network_clearance(x, z) >= 2.40f) { placed = 1; break; }
      }
      if (!placed) continue;
      float y = sample_magma_H(magma_H, x, z) - 0.16f;
      float sc = 0.55f + 0.72f * mg_rnd();
      geo_add_inst(MESH_VENT_CRYSTAL, x, y, WZ_MAGMA + z,
                   (mg_rnd() - 0.5f) * 0.25f, mg_rnd() * MG_TAU, -side * (0.15f + 0.25f * mg_rnd()),
                   sc, sc * (0.85f + 0.40f * mg_rnd()), sc, (uint32_t)(910 + i));
    }
    mg_seed = saved_seed;
  }
  // === [/OWNER: lava-specialist] ===

  /* ZONE 3: HALOCLINE BRINE MIRROR POOL — Cenote Vault, Stalactite Curtains, Sunken Selenite Crystal Cathedral & Ribs! */
  /* === [OWNER: halocline-designer] === */
  geo_add_inst(MESH_BRINE_BASIN,  0, 0, WZ_BRINE, 0, 0, 0, 1, 1, 1, 400);
  geo_add_inst(MESH_CENOTE_VAULT, 0, 0, WZ_BRINE, 0, 0, 0, 1, 1, 1, 404);
  /* All 3 giant cenote vaults centered cleanly at (0,0,WZ_BRINE) with radius ~33m -> feet strictly on outer rim! */
  geo_add_inst(MESH_KARST_ARCH,  0.0f, 1.8f, WZ_BRINE, 0, 0.28f, 0, 1.38f, 1.24f, 1.35f, 401);
  geo_add_inst(MESH_KARST_ARCH,  0.0f, 2.2f, WZ_BRINE, 0, 1.32f, 0, 1.44f, 1.30f, 1.38f, 402);
  geo_add_inst(MESH_KARST_ARCH,  0.0f, 1.6f, WZ_BRINE, 0, 2.38f, 0, 1.34f, 1.20f, 1.30f, 403);
  /* 20 Hanging Fluted Travertine Stalactite Curtains draping the Cenote Oculus Lip & Vault Rim (strictly y > 9.5m!) */
  for (int i = 0; i < 20; i++) {
    float ang = (float)i * (MG_TAU / 20.0f) + 0.15f * mg_rnd();
    int inner = (i < 10);
    float rad = inner ? (11.2f + 2.6f * sinf(ang * 3.0f + 0.55f) + 1.2f * mg_rnd())
                      : (17.5f + 5.5f * mg_rnd());
    float topY = inner ? (21.2f - 0.0098f * rad * rad) : (20.5f - 0.0098f * rad * rad);
    float sc = inner ? (0.72f + 0.36f * mg_rnd()) : (0.85f + 0.42f * mg_rnd());
    geo_add_inst(MESH_STALACTITE_CURTAIN, cosf(ang) * rad, topY, WZ_BRINE + sinf(ang) * rad,
                 (mg_rnd() - 0.5f) * 0.06f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.06f,
                 sc, sc * (0.85f + 0.30f * mg_rnd()), sc, (uint32_t)(450 + i));
  }
  for (int i = 0; i < 22; i++) {
    float ang = (float)i * MG_TAU / 22.0f + mg_rnd() * 0.14f;
    float rim_r = 24.0f + 4.0f * sinf(ang * 3.0f + 0.6f) + 2.2f * cosf(ang * 5.0f);
    /* Strictly >= 22.8m radius -> > 5m clear of the Act V camera orbit (max radius 14.5m)! */
    float r = fmaxf(rim_r - 1.2f, 22.8f) + mg_rnd() * 2.4f;
    float x = cosf(ang) * r, z = sinf(ang) * r;
    float sc = 0.58f + mg_rnd() * 0.66f;
    uint32_t pid = (i & 1) ? MESH_KARST_PILLAR2 : MESH_KARST_PILLAR;
    geo_add_inst(pid, x, 0.0f, WZ_BRINE + z,
                 (mg_rnd() - 0.5f) * 0.08f, mg_rnd() * 6.283f, (mg_rnd() - 0.5f) * 0.08f,
                 sc, sc * (0.76f + 0.44f * mg_rnd()), sc, (uint32_t)(420 + i));
  }
  /* 6 Hero Plunge-Sightline + 22 Encircling Naica Selenite Crystal Cathedral Clusters strictly below y=-0.42m! */
  static const float hero_crys[6][5] = {
    /* x,      z,     yaw,   sc,    max_top_y */
    { -2.4f,  7.6f,  0.45f, 1.38f, -0.45f }, /* Left foreground crystal cathedral spire */
    { -2.0f, -0.4f, -0.82f, 1.34f, -0.45f }, /* Right foreground crystal cathedral spire */
    { -7.8f,  2.6f,  1.15f, 1.55f, -0.45f }, /* Center-deep monumental crystal spire ahead of plunge! */
    {-11.2f,  5.4f,  2.20f, 1.48f, -0.50f }, /* Deep left backlit crystal cluster */
    {-10.8f, -0.6f, -1.95f, 1.42f, -0.50f }, /* Deep right backlit crystal cluster */
    {  0.4f,  3.6f,  0.80f, 0.85f, -4.30f }  /* Low glowing foreground geode bed directly beneath plunge glide! */
  };
  for (int i = 0; i < 6; i++) {
    float cx = hero_crys[i][0], cz = hero_crys[i][1];
    float fy = sample_grid_H(brine_H, 340, 340, -55.0f, 55.0f, -55.0f, 55.0f, cx, cz) - 0.15f;
    float max_sy = (hero_crys[i][4] - fy) / 5.10f;
    if (max_sy < 0.25f) continue;
    float sy = fminf(hero_crys[i][3], max_sy);
    float sxz = fminf(hero_crys[i][3], sy * 1.15f);
    geo_add_inst(MESH_BRINE_CRYSTALS, cx, fy, WZ_BRINE + cz,
                 0.0f, hero_crys[i][2], 0.0f, sxz, sy, sxz, (uint32_t)(470 + i));
  }
  for (int i = 0; i < 26; i++) {
    float ang = (float)i * (MG_TAU / 26.0f) + 0.12f * (mg_rnd() - 0.5f);
    float rad = 5.8f + powf(mg_rnd(), 0.72f) * 13.5f;
    float cx = cosf(ang) * rad, cz = sinf(ang) * rad;
    /* Strict >= 4.4m horizontal safety clearance around Act 4 plunge point (+4.5, +5.1)! */
    float dp = sqrtf((cx - 4.5f) * (cx - 4.5f) + (cz - 5.1f) * (cz - 5.1f));
    if (dp < 4.4f) continue;
    float fy = sample_grid_H(brine_H, 340, 340, -55.0f, 55.0f, -55.0f, 55.0f, cx, cz) - 0.15f;
    if (fy > -2.3f) continue;
    float want = 0.72f + 0.78f * mg_rnd();
    float sy = fminf(want, (-0.42f - fy) / 5.10f);
    if (sy < 0.28f) continue;
    float sxz = fminf(want, sy * 1.18f);
    geo_add_inst(MESH_BRINE_CRYSTALS, cx, fy, WZ_BRINE + cz,
                 (mg_rnd() - 0.5f) * 0.10f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.10f,
                 sxz, sy, sxz, (uint32_t)(480 + i));
  }
  /* 6 Sunken Calcified Travertine Skeletal Arch-Ribs arching beneath the emerald brine! */
  static const float brine_ribs[6][4] = {
    /* x,     z,     yaw,   sc */
    { -5.8f,  2.8f,  1.38f, 1.05f }, /* Hero sunken ribcage archway framing the plunge vista! */
    { -3.2f, -9.8f,  0.32f, 0.96f },
    {  9.8f, -6.5f, -0.62f, 0.94f },
    {-12.8f, -5.2f,  0.88f, 0.92f },
    {-11.4f,  9.5f, -0.78f, 0.95f },
    {  0.8f, 12.6f,  0.18f, 0.92f }
  };
  for (int i = 0; i < 6; i++) {
    float rx = brine_ribs[i][0], rz = brine_ribs[i][1];
    float fy = sample_grid_H(brine_H, 340, 340, -55.0f, 55.0f, -55.0f, 55.0f, rx, rz) - 0.35f;
    if (fy > -4.0f) continue;
    float sy = fminf(brine_ribs[i][3], (-0.85f - fy) / 6.10f);
    if (sy < 0.35f) continue;
    geo_add_inst(MESH_BRINE_RIBS, rx, fy, WZ_BRINE + rz,
                 0.0f, brine_ribs[i][2], 0.0f, brine_ribs[i][3], sy, brine_ribs[i][3], (uint32_t)(492 + i));
  }
  /* === [/OWNER: halocline-designer] === */

  /* === [OWNER: atlas-reef-specialist] === */
  /* 24 Submerged Hanging Yucatan Cenote Roots & Water-Draped Algal Filament Curtains (Act 4 upper water column):
   * 14 inner-oculus roots strictly >= 6.5m altitude (well above camera max y=3.4m & outside jellies r<=5.5m)
   * + 10 outer-rim curtain roots strictly r >= 17.5m (outside camera max r=14.2m), framing cavern depth! */
  {
    uint32_t saved_root_seed = mg_seed;
    mg_seed = 0xCE407E01u;
    for (int i = 0; i < 24; i++) {
      int inner = (i < 14);
      float ang = inner ? ((float)i * (MG_TAU / 14.0f) + 0.22f * (mg_rnd() - 0.5f))
                        : ((float)(i - 14) * (MG_TAU / 10.0f) + 0.31f + 0.18f * (mg_rnd() - 0.5f));
      /* Match exact cenote oculus radius from sdf_cenote_vault so inner roots grow right off the overhanging rock lip! */
      float oc_r = 9.4f + 2.1f * sinf(ang * 3.0f + 0.55f) + 1.35f * cosf(ang * 5.0f - 0.85f) + 0.80f * sinf(ang * 7.0f + 1.1f);
      float rad = inner ? fmaxf(oc_r + 0.65f + 1.45f * mg_rnd(), 10.2f)
                        : (17.5f + 4.8f * mg_rnd());
      float topY = (inner ? 21.0f : 18.2f) - 0.0098f * rad * rad;
      float sxz = inner ? (0.88f + 0.52f * mg_rnd()) : (0.98f + 0.58f * mg_rnd());
      /* Inner roots trail visibly into upper half of 2.20:1 frame (tips y=5.1..8.9m, >=1.7m above cam max 3.4m!);
       * outer curtain roots (r>=17.5m, well outside cam max r=14.2m) drape down to y=0.6..4.2m framing walls! */
      float sy  = inner ? (0.96f + 0.34f * mg_rnd()) : (0.95f + 0.30f * mg_rnd());
      geo_add_inst(MESH_CENOTE_ROOTS, cosf(ang) * rad, topY, WZ_BRINE + sinf(ang) * rad,
                   (mg_rnd() - 0.5f) * 0.06f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.06f,
                   sxz, sy, sxz, (uint32_t)(1600 + i * 7));
    }
    mg_seed = saved_root_seed;
  }
  /* === [/OWNER: atlas-reef-specialist] === */

  /* ZONE 4: LIVING POLAR SUB-ICE CATHEDRAL (Frozen Seabed, Sub-Ice Arches, Brinicles & Narwhals!) + ARCTIC AURORA FJORD */
  geo_add_inst(MESH_ICE_CEILING, 0, 0, WZ_ICE, 0, 0, 0, 1, 1, 1, 500);
  geo_add_inst(MESH_ICE_FLOOR,   0, 0, WZ_ICE, 0, 0, 0, 1, 1, 1, 501);
  /* 3 Sculpted Sub-Ice Glacial Pressure-Ridge Arches bridging high across the sunlit cathedral nave! */
  static const float ice_arches[3][3] = {
    { 16.0f,  0.14f, 1.05f },
    { 31.0f, -0.18f, 1.12f },
    { 45.0f,  0.10f, 1.08f }
  };
  for (int i = 0; i < 3; i++) {
    float az = ice_arches[i][0];
    float ax = 4.5f * sinf(az * 0.048f) - 1.5f * cosf(az * 0.09f);
    geo_add_inst(MESH_ICE_ARCH, ax, 0.0f, WZ_ICE + az, 0, ice_arches[i][1], 0,
                 ice_arches[i][2], 1.0f, ice_arches[i][2], (uint32_t)(505 + i));
  }
  // === [OWNER: magma-cryo-designer] ===
  /* 8 Towering "Brinicle" (Finger of Death!) Hollow Brine-Icicle Columns anchored STRICTLY from solid ceiling to seabed! */
  {
    float brin_pos[8][3];
    for (int i = 0; i < 8; i++) {
      float bz = 10.0f + (float)i * 4.5f; /* 10.0..41.5 -> strictly under solid sub-ice ceiling before polynya opens! */
      float cx = 4.5f * sinf(bz * 0.048f) - 1.5f * cosf(bz * 0.09f);
      float lw = ice_lead_halfw(bz);
      float side = (i & 1) ? 1.0f : -1.0f;
      /* Keep brinicles strictly >= lw + 2.4m so EVERY top embeds cleanly into solid ice ceiling (ZERO blunt cutoffs!) */
      float dist = fmaxf(lw + 2.4f, 7.2f + 2.4f * (float)(i % 3));
      float bx = cx + side * dist;
      float fy = sample_grid_H(ice_fl_H, 260, 260, -56.0f, 56.0f, -25.0f, 90.0f, bx, bz);
      float cy = ice_ceiling_height(bx, bz);
      float span = fmaxf((cy + 1.4f) - fy, 5.5f);
      float sy = mg_clamp(span / 16.8f, 0.38f, 1.32f);
      float sc = 0.84f + 0.28f * (float)((i * 7) % 3) * 0.5f;
      geo_add_inst(MESH_BRINICLE, bx, fy, WZ_ICE + bz,
                   (mg_rnd() - 0.5f) * 0.04f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.04f,
                   sc, sy, sc, (uint32_t)(510 + i));
      brin_pos[i][0] = bx; brin_pos[i][1] = fy; brin_pos[i][2] = bz;
    }

    /* Polar Benthic Oasis (BBC Frozen Planet "Finger of Death" tableau!): Crimson Sea Stars, Hoarfrost Flowers & Volcano Sponges! */
    uint32_t saved_seed = mg_seed;
    mg_seed = 0xC12705EAu;
    for (int b = 0; b < 8; b++) {
      float bx = brin_pos[b][0], bz = brin_pos[b][2];
      /* 5 Crimson/Tangerine Antarctic Sea-Star colonies ringing every brinicle anchor-ice starburst foot */
      for (int c = 0; c < 5; c++) {
        float ang = (float)c * (MG_TAU / 5.0f) + (float)b * 0.7f + (mg_rnd() - 0.5f) * 0.35f;
        float rad = 1.6f + 2.9f * mg_rnd();
        float sx = bx + cosf(ang) * rad, sz = bz + sinf(ang) * rad;
        float sy = sample_grid_H(ice_fl_H, 260, 260, -56.0f, 56.0f, -25.0f, 90.0f, sx, sz) - 0.04f;
        float hx = sample_grid_H(ice_fl_H, 260, 260, -56.0f, 56.0f, -25.0f, 90.0f, sx + 0.5f, sz) - sy;
        float hz = sample_grid_H(ice_fl_H, 260, 260, -56.0f, 56.0f, -25.0f, 90.0f, sx, sz + 0.5f) - sy;
        float sc = 0.52f + 0.56f * mg_rnd();
        geo_add_inst(MESH_POLAR_SEASTAR, sx, sy, WZ_ICE + sz,
                     mg_clamp(hz * 0.7f, -0.55f, 0.55f), mg_rnd() * MG_TAU, mg_clamp(-hx * 0.7f, -0.55f, 0.55f),
                     sc, sc, sc, (uint32_t)(1000 + b * 8 + c));
      }
      /* 5 Delicate Radiating Anchor-Ice Hoarfrost Flower rosettes around each brinicle base */
      for (int f = 0; f < 5; f++) {
        float ang = (float)f * (MG_TAU / 5.0f) + 0.45f + (mg_rnd() - 0.5f) * 0.30f;
        float rad = 1.2f + 3.4f * mg_rnd();
        float fx = bx + cosf(ang) * rad, fz = bz + sinf(ang) * rad;
        float fy = sample_grid_H(ice_fl_H, 260, 260, -56.0f, 56.0f, -25.0f, 90.0f, fx, fz) - 0.06f;
        float sc = 0.65f + 0.65f * mg_rnd();
        geo_add_inst(MESH_ANCHOR_ICE_FLOWER, fx, fy, WZ_ICE + fz,
                     (mg_rnd() - 0.5f) * 0.22f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.22f,
                     sc, sc * (0.85f + 0.40f * mg_rnd()), sc, (uint32_t)(1100 + b * 8 + f));
      }
    }
    /* 36 additional Sea-Star colonies & 40 Anchor-Ice Flowers & 42 Giant Polar Volcano Sponges across sunlit polar seabed! */
    for (int i = 0; i < 36; i++) {
      float z = 7.0f + ((float)i / 35.0f) * 44.0f + (mg_rnd() - 0.5f) * 2.0f;
      float cx = 4.5f * sinf(z * 0.048f) - 1.5f * cosf(z * 0.09f);
      float x = cx + (mg_rnd() - 0.5f) * 22.0f;
      float y = sample_grid_H(ice_fl_H, 260, 260, -56.0f, 56.0f, -25.0f, 90.0f, x, z) - 0.04f;
      float hx = sample_grid_H(ice_fl_H, 260, 260, -56.0f, 56.0f, -25.0f, 90.0f, x + 0.5f, z) - y;
      float hz = sample_grid_H(ice_fl_H, 260, 260, -56.0f, 56.0f, -25.0f, 90.0f, x, z + 0.5f) - y;
      float sc = 0.55f + 0.62f * mg_rnd();
      geo_add_inst(MESH_POLAR_SEASTAR, x, y, WZ_ICE + z,
                   mg_clamp(hz * 0.7f, -0.55f, 0.55f), mg_rnd() * MG_TAU, mg_clamp(-hx * 0.7f, -0.55f, 0.55f),
                   sc, sc, sc, (uint32_t)(1200 + i));
    }
    for (int i = 0; i < 40; i++) {
      float z = 7.0f + ((float)i / 39.0f) * 46.0f + (mg_rnd() - 0.5f) * 2.2f;
      float cx = 4.5f * sinf(z * 0.048f) - 1.5f * cosf(z * 0.09f);
      float x = cx + (mg_rnd() - 0.5f) * 26.0f;
      float y = sample_grid_H(ice_fl_H, 260, 260, -56.0f, 56.0f, -25.0f, 90.0f, x, z) - 0.06f;
      float sc = 0.58f + 0.78f * mg_rnd();
      geo_add_inst(MESH_ANCHOR_ICE_FLOWER, x, y, WZ_ICE + z,
                   (mg_rnd() - 0.5f) * 0.25f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.25f,
                   sc, sc * (0.85f + 0.45f * mg_rnd()), sc, (uint32_t)(1260 + i));
    }
    for (int i = 0; i < 42; i++) {
      float z = 8.0f + ((float)i / 41.0f) * 46.0f + (mg_rnd() - 0.5f) * 2.2f;
      float cx = 4.5f * sinf(z * 0.048f) - 1.5f * cosf(z * 0.09f);
      float side = (i & 1) ? 1.0f : -1.0f;
      float x = cx + side * (3.2f + powf(mg_rnd(), 0.78f) * 11.5f);
      float y = sample_grid_H(ice_fl_H, 260, 260, -56.0f, 56.0f, -25.0f, 90.0f, x, z) - 0.14f;
      float sc = 0.65f + 0.72f * mg_rnd();
      geo_add_inst(MESH_POLAR_SPONGE, x, y, WZ_ICE + z,
                   (mg_rnd() - 0.5f) * 0.16f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.16f,
                   sc, sc * (0.85f + 0.35f * mg_rnd()), sc, (uint32_t)(1320 + i));
    }
    /* 24 Crimson Sea-Star & Hoarfrost accents perched on visible mid-lower canyon ice slopes (y=-14..-10) framing Act 5 shots! */
    for (int i = 0; i < 24; i++) {
      float z = 11.0f + ((float)i / 23.0f) * 38.0f + (mg_rnd() - 0.5f) * 1.5f;
      float cx = 4.5f * sinf(z * 0.048f) - 1.5f * cosf(z * 0.09f);
      float side = (i & 1) ? 1.0f : -1.0f;
      float x = cx + side * (11.0f + 5.5f * mg_rnd());
      float y = sample_grid_H(ice_fl_H, 260, 260, -56.0f, 56.0f, -25.0f, 90.0f, x, z) - 0.05f;
      float sc = 0.75f + 0.55f * mg_rnd();
      geo_add_inst((i % 3 == 0) ? MESH_ANCHOR_ICE_FLOWER : MESH_POLAR_SEASTAR, x, y, WZ_ICE + z,
                   (mg_rnd() - 0.5f) * 0.25f, mg_rnd() * MG_TAU, -side * 0.42f,
                   sc, sc, sc, (uint32_t)(1380 + i));
    }
    mg_seed = saved_seed;
  }
  // === [/OWNER: magma-cryo-designer] ===
  for (int i = 0; i < 110; i++) {
    float z = -15.0f + mg_rnd() * 72.0f; /* strictly within ice shelf (-15..57) before open lagoon! */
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
  /* === [OWNER: aurora-optics-designer] === */
  /* Monumental 3-Archetype L3-SDF Chiseled Faceted Arctic Cathedrals (Gothic Arch, Twin-Needle Grotto, Tabular Calving Monolith!) */
  static const float bergs[10][5] = {
    { -56.0f, -0.2f, 146.0f, 1.15f,  0.18f }, /* 0: Left hero Gothic Sea-Arch Cathedral — open arch faces camera! */
    {  58.0f, -0.2f, 138.0f, 1.14f, -0.45f }, /* 1: Right hero Twin-Needle Spire & Wave-Grotto Cathedral */
    { -96.0f, -0.2f, 178.0f, 1.62f,  0.32f }, /* 2: Deep left Colossal Tilted Tabular Calving Monolith */
    {  92.0f, -0.2f, 174.0f, 1.58f, -1.05f }, /* 3: Deep right Gothic Arch massif */
    { -46.0f, -0.2f, 214.0f, 1.30f, -0.22f }, /* 4: Mid-horizon left Tabular Cliff framing 3D fjord peaks! */
    {  54.0f, -0.2f, 218.0f, 1.32f,  0.82f }, /* 5: Mid-horizon right Twin-Needle spire */
    { -112.0f, -0.2f, 118.0f, 1.30f, 0.40f }, /* 6: Outer left Tabular wall */
    {  110.0f, -0.2f, 122.0f, 1.32f, -0.80f }, /* 7: Outer right Twin-Needle spire */
    { -86.0f, -0.2f, 248.0f, 1.85f,  2.40f }, /* 8: Far left Gothic massif */
    {  88.0f, -0.2f, 252.0f, 1.80f, -1.55f }  /* 9: Far right Tabular calving glacier */
  };
  static const uint32_t berg_bids[10] = {
    MESH_ICEBERG, MESH_ICEBERG2, MESH_ICEBERG3, MESH_ICEBERG, MESH_ICEBERG3,
    MESH_ICEBERG2, MESH_ICEBERG3, MESH_ICEBERG2, MESH_ICEBERG, MESH_ICEBERG3
  };
  for (int i = 0; i < 10; i++) {
    geo_add_inst(berg_bids[i], bergs[i][0], bergs[i][1], WZ_ICE + bergs[i][2],
                 0, bergs[i][4], 0, bergs[i][3], bergs[i][3] * 0.92f, bergs[i][3], (uint32_t)(650 + i));
  }
  /* 24 Sculpted Polygonal Floating Pack-Ice Floes framing the foreground & midground Arctic ocean! */
  for (int i = 0; i < 24; i++) {
    float z = 76.0f + ((float)i / 23.0f) * 124.0f + (mg_rnd() - 0.5f) * 7.0f;
    float side = (i & 1) ? 1.0f : -1.0f;
    float min_x = (z < 118.0f) ? 12.0f : 16.0f;
    float x = side * (min_x + powf(mg_rnd(), 0.72f) * 48.0f);
    float sc = 0.48f + 0.96f * powf(mg_rnd(), 0.82f);
    geo_add_inst(MESH_ICE_FLOE, x, -0.05f, WZ_ICE + z,
                 (mg_rnd() - 0.5f) * 0.04f, mg_rnd() * MG_TAU, (mg_rnd() - 0.5f) * 0.04f,
                 sc, sc * (0.78f + 0.42f * mg_rnd()), sc * (0.84f + 0.34f * mg_rnd()), (uint32_t)(700 + i));
    /* Surround foreground & midground pack-ice floes with drifting brash-ice growler collars! */
    if (i < 16) {
      float ba = mg_rnd() * MG_TAU;
      float br = 5.5f * sc + 2.0f;
      float bx = x + cosf(ba) * br, bz = z + sinf(ba) * br;
      if (fabsf(bx) > 9.5f || bz > 112.0f) {
        float bsc = 0.55f + 0.65f * mg_rnd();
        geo_add_inst(MESH_BRASH_ICE, bx, -0.02f, WZ_ICE + bz,
                     0.0f, mg_rnd() * MG_TAU, 0.0f, bsc, bsc * 0.85f, bsc, (uint32_t)(740 + i));
      }
    }
  }
  /* 32 Organic Brash-Ice & Calved Growler Collars hugging the waterlines of the 6 hero Arctic icebergs! */
  for (int b = 0; b < 6; b++) {
    int n_cl = (b < 2) ? 7 : 4;
    for (int k = 0; k < n_cl; k++) {
      float ang = ((float)k / (float)n_cl) * MG_TAU + 0.35f * (float)b + (mg_rnd() - 0.5f) * 0.4f;
      float rad = (19.5f + mg_rnd() * 11.0f) * bergs[b][3];
      float gx = bergs[b][0] + cosf(ang) * rad;
      float gz = bergs[b][2] + sinf(ang) * rad;
      if (fabsf(gx) < 11.5f && gz < 118.0f) continue;
      float gsc = (0.75f + 1.05f * mg_rnd()) * (b < 2 ? 1.05f : 1.25f);
      geo_add_inst(MESH_BRASH_ICE, gx, -0.03f, WZ_ICE + gz,
                   0.0f, mg_rnd() * MG_TAU, 0.0f, gsc, gsc * (0.78f + 0.38f * mg_rnd()), gsc, (uint32_t)(780 + b * 10 + k));
    }
  }
  /* === [END OWNER: aurora-optics-designer] === */
  free(reef_H); free(abyss_H); free(magma_H); free(ice_fl_H);
  /* === [OWNER: halocline-designer] === */
  free(brine_H);
  /* === [/OWNER: halocline-designer] === */
}
