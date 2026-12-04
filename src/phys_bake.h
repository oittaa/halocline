/* === [OWNER: fauna-physics-specialist] === */
/* phys_bake.h — RAM-Precompute #4: Pre-Simulated Looping Physics Keyframe Baker in RAM -> VRAM.
 * Pre-simulates 48-frame seamlessly periodic physics loops during CPU preload:
 *   1. Act 2 Abyssal Flora (MESH_SEA_FAN, MESH_SEA_FAN1, MESH_GLASS_SPONGE):
 *      Genuine XPBD inextensible distance-constraint + elastic-restoring + quadratic fluid-drag
 *      deep-ocean current simulation (3 warm-up/limit cycles, roots 100% bolted, organic tip lag!).
 *   2. Act 6 Arctic Seabirds (MESH_DYN_BIRD):
 *      3-joint anatomical wingbeat + soaring glide cycle coupled with a 2nd-order aeroelastic
 *      damped spring-mass ODE for flexible primary-feather tip whip & trailing-edge camber lag!
 * Packs all 48 keyframes compactly at 16 bytes/vert/frame (pos.xyz + NaN-free 28-bit octahedral
 * normal) into 16 GeoVert slots/vert inside g_geo.verts (zero extra Vulkan descriptor bindings!). */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define PHYS_KF_COUNT   48u
#define PHYS_KF_STRIDE  16u /* 48 frames / 3 vec4 slots per GeoVert = 16 GeoVerts per vertex */

/* Telemetry for RAM-Precompute #4 reporting */
static size_t g_phys_peak_ram_bytes = 0;
static size_t g_phys_vram_bytes     = 0;

/* Safe 28-bit octahedral normal packer: guarantees finite positive normal IEEE-754 float32
 * (exponent in [64..95] via 0x20000000u prefix -> NEVER NaN, NEVER Inf, NEVER denormal!). */
static float phys_pack_oct_safe(float nx, float ny, float nz) {
  float l1 = fabsf(nx) + fabsf(ny) + fabsf(nz);
  if (l1 < 1e-8f) { nx = 0.0f; ny = 1.0f; nz = 0.0f; l1 = 1.0f; }
  float ox = nx / l1, oy = ny / l1;
  if (nz < 0.0f) {
    float tx = (1.0f - fabsf(oy)) * (ox >= 0.0f ? 1.0f : -1.0f);
    float ty = (1.0f - fabsf(ox)) * (oy >= 0.0f ? 1.0f : -1.0f);
    ox = tx; oy = ty;
  }
  int ix = (int)floorf((ox * 0.5f + 0.5f) * 16383.0f + 0.5f);
  int iy = (int)floorf((oy * 0.5f + 0.5f) * 16383.0f + 0.5f);
  if (ix < 0) ix = 0; else if (ix > 16383) ix = 16383;
  if (iy < 0) iy = 0; else if (iy > 16383) iy = 16383;
  uint32_t bits = 0x20000000u | (uint32_t)ix | ((uint32_t)iy << 14u);
  float out;
  memcpy(&out, &bits, 4);
  return out;
}

/* Compute exact smooth area-weighted vertex normals for all 48 keyframes & pack into g_geo.verts.
 * Returns starting GeoVert offset (kf_voff) inside g_geo.verts. */
static uint32_t phys_pack_frames_to_geo(const float *pos_frames, uint32_t nv,
                                        const uint32_t *idx, uint32_t ni) {
  float *nrm_frames = (float *)calloc((size_t)PHYS_KF_COUNT * nv * 3u, sizeof(float));
  size_t cur_ram = (size_t)PHYS_KF_COUNT * nv * 6u * sizeof(float);
  if (cur_ram > g_phys_peak_ram_bytes) g_phys_peak_ram_bytes = cur_ram;

  #pragma omp parallel for schedule(static)
  for (int f = 0; f < (int)PHYS_KF_COUNT; f++) {
    const float *P = pos_frames + (size_t)f * nv * 3u;
    float *N       = nrm_frames + (size_t)f * nv * 3u;
    for (uint32_t t = 0; t < ni; t += 3u) {
      uint32_t ia = idx[t], ib = idx[t + 1u], ic = idx[t + 2u];
      float ax = P[ia*3], ay = P[ia*3+1], az = P[ia*3+2];
      float e1x = P[ib*3] - ax, e1y = P[ib*3+1] - ay, e1z = P[ib*3+2] - az;
      float e2x = P[ic*3] - ax, e2y = P[ic*3+1] - ay, e2z = P[ic*3+2] - az;
      float nx = e1y * e2z - e1z * e2y;
      float ny = e1z * e2x - e1x * e2z;
      float nz = e1x * e2y - e1y * e2x;
      N[ia*3] += nx; N[ia*3+1] += ny; N[ia*3+2] += nz;
      N[ib*3] += nx; N[ib*3+1] += ny; N[ib*3+2] += nz;
      N[ic*3] += nx; N[ic*3+1] += ny; N[ic*3+2] += nz;
    }
    for (uint32_t v = 0; v < nv; v++) {
      float nx = N[v*3], ny = N[v*3+1], nz = N[v*3+2];
      float l = sqrtf(nx*nx + ny*ny + nz*nz);
      if (l > 1e-8f) { N[v*3] = nx / l; N[v*3+1] = ny / l; N[v*3+2] = nz / l; }
      else           { N[v*3] = 0.0f;   N[v*3+1] = 1.0f;   N[v*3+2] = 0.0f; }
    }
  }

  uint32_t need_gv = PHYS_KF_STRIDE * nv;
  geo_reserve_v(need_gv);
  uint32_t kf_voff = g_geo.nv;
  g_geo.nv += need_gv;
  g_phys_vram_bytes += (size_t)need_gv * sizeof(GeoVert);

  GeoVert *dst = g_geo.verts + kf_voff;
  for (uint32_t f = 0; f < PHYS_KF_COUNT; f++) {
    uint32_t tidx = f / 3u, slot = f % 3u;
    const float *P = pos_frames + (size_t)f * nv * 3u;
    const float *N = nrm_frames + (size_t)f * nv * 3u;
    GeoVert *row = dst + (size_t)tidx * nv;
    for (uint32_t v = 0; v < nv; v++) {
      float px = P[v*3], py = P[v*3+1], pz = P[v*3+2];
      float on = phys_pack_oct_safe(N[v*3], N[v*3+1], N[v*3+2]);
      if (slot == 0u)      { row[v].px = px; row[v].py = py; row[v].pz = pz; row[v].uvx = on; }
      else if (slot == 1u) { row[v].nx = px; row[v].ny = py; row[v].nz = pz; row[v].uvy = on; }
      else                 { row[v].r  = px; row[v].g  = py; row[v].b  = pz; row[v].mat = on; }
    }
  }

  free(nrm_frames);
  return kf_voff;
}

/* ---- 1. Act 2 Abyssal Flora: 48-Frame Looping XPBD + Quadratic Fluid-Drag Simulation ---- */
typedef struct { uint32_t a, b; float rest_len; } PhysEdge;

static uint32_t phys_bake_xpbd_flora(int mesh_id, float dir_ang, float current_amp,
                                     float pin_y, float stiff_base, float compliance, float phase_off) {
  MeshRange *mr = &g_geo.ranges[mesh_id];
  const uint32_t nv = mr->v_cnt, ni = mr->i_cnt;
  const GeoVert *V = g_geo.verts + mr->v_off;
  const uint32_t *I = g_geo.idx + mr->i_off;

  /* 1. Spatial-hash weld coincident vertices (e.g. UV seams) so XPBD never splits seams */
  uint32_t vht_sz = 16u;
  while (vht_sz < nv * 4u) vht_sz <<= 1;
  uint32_t vmask = vht_sz - 1u;
  uint32_t *vht = (uint32_t *)malloc((size_t)vht_sz * sizeof(uint32_t));
  memset(vht, 0xFF, (size_t)vht_sz * sizeof(uint32_t));

  uint32_t *v2p = (uint32_t *)malloc((size_t)nv * sizeof(uint32_t));
  float *rest = (float *)malloc((size_t)nv * 3u * sizeof(float));
  uint32_t np = 0;
  float max_y = pin_y + 0.5f;

  for (uint32_t v = 0; v < nv; v++) {
    float x = V[v].px, y = V[v].py, z = V[v].pz;
    if (y > max_y) max_y = y;
    int32_t qx = (int32_t)floorf(x * 2000.0f + 0.5f);
    int32_t qy = (int32_t)floorf(y * 2000.0f + 0.5f);
    int32_t qz = (int32_t)floorf(z * 2000.0f + 0.5f);
    uint32_t h = ((uint32_t)qx * 73856093u) ^ ((uint32_t)qy * 19349663u) ^ ((uint32_t)qz * 83492791u);
    uint32_t slot = h & vmask;
    uint32_t pid = 0xFFFFFFFFu;
    for (;;) {
      uint32_t cur = vht[slot];
      if (cur == 0xFFFFFFFFu) {
        pid = np++;
        rest[pid*3] = x; rest[pid*3+1] = y; rest[pid*3+2] = z;
        vht[slot] = pid;
        break;
      }
      float dx = rest[cur*3] - x, dy = rest[cur*3+1] - y, dz = rest[cur*3+2] - z;
      if (dx*dx + dy*dy + dz*dz < 1e-6f) { pid = cur; break; }
      slot = (slot + 1u) & vmask;
    }
    v2p[v] = pid;
  }
  free(vht);

  /* 2. Extract deduplicated structural triangle edges on welded particles */
  uint32_t eht_sz = 16u;
  while (eht_sz < ni * 4u) eht_sz <<= 1;
  uint32_t emask = eht_sz - 1u;
  uint64_t *eht = (uint64_t *)calloc(eht_sz, sizeof(uint64_t));
  PhysEdge *edges = (PhysEdge *)malloc((size_t)ni * sizeof(PhysEdge));
  uint32_t ne = 0;

  for (uint32_t t = 0; t < ni; t += 3u) {
    uint32_t p[3] = { v2p[I[t]], v2p[I[t + 1u]], v2p[I[t + 2u]] };
    for (int k = 0; k < 3; k++) {
      uint32_t a = p[k], b = p[(k + 1) % 3];
      if (a == b) continue;
      if (a > b) { uint32_t tmp = a; a = b; b = tmp; }
      uint64_t key = (((uint64_t)a + 1ull) << 32) | ((uint64_t)b + 1ull);
      uint32_t slot = (uint32_t)((key * 0xbf58476d1ce4e5b9ull) >> 32) & emask;
      for (;;) {
        if (eht[slot] == 0ull) {
          eht[slot] = key;
          float dx = rest[b*3]-rest[a*3], dy = rest[b*3+1]-rest[a*3+1], dz = rest[b*3+2]-rest[a*3+2];
          float L = sqrtf(dx*dx + dy*dy + dz*dz);
          if (L > 1e-5f) edges[ne++] = (PhysEdge){ a, b, L };
          break;
        }
        if (eht[slot] == key) break;
        slot = (slot + 1u) & emask;
      }
    }
  }
  free(eht);

  /* 3. Per-particle height-graded inverse mass & elastic stiffness (100% bolted below pin_y!) */
  float *pos   = (float *)malloc((size_t)np * 3u * sizeof(float));
  float *prev  = (float *)malloc((size_t)np * 3u * sizeof(float));
  float *vel   = (float *)calloc((size_t)np * 3u, sizeof(float));
  float *invm  = (float *)malloc((size_t)np * sizeof(float));
  float *kstif = (float *)malloc((size_t)np * sizeof(float));
  memcpy(pos, rest, (size_t)np * 3u * sizeof(float));

  float h_span = fmaxf(max_y - pin_y, 0.5f);
  for (uint32_t i = 0; i < np; i++) {
    float h = rest[i*3 + 1] - pin_y;
    if (h <= 0.0f) {
      invm[i] = 0.0f; kstif[i] = 0.0f;
    } else {
      float hn = mg_clamp(h / h_span, 0.0f, 1.0f);
      float root_ramp = mg_smooth(0.0f, 0.24f, hn);
      invm[i]  = root_ramp * (0.25f + 0.75f * hn);
      /* Stronger stem elasticity near base -> supple flexible swaying crowns & tips! */
      float stiff_fall = 1.0f - 0.68f * hn;
      kstif[i] = stiff_base * (stiff_fall * stiff_fall + 0.14f);
    }
  }

  /* 4. Multi-cycle periodic XPBD + quadratic hydrodynamic fluid drag -> converges to exact limit cycle! */
  const float T_loop = 5.4f;
  const int SUBSTEPS = 4;
  const float dt = (T_loop / (float)PHYS_KF_COUNT) / (float)SUBSTEPS;
  const float inv_dt = 1.0f / dt;
  const float alpha_t = compliance / (dt * dt);
  const float cd_x = cosf(dir_ang), cd_z = sinf(dir_ang);
  const float px_x = -cd_z,         px_z = cd_x;

  /* Record 49 snapshots of cycle 3 (0..48) to apply exact C^1 periodic seam closure */
  float *rec_p = (float *)malloc((size_t)(PHYS_KF_COUNT + 1u) * np * 3u * sizeof(float));

  const int N_CYCLES = 3;
  for (int cyc = 0; cyc < N_CYCLES; cyc++) {
    for (uint32_t f = 0; f < PHYS_KF_COUNT; f++) {
      if (cyc == N_CYCLES - 1)
        memcpy(rec_p + (size_t)f * np * 3u, pos, (size_t)np * 3u * sizeof(float));

      for (int sub = 0; sub < SUBSTEPS; sub++) {
        float u_phase = ((float)f + (float)sub / (float)SUBSTEPS) / (float)PHYS_KF_COUNT;
        float th = u_phase * MG_TAU + phase_off;

        /* Explicit forces: quadratic fluid drag in swirling abyssal current + rest-shape elasticity */
        for (uint32_t i = 0; i < np; i++) {
          float im = invm[i];
          prev[i*3] = pos[i*3]; prev[i*3+1] = pos[i*3+1]; prev[i*3+2] = pos[i*3+2];
          if (im <= 0.0f) continue;

          float rx = rest[i*3], ry = rest[i*3+1], rz = rest[i*3+2];
          float h = fmaxf(ry - pin_y, 0.0f);
          float ph1 = th - h * 0.58f;
          float ph2 = th * 2.0f - h * 0.92f + 0.85f;
          float v_main  = current_amp * (1.00f * sinf(ph1) + 0.34f * sinf(ph2));
          float v_cross = current_amp * (0.44f * cosf(ph1 + 0.95f) + 0.22f * sinf(ph2 + rx * 0.85f));
          float fvx = cd_x * v_main + px_x * v_cross;
          float fvz = cd_z * v_main + px_z * v_cross;
          float fvy = current_amp * 0.14f * sinf(th - sqrtf(rx*rx + rz*rz) * 1.4f);

          float rvx = fvx - vel[i*3], rvy = fvy - vel[i*3+1], rvz = fvz - vel[i*3+2];
          float rv_len = sqrtf(rvx*rvx + rvy*rvy + rvz*rvz) + 0.15f;
          const float Cd = 2.6f;
          float ax = Cd * rv_len * rvx + kstif[i] * (rx - pos[i*3]);
          float ay = Cd * rv_len * rvy + kstif[i] * (ry - pos[i*3+1]);
          float az = Cd * rv_len * rvz + kstif[i] * (rz - pos[i*3+2]);

          vel[i*3]   = (vel[i*3]   + ax * dt) * 0.93f;
          vel[i*3+1] = (vel[i*3+1] + ay * dt) * 0.93f;
          vel[i*3+2] = (vel[i*3+2] + az * dt) * 0.93f;

          pos[i*3]   += vel[i*3]   * dt;
          pos[i*3+1] += vel[i*3+1] * dt;
          pos[i*3+2] += vel[i*3+2] * dt;
        }

        /* XPBD Gauss-Seidel inextensible structural edge constraints (preserves branch & flute length!) */
        for (int it = 0; it < 3; it++) {
          for (uint32_t e = 0; e < ne; e++) {
            uint32_t a = edges[e].a, b = edges[e].b;
            float wa = invm[a], wb = invm[b];
            float wsum = wa + wb;
            if (wsum <= 0.0f) continue;
            float dx = pos[b*3] - pos[a*3], dy = pos[b*3+1] - pos[a*3+1], dz = pos[b*3+2] - pos[a*3+2];
            float d = sqrtf(dx*dx + dy*dy + dz*dz);
            if (d < 1e-6f) continue;
            float C = d - edges[e].rest_len;
            float s = C / ((wsum + alpha_t) * d);
            if (wa > 0.0f) { pos[a*3] += dx * (s * wa); pos[a*3+1] += dy * (s * wa); pos[a*3+2] += dz * (s * wa); }
            if (wb > 0.0f) { pos[b*3] -= dx * (s * wb); pos[b*3+1] -= dy * (s * wb); pos[b*3+2] -= dz * (s * wb); }
          }
        }

        /* XPBD velocity update */
        for (uint32_t i = 0; i < np; i++) {
          if (invm[i] <= 0.0f) continue;
          vel[i*3]   = (pos[i*3]   - prev[i*3])   * inv_dt;
          vel[i*3+1] = (pos[i*3+1] - prev[i*3+1]) * inv_dt;
          vel[i*3+2] = (pos[i*3+2] - prev[i*3+2]) * inv_dt;
        }
      }
    }
  }
  memcpy(rec_p + (size_t)PHYS_KF_COUNT * np * 3u, pos, (size_t)np * 3u * sizeof(float));

  /* 5. Expand welded particles back to render vertices with exact seamless loop closure */
  float *pos_frames = (float *)malloc((size_t)PHYS_KF_COUNT * nv * 3u * sizeof(float));
  const float *p_start = rec_p;
  const float *p_end   = rec_p + (size_t)PHYS_KF_COUNT * np * 3u;
  for (uint32_t f = 0; f < PHYS_KF_COUNT; f++) {
    float frac = (float)f / (float)PHYS_KF_COUNT;
    const float *pf = rec_p + (size_t)f * np * 3u;
    float *out = pos_frames + (size_t)f * nv * 3u;
    for (uint32_t v = 0; v < nv; v++) {
      uint32_t pid = v2p[v];
      if (invm[pid] <= 0.0f) {
        out[v*3] = V[v].px; out[v*3+1] = V[v].py; out[v*3+2] = V[v].pz;
      } else {
        out[v*3]   = pf[pid*3]   - frac * (p_end[pid*3]   - p_start[pid*3]);
        out[v*3+1] = pf[pid*3+1] - frac * (p_end[pid*3+1] - p_start[pid*3+1]);
        out[v*3+2] = pf[pid*3+2] - frac * (p_end[pid*3+2] - p_start[pid*3+2]);
      }
    }
  }

  free(v2p); free(rest); free(edges);
  free(pos); free(prev); free(vel); free(invm); free(kstif); free(rec_p);

  uint32_t kf_voff = phys_pack_frames_to_geo(pos_frames, nv, I, ni);
  free(pos_frames);
  return kf_voff;
}

/* ---- 2. Act 6 Arctic Seabird: 48-Frame Aeroelastic 3-Joint Wingbeat + Soaring Glide Baker ---- */
/* Evaluates exact anatomical 3-joint bird kinematics at normalized cycle phase u in [0, 1) */
static void phys_bird_kinematics(float u, float *sh_ang, float *sh_sweep, float *sh_pitch,
                                 float *wr_fold, float *wr_sweep, float *wr_twist,
                                 float *body_heave, float *body_pitch, float *tail_pitch, float *tail_fan) {
  /* Natural Arctic Tern cadence: 3 crisp articulated wingbeats (u in [0..0.72]) -> buoyant arched soar (u in [0.72..1.00])! */
  float flap_env = mg_smooth(0.00f, 0.07f, u) * (1.0f - mg_smooth(0.64f, 0.75f, u));
  /* Asymmetric real-bird stroke within each of the 3 beats: fast power downstroke (42%), graceful tucked upstroke (58%) */
  float b_raw = (u / 0.24f);
  float b_frac = b_raw - floorf(b_raw);
  /* Warp phase so downstroke (0->PI) is brisk & powerful and recovery upstroke (PI->2PI) lifts smoothly */
  float phi;
  if (b_frac < 0.44f) phi = (b_frac / 0.44f) * MG_PI;
  else                phi = MG_PI + ((b_frac - 0.44f) / 0.56f) * MG_PI;

  float stroke     = cosf(phi);  /* +1 at peak upstroke -> -1 at bottom of downstroke */
  float stroke_vel = -sinf(phi); /* <0 on downstroke (pushing down), >0 on upstroke (lifting) */
  float is_up      = mg_clamp(stroke_vel, 0.0f, 1.0f);
  float is_down    = mg_clamp(-stroke_vel, 0.0f, 1.0f);

  /* Soaring glide posture (iconic gull M-arch with gentle wind shimmer!) */
  float soar_sh   =  0.19f + 0.03f * sinf(u * MG_TAU * 2.0f);  /* inner arm gently arched up +11 deg */
  float soar_wr   = -0.25f + 0.02f * cosf(u * MG_TAU * 2.0f);  /* outer hand curving level/gracefully bowed */

  /* Joint 1 (Shoulder): bold -42 deg power downstroke to +46 deg high upstroke */
  float beat_sh = 0.05f + 0.78f * stroke;
  *sh_ang   = soar_sh * (1.0f - flap_env) + beat_sh * flap_env;
  *sh_sweep = flap_env * (0.16f * is_down - 0.12f * is_up);    /* protract forward on downstroke */
  *sh_pitch = flap_env * (-0.22f * is_down + 0.30f * is_up);   /* nose-down thrust on downstroke, slice up on recovery */

  /* Joint 2 (Carpal Wrist / Elbow): extends straight on power downstroke, tucks & folds -46 deg on recovery upstroke! */
  float beat_wr = 0.10f * is_down - 0.80f * powf(is_up, 0.85f) - 0.16f * fmaxf(stroke, 0.0f);
  *wr_fold  = soar_wr * (1.0f - flap_env) + beat_wr * flap_env;
  *wr_sweep = flap_env * (0.06f * is_down - 0.24f * is_up);
  *wr_twist = flap_env * (-0.24f * is_down + 0.44f * is_up);   /* feathering supination on upstroke! */

  /* Counter-phase body heave (Newton 3rd law: body lifts when wings drive downward!) & tail balance */
  *body_heave = flap_env * (-0.082f * cosf(phi - 0.35f)) + (1.0f - flap_env) * 0.015f * sinf(u * MG_TAU);
  *body_pitch = flap_env * (0.065f * sinf(phi - 0.25f));
  *tail_pitch = flap_env * (-0.14f * stroke + 0.07f * is_down) - 0.04f * (1.0f - flap_env);
  *tail_fan   = 1.0f + 0.18f * (flap_env * is_down + 0.55f * (1.0f - flap_env));
}

static uint32_t phys_bake_seabird(int mesh_id) {
  MeshRange *mr = &g_geo.ranges[mesh_id];
  const uint32_t nv = mr->v_cnt, ni = mr->i_cnt;
  const GeoVert *V = g_geo.verts + mr->v_off;
  const uint32_t *I = g_geo.idx + mr->i_off;

  /* 1. Solve periodic 2nd-order aeroelastic spring-damper ODE for outer primary tip whip & camber flex!
   *    m * q'' + c * q' + k * q = F_aero(-v_wing) + F_inertia(-a_wing) over 3 full cycles! */
  const float T_bird = 2.20f;
  const int SUBS = 8;
  const int NSTEP = (int)PHYS_KF_COUNT * SUBS;
  const float dt = T_bird / (float)NSTEP;

  float tip_q = 0.0f, tip_v = 0.0f;       /* aeroelastic primary tip bending angle (rad) */
  float camber_q = 0.0f, camber_v = 0.0f; /* trailing-edge feather cup / whip deflection */
  float prev_ang = 0.0f, prev_vel = 0.0f;

  float kf_tip[PHYS_KF_COUNT], kf_camber[PHYS_KF_COUNT];

  for (int cyc = 0; cyc < 3; cyc++) {
    for (int st = 0; st < NSTEP; st++) {
      float u = (float)st / (float)NSTEP;
      float sh_a, sh_sw, sh_p, wr_f, wr_sw, wr_t, bh, bp, tp, tf;
      phys_bird_kinematics(u, &sh_a, &sh_sw, &sh_p, &wr_f, &wr_sw, &wr_t, &bh, &bp, &tp, &tf);
      float wing_ang = sh_a + 0.65f * wr_f;
      float wing_vel = (cyc == 0 && st == 0) ? 0.0f : (wing_ang - prev_ang) / dt;
      float wing_acc = (cyc == 0 && st < 2)  ? 0.0f : (wing_vel - prev_vel) / dt;
      prev_ang = wing_ang; prev_vel = wing_vel;

      /* Aerodynamic lift bends tips UP during fast downward velocity (-wing_vel > 0) + subtle inertial lag! */
      float f_tip    = -18.5f * wing_vel - 0.45f * wing_acc;
      float a_tip    = f_tip - 240.0f * tip_q - 24.0f * tip_v;
      tip_v += a_tip * dt; tip_q += tip_v * dt;

      /* Trailing-edge feather vane cups downward under positive lift and whips through reversal */
      float f_cam    = -9.2f * wing_vel - 0.18f * wing_acc;
      float a_cam    = f_cam - 310.0f * camber_q - 28.0f * camber_v;
      camber_v += a_cam * dt; camber_q += camber_v * dt;

      if (cyc == 2 && (st % SUBS) == 0) {
        int fi = st / SUBS;
        kf_tip[fi]    = mg_clamp(tip_q, -0.34f, 0.42f);
        kf_camber[fi] = mg_clamp(camber_q, -0.055f, 0.065f);
      }
    }
  }

  /* 2. Evaluate all 48 articulated vertex poses (zero wing-root stretch, C^2 shoulder fillet, aeroelastic tips!) */
  float *pos_frames = (float *)malloc((size_t)PHYS_KF_COUNT * nv * 3u * sizeof(float));

  #pragma omp parallel for schedule(static)
  for (int f = 0; f < (int)PHYS_KF_COUNT; f++) {
    float u = (float)f / (float)PHYS_KF_COUNT;
    float sh_a, sh_sw, sh_p, wr_f, wr_sw, wr_t, bh, bp, tp, tf;
    phys_bird_kinematics(u, &sh_a, &sh_sw, &sh_p, &wr_f, &wr_sw, &wr_t, &bh, &bp, &tp, &tf);
    float tip_flex   = kf_tip[f];
    float cam_flex   = kf_camber[f];
    float *out = pos_frames + (size_t)f * nv * 3u;

    /* Precompute exact transformed right-wrist pivot after shoulder pitch -> dihedral -> sweep */
    const float sh_x = 0.105f, sh_y = 0.042f, sh_z = 0.04f;
    const float wr_x = 0.50f,  wr_y = 0.118f, wr_z = 0.14f;
    float dx_w = wr_x - sh_x, dy_w = wr_y - sh_y, dz_w = wr_z - sh_z;
    float cap_w = cosf(sh_p), sap_w = sinf(sh_p);
    float wy0 = dy_w * cap_w - dz_w * sap_w;
    float wz0 = dy_w * sap_w + dz_w * cap_w;
    float csh = cosf(sh_a), ssh = sinf(sh_a);
    float w1x = dx_w * csh - wy0 * ssh;
    float w1y = dx_w * ssh + wy0 * csh;
    float csw = cosf(sh_sw), ssw = sinf(sh_sw);
    float w2x = w1x * csw - wz0 * ssw;
    float w2z = w1x * ssw + wz0 * csw;
    float wr_tx = sh_x + w2x, wr_ty = sh_y + w1y, wr_tz = sh_z + w2z;

    float cbp = cosf(bp), sbp = sinf(bp);

    for (uint32_t v = 0; v < nv; v++) {
      float x = V[v].px, y = V[v].py, z = V[v].pz;
      float ax = fabsf(x);
      float side = (x >= 0.0f) ? 1.0f : -1.0f;

      /* Smooth wing articulation mask (strictly 0 on body/head/beak/eyes/forked-tail via uvx & ax!) */
      float w_wing = mg_smooth(0.02f, 0.16f, V[v].uvx) * mg_smooth(0.088f, 0.21f, ax);
      if (w_wing > 0.0001f) {
        float u_arm  = mg_clamp((ax - sh_x) / (wr_x - sh_x), 0.0f, 1.0f);
        float w_hand = mg_smooth(0.41f, 0.58f, ax);
        float u_tip  = mg_smooth(0.74f, 1.30f, ax);

        /* Joint 1: Shoulder airfoil pitch -> dihedral roll -> forward protraction sweep */
        float qx = ax - sh_x, qy = y - sh_y, qz = z - sh_z;
        float ap = sh_p * u_arm * w_wing;
        float cap = cosf(ap), sap = sinf(ap);
        float py0 = qy * cap - qz * sap;
        float pz0 = qy * sap + qz * cap;
        float a1 = sh_a * w_wing;
        float c1 = cosf(a1), s1 = sinf(a1);
        float rx1 = qx * c1 - py0 * s1;
        float ry1 = qx * s1 + py0 * c1;
        float as1 = sh_sw * u_arm * w_wing;
        float cs1 = cosf(as1), ss1 = sinf(as1);
        float rx2 = rx1 * cs1 - pz0 * ss1;
        float rz2 = rx1 * ss1 + pz0 * cs1;
        float wx = sh_x + rx2, wy = sh_y + ry1, wz = sh_z + rz2;

        /* Joint 2 + 3: Carpal wrist fold/twist + aeroelastic primary-feather tip whip! */
        if (w_hand > 0.0001f) {
          float hx = wx - wr_tx, hy = wy - wr_ty, hz = wz - wr_tz;
          float a_tot = (wr_f + tip_flex * u_tip * u_tip) * w_hand;
          float a_tw  = (wr_t * (0.45f + 0.55f * u_tip)) * w_hand;
          float a_sw  = (wr_sw * w_hand);
          /* Feathering twist around span axis */
          float ctw = cosf(a_tw), stw = sinf(a_tw);
          float hy0 = hy * ctw - hz * stw;
          float hz0 = hy * stw + hz * ctw;
          /* Wrist dihedral fold + aeroelastic tip bend */
          float cf = cosf(a_tot), sf = sinf(a_tot);
          float hx1 = hx * cf - hy0 * sf;
          float hy1 = hx * sf + hy0 * cf;
          /* Hand sweep tuck */
          float csw2 = cosf(a_sw), ssw2 = sinf(a_sw);
          float hx2 = hx1 * csw2 - hz0 * ssw2;
          float hz2 = hx1 * ssw2 + hz0 * csw2;
          wx = wr_tx + hx2; wy = wr_ty + hy1; wz = wr_tz + hz2;
        }

        /* Aeroelastic trailing-edge feather cup/camber deflection */
        float chord_v = mg_clamp(V[v].uvy, 0.0f, 1.0f);
        wy += cam_flex * chord_v * chord_v * (0.35f + 0.65f * u_tip) * w_wing;

        x = side * wx; y = wy; z = wz;
      } else if (z < -0.34f) {
        /* Forked V-tail counter-pitch & aerodynamic fan spread */
        float wt = mg_smooth(-0.34f, -0.52f, z);
        float tz = z - (-0.36f), ty = y - 0.022f;
        float ct = cosf(tp * wt), st_a = sinf(tp * wt);
        y = 0.022f + ty * ct - tz * st_a;
        z = -0.36f + ty * st_a + tz * ct;
        x *= (1.0f + (tf - 1.0f) * wt);
      } else if (z > 0.22f) {
        /* Subtle head/beak gaze stabilization counter-pitch */
        float wh = mg_smooth(0.20f, 0.34f, z);
        float hz = z - 0.22f, hy = y - 0.056f;
        float ch = cosf(-bp * 0.65f * wh), sh_h = sinf(-bp * 0.65f * wh);
        y = 0.056f + hy * ch - hz * sh_h;
        z = 0.22f  + hy * sh_h + hz * ch;
      }

      /* Whole-body counter-phase heave & gentle stroke pitch */
      float by = y * cbp - z * sbp + bh;
      float bz = y * sbp + z * cbp;
      out[v*3] = x; out[v*3+1] = by; out[v*3+2] = bz;
    }
  }

  uint32_t kf_voff = phys_pack_frames_to_geo(pos_frames, nv, I, ni);
  free(pos_frames);
  return kf_voff;
}

#ifdef HALOCLINE_DEV
/* Fast multi-threaded Act 5 Narwhal-vs-Ice exact triangle clearance verifier (< 0.05s on 16 threads!).
 * Evaluates ALL 3 narwhals' full deformed 3D bounding capsules (tusk tip -> melon -> torso -> flippers -> flukes)
 * at every 0.05s step across 142.5..168.75s against EVERY generated Act 5 Zone-4 static triangle! */
static float dev_pt_tri_d2(float px, float py, float pz,
                           float ax, float ay, float az,
                           float bx, float by, float bz,
                           float cx, float cy, float cz) {
  float abx = bx-ax, aby = by-ay, abz = bz-az;
  float acx = cx-ax, acy = cy-ay, acz = cz-az;
  float apx = px-ax, apy = py-ay, apz = pz-az;
  float d1 = abx*apx + aby*apy + abz*apz, d2 = acx*apx + acy*apy + acz*apz;
  if (d1 <= 0.0f && d2 <= 0.0f) return apx*apx + apy*apy + apz*apz;
  float bpx = px-bx, bpy = py-by, bpz = pz-bz;
  float d3 = abx*bpx + aby*bpy + abz*bpz, d4 = acx*bpx + acy*bpy + acz*bpz;
  if (d3 >= 0.0f && d4 <= d3) return bpx*bpx + bpy*bpy + bpz*bpz;
  float vc = d1*d4 - d3*d2;
  if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
    float v = d1 / (d1 - d3);
    float dx = px - (ax + abx*v), dy = py - (ay + aby*v), dz = pz - (az + abz*v);
    return dx*dx + dy*dy + dz*dz;
  }
  float cpx = px-cx, cpy = py-cy, cpz = pz-cz;
  float d5 = abx*cpx + aby*cpy + abz*cpz, d6 = acx*cpx + acy*cpy + acz*cpz;
  if (d6 >= 0.0f && d5 <= d6) return cpx*cpx + cpy*cpy + cpz*cpz;
  float vb = d5*d2 - d1*d6;
  if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
    float w = d2 / (d2 - d6);
    float dx = px - (ax + acx*w), dy = py - (ay + acy*w), dz = pz - (az + acz*w);
    return dx*dx + dy*dy + dz*dz;
  }
  float va = d3*d6 - d5*d4;
  if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
    float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
    float dx = px - (bx + (cx-bx)*w), dy = py - (by + (cy-by)*w), dz = pz - (bz + (cz-bz)*w);
    return dx*dx + dy*dy + dz*dz;
  }
  float inv = 1.0f / (va + vb + vc);
  float v = vb * inv, w = vc * inv;
  float dx = px - (ax + abx*v + acx*w), dy = py - (ay + aby*v + acy*w), dz = pz - (az + abz*v + acz*w);
  return dx*dx + dy*dy + dz*dz;
}

static void dev_narwhal_pos(uint32_t k, float t, float *ox, float *oy, float *oz) {
  float tu = (t - 142.5f) / 26.25f;
  float u = mg_clamp(tu, 0.0f, 1.0f);
  float cruiseZ = 4.0f + 48.0f * (0.22f * tu + 0.78f * mg_smooth(0.0f, 0.93f, u));
  float dt0 = t - 146.0f;
  float nz, nx, ny;
  if (k == 0u)      nz = cruiseZ + 15.2f + 0.70f * sinf(dt0 * 0.34f);
  else if (k == 1u) nz = cruiseZ + 21.6f + 0.75f * cosf(dt0 * 0.30f + 1.1f);
  else              nz = cruiseZ +  9.8f + 0.65f * sinf(dt0 * 0.36f + 2.3f);
  float d0 = (nz - 16.0f) / 5.8f, d1 = (nz - 31.0f) / 6.0f, d2 = (nz - 45.0f) / 6.2f;
  float dip = expf(-d0*d0) + expf(-d1*d1) + expf(-d2*d2);
  float openW = mg_smooth(50.5f, 59.5f, nz);
  float cx = 4.5f * sinf(nz * 0.048f) - 1.5f * cosf(nz * 0.09f);
  if (k == 0u) {
    nx = cx + (2.60f + 0.90f * openW) * sinf(dt0 * 0.42f + 0.15f) + mg_smooth(0.76f, 1.0f, u) * (-5.6f) * openW;
    ny = -8.15f + 0.56f * sinf(dt0 * 0.46f + 0.4f) - 0.72f * dip + openW * 2.10f;
  } else if (k == 1u) {
    nx = cx + (2.50f + 0.95f * openW) * sinf(dt0 * 0.38f + 2.40f) + mg_smooth(0.76f, 1.0f, u) * (6.0f) * openW;
    ny = -6.85f + 0.42f * cosf(dt0 * 0.42f + 1.7f) - 1.38f * dip + openW * 2.25f;
  } else {
    nx = cx + (2.40f + 0.85f * openW) * sinf(dt0 * 0.44f - 1.10f) + mg_smooth(0.76f, 1.0f, u) * (2.8f) * openW;
    ny = -9.95f + 0.50f * sinf(dt0 * 0.48f + 2.8f) - 0.32f * dip + openW * 2.65f;
  }
  *ox = nx; *oy = mg_clamp(ny, -12.4f, -4.5f); *oz = WZ_ICE + nz;
}

static void dev_audit_act5_narwhal_clearance(void) {
  typedef struct { float ax,ay,az, bx,by,bz, cx,cy,cz, mnx,mny,mnz, mxx,mxy,mxz; uint32_t mid; } A5Tri;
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
        px[j] = si->m[0]*v->px + si->m[1]*v->py + si->m[2]*v->pz + si->m[3];
        py[j] = si->m[4]*v->px + si->m[5]*v->py + si->m[6]*v->pz + si->m[7];
        pz[j] = si->m[8]*v->px + si->m[9]*v->py + si->m[10]*v->pz + si->m[11];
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
    int b0 = (int)floorf((tris[i].mnz - (WZ_ICE - 4.0f)) * 0.5f);
    int b1 = (int)floorf((tris[i].mxz - (WZ_ICE - 4.0f)) * 0.5f);
    if (b0 < 0) b0 = 0;
    if (b1 >= NB) b1 = NB - 1;
    for (int b = b0; b <= b1; b++) bcnt[b]++;
  }
  for (int b = 0; b < NB; b++) boff[b + 1] = boff[b] + bcnt[b];
  uint32_t *bidx = (uint32_t *)malloc((size_t)boff[NB] * sizeof(uint32_t));
  memset(bcnt, 0, sizeof bcnt);
  for (size_t i = 0; i < nt; i++) {
    int b0 = (int)floorf((tris[i].mnz - (WZ_ICE - 4.0f)) * 0.5f);
    int b1 = (int)floorf((tris[i].mxz - (WZ_ICE - 4.0f)) * 0.5f);
    if (b0 < 0) b0 = 0;
    if (b1 >= NB) b1 = NB - 1;
    for (int b = b0; b <= b1; b++) bidx[boff[b] + bcnt[b]++] = (uint32_t)i;
  }

  static const float pr[12][4] = {
    { -0.052f, -0.06f,  4.81f, 0.05f }, { -0.052f, -0.05f,  3.80f, 0.06f },
    { -0.052f, -0.04f,  2.75f, 0.08f }, {  0.00f,   0.00f,  1.95f, 0.40f },
    {  0.00f,   0.04f,  0.80f, 0.65f }, {  0.00f,   0.02f, -0.10f, 0.65f },
    {  0.00f,  -0.02f, -1.10f, 0.46f }, {  0.00f,  -0.06f, -2.10f, 0.28f },
    { -0.74f,  -0.08f, -2.85f, 0.24f }, {  0.74f,  -0.08f, -2.85f, 0.24f },
    { -1.14f,  -0.20f,  0.65f, 0.18f }, {  1.14f,  -0.20f,  0.65f, 0.18f },
  };
  float wmin[3] = { 999.0f, 999.0f, 999.0f };
  int viol = 0;
  #pragma omp parallel for schedule(static) reduction(+:viol)
  for (int step = 0; step <= 525; step++) {
    float t = 142.5f + (float)step * 0.05f;
    for (uint32_t k = 0; k < 3u; k++) {
      float p0x,p0y,p0z, px,py,pz, p2x,p2y,p2z;
      dev_narwhal_pos(k, t - 0.14f, &p0x, &p0y, &p0z);
      dev_narwhal_pos(k, t,         &px,  &py,  &pz);
      dev_narwhal_pos(k, t + 0.14f, &p2x, &p2y, &p2z);
      float fx = p2x - p0x, fy = p2y - p0y, fz = p2z - p0z + 1e-4f;
      float fl = sqrtf(fx*fx + fy*fy + fz*fz);
      fx /= fl; fy /= fl; fz /= fl;
      float rx = fz, ry = 0.0f, rz = -fx;
      float rl = sqrtf(rx*rx + rz*rz) + 1e-6f;
      rx /= rl; rz /= rl;
      float ux = fy*rz - fz*ry, uy = fz*rx - fx*rz, uz = fx*ry - fy*rx;
      float sc = (k == 2u) ? 0.96f : ((k == 0u) ? 1.15f : 1.04f);
      float tuskSc = (k == 0u) ? 1.06f : ((k == 1u) ? 0.88f : 0.80f);
      float best = 999.0f;
      for (int p = 0; p < 12; p++) {
        float lx = pr[p][0], ly = pr[p][1], lz = (p < 3) ? (1.98f + (pr[p][2] - 1.98f) * tuskSc) : pr[p][2];
        /* Conservative spine-flex padding on peduncle/flukes */
        float rad = (pr[p][3] + (p >= 7 && p <= 9 ? 0.35f : 0.0f)) * sc;
        float wx = px + (rx*lx + ux*ly + fx*lz) * sc;
        float wy = py + (ry*lx + uy*ly + fy*lz) * sc;
        float wz = pz + (rz*lx + uz*ly + fz*lz) * sc;
        float lim = fminf(best, 4.5f) + rad;
        int b0 = (int)floorf((wz - lim - (WZ_ICE - 4.0f)) * 0.5f);
        int b1 = (int)floorf((wz + lim - (WZ_ICE - 4.0f)) * 0.5f);
        if (b0 < 0) b0 = 0;
        if (b1 >= NB) b1 = NB - 1;
        for (int b = b0; b <= b1; b++) {
          for (int bi = boff[b]; bi < boff[b + 1]; bi++) {
            const A5Tri *tr = &tris[bidx[bi]];
            if (tr->mxx < wx - lim || tr->mnx > wx + lim ||
                tr->mxy < wy - lim || tr->mny > wy + lim ||
                tr->mxz < wz - lim || tr->mnz > wz + lim) continue;
            float clr = sqrtf(dev_pt_tri_d2(wx,wy,wz, tr->ax,tr->ay,tr->az, tr->bx,tr->by,tr->bz, tr->cx,tr->cy,tr->cz)) - rad;
            if (clr < best) { best = clr; lim = fminf(best, 4.5f) + rad; }
          }
        }
      }
      if (best < 2.0f) viol++;
      #pragma omp critical
      { if (best < wmin[k]) wmin[k] = best; }
    }
  }
  float gmin = fminf(wmin[0], fminf(wmin[1], wmin[2]));
  fprintf(stderr, "[ACT5 NARWHAL AUDIT] %zu ice tris | min_clr=%+.3fm (w0=%+.3fm w1=%+.3fm w2=%+.3fm) | viol(<2.0m)=%d -> %s\n",
          nt, gmin, wmin[0], wmin[1], wmin[2], viol, (gmin >= 2.0f && viol == 0) ? "PASS" : "FAIL");
  free(tris); free(bidx);
}
#endif
/* === [/OWNER: fauna-physics-specialist] === */
