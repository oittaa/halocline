/* common.glsl — Shared bindings, math, optics, camera choreography & RT helpers */
#define PI 3.14159265
#define TAU 6.2831853

layout(binding=0) uniform sampler3D uNoise3D;
layout(binding=1) uniform sampler3D uPlume3D;
layout(binding=2) uniform sampler2D uCaustic;
layout(binding=4) uniform sampler2D uFontSDF;
layout(binding=5) uniform accelerationStructureEXT uTLASStatic;
layout(binding=6) uniform accelerationStructureEXT uTLASDyn;
struct GeoVert { vec4 p_ux, n_uy, col_mat; };
layout(std430,binding=7) buffer BGeoVert { GeoVert gVerts[]; };
layout(std430,binding=8) readonly buffer BGeoIdx { uint gIdx[]; };
layout(std430,binding=9) readonly buffer BMeshRng { uvec4 gRange[]; };
struct AsInst { vec4 m0, m1, m2; uint custom_mask, sbt_flags, addr_lo, addr_hi; };
layout(std430,binding=10) buffer BDynInst { AsInst dynInst[]; };
layout(std430,binding=11) buffer BBoids { vec4 boids[]; };
layout(std430,binding=12) buffer BCaustA { uint caustAccum[]; };
layout(rgba16f,binding=13) uniform image3D imgNoise3D;
layout(rgba16f,binding=14) uniform image3D imgPlume3D;
layout(rgba16f,binding=15) uniform image2D imgCaustic;
layout(rgba16f,binding=17) uniform image2D imgScene;
layout(rgba16f,binding=18) uniform image2D imgAux;
layout(binding=19) uniform sampler2D uScene;
layout(binding=20) uniform sampler2D uHistory;
layout(rgba16f,binding=21) uniform image2D imgTAA;
layout(binding=22) uniform sampler2D uTAA;
layout(rgba16f,binding=23) uniform image2D imgBloom;
layout(binding=24) uniform sampler2D uBloom;
layout(rgba8,binding=25) uniform image2D imgFinal;
#ifdef HALOCLINE_DEV
layout(rgba16f,binding=26) uniform image2D imgFinal16;
#endif
layout(std430,binding=27) readonly buffer BNrcW16 { float16_t w16[]; };
layout(std430,binding=28) readonly buffer BNrcB16 { float16_t b16[]; };
layout(std430,binding=29) buffer BNrcSF { float16_t sf[]; };
layout(std430,binding=30) buffer BNrcST { vec4 st[]; };
layout(std430,binding=31) buffer BSync { uint syncRaw[]; };
layout(binding=32) uniform sampler2DArray uMatAlb;
layout(binding=33) uniform sampler2DArray uMatNrm;
layout(rgba8,binding=34) uniform image2DArray imgMatAlb;
layout(rgba8,binding=35) uniform image2DArray imgMatNrm;

layout(push_constant) uniform PC {
  float time, prev_time; uint w, h, out_w, out_h, frame, flags; float jx, jy, scale, exposure;
  uint nrc_off[5]; float p0, p1, p2; uint sync_len, n_dyn;
} pc;

float sat(float x) { return clamp(x, 0., 1.); }
vec3 sat3(vec3 x) { return clamp(x, 0., 1.); }
bool bad3(vec3 v) { return !(dot(v, v) < 1e30); }
vec4 n3(vec3 p) { return textureLod(uNoise3D, p, 0.); }
float sstep(float a, float b, float x) { float t = sat((x - a) / (b - a)); return t * t * (3. - 2. * t); }
vec3 orthoT(vec3 n) { return normalize(cross(n, abs(n.y) < .9 ? vec3(0,1,0) : vec3(1,0,0))); }
vec3 fogUW(vec3 c, vec3 a, vec3 s, float d) { return mix(a, c, exp(-s * d)); }

float syncVal(uint ch, float t) {
  float f = clamp(t * 100., 0., float(pc.sync_len - 2u)); uint i = uint(f), b = ch * pc.sync_len + i;
  return clamp(mix(uintBitsToFloat(syncRaw[b]), uintBitsToFloat(syncRaw[b + 1u]), f - float(i)), 0., 2.);
}
vec4 getVentMouth(uint k) { uint b = 12u * pc.sync_len + 32u + k * 4u; vec4 v; for (uint j = 0u; j < 4u; j++) v[j] = uintBitsToFloat(syncRaw[b + j]); return v; }

void sampleTriplanarPBR(vec3 p, vec3 n, float lyr, float sc, float dist, out vec4 aS, out vec2 rx, out vec3 wN) {
  vec3 w = pow(abs(n), vec3(4)), nA = vec3(0); w /= dot(w, vec3(1)) + 1e-5; float lod = clamp(log2(max(dist * sc, 1.)), 0., 9.);
  aS = vec4(0); rx = vec2(0);
  for (int i = 0; i < 3; i++) if (w[i] > .02) {
    vec2 uv = (i < 1 ? p.zy : i < 2 ? p.xz : p.xy) * sc; vec4 cn = textureLod(uMatNrm, vec3(uv, lyr), lod);
    vec2 t = (cn.rg * 2. - 1.) * .55; t.x *= sign(n[i]); aS += textureLod(uMatAlb, vec3(uv, lyr), lod) * w[i]; rx += cn.ba * w[i];
    nA += (n + (i < 1 ? vec3(0, t.y, t.x) : i < 2 ? vec3(t.x, 0, t.y) : vec3(t.x, t.y, 0))) * w[i];
  }
  wN = normalize(nA);
}

uint pcgHash(uint v) { uint s = v * 747796405u + 2891336453u, w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u; return (w >> 22u) ^ w; }
float u01(uint h) { return float(h) * 2.3283064e-10; }
vec3 hash33(uvec3 p) { uint h = pcgHash(p.x ^ pcgHash(p.y ^ pcgHash(p.z))), h2 = pcgHash(h + 1u); return vec3(u01(h), u01(h2), u01(pcgHash(h2 + 1u))); }

vec3 thinFilm(float o) { return .5 + .5 * cos(TAU * o / vec3(.7,.5,.4) + vec3(0,.3,.7)); }
float hgPhase(float c, float g) { return (1. - g * g) / (4. * PI * pow(max(1. + g * g - 2. * g * c, .001), 1.5)); }

vec3 oceanWave(vec2 xz, float t, int oct) {
  float h = 0., fr = .25, am = .25, sp = 1.1; vec2 g = vec2(0);
  for (int i = 0; i < oct; i++) { float a = float(i) * 2.4 + .5; vec2 d = vec2(cos(a), sin(a)); float ph = dot(xz, d) * fr + t * sp; h += am * sin(ph); g += d * (am * fr * cos(ph)); fr *= 1.6; am *= .6; sp *= 1.3; }
  return vec3(g.x, h, g.y);
}

float actX(int a, float z) { return a <= 1 ? 5.5 * sin(z * .048) - 2. * cos(z * .025) : a == 2 ? 5. * sin(z * .055) : a == 3 ? 4.2 * sin(z * .068) : 4.5 * sin(z * .048) - 1.5 * cos(z * .09); }
vec3 act2J(int k, float t) { float fk = float(k), z = 18. + fk * 7.2; return vec3(actX(2, z) + ((k & 1) == 0 ? -5.5 : 5.5) + .6 * sin(t * .45 + fk), 1.6 + .6 * cos(t * .55 + fk * 2.), 1e3 + z); }
vec3 act2C(int k, float t) { float fk = float(k), az = k == 5 ? 34. : 54.; return vec3(actX(2, az) + (k == 5 ? 4.2 : -4.2) + .6 * sin(t * .5 + fk), -.2 + .7 * sin(t * .6 + fk), 1e3 + az); }
vec3 act2S(float z, float t) { return vec3(actX(2, z) + 3.8 * sin(z * .18 - t * .6), .15 + 2.2 * cos(z * .14 - t * .5), 1e3 + z); }

vec3 getCamera(float t, out vec3 ro, out vec3 ta) {
  const float t0[8] = float[8](0, 30, 60, 90, 120, 142.5, 168.75, 180);
  int a = 0; while (a < 6 && t >= t0[a + 1]) a++; float u = sat((t - t0[a]) / (t0[a + 1] - t0[a])); vec3 cg = vec3(54, 15, .012);
  if (a <= 1) {
    float u6 = t / 60., tr = exp(-pow((t - 30.) * .5, 2.)), z = mix(-18., 74., u6 - .03 * sin(u6 * TAU)), sw = 1.2 * sin(u6 * 9.), dr = 5. * sstep(.85, 1., u6);
    float y = mix(-8.8, -7.2, sstep(0., .2, u6)) - 1.2 * sin(u6 * PI) - .8 * tr - dr, tz = z + 16., tx = actX(0, tz);
    ro = vec3(actX(0, z) + sw, y, z);
    ta = mix(vec3(tx - sw * .3, y - .8 - dr, tz), vec3(tx + 1.5, -7.2, tz), 1. - sstep(.03, .15, u6));
    cg.x = 54. + 7. * tr;
  } else if (a <= 3) {
    float z = mix(a == 2 ? 2. : -4., a == 2 ? 52. : 56., u), sw = 1.4 * sin(u * 7.2), wz = a == 2 ? 1e3 : 2e3, tz = z + 16., y = a == 2 ? 1.6 * cos(u * 4.7) - 1.2 : mix(-3.6, 5.2, sstep(.28, 1., u)) + 1.1 * sin(u * 7.8);
    ro = vec3(actX(a, z) + sw, y, wz + z); ta = vec3(actX(a, tz) - sw * .3, a == 2 ? y - .5 + 1.2 * sin(u * PI) : mix(-6.5, .2, sstep(.35, 1., u)), wz + tz); if (a == 2) cg.x = 48.;
  } else if (a == 4) {
    float ag = mix(-2.25, .85, sstep(0., .82, u)), rd = mix(14.2, 6.8, sstep(0., .88, u));
    ro = vec3(cos(ag) * rd, mix(mix(3.4, .72, sstep(0., .72, u)), -2.4, sstep(.82, .98, u)), 3e3 + sin(ag) * rd);
    ta = mix(vec3(-cos(ag) * 3.2, mix(2.5, 1., sstep(0., .75, u)), 3e3 - sin(ag) * 3.2), vec3(0,-3.1,3004), sstep(.82, .96, u));
  } else if (a == 5) {
    float z = mix(4., 52., sstep(0., .92, u)), sw = 2. * sin(u * 6.) * (1. - sstep(.78, 1., u)), tz = z + 16.;
    ro = vec3(actX(5, z) + sw, mix(mix(-11.2, -7.8, sstep(0., .65, u)), -3.5, sstep(.74, 1., u)), 4e3 + z);
    ta = mix(vec3(actX(5, tz) - sw * .3, -9.6 + 2.6 * sstep(.45, .85, u), 4e3 + tz), vec3(actX(5, 68.), -2.8, 4068.), sstep(.78, 1., u));
  } else {
    float pan = sstep(0., .48, u), z = mix(58., 80., sstep(0., 1., u));
    ro = vec3(2.2 * sin(u * 1.4), 1.85 + 10. * sstep(.02, .65, u), 4e3 + z);
    ta = vec3(1.8 * cos(u * 1.1), mix(-5.5, 22., pan), 4e3 + z + mix(28., 82., pan)); cg = vec3(56, mix(22., 68., pan), .004);
  }
  return cg;
}
void camBasis(vec3 ro, vec3 ta, out vec3 fw, out vec3 rt, out vec3 up) { fw = normalize(ta - ro); rt = normalize(cross(fw, abs(fw.y) > .98 ? vec3(0,0,1) : vec3(0,1,0))); up = cross(rt, fw); }

struct HitInfo { float t; vec3 pos, norm, col; vec2 uv; int mat; uint seed; bool dyn; };

void fetchRayHit(rayQueryEXT rq, bool isD, vec3 ro, vec3 rd, out HitInfo h) {
  h.t = rayQueryGetIntersectionTEXT(rq, true); h.pos = ro + rd * h.t; h.dyn = isD;
  uint c = rayQueryGetIntersectionInstanceCustomIndexEXT(rq, true), pr = uint(rayQueryGetIntersectionPrimitiveIndexEXT(rq, true)) * 3u;
  h.seed = (c >> 12u) & 4095u; vec2 by = rayQueryGetIntersectionBarycentricsEXT(rq, true); vec3 bw = vec3(1. - by.x - by.y, by), wn = vec3(0); h.uv = vec2(0); h.col = vec3(0);
  uvec4 mr = gRange[c & 4095u];
  for (int j = 0; j < 3; j++) { GeoVert v = gVerts[mr.x + gIdx[mr.y + pr + uint(j)]]; wn += v.n_uy.xyz * bw[j]; h.uv += vec2(v.p_ux.w, v.n_uy.w) * bw[j]; h.col += v.col_mat.rgb * bw[j]; if (j == 0) h.mat = int(v.col_mat.w + .5); }
  wn = normalize(mat3(rayQueryGetIntersectionObjectToWorldEXT(rq, true)) * wn); h.norm = dot(wn, rd) > 0. ? -wn : wn;
}

bool traceRay(vec3 ro, vec3 rd, float mx, out HitInfo h) {
  float am = abs(mx); rayQueryEXT s; rayQueryInitializeEXT(s, uTLASStatic, 1u, 255, ro, .05, rd, am); while (rayQueryProceedEXT(s)) {}
  bool hs = rayQueryGetIntersectionTypeEXT(s, true) != gl_RayQueryCommittedIntersectionNoneEXT;
  if (mx > 0.) {
    rayQueryEXT d; rayQueryInitializeEXT(d, uTLASDyn, 1u, 255, ro, .05, rd, hs ? rayQueryGetIntersectionTEXT(s, true) : am); while (rayQueryProceedEXT(d)) {}
    if (rayQueryGetIntersectionTypeEXT(d, true) != gl_RayQueryCommittedIntersectionNoneEXT) { fetchRayHit(d, true, ro, rd, h); return true; }
  }
  if (hs) { fetchRayHit(s, false, ro, rd, h); return true; }
  h.t = am; return false;
}
float traceShadow(vec3 ro, vec3 rd, float mx) {
  rayQueryEXT q; rayQueryInitializeEXT(q, uTLASStatic, 5u, 255, ro, .08, rd, mx); while (rayQueryProceedEXT(q)) {}
  return rayQueryGetIntersectionTypeEXT(q, true) == gl_RayQueryCommittedIntersectionNoneEXT ? 1. : 0.;
}
