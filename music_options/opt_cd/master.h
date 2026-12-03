/* master.h - render pipeline for HALOCLINE opt_cd auditions.
 * Includes Juno-style warm BBD stereo chorus in track_proc. */

static void master_defaults(void) {
  memset(&M, 0, sizeof M);
  M.rt = 2.8f; M.size = 1; M.damp = 6000; M.pre = 0.02f; M.rhp = 220; M.rlp = 11000; M.rduck = 0.3f; M.er = 0.3f;
  M.rt2 = 0.8f; M.size2 = 0.4f; M.damp2 = 8000; M.pre2 = 0.004f;
  M.dtime = 0.75f; M.dfb = 0.38f; M.dlp = 4500; M.dhp = 300; M.dduck = 0.4f; M.dwid = 1;
  M.drel = 0.5f; M.dshape = 1.5f;
  M.dbus_drive = 1.2f;
  M.side_hp = 125; M.hp = 26;
  M.cthr = -14; M.cratio = 2; M.catt = 0.025f; M.crel = 0.25f;
  M.clip = 0.6f; M.ceil = -1.25f; M.lufs = -9.2f;
  M.irpre = 0.012f; M.ihp = 180; M.ilp = 12000;
}

static void curve_fill(const Curve *c, float *dst, int n, float def, int isdb) {
  float prev = cv(c, 0, def);
  for (int i0 = 0; i0 < n; i0 += 64) {
    float nx = cv(c, (i0 + 64) * (1.f / SR), def);
    for (int j = 0; j < 64 && i0 + j < n; j++) { float v = prev + (nx - prev) * j * (1.f / 64); dst[i0 + j] = isdb ? dbl(v) : v; }
    prev = nx;
  }
}

/* ---------------------------------------------------------------- 16-line FDN hall */
#define FN 16
static void fdn(const float *iL, const float *iR, float *oL, float *oR, int n, float rt, float size, float damp, float pre, float er) {
  static const int DL[FN] = {1031, 1129, 1237, 1361, 1489, 1621, 1777, 1949, 2111, 2309, 2539, 2767, 3011, 3299, 3607, 3929};
  static const int AD[2][4] = {{142, 107, 379, 277}, {151, 113, 397, 293}};
  static const float ERT[2][6] = {{.0071f, .0113f, .0179f, .0233f, .0317f, .0411f}, {.0083f, .0137f, .0191f, .0271f, .0353f, .0439f}};
  enum { BS = 1 << 15, BM = BS - 1, AS = 2048, PS = 1 << 16, PM = PS - 1 };
  float *buf = (float *)calloc((size_t)FN * BS, 4), *ap = (float *)calloc(8 * AS, 4), *pd = (float *)calloc(2 * PS, 4);
  float len[FN], g[FN], lp[FN] = {0}, mr[FN], mi[FN], cr[FN], ci[FN], c = expf(-TAU * damp / SR), md = 2 + 4 * size;
  int api[8] = {0}, apl[8];
  for (int i = 0; i < FN; i++) {
    len[i] = DL[i] * size; if (len[i] > BS - 64) len[i] = BS - 64;
    g[i] = powf(10.f, -3.f * len[i] / (rt * SR));
    float f = 0.13f + 0.071f * i, ph = 0.37f * i; mr[i] = cosf(ph); mi[i] = sinf(ph); cr[i] = cosf(TAU * f / SR); ci[i] = sinf(TAU * f / SR);
  }
  for (int k = 0; k < 8; k++) apl[k] = (int)(AD[k >> 2][k & 3] * (0.6f + 0.4f * size));
  int P = (int)(pre * SR) + 1, et[2][6]; for (int s = 0; s < 2; s++) for (int k = 0; k < 6; k++) et[s][k] = (int)(ERT[s][k] * SR * (0.5f + 0.5f * size)) + P;
  float on = 1.f / sqrtf(FN);
  for (int t = 0; t < n; t++) {
    pd[t & PM] = iL[t]; pd[PS + (t & PM)] = iR[t];
    float x[2] = {pd[(t - P) & PM], pd[PS + ((t - P) & PM)]}, e[2] = {0, 0};
    for (int s = 0; s < 2; s++) for (int k = 0; k < 6; k++) e[s] += pd[s * PS + ((t - et[s][k]) & PM)] * (0.5f - 0.06f * k) * ((k & 1) ? -1 : 1);
    for (int s = 0; s < 2; s++) for (int k = 0; k < 4; k++) {
      int id = s * 4 + k; float *b = ap + id * AS, dd = b[api[id]], v = x[s] + 0.6f * dd;
      x[s] = dd - 0.6f * v; b[api[id]] = v; if (++api[id] >= apl[id]) api[id] = 0;
    }
    float y[FN], sum = 0;
    for (int i = 0; i < FN; i++) {
      float a = mr[i]; mr[i] = a * cr[i] - mi[i] * ci[i]; mi[i] = a * ci[i] + mi[i] * cr[i];
      float dly = len[i] + md * mi[i], rp = (float)t - dly; int r0 = (int)floorf(rp); float fr = rp - r0;
      float *b = buf + (size_t)i * BS, v = b[r0 & BM] * (1 - fr) + b[(r0 + 1) & BM] * fr;
      lp[i] = v * (1 - c) + lp[i] * c; y[i] = lp[i] * g[i]; sum += y[i];
    }
    sum *= 2.f / FN;
    float l = 0, r = 0;
    for (int i = 0; i < FN; i++) {
      buf[(size_t)i * BS + (t & BM)] = y[i] - sum + x[i & 1] * ((i & 2) ? 0.5f : -0.5f);
      l += y[i] * ((i & 1) ? 1.f : -1.f) * ((i & 4) ? 1 : 0.8f);
      r += y[i] * ((i & 2) ? 1.f : -1.f) * ((i & 8) ? 1 : 0.8f);
    }
    oL[t] = l * on + e[0] * er; oR[t] = r * on + e[1] * er;
  }
  free(buf); free(ap); free(pd);
}
/* ---------------------------------------------------------------- ping-pong / dub delay */
static void delayfx(const float *iL, const float *iR, float *oL, float *oR, int n) {
  enum { DS = 1 << 18, DM = DS - 1 };
  float *bl = (float *)calloc(DS, 4), *br = (float *)calloc(DS, 4);
  float D = M.dtime * (float)SPB * SR, la = 0, lb = 0, ha = 0, hb = 0, Gl = opG(M.dlp, SR), Gh = opG(M.dhp, SR), dr = M.ddrive;
  for (int t = 0; t < n; t++) {
    float dm = D * (1 + 0.0008f * sinf(TAU * 0.29f * t / SR)), rp = t - dm; int r0 = (int)floorf(rp); float fr = rp - r0;
    float yl = bl[r0 & DM] * (1 - fr) + bl[(r0 + 1) & DM] * fr, yr = br[r0 & DM] * (1 - fr) + br[(r0 + 1) & DM] * fr;
    float fl = op_lp(&la, yl, Gl), fr2 = op_lp(&lb, yr, Gl);
    fl -= op_lp(&ha, fl, Gh); fr2 -= op_lp(&hb, fr2, Gh);
    if (dr > 0) { fl = ftanh(fl * dr) / dr; fr2 = ftanh(fr2 * dr) / dr; }
    float in = 0.5f * (iL[t] + iR[t]);
    bl[t & DM] = in + M.dfb * fr2; br[t & DM] = M.dfb * fl;
    float m = 0.5f * (yl + yr) * (1 - M.dwid);
    oL[t] = yl * M.dwid + m; oR[t] = yr * M.dwid + m;
  }
  free(bl); free(br);
}

/* ---------------------------------------------------------------- 4x oversampled helpers */
#define NP 49
static float HP4[OS][NP], HREV[NT + 3];
static void poly_init(void) {
  for (int p = 0; p < OS; p++) for (int j = 0; j < NP; j++) { int k = NP - 1 - j, t = p + 4 * k; HP4[p][j] = t < NT ? H[t] * OS : 0; }
  for (int j = 0; j < NT; j++) HREV[j] = H[NT - 1 - j];
}
static float *padded(const float *x, int n, int extra) { float *xp = (float *)calloc((size_t)n + NP + extra + 64, 4); memcpy(xp + NP, x, (size_t)n * 4); return xp; }
static void os_softclip(float *x, int n, float knee) {
  int no = n + 48; float *xp = padded(x, n, 64), *y = (float *)calloc((size_t)no * OS + NT + 8, 4), *yo = y + NT;
  #pragma omp parallel for schedule(static)
  for (int m = 0; m < no; m++) {
    const float *xs = xp + NP + m - (NP - 1);
    for (int p = 0; p < OS; p++) {
      float s = 0; for (int j = 0; j < NP; j++) s += HP4[p][j] * xs[j];
      float a = fabsf(s);
      if (a > knee) s = copysignf(knee + (1 - knee) * ftanh((a - knee) / (1 - knee)), s);
      yo[m * OS + p] = s;
    }
  }
  #pragma omp parallel for schedule(static)
  for (int m = 0; m < n; m++) { const float *ys = yo + (m + 48) * OS - (NT - 1); float s = 0; for (int j = 0; j < NT; j++) s += HREV[j] * ys[j]; x[m] = s; }
  free(xp); free(y);
}
static void truepeak(const float *L, const float *R, float *pk, int n) {
  float *lp = padded(L, n, 64), *rp = padded(R, n, 64);
  #pragma omp parallel for schedule(static)
  for (int i = 0; i < n; i++) {
    int m = i + 24; const float *a = lp + NP + m - (NP - 1), *b = rp + NP + m - (NP - 1); float mx = fmaxf(fabsf(L[i]), fabsf(R[i]));
    for (int p = 0; p < OS; p++) { float u = 0, v = 0; for (int j = 0; j < NP; j++) { u += HP4[p][j] * a[j]; v += HP4[p][j] * b[j]; } mx = fmaxf(mx, fmaxf(fabsf(u), fabsf(v))); }
    pk[i] = mx;
  }
  free(lp); free(rp);
}
static float max_tp(const float *L, const float *R, int n) {
  float *pk = (float *)malloc((size_t)n * 4), m = 0; truepeak(L, R, pk, n);
  for (int i = 0; i < n; i++) m = fmaxf(m, pk[i]);
  free(pk); return m;
}
static void limiter(float *L, float *R, int n, float ceil, float la_s, float rel_s) {
  int LA = (int)(la_s * SR); float *g = (float *)malloc((size_t)n * 4), *h = (float *)malloc((size_t)n * 4);
  truepeak(L, R, g, n);
  for (int i = 0; i < n; i++) g[i] = g[i] > ceil ? ceil / g[i] : 1.f;
  int *dq = (int *)malloc((size_t)(n + 1) * sizeof(int)), qh = 0, qt = 0;
  for (int i = n - 1; i >= 0; i--) {
    while (qt > qh && g[dq[qt - 1]] >= g[i]) qt--;
    dq[qt++] = i;
    while (dq[qh] >= i + LA) qh++;
    h[i] = g[dq[qh]];
  }
  float ra = 1 - expf(-1.f / (rel_s * SR)), r = 1;
  for (int i = 0; i < n; i++) { r = r + (1 - r) * ra; if (h[i] < r) r = h[i]; h[i] = r; }
  double s = 0;
  for (int i = 0; i < n; i++) { s += h[i]; if (i >= LA) s -= h[i - LA]; float gg = (float)(s / (i + 1 < LA ? i + 1 : LA)); if (i + 1 < LA) gg = fminf(gg, h[i]); L[i] *= gg; R[i] *= gg; }
  free(g); free(h); free(dq);
}
static void glue(float *L, float *R, int n) {
  float aa = expf(-1.f / (M.catt * SR)), ar = expf(-1.f / (M.crel * SR)), ap = expf(-1.f / (0.005f * SR)), env = 0, p = 0, knee = 6;
  Bq hl, hr; bq_set(&hl, 1, 90, 0.7f, 0); bq_set(&hr, 1, 90, 0.7f, 0);
  for (int i = 0; i < n; i++) {
    float a = bq(&hl, L[i]), b = bq(&hr, R[i]); p = ap * p + (1 - ap) * 0.5f * (a * a + b * b);
    float lv = 10 * log10f(p + 1e-12f) + 3, ov = lv - M.cthr, gr;
    gr = ov <= -knee / 2 ? 0 : ov < knee / 2 ? (1 - 1 / M.cratio) * (ov + knee / 2) * (ov + knee / 2) / (2 * knee) : (1 - 1 / M.cratio) * ov;
    env = gr > env ? aa * env + (1 - aa) * gr : ar * env + (1 - ar) * gr;
    float gg = dbl(-env); L[i] *= gg; R[i] *= gg;
  }
}
static float lufs(const float *L, const float *R, int a, int b) {
  if (b - a < SR / 2) return -99;
  static const double B1[3] = {1.53512485958697, -2.69169618940638, 1.19839281085285}, A1[2] = {-1.69065929318241, 0.73248077421585};
  static const double B2[3] = {1.0, -2.0, 1.0}, A2[2] = {-1.99004745483398, 0.99007225036621};
  int n = b - a, hop = SR / 10, nb = (n - 4 * hop) / hop + 1;
  double *ms = (double *)calloc((size_t)nb, sizeof(double)), *sq = (double *)calloc((size_t)n / hop + 2, sizeof(double));
  for (int ch = 0; ch < 2; ch++) {
    const float *x = ch ? R : L; double z1 = 0, z2 = 0, w1 = 0, w2 = 0;
    for (int i = 0; i < n; i++) {
      double v = x[a + i], y = B1[0] * v + z1; z1 = B1[1] * v - A1[0] * y + z2; z2 = B1[2] * v - A1[1] * y;
      double y2 = B2[0] * y + w1; w1 = B2[1] * y - A2[0] * y2 + w2; w2 = B2[2] * y - A2[1] * y2;
      sq[i / hop] += y2 * y2;
    }
  }
  for (int k = 0; k < nb; k++) ms[k] = (sq[k] + sq[k + 1] + sq[k + 2] + sq[k + 3]) / (4.0 * hop);
  double s = 0; int c = 0;
  for (int k = 0; k < nb; k++) if (-0.691 + 10 * log10(ms[k] + 1e-20) > -70) { s += ms[k]; c++; }
  if (!c) { free(ms); free(sq); return -99; }
  double rel = -0.691 + 10 * log10(s / c) - 10; s = 0; c = 0;
  for (int k = 0; k < nb; k++) if (-0.691 + 10 * log10(ms[k] + 1e-20) > rel && -0.691 + 10 * log10(ms[k] + 1e-20) > -70) { s += ms[k]; c++; }
  free(ms); free(sq);
  return c ? (float)(-0.691 + 10 * log10(s / c)) : -99;
}

/* ---------------------------------------------------------------- pipeline */
static float *OUTL, *OUTR, MGAIN;
static double TM[6]; static float FXDB[5];
static int TAILWARN[MAXTR];

static void ev_render(Ev *e) {
  Track *T = &TR[e->tr];
  int n = (int)((e->len + T->tail) * SR) + 1, s0 = (int)(e->t * SR);
  if (s0 >= NS) return;
  if (s0 + n > NS) n = NS - s0;
  float *b = (float *)calloc((size_t)2 * n, 4);
  T->fn(e, T, b, b + n, n);
  float pk = 0, tl = 0; int bad = 0;
  for (int i = 0; i < 2 * n; i++) { if (!(b[i] == b[i]) || fabsf(b[i]) > 1e4f) { b[i] = 0; bad = 1; } pk = fmaxf(pk, fabsf(b[i])); }
  int fz = SR / 100 < n ? SR / 100 : n;
  for (int i = n - fz; i < n; i++) { tl = fmaxf(tl, fmaxf(fabsf(b[i]), fabsf(b[n + i]))); float w = 0.5f + 0.5f * cosf(PI * (i - (n - fz)) / fz); b[i] *= w; b[n + i] *= w; }
  if (bad || (pk > 0 && tl > pk * 0.003f && s0 + n < NS)) {
    #pragma omp atomic
    TAILWARN[e->tr]++;
  }
  omp_set_lock(&T->lk);
  for (int i = 0; i < n; i++) { T->L[s0 + i] += b[i]; T->R[s0 + i] += b[n + i]; }
  omp_unset_lock(&T->lk);
  free(b);
}
static int ev_cmp(const void *a, const void *b) {
  const Ev *x = *(Ev *const *)a, *y = *(Ev *const *)b;
  float cx = x->len + TR[x->tr].tail, cy = y->len + TR[y->tr].tail;
  if (TR[x->tr].fn == i_va) cx *= 1 + ((const Va *)TR[x->tr].p)->uni * 0.3f;
  if (TR[y->tr].fn == i_va) cy *= 1 + ((const Va *)TR[y->tr].p)->uni * 0.3f;
  return cx < cy ? 1 : cx > cy ? -1 : 0;
}
static void track_proc(Track *T, float *duck) {
  float *L = T->L, *R = T->R; int n = NS;
  if (T->irev > 0) {
    float *wl = (float *)calloc(n, 4), *wr = (float *)calloc(n, 4);
    fdn(L, R, wl, wr, n, T->irev, 0.7f, 2500, 0.0f, 0); memcpy(L, wl, n * 4); memcpy(R, wr, n * 4); free(wl); free(wr);
  }
  if (T->chorus > 0) {
    enum { CS = 2048, CM = CS - 1 };
    float *cl = (float *)calloc(CS, 4), *cr = (float *)calloc(CS, 4);
    float wmix = clampf(T->chorus, 0, 1), lp1 = 0, lp2 = 0, Gl = opG(5500.f, SR);
    for (int i = 0; i < n; i++) {
      cl[i & CM] = L[i]; cr[i & CM] = R[i];
      float t = i * (1.f / SR);
      float d1 = (0.0115f + 0.0032f * sinf(TAU * 0.43f * t)) * SR;
      float d2 = (0.0145f + 0.0034f * sinf(TAU * 0.57f * t + 1.57f)) * SR;
      float r1 = (float)i - d1; int i1 = (int)floorf(r1); float f1 = r1 - i1;
      float r2 = (float)i - d2; int i2 = (int)floorf(r2); float f2 = r2 - i2;
      float wl = op_lp(&lp1, cl[i1 & CM] * (1 - f1) + cl[(i1 + 1) & CM] * f1, Gl);
      float wr = op_lp(&lp2, cr[i2 & CM] * (1 - f2) + cr[(i2 + 1) & CM] * f2, Gl);
      L[i] = L[i] * (1.f - 0.35f * wmix) + (0.68f * wl + 0.32f * wr) * wmix;
      R[i] = R[i] * (1.f - 0.35f * wmix) + (0.68f * wr + 0.32f * wl) * wmix;
    }
    free(cl); free(cr);
  }
  if (T->drive > 0) for (int i = 0; i < n; i++) { L[i] = ftanh(L[i] * T->drive) / T->drive; R[i] = ftanh(R[i] * T->drive) / T->drive; }
  if (T->hp > 0) { Bq a, b, c, d; bq_set(&a, 1, T->hp, 0.5412f, 0); bq_set(&b, 1, T->hp, 1.3066f, 0); c = a; d = b; for (int i = 0; i < n; i++) { L[i] = bq(&b, bq(&a, L[i])); R[i] = bq(&d, bq(&c, R[i])); } }
  if (T->lp > 0) { Bq a, b, c, d; bq_set(&a, 0, T->lp, 0.5412f, 0); bq_set(&b, 0, T->lp, 1.3066f, 0); c = a; d = b; for (int i = 0; i < n; i++) { L[i] = bq(&b, bq(&a, L[i])); R[i] = bq(&d, bq(&c, R[i])); } }
  float *v = (float *)malloc((size_t)n * 4); curve_fill(&T->c[VOL], v, n, 0, 1);
  float gn = dbl(T->gain), pl = T->pan < 0 ? 1 : 1 - T->pan, pr = T->pan > 0 ? 1 : 1 + T->pan, gs = 0, w = T->width;
  float ga = expf(-1.f / (0.002f * SR));
  for (int i = 0; i < n; i++) {
    float g = gn * v[i];
    if (T->gpat) {
      float b = (float)(i / (SR * SPB)), tg = 1;
      if (b >= T->gfrom && b < T->gto) { int len = (int)strlen(T->gpat); int st = (int)(b / T->gstep) % len; tg = T->gpat[st] == 'x' ? 1 : 1 - T->gdepth; }
      gs = tg + (gs - tg) * ga; g *= gs;
    }
    float l = L[i], r = R[i];
    if (w != 1) { float m = 0.5f * (l + r), s = 0.5f * (l - r) * w; l = m + s; r = m - s; }
    float ppl = pl, ppr = pr;
    if (T->apan > 0) { float a = T->apan * sinf(TAU * (float)(i / (SR * SPB)) / T->aprate); ppl = fminf(1, 1 - a) * pl; ppr = fminf(1, 1 + a) * pr; }
    L[i] = l * g * ppl; R[i] = r * g * ppr;
  }
  free(v); (void)duck;
}

static void render(void) {
  double t0 = omp_get_wtime(), tA;
  #pragma omp parallel
  _mm_setcsr(_mm_getcsr() | 0x8040);
  _mm_setcsr(_mm_getcsr() | 0x8040);
  fir_init(); poly_init(); master_defaults();
  song();
  NS = (int)(SONGLEN * SR);
#ifndef SHIP
  if (M.irfile && !M.irn) M.irn = ir_load(M.irfile, &M.irL, &M.irR);
#endif
  if (M.irn > 0) ir_prep(M.irL, M.irR, &M.irn);
  for (int i = 0; i < NTR; i++) { TR[i].L = (float *)calloc(NS, 4); TR[i].R = (float *)calloc(NS, 4); omp_init_lock(&TR[i].lk); }
  tA = omp_get_wtime();
  for (int i = 0; i < NTR; i++) if (TR[i].fn == i_flute) {
    const FluteP *fp = (const FluteP *)TR[i].p; float c = flute_c(fp), jr = fp->jet > 0 ? fp->jet : 0.32f;
    float *tb = FLTUNE[i]; for (int k = 0; k < 128; k++) tb[k] = 1;
    enum { SZ = 32768, MK = SZ - 1 };
    for (int pass = 0; pass < 3; pass++) {
      #pragma omp parallel for schedule(dynamic)
      for (int k = 48; k <= 108; k += 2) {
        float *bore = (float *)calloc(SZ, 4), *jet = (float *)calloc(SZ, 4); int N = FS / 4; float *o = (float *)malloc((size_t)N * 4);
        FlS s = {0}; uint32_t rs = 77 + k; float Db, Dj, f = mtof((float)k) * 0.66666f, w = TAU * f / FS;
        Db = (FS / f - pd_lp(c, w) - 1.f) * tb[k]; Dj = Db * jr;
        for (int j = 0; j < N; j++) { float bp = 0.95f * fminf(1, j / (0.04f * FS)); bp += bp * 0.02f * rnd(&rs); o[j] = flute_tick(bore, jet, MK, j, Db, Dj, c, &s, bp, 0.5f, 0.5f); }
        float T0 = FS / mtof((float)k); int a0 = (int)(T0 * 0.8f), a1 = (int)(T0 * 1.25f) + 2, st = N - FS / 25 - a1 - 2;
        double best = -1e30; int bl = a0;
        for (int lag = a0; lag <= a1; lag++) { double sm = 0; for (int j = st; j < N - a1 - 2; j++) sm += o[j] * o[j + lag]; if (sm > best) { best = sm; bl = lag; } }
        double cc[3]; for (int q = -1; q <= 1; q++) { double sm = 0; for (int j = st; j < N - a1 - 2; j++) sm += o[j] * o[j + bl + q]; cc[q + 1] = sm; }
        double den = cc[0] - 2 * cc[1] + cc[2], fr = den != 0 ? 0.5 * (cc[0] - cc[2]) / den : 0;
        double Tm = bl + (fr > 0.5 ? 0.5 : fr < -0.5 ? -0.5 : fr);
        if (best > 0 && bl > a0 && bl < a1) tb[k] *= (float)(T0 / Tm);
        free(bore); free(jet); free(o);
      }
      for (int k = 49; k < 108; k += 2) tb[k] = 0.5f * (tb[k - 1] + tb[k + 1]);
    }
    for (int k = 0; k < 48; k++) tb[k] = tb[48];
    for (int k = 109; k < 128; k++) tb[k] = tb[108];
  }
  TM[5] = omp_get_wtime() - tA;
  float *duck = (float *)calloc(NS, 4), rel = M.drel * (float)SPB;
  for (int j = 0; j < NEV; j++) if (TR[EV[j].tr].sc) {
    int s0 = (int)(EV[j].t * SR), n = (int)((rel + 0.003f) * SR);
    for (int i = 0; i < n && s0 + i < NS; i++) {
      float x = i * (1.f / SR), v = x < 0.003f ? x / 0.003f : powf(fmaxf(0, 1 - (x - 0.003f) / rel), M.dshape);
      v *= fminf(1, EV[j].vel * 1.2f);
      if (v > duck[s0 + i]) duck[s0 + i] = v;
    }
  }
  tA = omp_get_wtime();
  Ev **ord = (Ev **)malloc(sizeof(Ev *) * NEV);
  for (int j = 0; j < NEV; j++) ord[j] = &EV[j];
  qsort(ord, NEV, sizeof(Ev *), ev_cmp);
  #pragma omp parallel for schedule(dynamic, 1)
  for (int j = 0; j < NEV; j++) ev_render(ord[j]);
  free(ord);
  TM[0] = omp_get_wtime() - tA;
  tA = omp_get_wtime();
  #pragma omp parallel for schedule(dynamic, 1)
  for (int i = 0; i < NTR; i++) track_proc(&TR[i], duck);
  float *bus = (float *)calloc((size_t)NS * 12, 4);
  float *fxc = (float *)malloc((size_t)NS * 4 * NTR);
  for (int i = 0; i < NTR; i++) curve_fill(&TR[i].c[FXS], fxc + (size_t)i * NS, NS, 1, 0);
  #pragma omp parallel for schedule(static)
  for (int i = 0; i < NS; i++) {
    for (int k = 0; k < NTR; k++) {
      Track *T = &TR[k]; float l = T->L[i], r = T->R[i], f = fxc[(size_t)k * NS + i];
      float hv = T->rev + (M.irn ? 0 : T->cv);
      bus[NS * 4 + i] += l * hv * f; bus[NS * 5 + i] += r * hv * f;
      bus[NS * 6 + i] += l * T->rev2 * f; bus[NS * 7 + i] += r * T->rev2 * f;
      bus[NS * 8 + i] += l * T->dly * f; bus[NS * 9 + i] += r * T->dly * f;
      bus[NS * 10 + i] += (l + r) * 0.5f * T->cv * f;
      float dk = 1 - T->duck * duck[i];
      bus[NS * 2 * T->bus + i] += l * dk; bus[NS * (2 * T->bus + 1) + i] += r * dk;
    }
  }
  free(fxc);
  TM[1] = omp_get_wtime() - tA;
  tA = omp_get_wtime();
  float *fx = (float *)calloc((size_t)NS * 8, 4);
  #pragma omp parallel sections
  {
    #pragma omp section
    { _mm_setcsr(_mm_getcsr() | 0x8040); if (M.rt > 0) fdn(bus + NS * 4, bus + NS * 5, fx, fx + NS, NS, M.rt, M.size, M.damp, M.pre, M.er); }
    #pragma omp section
    { _mm_setcsr(_mm_getcsr() | 0x8040); if (M.rt2 > 0) fdn(bus + NS * 6, bus + NS * 7, fx + NS * 2, fx + NS * 3, NS, M.rt2, M.size2, M.damp2, M.pre2, 0.5f); }
    #pragma omp section
    { _mm_setcsr(_mm_getcsr() | 0x8040); delayfx(bus + NS * 8, bus + NS * 9, fx + NS * 4, fx + NS * 5, NS); }
    #pragma omp section
    { if (M.irn > 0) {
        int pd = (int)(M.irpre * SR); float g = dbl(M.irg);
        float *x = (float *)calloc(NS, 4); for (int i = 0; i + pd < NS; i++) x[i + pd] = bus[NS * 10 + i] * g;
        conv_ola(x, NS, M.irL, M.irR, M.irn, fx + NS * 6, fx + NS * 7); free(x);
        Bq a1, a2, b1, b2; bq_set(&a1, 1, M.ihp, 0.7f, 0); a2 = a1; bq_set(&b1, 0, M.ilp, 0.7f, 0); b2 = b1;
        for (int i = 0; i < NS; i++) { fx[NS * 6 + i] = bq(&b1, bq(&a1, fx[NS * 6 + i])); fx[NS * 7 + i] = bq(&b2, bq(&a2, fx[NS * 7 + i])); }
    } }
  }
  {
    Bq h1, h2, l1, l2; bq_set(&h1, 1, M.rhp, 0.7f, 0); h2 = h1; bq_set(&l1, 0, M.rlp, 0.7f, 0); l2 = l1;
    for (int i = 0; i < NS; i++) { fx[i] = bq(&l1, bq(&h1, fx[i])); fx[NS + i] = bq(&l2, bq(&h2, fx[NS + i])); }
    Bq h3, h4; bq_set(&h3, 1, 150, 0.7f, 0); h4 = h3;
    for (int i = 0; i < NS; i++) { fx[NS * 2 + i] = bq(&h3, fx[NS * 2 + i]); fx[NS * 3 + i] = bq(&h4, fx[NS * 3 + i]); }
  }
  if (M.mlp.n || M.mhp.n) {
    float *cl = (float *)malloc((size_t)NS * 4), *ch = (float *)malloc((size_t)NS * 4);
    curve_fill(&M.mlp, cl, NS, 22000, 0); curve_fill(&M.mhp, ch, NS, 10, 0);
    Svf a = {0}, b = {0}, c = {0}, d = {0};
    for (int i = 0; i < NS; i++) {
      float gl = gco(fminf(cl[i], 22000), SR), gh = gco(fmaxf(ch[i], 10), SR);
      if (M.mlp.n) { bus[i] = svf(&a, bus[i], gl, 1.2f, 0); bus[NS + i] = svf(&b, bus[NS + i], gl, 1.2f, 0); }
      if (M.mhp.n) { bus[i] = svf(&c, bus[i], gh, 1.2f, 2); bus[NS + i] = svf(&d, bus[NS + i], gh, 1.2f, 2); }
    }
    free(cl); free(ch);
  }
  if (M.dbus_drive > 0) { float k = M.dbus_drive; for (int i = 0; i < NS * 2; i++) bus[NS * 2 + i] = ftanh(bus[NS * 2 + i] * k) / k; }
  TM[2] = omp_get_wtime() - tA;
  tA = omp_get_wtime();
  float *ML = (float *)malloc((size_t)NS * 4), *MR = (float *)malloc((size_t)NS * 4);
  {
    Bq sh, e1[2], e2[2], e3[2], e4[2], e5[2], e6[2];
    bq_set(&sh, 1, M.side_hp, 0.7f, 0);
    for (int c = 0; c < 2; c++) { bq_set(&e1[c], 1, M.hp, 0.5412f, 0); bq_set(&e2[c], 1, M.hp, 1.3066f, 0); bq_set(&e3[c], 3, M.ls_f > 0 ? M.ls_f : 100, 0.7f, M.ls_db); bq_set(&e4[c], 4, M.hs_f > 0 ? M.hs_f : 8000, 0.7f, M.hs_db); bq_set(&e5[c], 2, M.pk_f > 0 ? M.pk_f : 1000, M.pk_q > 0 ? M.pk_q : 1, M.pk_db); bq_set(&e6[c], 2, M.pk2_f > 0 ? M.pk2_f : 3000, M.pk2_q > 0 ? M.pk2_q : 1, M.pk2_db); }
    for (int i = 0; i < NS; i++) {
      float dk = 1 - M.rduck * duck[i], dd = 1 - M.dduck * duck[i];
      float l = bus[i] + bus[NS * 2 + i] + (fx[i] + fx[NS * 2 + i] + fx[NS * 6 + i]) * dk + fx[NS * 4 + i] * dd;
      float r = bus[NS + i] + bus[NS * 3 + i] + (fx[NS + i] + fx[NS * 3 + i] + fx[NS * 7 + i]) * dk + fx[NS * 5 + i] * dd;
      float m = 0.5f * (l + r), s = bq(&sh, 0.5f * (l - r));
      l = m + s; r = m - s;
      float x[2] = {l, r};
      for (int c = 0; c < 2; c++) x[c] = bq(&e6[c], bq(&e5[c], bq(&e4[c], bq(&e3[c], bq(&e2[c], bq(&e1[c], x[c]))))));
      ML[i] = x[0]; MR[i] = x[1];
    }
  }
  for (int k = 0; k < 5; k++) {
    const float *b = k ? fx + (size_t)NS * 2 * (k - 1) : bus; double e = 0;
    for (int i = 0; i < NS * 2; i++) e += (double)b[i] * b[i];
    if (!k) for (int i = NS * 2; i < NS * 4; i++) e += (double)bus[i] * bus[i];
    FXDB[k] = (float)(10 * log10(e / (2.0 * NS) + 1e-12));
  }
  free(bus); free(fx); free(duck);
  int a = (int)(M.t0 * SR), b = M.t1 > 0 ? (int)(M.t1 * SR) : NS; if (b > NS) b = NS; if (a < 0 || a >= b) a = 0;
  int a2 = a - 3 * SR < 0 ? 0 : a - 3 * SR, nn = b - a2;
  float *tl = (float *)malloc((size_t)nn * 4), *tr = (float *)malloc((size_t)nn * 4), ceil = dbl(M.ceil);
  float G = 0, lu0 = lufs(ML + a, MR + a, 0, b - a), slope = 1; G = M.lufs - lu0;
  float Gp = 0, lp = lu0;
  for (int it = 0; it < 10; it++) {
    float g = dbl(G);
    for (int i = 0; i < nn; i++) { tl[i] = ML[a2 + i] * g; tr[i] = MR[a2 + i] * g; }
    glue(tl, tr, nn); os_softclip(tl, nn, M.clip); os_softclip(tr, nn, M.clip); limiter(tl, tr, nn, ceil, 0.004f, 0.08f);
    float lu = lufs(tl, tr, a - a2, nn);
    if (fabsf(lu - M.lufs) < 0.02f) break;
    if (it > 0 && fabsf(G - Gp) > 1e-3f) slope = clampf((lu - lp) / (G - Gp), 0.15f, 1.5f);
    Gp = G; lp = lu; G += (M.lufs - lu) / slope;
    if (G > 40) G = 40;
  }
  free(tl); free(tr);
  MGAIN = G;
  float g = dbl(MGAIN);
  for (int i = 0; i < NS; i++) { ML[i] *= g; MR[i] *= g; }
  glue(ML, MR, NS); os_softclip(ML, NS, M.clip); os_softclip(MR, NS, M.clip); limiter(ML, MR, NS, ceil, 0.004f, 0.08f);
  {
    float *v = (float *)malloc((size_t)NS * 4); curve_fill(&M.mvol, v, NS, 0, 1);
    int fz = (int)(M.fade * SR);
    for (int i = 0; i < NS; i++) { float f = v[i]; if (fz > 0 && i > NS - fz) f *= (float)(NS - i) / fz; int e = NS - i; if (e < SR / 50) f *= (float)e / (SR / 50); ML[i] *= f; MR[i] *= f; }
    free(v);
  }
  OUTL = ML; OUTR = MR;
  TM[3] = omp_get_wtime() - tA;
  TM[4] = omp_get_wtime() - t0;
}
