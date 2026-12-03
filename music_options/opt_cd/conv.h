/* conv.h - optional FFT convolution send (unused when M.irn == 0). */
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
  if (lg < 20) lg = 20;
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
  float mx = 0; for (int i = 0; i < *n; i++) mx = fmaxf(mx, fmaxf(fabsf(L[i]), fabsf(R[i])));
  int on = 0; while (on < *n && fmaxf(fabsf(L[on]), fabsf(R[on])) < 0.02f * mx) on++;
  int m = *n - on; memmove(L, L + on, (size_t)m * 4); memmove(R, R + on, (size_t)m * 4); *n = m;
  for (int i = 0; i < SR / 500 && i < m; i++) { L[i] *= 0.05f; R[i] *= 0.05f; }
  int fd = SR / 4; for (int i = 0; i < fd && i < m; i++) { float g = (float)i / fd; L[m - 1 - i] *= g; R[m - 1 - i] *= g; }
  double e = 0; for (int i = 0; i < m; i++) e += L[i] * L[i] + R[i] * R[i];
  float g = (float)(1.0 / sqrt(e / 2 + 1e-20)); for (int i = 0; i < m; i++) { L[i] *= g; R[i] *= g; }
}
#ifndef SHIP
static int ir_load(const char *path, float **L, float **R) {
  FILE *f = fopen(path, "rb"); if (!f) { fprintf(stderr, "IR %s not found\n", path); return 0; }
  unsigned char h[12]; if (fread(h, 1, 12, f) != 12) { fclose(f); return 0; }
  int ch = 2, bits = 16, fmt = 1, n = 0;
  for (;;) {
    unsigned char c[8]; if (fread(c, 1, 8, f) != 8) break;
    unsigned sz = c[4] | c[5] << 8 | c[6] << 16 | (unsigned)c[7] << 24;
    if (!memcmp(c, "fmt ", 4)) { unsigned char b[64]; if (sz > 64 || fread(b, 1, sz, f) != sz) break; fmt = b[0] | b[1] << 8; ch = b[2]; bits = b[14]; }
    else if (!memcmp(c, "data", 4)) {
      int bps = bits / 8; n = (int)(sz / (unsigned)(bps * ch));
      unsigned char *d = (unsigned char *)malloc(sz); if (fread(d, 1, sz, f) != sz) { free(d); n = 0; break; }
      *L = (float *)malloc((size_t)n * 4); *R = (float *)malloc((size_t)n * 4);
      for (int i = 0; i < n; i++) for (int k = 0; k < 2; k++) {
        const unsigned char *p = d + ((size_t)i * ch + (k < ch ? k : 0)) * bps; float v;
        if (fmt == 3) memcpy(&v, p, 4); else v = (short)(p[0] | p[1] << 8) / 32768.f;
        (k ? *R : *L)[i] = v;
      }
      free(d); break;
    } else fseek(f, sz + (sz & 1), SEEK_CUR);
  }
  fclose(f); return n;
}
#endif
#endif
