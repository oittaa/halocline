/* common.glsl — Shared bindings, math, spectral optics, camera choreography (96 bars = 180s),
 * music sync lookup, and hardware RT hit-attribute interpolation for HALOCLINE. */

#define PI  3.14159265359
#define TAU 6.28318530718

/* Material IDs (match mesh_gen.h) */
#define MAT_SAND            0
#define MAT_REEF_ROCK       1
#define MAT_CORAL_BRANCH    2
#define MAT_CORAL_BRAIN     3
#define MAT_KELP_STALK      4
#define MAT_KELP_BLADE      5
#define MAT_FISH_SILVER     6
#define MAT_MANTA           7
#define MAT_ABYSS_BASALT    8
#define MAT_GLASS_SPONGE    9
#define MAT_SULFIDE_CHIMNEY 10
#define MAT_MAGMA_CRUST     11
#define MAT_BRINE_CARBONATE 12
#define MAT_GLACIAL_ICE     13
#define MAT_ICE_CRYSTAL     14
#define MAT_NARWHAL         15
// === [OWNER: magma-cryo-designer] ===
#define MAT_TUBEWORM        16
#define MAT_MINERAL_CRYSTAL 17
#define MAT_POLAR_BENTHIC   18
#define MAT_AIR_BUBBLE      19
#define MESH_ID_DYN_BUBBLE  47u
// === [/OWNER: magma-cryo-designer] ===
/* === [OWNER: halocline-designer] === */
#define MAT_BRINE_CRYSTAL   20
#define MAT_VSQUID          21
#define MESH_ID_VSQUID      32u
/* === [/OWNER: halocline-designer] === */
// === [OWNER: aurora-optics-designer] ===
#define MAT_SEABIRD         22
#define MESH_ID_DYN_BIRD    51u
// === [END OWNER: aurora-optics-designer] ===
// === [OWNER: atlas-reef-specialist] ===
#define MAT_CENOTE_ROOT     23
// === [/OWNER: atlas-reef-specialist] ===

#define WZ_REEF  0.0
#define WZ_ABYSS 1000.0
#define WZ_MAGMA 2000.0
#define WZ_BRINE 3000.0
#define WZ_ICE   4000.0

#define SYNC_CH  12u
#define CAUST_SZ 512u

/* Unified 32-binding descriptor set (matches main.c) */
layout(set = 0, binding = 0)  uniform sampler3D uNoise3D;
layout(set = 0, binding = 1)  uniform sampler3D uPlume3D;
layout(set = 0, binding = 2)  uniform sampler2D uCaustic;
layout(set = 0, binding = 3)  uniform sampler2D uWorldMap;
layout(set = 0, binding = 4)  uniform sampler2D uFontSDF;
layout(set = 0, binding = 5)  uniform accelerationStructureEXT uTLASStatic;
layout(set = 0, binding = 6)  uniform accelerationStructureEXT uTLASDyn;

struct GeoVert { vec4 p_ux; vec4 n_uy; vec4 col_mat; };
// === [OWNER: kelp-specialist + narwhal-specialist] ===
layout(std430, set = 0, binding = 7)  buffer BGeoVert  { GeoVert gVerts[]; };
// === [/OWNER: kelp-specialist + narwhal-specialist] ===
layout(std430, set = 0, binding = 8)  readonly buffer BGeoIdx   { uint gIdx[]; };
layout(std430, set = 0, binding = 9)  readonly buffer BMeshRng  { uvec4 gRange[]; };

/* VkAccelerationStructureInstanceKHR = 64 bytes = 16 uints */
struct AsInst {
  vec4 m0, m1, m2;
  uint custom_mask;
  uint sbt_flags;
  uint addr_lo, addr_hi;
};
layout(std430, set = 0, binding = 10) buffer BDynInst { AsInst dynInst[]; };
layout(std430, set = 0, binding = 11) buffer BBoids   { vec4 boids[]; };
layout(std430, set = 0, binding = 12) buffer BCaustA  { uint caustAccum[]; };

layout(rgba16f, set = 0, binding = 13) uniform image3D imgNoise3D;
layout(rgba16f, set = 0, binding = 14) uniform image3D imgPlume3D;
layout(rgba16f, set = 0, binding = 15) uniform image2D imgCaustic;
layout(rgba16f, set = 0, binding = 16) uniform image2D imgWorldMap;
layout(rgba16f, set = 0, binding = 17) uniform image2D imgScene;
layout(rgba16f, set = 0, binding = 18) uniform image2D imgAux;

layout(set = 0, binding = 19) uniform sampler2D uScene;
layout(set = 0, binding = 20) uniform sampler2D uHistory;
layout(rgba16f, set = 0, binding = 21) uniform image2D imgTAA;
layout(set = 0, binding = 22) uniform sampler2D uTAA;
layout(rgba16f, set = 0, binding = 23) uniform image2D imgBloom;
layout(set = 0, binding = 24) uniform sampler2D uBloom;
layout(rgba8,   set = 0, binding = 25) uniform image2D imgFinal;
layout(rgba16f, set = 0, binding = 26) uniform image2D imgFinal16;

layout(std430, set = 0, binding = 27) readonly buffer BNrcW16 { float16_t w16[]; };
layout(std430, set = 0, binding = 28) readonly buffer BNrcB16 { float16_t b16[]; };
layout(std430, set = 0, binding = 29) buffer BNrcSF { float16_t sf[]; };
layout(std430, set = 0, binding = 30) buffer BNrcST { vec4 st[]; };
layout(std430, set = 0, binding = 31) buffer BSync  { uint syncRaw[]; };

/* 2048x2048 x 8 mipmapped PBR material atlas (baked at preload) */
layout(set = 0, binding = 32) uniform sampler2DArray uMatAlb;
layout(set = 0, binding = 33) uniform sampler2DArray uMatNrm;
layout(rgba8, set = 0, binding = 34) uniform image2DArray imgMatAlb;
layout(rgba8, set = 0, binding = 35) uniform image2DArray imgMatNrm;

layout(push_constant) uniform PC {
  float time, prev_time;
  uint w, h, out_w, out_h, frame, flags;
  float jx, jy, scale, exposure;
  uint nrc_off0, nrc_off1, nrc_off2, nrc_off3, nrc_off4;
  float p0, p1, p2;
  uint sync_len, n_dyn;
  uint pad0, pad1, pad2, pad3, pad4, pad5, pad6, pad7, pad8, pad9;
} pc;

uint nrc_off(int l) {
  if (l == 0) return pc.nrc_off0;
  if (l == 1) return pc.nrc_off1;
  if (l == 2) return pc.nrc_off2;
  if (l == 3) return pc.nrc_off3;
  return pc.nrc_off4;
}

int actAt(float t) {
  if (t < 30.0) return 0;
  if (t < 60.0) return 1;
  if (t < 90.0) return 2;
  if (t < 120.0) return 3;
  if (t < 142.5) return 4;
  if (t < 168.75) return 5;
  return 6;
}

float worldZForAct(int act) {
  if (act <= 1) return WZ_REEF;
  if (act == 2) return WZ_ABYSS;
  if (act == 3) return WZ_MAGMA;
  if (act == 4) return WZ_BRINE;
  return WZ_ICE;
}

/* Smoothly interpolated 100 Hz soundtrack sync channel lookup (0..11) */
float syncVal(uint ch, float t) {
  float f = clamp(t * 100.0, 0.0, float(pc.sync_len - 2u));
  uint i = uint(f);
  float fr = f - float(i);
  uint base = ch * pc.sync_len;
  float a = uintBitsToFloat(syncRaw[base + i]);
  float b = uintBitsToFloat(syncRaw[base + i + 1u]);
  return clamp(mix(a, b, fr), 0.0, 2.0);
}

/* Exact 3D world-space chimney orifice center (xyz) & aperture radius (w) for hero spire k (0..23) */
vec4 getVentMouth(uint k) {
  uint b = SYNC_CH * pc.sync_len + 32u + k * 4u;
  return vec4(
    uintBitsToFloat(syncRaw[b + 0u]),
    uintBitsToFloat(syncRaw[b + 1u]),
    uintBitsToFloat(syncRaw[b + 2u]),
    uintBitsToFloat(syncRaw[b + 3u])
  );
}

/* Seamless 2048x2048 Triplanar PBR sampling with distance-adaptive mip LOD & Whiteout normal blending */
void sampleTriplanarPBR(vec3 p, vec3 n, float layer, float scale, float dist, float nrmStr,
                        out vec3 alb, out float ao, out vec3 wNorm, out float rough, out float aux) {
  vec3 an = abs(n);
  vec3 w = pow(an, vec3(4.0));
  w /= (w.x + w.y + w.z + 1e-5);
  float lod = clamp(log2(max(dist * scale * 0.95, 1.0)), 0.0, 8.5);

  vec4 aSum = vec4(0.0);
  float rSum = 0.0, xSum = 0.0;
  vec3 nAccum = vec3(0.0);

  if (w.x > 0.02) {
    vec2 uv = p.zy * scale;
    vec4 ca = textureLod(uMatAlb, vec3(uv, layer), lod);
    vec4 cn = textureLod(uMatNrm, vec3(uv, layer), lod);
    vec2 tn = (cn.rg * 2.0 - 1.0) * nrmStr;
    float sgn = (n.x >= 0.0) ? 1.0 : -1.0;
    vec3 wn = vec3(n.x, n.y + tn.y, n.z + tn.x * sgn);
    aSum += ca * w.x; rSum += cn.b * w.x; xSum += cn.a * w.x; nAccum += wn * w.x;
  }
  if (w.y > 0.02) {
    vec2 uv = p.xz * scale;
    vec4 ca = textureLod(uMatAlb, vec3(uv, layer), lod);
    vec4 cn = textureLod(uMatNrm, vec3(uv, layer), lod);
    vec2 tn = (cn.rg * 2.0 - 1.0) * nrmStr;
    float sgn = (n.y >= 0.0) ? 1.0 : -1.0;
    vec3 wn = vec3(n.x + tn.x * sgn, n.y, n.z + tn.y);
    aSum += ca * w.y; rSum += cn.b * w.y; xSum += cn.a * w.y; nAccum += wn * w.y;
  }
  if (w.z > 0.02) {
    vec2 uv = p.xy * scale;
    vec4 ca = textureLod(uMatAlb, vec3(uv, layer), lod);
    vec4 cn = textureLod(uMatNrm, vec3(uv, layer), lod);
    vec2 tn = (cn.rg * 2.0 - 1.0) * nrmStr;
    float sgn = (n.z >= 0.0) ? 1.0 : -1.0;
    vec3 wn = vec3(n.x + tn.x * sgn, n.y + tn.y, n.z);
    aSum += ca * w.z; rSum += cn.b * w.z; xSum += cn.a * w.z; nAccum += wn * w.z;
  }
  alb = aSum.rgb;
  ao  = aSum.a;
  rough = rSum;
  aux = xSum;
  wNorm = normalize(nAccum);
}

/* ---- Deterministic hashes & noise ---- */
uint pcgHash(uint v) {
  uint s = v * 747796405u + 2891336453u;
  uint w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u;
  return (w >> 22u) ^ w;
}
float hash11(float p) { return float(pcgHash(floatBitsToUint(p))) * (1.0 / 4294967296.0); }
float hash21(vec2 p)  { return float(pcgHash(pcgHash(floatBitsToUint(p.x)) ^ floatBitsToUint(p.y))) * (1.0 / 4294967296.0); }
vec3  hash33(uvec3 p) {
  uint h = pcgHash(p.x ^ pcgHash(p.y ^ pcgHash(p.z)));
  uint h2 = pcgHash(h + 1u);
  uint h3 = pcgHash(h2 + 1u);
  return vec3(h, h2, h3) * (1.0 / 4294967296.0);
}

float sat(float x) { return clamp(x, 0.0, 1.0); }
vec3  sat3(vec3 x) { return clamp(x, 0.0, 1.0); }
float sstep(float a, float b, float x) { return smoothstep(a, b, x); }

/* Blackbody thermal color (1000 K deep magma red -> 3500 K blazing yellow-white) */
vec3 blackbody(float K) {
  float t = clamp((K - 800.0) / 2600.0, 0.0, 1.0);
  vec3 c = vec3(
    sat(t * 2.4),
    sat(pow(max(t - 0.14, 0.0) * 1.35, 1.55)),
    sat(pow(max(t - 0.52, 0.0) * 2.1, 2.1))
  );
  return c * (0.35 + 14.0 * pow(t, 2.8));
}

/* Physical thin-film Newton interference color (opd in micrometers ~ 0.1..2.0) */
vec3 thinFilm(float opd) {
  /* Phase shift for R=0.65um, G=0.53um, B=0.45um */
  vec3 lambda = vec3(0.65, 0.53, 0.45);
  vec3 ph = (TAU * opd) / lambda;
  return 0.5 + 0.5 * cos(ph + vec3(0.0, 0.35, 0.7));
}

/* Henyey-Greenstein scattering phase function (water forward scatter g ~ 0.72-0.86) */
float hgPhase(float cosT, float g) {
  float g2 = g * g;
  return (1.0 - g2) / (4.0 * PI * pow(max(1.0 + g2 - 2.0 * g * cosT, 0.001), 1.5));
}

/* Animated ocean surface wave height & slope (shared by Snell's window, caustics & Act VII ocean!) */
vec3 oceanWave(vec2 xz, float t) {
  float h = 0.0;
  vec2 g = vec2(0.0);
  /* 6 Gerstner-like directional wave octaves */
  const vec2 dirs[6] = vec2[6](
    vec2(0.84, 0.54), vec2(-0.62, 0.78), vec2(0.32, -0.95),
    vec2(0.96, -0.28), vec2(-0.88, -0.47), vec2(0.18, 0.98)
  );
  const float freqs[6] = float[6](0.28, 0.46, 0.79, 1.35, 2.25, 3.8);
  const float amps[6]  = float[6](0.26, 0.16, 0.095, 0.052, 0.026, 0.012);
  const float spds[6]  = float[6](1.15, 1.48, 1.85, 2.35, 3.1, 4.0);
  for (int i = 0; i < 6; i++) {
    float ph = dot(xz, dirs[i]) * freqs[i] + t * spds[i];
    float s = sin(ph), c = cos(ph);
    h += amps[i] * s;
    g += dirs[i] * (amps[i] * freqs[i] * c);
  }
  return vec3(g.x, h, g.y); /* (dh/dx, h, dh/dz) */
}

// === [OWNER: aurora-optics-designer] ===
/* Rich 10-octave directional swell + capillary ripple field exclusively for Act 6 Arctic Fjord ocean! */
vec3 oceanWaveArctic(vec2 xz, float t) {
  float h = 0.0;
  vec2 g = vec2(0.0);
  const vec2 dirs[10] = vec2[10](
    vec2( 0.86,  0.51), vec2(-0.60,  0.80), vec2( 0.34, -0.94), vec2( 0.95, -0.31), vec2(-0.87, -0.49),
    vec2( 0.21,  0.98), vec2(-0.42, -0.91), vec2( 0.72, -0.69), vec2(-0.96,  0.28), vec2( 0.55,  0.84)
  );
  const float freqs[10] = float[10](0.24, 0.42, 0.72, 1.18, 1.92, 3.10, 4.90, 7.60, 11.8, 18.2);
  const float amps[10]  = float[10](0.25, 0.15, 0.092, 0.054, 0.030, 0.017, 0.0095, 0.0052, 0.0028, 0.0014);
  const float spds[10]  = float[10](1.05, 1.38, 1.75, 2.20, 2.85, 3.60, 4.50, 5.60, 6.90, 8.40);
  for (int i = 0; i < 10; i++) {
    float ph = dot(xz, dirs[i]) * freqs[i] + t * spds[i];
    float s = sin(ph), c = cos(ph);
    h += amps[i] * s;
    g += dirs[i] * (amps[i] * freqs[i] * c);
  }
  return vec3(g.x, h, g.y);
}
// === [END OWNER: aurora-optics-designer] ===

/* ---- Master Camera Choreography across all 7 Acts (0..180 s) ---- */
float reefCenterX(float z) { return 5.5 * sin(z * 0.048) - 2.0 * cos(z * 0.025); }
float iceCenterX(float z)  { return 4.5 * sin(z * 0.048) - 1.5 * cos(z * 0.09); }
float magmaCenterX(float z){ return 4.2 * sin(z * 0.068); }

void getCamera(float t, out vec3 ro, out vec3 ta, out float fov, out float focDist, out float aper) {
  int act = actAt(t);
  fov = 52.0; focDist = 14.0; aper = 0.015;

  if (act == 0) {
    /* ACT I PHOTIC (0-30s): Snell's Window upward reveal -> sunlit coral canyon -> Volcanic Sea-Arch */
    float u = t / 30.0;
    float z = mix(-18.0, 22.0, smoothstep(0.0, 1.0, u));
    float cx = reefCenterX(z);
    float y = mix(-8.8, -7.2, sstep(0.0, 0.35, u)) - 1.4 * sin(u * PI);
    ro = vec3(cx + 1.2 * sin(u * TAU * 0.65), y, WZ_REEF + z);
    float lookUp = 1.0 - sstep(0.06, 0.32, u);
    float tz = z + 15.0;
    vec3 archTarget = vec3(reefCenterX(tz) + 0.5 * cos(u * 3.5), -8.6 + 2.4 * sin(u * PI), WZ_REEF + tz);
    vec3 skyTarget  = vec3(cx + 2.2, 2.8, WZ_REEF + z + 11.0);
    ta = mix(archTarget, skyTarget, lookUp);
    fov = mix(56.0, 50.0, u);
    focDist = mix(13.0, 16.0, u);
    aper = 0.010;
  } else if (act == 1) {
    /* ACT II PELAGIA (30-60s): Giant Kelp Cathedral -> Soaring above arch -> Silver Baitball & Mantas -> Shelf Drop-Off */
    float u = (t - 30.0) / 30.0;
    float z = mix(22.0, 74.0, u);
    float cx = reefCenterX(z);
    float sway = 1.2 * sin(u * TAU * 0.85);
    /* Arch 2 sits at z=44 with crown at y=-3.5 — glide cleanly underneath at y=-8.2 then cruise over shelf drop! */
    float y = mix(-8.2, -7.8, sin(u * PI)) - 4.8 * sstep(0.75, 1.0, u);
    ro = vec3(cx + sway, y, WZ_REEF + z);
    float tz = z + 17.0;
    ta = vec3(reefCenterX(tz) - sway * 0.4, y - 0.8 - 5.2 * sstep(0.74, 1.0, u), WZ_REEF + tz);
    fov = mix(54.0, 58.0, sstep(0.5, 1.0, u));
    focDist = 14.0;
    aper = 0.012;
  } else if (act == 2) {
    /* ACT III TWILIGHT (60-90s): Bioluminescent Jellyfish, Comb-Jellies & Siphonophore in Abyssal Rift */
    float u = (t - 60.0) / 30.0;
    float z = mix(2.0, 52.0, u);
    float cx = 5.0 * sin(z * 0.055);
    float orbit = 3.2 * sin(u * TAU * 1.15);
    float y = 1.6 * cos(u * PI * 1.5) - 1.2;
    ro = vec3(cx + orbit, y, WZ_ABYSS + z);
    float tz = z + 15.0;
    ta = vec3(5.0 * sin(tz * 0.055) - orbit * 0.25, y - 0.5 + 1.2 * sin(u * PI), WZ_ABYSS + tz);
    fov = 48.0;
    focDist = 13.0;
    aper = 0.016;
  } else if (act == 3) {
    /* ACT IV MAGMA (90-120s, DROP 1): Guaranteed collision-free flight down molten rift canyon! */
    float u = (t - 90.0) / 30.0;
    float z = mix(-4.0, 56.0, u);
    float cx = magmaCenterX(z);
    float bank = 1.4 * sin(u * TAU * 1.15);
    float y = mix(-3.6, 5.2, sstep(0.28, 1.0, u)) + 1.1 * sin(u * PI * 2.5);
    ro = vec3(cx + bank, y, WZ_MAGMA + z);
    float tz = z + 16.0;
    ta = vec3(magmaCenterX(tz) - bank * 0.35, mix(-6.5, 0.2, sstep(0.35, 1.0, u)), WZ_MAGMA + tz);
    fov = 56.0;
    focDist = 16.0;
    aper = 0.012;
  } else if (act == 4) {
    /* ACT V HALOCLINE (120-142.5s): Guaranteed collision-free skim over Brine Mirror Lake -> Plunge through Halocline! */
    float u = (t - 120.0) / 22.5;
    float ang = mix(-2.25, 0.85, sstep(0.0, 0.82, u));
    float rad = mix(14.2, 6.8, sstep(0.0, 0.88, u));
    float y = mix(3.4, 0.72, sstep(0.0, 0.72, u));
    y = mix(y, -2.4, sstep(0.82, 0.98, u));
    ro = vec3(cos(ang) * rad, y, WZ_BRINE + sin(ang) * rad);
    vec3 aimAbove = vec3(-cos(ang) * 3.2, mix(2.5, 1.05, sstep(0.0, 0.75, u)), WZ_BRINE - sin(ang) * 3.2);
    vec3 aimBelow = vec3(0.0, -3.1, WZ_BRINE + 4.0);
    ta = mix(aimAbove, aimBelow, sstep(0.82, 0.96, u));
    fov = 52.0;
    focDist = 14.0;
    aper = 0.014;
  } else if (act == 5) {
    /* ACT VI CRYOSPHERE (142.5-168.75s, DROP 2 CLIMAX): Soaring Sub-Ice Polar Cathedral -> Sunlit Lead Ascent */
    float u = (t - 142.5) / 26.25;
    float z = mix(4.0, 52.0, sstep(0.0, 0.92, u));
    float cx = iceCenterX(z);
    float sway = 2.0 * sin(u * TAU * 0.95) * (1.0 - sstep(0.78, 1.0, u));
    float y = mix(-11.2, -7.8, sstep(0.0, 0.65, u));
    y = mix(y, -1.8, sstep(0.74, 1.0, u));
    ro = vec3(cx + sway, y, WZ_ICE + z);
    float tz = z + 16.0;
    vec3 naveAim = vec3(iceCenterX(tz) - sway * 0.3, -6.4 + 2.6 * sstep(0.45, 0.85, u), WZ_ICE + tz);
    vec3 upAim   = vec3(iceCenterX(52.0), 5.0, WZ_ICE + 58.0);
    ta = mix(naveAim, upAim, sstep(0.78, 1.0, u));
    fov = mix(56.0, 60.0, sstep(0.5, 1.0, u));
    focDist = 16.0;
    aper = 0.010;
  } else {
    /* ACT VII EMERGENCE (168.75-180.0s): Smooth swift breakthrough from open polynya -> Starry Aurora Borealis Arctic Fjord! */
    float u = sat((t - 168.75) / 11.25);
    float z = mix(52.0, 78.0, sstep(0.0, 1.0, u));
    /* Rise decisively through the wavy ocean surface by u=0.14 (~t=170.3s) -> 9.7 full seconds soaking in the Aurora Fjord! */
    float y = mix(-1.8, 8.2, sstep(0.0, 0.34, u)) + 2.4 * sstep(0.34, 1.0, u);
    ro = vec3(iceCenterX(52.0) * (1.0 - sstep(0.0, 0.55, u)) + 2.2 * sin(u * 1.3), y, WZ_ICE + z);
    ta = vec3(1.8 * cos(u * 1.1), mix(3.2, 21.5, sstep(0.08, 0.85, u)), WZ_ICE + z + 82.0);
    fov = 56.0;
    focDist = 68.0;
    aper = 0.004;
  }
}

void camBasis(vec3 ro, vec3 ta, out vec3 fwd, out vec3 right, out vec3 up) {
  fwd = normalize(ta - ro);
  vec3 worldUp = vec3(0.0, 1.0, 0.0);
  if (abs(dot(fwd, worldUp)) > 0.985) worldUp = vec3(0.0, 0.0, 1.0);
  right = normalize(cross(fwd, worldUp));
  up = cross(right, fwd);
}

/* ---- Fetch interpolated vertex attributes from a committed rayQuery hit ---- */
struct HitInfo {
  float t;
  vec3 pos;
  vec3 norm;
  vec3 col;
  vec2 uv;
  int mat;
  uint seed;
  bool dyn;
};

void fetchRayHit(rayQueryEXT rq, bool isDyn, vec3 ro, vec3 rd, out HitInfo h) {
  h.t = rayQueryGetIntersectionTEXT(rq, true);
  h.pos = ro + rd * h.t;
  h.dyn = isDyn;
  uint custom = rayQueryGetIntersectionInstanceCustomIndexEXT(rq, true);
  uint meshId = custom & 0xFFFu;
  h.seed = (custom >> 12u) & 0xFFFu;
  uint prim = uint(rayQueryGetIntersectionPrimitiveIndexEXT(rq, true));
  vec2 bary = rayQueryGetIntersectionBarycentricsEXT(rq, true);
  float b0 = 1.0 - bary.x - bary.y;

  uvec4 mr = gRange[meshId];
  uint i0 = mr.x + gIdx[mr.y + prim * 3u + 0u];
  uint i1 = mr.x + gIdx[mr.y + prim * 3u + 1u];
  uint i2 = mr.x + gIdx[mr.y + prim * 3u + 2u];
  GeoVert v0 = gVerts[i0], v1 = gVerts[i1], v2 = gVerts[i2];

  vec3 ln = normalize(v0.n_uy.xyz * b0 + v1.n_uy.xyz * bary.x + v2.n_uy.xyz * bary.y);
  mat4x3 o2w = rayQueryGetIntersectionObjectToWorldEXT(rq, true);
  /* Transform normal using object-to-world 3x3 (fine for near-uniform scales) */
  vec3 wn = normalize(mat3(o2w) * ln);
  if (dot(wn, rd) > 0.0) wn = -wn;
  h.norm = wn;
  h.uv = vec2(
    v0.p_ux.w * b0 + v1.p_ux.w * bary.x + v2.p_ux.w * bary.y,
    v0.n_uy.w * b0 + v1.n_uy.w * bary.x + v2.n_uy.w * bary.y
  );
  h.col = v0.col_mat.rgb * b0 + v1.col_mat.rgb * bary.x + v2.col_mat.rgb * bary.y;
  h.mat = int(v0.col_mat.w + 0.5);
}

/* Trace closest hit against BOTH static world TLAS and dynamic organisms TLAS */
bool traceScene(vec3 ro, vec3 rd, float tmin, float tmax, out HitInfo hit) {
  rayQueryEXT rqS;
  rayQueryInitializeEXT(rqS, uTLASStatic, gl_RayFlagsOpaqueEXT, 0xFF, ro, tmin, rd, tmax);
  while (rayQueryProceedEXT(rqS)) {}
  bool hitS = (rayQueryGetIntersectionTypeEXT(rqS, true) != gl_RayQueryCommittedIntersectionNoneEXT);
  float tS = hitS ? rayQueryGetIntersectionTEXT(rqS, true) : tmax;

  rayQueryEXT rqD;
  rayQueryInitializeEXT(rqD, uTLASDyn, gl_RayFlagsOpaqueEXT, 0xFF, ro, tmin, rd, tS);
  while (rayQueryProceedEXT(rqD)) {}
  bool hitD = (rayQueryGetIntersectionTypeEXT(rqD, true) != gl_RayQueryCommittedIntersectionNoneEXT);

  if (hitD) {
    fetchRayHit(rqD, true, ro, rd, hit);
    return true;
  }
  if (hitS) {
    fetchRayHit(rqS, false, ro, rd, hit);
    return true;
  }
  hit.t = tmax;
  return false;
}

/* Fast visibility/shadow query against static world TLAS (early terminate!) */
float traceShadow(vec3 ro, vec3 rd, float tmin, float tmax) {
  rayQueryEXT rq;
  rayQueryInitializeEXT(rq, uTLASStatic,
    gl_RayFlagsOpaqueEXT | gl_RayFlagsTerminateOnFirstHitEXT, 0xFF, ro, tmin, rd, tmax);
  while (rayQueryProceedEXT(rq)) {}
  return (rayQueryGetIntersectionTypeEXT(rq, true) == gl_RayQueryCommittedIntersectionNoneEXT) ? 1.0 : 0.0;
}

// === [OWNER: magma-cryo-designer] ===
/* Fast closest-hit query against static world TLAS only (skips thousands of dynamic particles!) */
bool traceStatic(vec3 ro, vec3 rd, float tmin, float tmax, out HitInfo hit) {
  rayQueryEXT rqS;
  rayQueryInitializeEXT(rqS, uTLASStatic, gl_RayFlagsOpaqueEXT, 0xFF, ro, tmin, rd, tmax);
  while (rayQueryProceedEXT(rqS)) {}
  if (rayQueryGetIntersectionTypeEXT(rqS, true) != gl_RayQueryCommittedIntersectionNoneEXT) {
    fetchRayHit(rqS, false, ro, rd, hit);
    return true;
  }
  hit.t = tmax;
  return false;
}
// === [/OWNER: magma-cryo-designer] ===
