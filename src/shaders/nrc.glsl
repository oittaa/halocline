/* nrc.glsl — Online-Trained Tensor Core Neural Radiance Cache (GL_NV_cooperative_vector).
 * Learns real-time multi-bounce underwater & hydrothermal indirect radiance L(x, wo)
 * directly on the RTX 4080 SUPER Tensor Cores.
 * IMPORTANT: All cooperative vector calls run with converged lanes outside divergent loops. */

#define NRC_IN  64
#define NRC_H   64
#define NRC_OUT 16
#define NRC_FP16 gl_ComponentTypeFloat16NV
#define NRC_TOPT gl_CooperativeVectorMatrixLayoutTrainingOptimalNV

float nrc_tri(float x) { return abs(fract(x) * 2.0 - 1.0) * 2.0 - 1.0; }

void nrc_blob2(inout coopvecNV<float16_t, NRC_IN> v, int at, vec3 d) {
  float th = acos(clamp(d.y, -1.0, 1.0)) / 3.14159265;
  float ph = atan(d.z, d.x) / 6.2831853 + 0.5;
  for (int k = 0; k < 4; k++) {
    float c = (float(k) + 0.5) * 0.25;
    v[at + k] = float16_t(exp(-32.0 * (th - c) * (th - c)));
    float dp = abs(ph - c); dp = min(dp, 1.0 - dp);
    v[at + 4 + k] = float16_t(exp(-32.0 * dp * dp));
  }
}

/* Encode world position (normalized to active world zone), view dir, normal, roughness, albedo & act ID */
coopvecNV<float16_t, NRC_IN> nrc_encode(vec3 p, float worldZ, vec3 wo, vec3 n, float rough, vec3 kd, int act) {
  coopvecNV<float16_t, NRC_IN> v = coopvecNV<float16_t, NRC_IN>(float16_t(0.0));
  vec3 lp = vec3(p.x, p.y, p.z - worldZ);
  vec3 u = clamp((lp - vec3(-50.0, -30.0, -35.0)) / vec3(100.0, 60.0, 125.0), 0.0, 1.0);
  for (int f = 0; f < 11; f++) {
    float s = exp2(float(f));
    v[3 * f + 0] = float16_t(nrc_tri(u.x * s));
    v[3 * f + 1] = float16_t(nrc_tri(u.y * s));
    v[3 * f + 2] = float16_t(nrc_tri(u.z * s));
  }
  /* Zone one-hot / smooth code in slots 33..35 */
  float az = float(act) / 6.0;
  v[33] = float16_t(sin(az * 3.14159));
  v[34] = float16_t(cos(az * 3.14159));
  v[35] = float16_t(az * 2.0 - 1.0);
  nrc_blob2(v, 36, wo);
  nrc_blob2(v, 44, n);
  float r = 1.0 - exp(-rough * 2.0);
  for (int k = 0; k < 4; k++) {
    float c = (float(k) + 0.5) * 0.25;
    v[52 + k] = float16_t(exp(-32.0 * (r - c) * (r - c)));
  }
  v[56] = float16_t(kd.r); v[57] = float16_t(kd.g); v[58] = float16_t(kd.b);
  v[59] = float16_t(u.y);  v[60] = float16_t(u.z);  v[61] = float16_t(u.x);
  v[62] = float16_t(1.0);  v[63] = float16_t(1.0);
  return v;
}

vec3 nrc_eval(coopvecNV<float16_t, NRC_IN> x) {
  coopvecNV<float16_t, NRC_H> h, z;
  coopvecNV<float16_t, NRC_OUT> y;
  const coopvecNV<float16_t, NRC_H> Z = coopvecNV<float16_t, NRC_H>(float16_t(0.0));
  coopVecMatMulAddNV(z, x, NRC_FP16, w16, nrc_off(0), NRC_FP16, b16, 0,   NRC_FP16, NRC_H,   NRC_IN, NRC_TOPT, false, 0);
  h = max(z, Z);
  coopVecMatMulAddNV(z, h, NRC_FP16, w16, nrc_off(1), NRC_FP16, b16, 128, NRC_FP16, NRC_H,   NRC_H,  NRC_TOPT, false, 0);
  h = max(z, Z);
  coopVecMatMulAddNV(z, h, NRC_FP16, w16, nrc_off(2), NRC_FP16, b16, 256, NRC_FP16, NRC_H,   NRC_H,  NRC_TOPT, false, 0);
  h = max(z, Z);
  coopVecMatMulAddNV(z, h, NRC_FP16, w16, nrc_off(3), NRC_FP16, b16, 384, NRC_FP16, NRC_H,   NRC_H,  NRC_TOPT, false, 0);
  h = max(z, Z);
  coopVecMatMulAddNV(y, h, NRC_FP16, w16, nrc_off(4), NRC_FP16, b16, 512, NRC_FP16, NRC_OUT, NRC_H,  NRC_TOPT, false, 0);
  return clamp(vec3(float(y[0]), float(y[1]), float(y[2])), vec3(0.0), vec3(6.0));
}
