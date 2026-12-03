/* conv.h - FFT convolution space + compact procedural abyssal cathedral IR generator.
 * 100% self-contained in C (no external IR WAV required; packs to ~0.3 KB in a 64k intro).
 */
#ifndef CONV_H
#define CONV_H
typedef struct { int n, lg; float *wr, *wi, *tr, *ti; } Fft;
static void fft_plan(Fft *P, int n) {
  P->n = n; P->lg = 0; while ((1 << P->lg) < n) P->lg++;
  P->wr = (float *)malloc((size_t)n * 4); P->wi = (float *)malloc((size_t)n * 4);
  for (int st = 0, len = n, o = 0; st < P->lg; st++, o += len / 2, len >>= 1)
    for (int p = 0; p < len / 2; p++) { double a = -2 * M_PI * p / len; P->wr[o + p] = (float)cos(a); P->wi[o + p] = (float)sin(a); }
  P->tr = (float *)malloc((size_t)n * 4); P->ti = (float *)malloc((size_t)n * 4);
}
static void fft_free(Fft *P) { free(P->wr); free(P->wi); free(P->tr); free(P->ti); }
static void fft_run(Fft *P, float *xr, float *xi, int inv) {
  float *ar = xr, *ai = xi, *br = P->tr, *bi = P->ti, sg = inv ? -1.f : 1.f;
  for (int st = 0, n = P->n, s = 1, o = 0; st < P->lg; st++, o += n / 2, n >>= 1, s <<= 1) {
    int m = n / 2;
    for (int p = 0; p < m; p++) {
      float cr = P->wr[o + p], ci = sg * P->wi[o + p];
      const float *a0r = ar + s * p, *a0i = ai + s * p, *a1r = ar + s * (p + m), *a1i = ai + s * (p + m);
      float *y0r = br + s * 2 * p, *y0i = bi + s * 2 * p, *y1r = y0r + s, *y1i = y0i + s;
      for (int q = 0; q < s; q++) {
        float r0 = a0r[q], i0 = a0i[q], r1 = a1r[q], i1 = a1i[q], dr = r0 - r1, di = i0 - i1;
        y0r[q] = r0 + r1; y0i[q] = i0 + i1; y1r[q] = dr * cr - di * ci; y1i[q] = dr * ci + di * cr;
      }
    }
    float *t = ar; ar = br; br = t; t = ai; ai = bi; bi = t;
  }
  if (ar != xr) { memcpy(xr, ar, (size_t)P->n * 4); memcpy(xi, ai, (size_t)P->n * 4); }
}

static void conv_ola(const float *x, int nx, const float *hL, const float *hR, int nh, float *yL, float *yR) {
  int lg = 10; while ((1 << lg) < 2 * nh) lg++;
  if (lg < 19) lg = 19;
  int N = 1 << lg, B = N - nh + 1; Fft P; fft_plan(&P, N);
  float *gr = (float *)calloc(N, 4), *gi = (float *)calloc(N, 4), *xr = (float *)malloc((size_t)N * 4), *xi = (float *)malloc((size_t)N * 4);
  memcpy(gr, hL, (size_t)nh * 4); memcpy(gi, hR, (size_t)nh * 4); fft_run(&P, gr, gi, 0);
  float sc = 1.f / N;
  for (int b0 = 0; b0 < nx; b0 += B) {
    int nb = nx - b0 < B ? nx - b0 : B;
    memset(xr, 0, (size_t)N * 4); memset(xi, 0, (size_t)N * 4); memcpy(xr, x + b0, (size_t)nb * 4);
    fft_run(&P, xr, xi, 0);
    for (int k = 0; k < N; k++) { float a = xr[k], b = xi[k]; xr[k] = (a * gr[k] - b * gi[k]) * sc; xi[k] = (a * gi[k] + b * gr[k]) * sc; }
    fft_run(&P, xr, xi, 1);
    int ne = nb + nh - 1; if (b0 + ne > nx) ne = nx - b0;
    for (int i = 0; i < ne; i++) { yL[b0 + i] += xr[i]; yR[b0 + i] += xi[i]; }
  }
  free(gr); free(gi); free(xr); free(xi); fft_free(&P);
}

static void ir_prep(float *L, float *R, int *n) {
  int m = *n;
  int fd = SR / 3; if (fd > m / 4) fd = m / 4;
  for (int i = 0; i < fd; i++) { float g = (float)i / fd; g = 0.5f - 0.5f * cosf(PI * g); L[m - 1 - i] *= g; R[m - 1 - i] *= g; }
  double e = 0; for (int i = 0; i < m; i++) e += (double)L[i] * L[i] + (double)R[i] * R[i];
  float g = (float)(1.0 / sqrt(e / 2 + 1e-20));
  for (int i = 0; i < m; i++) { L[i] *= g; R[i] *= g; }
}

/* Procedural dark abyssal cathedral stereo IR:
 *  - Rich vaulted early reflections with stereo Haas dispersion
 *  - Dual-band exponentially decaying stereo diffuse tail (HF damps 2.6x faster than LF)
 *  - Natural gentle warmth & zero metallic comb ringing */
static void ir_make_cathedral(float rt_s, float dark_hz, uint32_t seed) {
  int n = (int)(rt_s * 1.15f * SR);
  if (n > 6 * SR) n = 6 * SR;
  float *L = (float *)calloc((size_t)n, 4), *R = (float *)calloc((size_t)n, 4);
  uint32_t s1 = hash(seed), s2 = hash(seed ^ 0x51a7c3d9u);
  /* 18 vaulted early reflections (14 ms .. 145 ms) */
  for (int k = 0; k < 18; k++) {
    float t_ms = 14.f + k * 7.2f + 4.5f * rnd01(&s1);
    int idxL = (int)(t_ms * 0.001f * SR);
    int idxR = (int)((t_ms + 1.8f + 3.2f * rnd01(&s2)) * 0.001f * SR);
    float a = 0.55f * expf(-t_ms / 85.f) * ((k & 1) ? 1.f : -1.f);
    if (idxL < n) L[idxL] += a * (0.7f + 0.3f * rnd01(&s1));
    if (idxR < n) R[idxR] += a * (0.7f + 0.3f * rnd01(&s2)) * ((k & 2) ? -1.f : 1.f);
  }
  /* Diffuse tail: low-mid warm body + faster-decaying high-frequency air */
  float lpl = 0, lpr = 0, hpl = 0, hpr = 0, lfL = 0, lfR = 0;
  float Glf = opG(dark_hz * 0.35f, SR), Ghp = opG(95.f, SR);
  for (int i = (int)(0.018f * SR); i < n; i++) {
    float t = (float)i / SR;
    float swell = 1.f - expf(-(t - 0.018f) / 0.065f);
    float env_lo = swell * expf(-6.9078f * t / rt_s);
    float env_hi = swell * expf(-6.9078f * t / (rt_s * 0.38f));
    /* Slightly Gaussian noise (sum of 2 uniform draws) -> silkier grain than raw white */
    float nL = 0.5f * (rnd(&s1) + rnd(&s1)), nR = 0.5f * (rnd(&s2) + rnd(&s2));
    /* Time-varying lowpass damping: hall naturally darkens over decay */
    float fc = fmaxf(380.f, dark_hz * expf(-t / (rt_s * 0.45f)));
    float G = opG(fc, SR);
    float hiL = op_lp(&lpl, nL, G), hiR = op_lp(&lpr, nR, G);
    float loL = op_lp(&lfL, nL, Glf), loR = op_lp(&lfR, nR, Glf);
    float yL = 0.65f * loL * env_lo + 0.55f * hiL * env_hi;
    float yR = 0.65f * loR * env_lo + 0.55f * hiR * env_hi;
    yL -= op_lp(&hpl, yL, Ghp);
    yR -= op_lp(&hpr, yR, Ghp);
    L[i] += yL; R[i] += yR;
  }
  M.irL = L; M.irR = R; M.irn = n;
}
#endif
