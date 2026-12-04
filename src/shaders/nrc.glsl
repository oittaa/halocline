/* nrc.glsl — Tensor Core Neural Radiance Cache */
void nrc_blob(inout coopvecNV<float16_t, 64> v, int at, float val, bool wrap) {
  for (int k = 0; k < 4; k++) { float d = abs(val - (float(k) + .5) * .25); if (wrap) d = min(d, 1. - d); v[at + k] = float16_t(exp(-32. * d * d)); }
}
coopvecNV<float16_t, 64> nrc_encode(vec3 p, float wZ, vec3 wo, vec3 n, float rgh, vec3 kd, int act) {
  coopvecNV<float16_t, 64> v = coopvecNV<float16_t, 64>(float16_t(0));
  vec3 u = sat3((vec3(p.x, p.y, p.z - wZ) - vec3(-50,-30,-35)) / vec3(100,60,125));
  for (int f = 0; f < 11; f++) { float s = exp2(float(f)); for (int c = 0; c < 3; c++) v[3*f + c] = float16_t(abs(fract(u[c] * s) * 2. - 1.) * 2. - 1.); }
  float az = float(act) / 6.; v[33] = float16_t(sin(az * PI)); v[34] = float16_t(cos(az * PI)); v[35] = float16_t(az * 2. - 1.);
  for (int j = 0; j < 2; j++) { vec3 d = j == 0 ? wo : n; nrc_blob(v, 36 + j * 8, acos(clamp(d.y, -1., 1.)) / PI, false); nrc_blob(v, 40 + j * 8, atan(d.z, d.x) / TAU + .5, true); }
  nrc_blob(v, 52, 1. - exp(-rgh * 2.), false);
  for (int c = 0; c < 3; c++) { v[56 + c] = float16_t(kd[c]); v[59 + c] = float16_t(u[c]); } v[62] = v[63] = float16_t(1);
  return v;
}
vec3 nrc_eval(coopvecNV<float16_t, 64> x) {
  coopvecNV<float16_t, 64> h = x, z; coopvecNV<float16_t, 16> y;
  for (int l = 0; l < 4; l++) {
    coopVecMatMulAddNV(z, h, gl_ComponentTypeFloat16NV, w16, pc.nrc_off[l], gl_ComponentTypeFloat16NV, b16, uint(l) * 128u, gl_ComponentTypeFloat16NV, 64, 64, gl_CooperativeVectorMatrixLayoutTrainingOptimalNV, false, 0);
    h = max(z, coopvecNV<float16_t, 64>(float16_t(0)));
  }
  coopVecMatMulAddNV(y, h, gl_ComponentTypeFloat16NV, w16, pc.nrc_off[4], gl_ComponentTypeFloat16NV, b16, 512u, gl_ComponentTypeFloat16NV, 16, 64, gl_CooperativeVectorMatrixLayoutTrainingOptimalNV, false, 0);
  return clamp(vec3(float(y[0]), float(y[1]), float(y[2])), 0., 6.);
}
