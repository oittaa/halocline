/* instruments.h - physical-modeling & warm analog voice renderers for HALOCLINE. */

static float pitch_at(const Ev *e, float tt, float gl, int *kk) {
  int k = 0; while (k + 1 < e->np && e->pt[k + 1] <= tt) k++;
  if (kk) *kk = k;
  float tg = e->pp[k]; if (k == 0 || gl <= 0) return tg;
  return tg + (e->pp[k - 1] - tg) * expf(-(tt - e->pt[k]) / gl);
}
static float vel_at(const Ev *e, float tt) { int k = 0; while (k + 1 < e->np && e->pt[k + 1] <= tt) k++; return e->pv[k]; }

/* ================================================================ VA: virtual analog with tape drift & asymmetric warmth */
typedef struct {
  float uni, det, spread;
  float saw, sq, pw, tri;
  float sub, noise;
  float o2, o2lev;
  float hpf;
  float ft;                     /* 0 ladder LP 24dB, 1 SVF LP, 2 SVF BP, 3 SVF HP, 4 none */
  float cut, res, kt, drive;
  float fenv, fa, fd, fs, fr;
  float a, d, s, r;
  float acc;
  float glide;
  float vib, vibr, vibd;
  float lfo, lfor, lfop, pwm;
  float sat;
  float penv, pdec;
  float drift;                  /* organic tape wow/flutter + per-voice drift (semitones) */
  float asym;                   /* asymmetric even-harmonic tube/tape saturation (0..0.6) */
  float phase_lock;             /* 1 = reset osc phase to 0 on every note (tight psy-bass!) */
} Va;

static void i_va(const Ev *e, const Track *T, float *L, float *R, int n) {
  const Va *p = (const Va *)T->p; uint32_t rs = e->seed;
  int U = p->uni < 1 ? 1 : p->uni > 32 ? 32 : (int)p->uni;
  float ws = p->saw, wq = p->sq, wt = p->tri;
  if (ws == 0 && wq == 0 && wt == 0 && p->sub == 0 && p->noise == 0 && p->o2lev == 0) ws = 1;
  float pw0 = p->pw > 0 ? p->pw : 0.5f, ph[32], mu[32], gl[32], gr[32], dp[32], dr[32], nrm = 0;
  for (int u = 0; u < U; u++) {
    float x = U > 1 ? 2.f * u / (U - 1) - 1.f : 0.f;
    mu[u] = exp2f(p->det * 0.5f * x * (0.4f + 0.6f * fabsf(x)) / 12.f);
    ph[u] = p->phase_lock > 0.5f ? 0.f : rnd01(&rs);
    dp[u] = rnd01(&rs); dr[u] = 0.23f + 0.41f * rnd01(&rs);
    float w = 1.f - 0.3f * fabsf(x), pn = U > 1 ? ((u & 1) ? 1.f : -1.f) * p->spread * (0.25f + 0.75f * fabsf(x)) : 0.f;
    gl[u] = w * sqrtf(1 - pn); gr[u] = w * sqrtf(1 + pn); nrm += w * w;
  }
  nrm = 1.f / sqrtf(nrm);
  float ph2 = rnd01(&rs), phs = 0, hL = 0, hR = 0, e0 = 0, vcur = e->pv[0];
  float dcxL = 0, dcyL = 0, dcxR = 0, dcyR = 0, dc = 1.f - 14.f * TAU / FS;
  float note_dr = p->drift > 0 ? p->drift * 0.25f * rnd(&rs) : 0.f;
  float twp1 = rnd01(&rs), twp2 = rnd01(&rs);
  Ladder lL = {{0}}, lR = {{0}}; Svf sL = {0}, sR = {0}; Dec d; dec_init(&d, L, R, n);
  int ft = (int)p->ft; float res = clampf(p->res, 0, 1), kL = res * 3.95f, ksv = 2.f - 1.96f * res;
  float cut0 = p->cut > 0 ? p->cut : 22000.f, drv = p->drive > 0 ? p->drive : 1.f;
  for (int i0 = 0; i0 < n * OS; i0 += 16) {
    float tt = i0 * (1.f / FS); int k;
    float pit = pitch_at(e, tt, p->glide, &k) + p->penv * expf(-tt / (p->pdec + 1e-4f)) + note_dr;
    if (p->vib > 0) pit += p->vib * sinf(TAU * p->vibr * tt) * clampf((tt - p->vibd) * 2.f, 0, 1);
    float tg = e->t + tt;
    if (p->drift > 0) {
      float wow = 0.65f * sinf(TAU * (0.41f * tg + twp1)) + 0.35f * sinf(TAU * (1.13f * tg + twp2));
      pit += p->drift * wow;
    }
    float f = mtof(pit), dtb = f / FS;
    float lf = sinf(TAU * (p->lfor * tg / (float)SPB + p->lfop));
    float accv = e->pa[k] ? expf(-(tt - e->pt[k]) / (p->fd > 0 ? p->fd * 0.7f : 0.15f)) : 0.f;
    float fe = adsr(tt, e->len, p->fa, p->fd, p->fs, p->fr);
    float co = cut0 * exp2f(p->fenv * fe + p->acc * accv + p->kt * (pit - 60.f) / 12.f + p->lfo * lf + cv(&T->c[CUT], tg, 0));
    float g = gco(co, FS), G = g / (1 + g), hG = p->hpf > 0 ? opG(f * p->hpf, FS) : 0;
    float pw = clampf(pw0 + p->pwm * lf, 0.05f, 0.95f), dt2 = dtb * exp2f(p->o2 / 12.f);
    vcur += (e->pv[k] - vcur) * 0.05f;
    float e1 = adsr(tt + 16.f / FS, e->len, p->a, p->d, p->s, p->r) * vcur * (1.f + 0.3f * accv), de = (e1 - e0) * (1.f / 16);
    float vmu[32];
    for (int u = 0; u < U; u++) {
      float ud = p->drift > 0 ? exp2f(p->drift * 0.45f * sinf(TAU * (dr[u] * tg + dp[u])) / 12.f) : 1.f;
      vmu[u] = dtb * mu[u] * ud;
    }
    for (int j = 0; j < 16; j++) {
      float sl = 0, sr = 0;
      for (int u = 0; u < U; u++) {
        float dt = vmu[u], q = ph[u] + dt; q -= (int)q; ph[u] = q;
        float o = 0;
        if (ws != 0) o += ws * osc_saw(q, dt);
        if (wq != 0) o += wq * osc_sq(q, dt, pw);
        if (wt != 0) o += wt * (4.f * fabsf(q - 0.5f) - 1.f);
        sl += o * gl[u]; sr += o * gr[u];
      }
      sl *= nrm; sr *= nrm;
      float m = 0;
      if (p->o2lev != 0) { ph2 += dt2; ph2 -= (int)ph2; m += p->o2lev * osc_sq(ph2, dt2, 0.5f); }
      if (p->sub != 0) { phs += dtb * 0.5f; phs -= (int)phs; m += p->sub * sinf(TAU * phs); }
      if (p->noise != 0) { float a = rnd(&rs) * p->noise; sl += a; sr += a * 0.6f + rnd(&rs) * p->noise * 0.4f; }
      sl += m; sr += m;
      if (hG > 0) { sl -= op_lp(&hL, sl, hG); sr -= op_lp(&hR, sr, hG); }
      if (ft == 0) { sl = ladder(&lL, sl * drv, G, kL); sr = ladder(&lR, sr * drv, G, kL); }
      else if (ft < 4) {
        if (p->drive > 0) { sl = ftanh(sl * drv); sr = ftanh(sr * drv); }
        sl = svf(&sL, sl, g, ksv, ft - 1); sr = svf(&sR, sr, g, ksv, ft - 1);
      }
      e0 += de; sl *= e0; sr *= e0;
      if (p->sat > 0) {
        if (p->asym > 0) {
          sl = ftanh((sl + p->asym * sl * sl) * p->sat) / p->sat;
          sr = ftanh((sr + p->asym * sr * sr) * p->sat) / p->sat;
          float yl = sl - dcxL + dc * dcyL; dcxL = sl; dcyL = yl; sl = yl;
          float yr = sr - dcxR + dc * dcyR; dcxR = sr; dcyR = yr; sr = yr;
        } else {
          sl = ftanh(sl * p->sat) / p->sat; sr = ftanh(sr * p->sat) / p->sat;
        }
      }
      dec_push(&d, sl, sr);
    }
  }
}

/* ================================================================ BOWED: physical wooden-body bowed strings / contrabass */
typedef struct {
  float voices;      /* players per note (1..8, 0 -> 5) */
  float size;        /* 0 viola/dark strings, 1 cello, 2 colossal contrabass */
  float det;         /* cents scatter across players (0 -> 14) */
  float spread;      /* stereo spread 0..1 */
  float bright;      /* bow brightness LP Hz (0 -> 1400) */
  float rosin;       /* bow friction breath noise (0 -> 0.08) */
  float vib;         /* vibrato semitones (0 -> 0.12) */
  float drift;       /* slow organic pitch drift semitones (0 -> 0.05) */
  float a, r;        /* bow attack s (0 -> 0.6), release tc s (0 -> 0.8) */
  float glide;       /* legato portamento tc s (0 -> 0.14) */
  float sub;         /* subtle clean warm fundamental weight (0..0.6) */
} BowedP;

/* 4 wooden body resonances [size: 0 viola, 1 cello, 2 contrabass][band] = {Hz, Q, amp} */
static const float BOW_BODY[3][4][3] = {
  {{235.f, 4.2f, 0.85f}, {495.f, 4.5f, 0.90f}, {1120.f, 3.8f, 0.65f}, {2450.f, 3.5f, 0.35f}},
  {{128.f, 4.0f, 1.00f}, {268.f, 4.4f, 0.88f}, {590.f,  3.8f, 0.62f}, {1380.f, 3.4f, 0.30f}},
  {{68.f,  3.5f, 1.15f}, {152.f, 4.0f, 0.92f}, {335.f,  3.5f, 0.58f}, {740.f,  3.2f, 0.24f}}
};

static void i_bowed(const Ev *e, const Track *T, float *L, float *R, int n) {
  const BowedP *p = (const BowedP *)T->p; uint32_t rs = e->seed;
  int V = p->voices > 0 ? (int)p->voices : 5; if (V > 10) V = 10;
  int sz = clampf(p->size, 0, 2);
  float det = p->det > 0 ? p->det : 14.f, br0 = p->bright > 0 ? p->bright : 1400.f;
  float ros = p->rosin > 0 ? p->rosin : 0.07f, vib = p->vib > 0 ? p->vib : 0.11f;
  float drf = p->drift > 0 ? p->drift : 0.045f, att = p->a > 0 ? p->a : 0.6f, rel = p->r > 0 ? p->r : 0.8f;
  float glt = p->glide > 0 ? p->glide : 0.14f;
  float ph[10], dv[10], vr[10], vp[10], brr[10], brp[10], gl[10], gr[10], stagger[10], lpv[10] = {0};
  for (int v = 0; v < V; v++) {
    ph[v] = rnd01(&rs); dv[v] = det * rnd(&rs) * 0.01f;
    vr[v] = 4.3f + 1.3f * rnd01(&rs); vp[v] = rnd01(&rs);
    brr[v] = 0.18f + 0.38f * rnd01(&rs); brp[v] = rnd01(&rs);
    stagger[v] = 0.08f * rnd01(&rs);
    float pn = V > 1 ? (2.f * v / (V - 1) - 1.f) * p->spread : 0.f;
    gl[v] = sqrtf(1.f - pn); gr[v] = sqrtf(1.f + pn);
  }
  Svf bL[4] = {{0}}, bR[4] = {{0}}, rL = {0}, rR = {0};
  float bg[4], bk[4], ba[4];
  for (int k = 0; k < 4; k++) { bg[k] = gco(BOW_BODY[sz][k][0], FS); bk[k] = 1.f / BOW_BODY[sz][k][1]; ba[k] = BOW_BODY[sz][k][2]; }
  float rg = gco(sz == 2 ? 950.f : sz == 1 ? 1750.f : 2600.f, FS);
  float phsub = 0, dlL = 0, dlR = 0;
  Dec d; dec_init(&d, L, R, n);
  float norm = 0.52f / sqrtf((float)V);
  for (int i0 = 0; i0 < n * OS; i0 += 32) {
    float tt = i0 * (1.f / FS), tg = e->t + tt;
    float pit = pitch_at(e, tt, glt, 0);
    float vel = vel_at(e, tt);
    float mod = cv(&T->c[MOD], tg, 0);
    float co = br0 * exp2f(cv(&T->c[CUT], tg, 0) + 0.35f * vel);
    float G = opG(co, FS), Gdir = opG(co * 0.48f, FS);
    float dts[10], amps[10];
    for (int v = 0; v < V; v++) {
      float tv = fmaxf(0.f, tt - stagger[v]);
      float env = adsr(tv, fmaxf(0.05f, e->len - stagger[v]), att, 0, 1, rel) * vel;
      float vb = (vib + 0.06f * mod) * sinf(TAU * (vr[v] * tt + vp[v])) * clampf((tt - 0.35f) * 1.4f, 0.08f, 1.f);
      float wd = drf * sinf(TAU * (brr[v] * tg + brp[v]));
      dts[v] = mtof(pit + dv[v] + vb + wd) / FS;
      amps[v] = env * (0.88f + 0.18f * sinf(TAU * (brr[v] * 1.3f * tg + vp[v])));
    }
    float dt_sub = mtof(pit) / FS;
    float env_sub = adsr(tt, e->len, att * 1.15f, 0, 1, rel) * vel;
    for (int j = 0; j < 32; j++) {
      float sl = 0, sr = 0;
      for (int v = 0; v < V; v++) {
        ph[v] += dts[v]; ph[v] -= (int)ph[v];
        /* Bow slip-stick wave: soft harmonic saw + slight 2nd harmonic body warmth */
        float saw = osc_saw(ph[v], dts[v]);
        float wv = 0.78f * saw + 0.22f * sinf(TAU * ph[v]);
        float g = op_lp(&lpv[v], wv, G) * amps[v];
        sl += g * gl[v]; sr += g * gr[v];
      }
      /* Rosin friction noise */
      float n0 = rnd(&rs), n1 = rnd(&rs);
      float rscale = ros * (1.f + 0.5f * mod) * env_sub * 1.6f;
      sl += svf(&rL, n0 + 0.4f * n1, rg, 0.85f, 1) * rscale;
      sr += svf(&rR, n0 - 0.4f * n1, rg, 0.85f, 1) * rscale;
      /* Wooden body resonance + warm damped direct foundation */
      float bl = 0, br = 0;
      for (int k = 0; k < 4; k++) {
        bl += ba[k] * svf(&bL[k], sl, bg[k], bk[k], 1);
        br += ba[k] * svf(&bR[k], sr, bg[k], bk[k], 1);
      }
      float fl = op_lp(&dlL, sl, Gdir), fr = op_lp(&dlR, sr, Gdir);
      float ol = (fl * 0.52f + bl * 0.48f) * norm;
      float orr = (fr * 0.52f + br * 0.48f) * norm;
      if (p->sub > 0) {
        phsub += dt_sub; phsub -= (int)phsub;
        float sb = sinf(TAU * phsub) * p->sub * env_sub * 0.55f;
        ol += sb; orr += sb;
      }
      dec_push(&d, ol, orr);
    }
  }
}

/* ================================================================ drums (with CUT curve support) */
typedef struct {
  float f1;
  float a1, t1;
  float a2, t2;
  float hold, dec;
  float drive;
  float click;
  float tone;
  float sub, sdec;
  float noise, ndec, nbp;
} KickP;
static void i_kick(const Ev *e, const Track *T, float *L, float *R, int n) {
  const KickP *p = (const KickP *)T->p; uint32_t rs = e->seed; Dec d; dec_init(&d, L, R, n);
  float f1 = e->pp[0] > 0 ? mtof(e->pp[0]) : p->f1, ph = 0, phs = 0.25f, lp = 0, np = 0;
  float tone_hz = (p->tone > 0 ? p->tone : 8000.f) * exp2f(cv(&T->c[CUT], e->t, 0));
  float tc = opG(clampf(tone_hz, 80.f, 20000.f), FS);
  float drv = p->drive > 0 ? p->drive : 1, nd = 1.f / ftanh(drv);
  float gb = gco(p->nbp > 0 ? p->nbp : 900, FS); Svf sv = {0};
  for (int i = 0; i < n * OS; i++) {
    float t = i * (1.f / FS);
    float f = f1 + p->a1 * expf(-t / (p->t1 + 1e-5f)) + p->a2 * expf(-t / (p->t2 + 1e-5f));
    ph += f / FS; ph -= (int)ph;
    float env = t < p->hold ? 1.f : expf(-(t - p->hold) / p->dec);
    float x = ftanh(sinf(TAU * ph) * env * drv) * nd;
    if (p->sub > 0) { phs += f1 / FS; phs -= (int)phs; x += p->sub * sinf(TAU * phs) * expf(-t / (p->sdec + 1e-3f)) * (1 - expf(-t / 0.02f)); }
    float nz = rnd(&rs);
    if (p->click > 0) { x += p->click * (nz - np) * expf(-t / 0.0012f); }
    if (p->noise > 0) x += p->noise * svf(&sv, nz, gb, 1.2f, 1) * expf(-t / (p->ndec + 1e-4f));
    np = nz;
    x = op_lp(&lp, x, tc) * e->vel;
    dec_push(&d, x, x);
  }
}

typedef struct {
  float f0, bend, bdec, body;
  float ndec, noise, nbp, nq;
  float nhp, sizz, sdec;
  float claps, cgap, cdec;
  float drive, tone, wid;
} SnareP;
static void i_snare(const Ev *e, const Track *T, float *L, float *R, int n) {
  const SnareP *p = (const SnareP *)T->p; uint32_t rs = e->seed; Dec d; dec_init(&d, L, R, n);
  float ph1 = 0, ph2 = 0, lpl = 0, lpr = 0, f0 = p->f0 > 0 ? p->f0 : 185;
  if (e->pp[0] > 0) f0 *= mtof(e->pp[0]) / mtof(60);
  Svf bl = {0}, br = {0}, hl = {0}, hr = {0};
  float cmod = exp2f(cv(&T->c[CUT], e->t, 0));
  float gb = gco(clampf((p->nbp > 0 ? p->nbp : 3000) * cmod, 200, 18000), FS);
  float kb = 1.f / (p->nq > 0 ? p->nq : 0.7f);
  float gh = gco(p->nhp > 0 ? p->nhp : 7000, FS);
  float tc = opG(clampf((p->tone > 0 ? p->tone : 16000) * cmod, 300, 20000), FS);
  float drv = p->drive > 0 ? p->drive : 1, nd = 1.f / ftanh(drv), w = p->wid > 0 ? p->wid : 0.3f;
  int nc = (int)p->claps;
  for (int i = 0; i < n * OS; i++) {
    float t = i * (1.f / FS);
    float f = f0 * (1 + p->bend * expf(-t / 0.012f));
    ph1 += f / FS; ph1 -= (int)ph1; ph2 += f * 1.593f / FS; ph2 -= (int)ph2;
    float b = (sinf(TAU * ph1) + 0.45f * sinf(TAU * ph2)) * expf(-t / (p->bdec + 1e-4f)) * p->body;
    float env;
    if (nc > 0) {
      env = 0;
      for (int k = 0; k < nc; k++) { float tk = t - k * p->cgap; if (tk >= 0) env += k < nc - 1 ? expf(-tk / p->cdec) : expf(-tk / p->ndec); }
    } else env = expf(-t / (p->ndec + 1e-4f));
    env *= 1 - expf(-t / 0.0004f);
    float n0 = rnd(&rs), n1 = rnd(&rs), nl = n0 + w * n1, nr = n0 - w * n1;
    float sl = svf(&bl, nl, gb, kb, 1) * env * p->noise, sr = svf(&br, nr, gb, kb, 1) * env * p->noise;
    if (p->sizz > 0) { float se = expf(-t / (p->sdec + 1e-4f)) * p->sizz; sl += svf(&hl, nl, gh, 1.4f, 2) * se; sr += svf(&hr, nr, gh, 1.4f, 2) * se; }
    sl = ftanh((sl + b) * drv) * nd; sr = ftanh((sr + b) * drv) * nd;
    sl = op_lp(&lpl, sl, tc) * e->vel; sr = op_lp(&lpr, sr, tc) * e->vel;
    dec_push(&d, sl, sr);
  }
}

typedef struct {
  float base;
  float dec;
  float bp, q, hp;
  float noise, metal;
  float att, wid;
} HatP;
static const float HR6[6] = {1, 1.4827f, 1.8003f, 2.5461f, 2.6303f, 3.8968f};
static void i_hat(const Ev *e, const Track *T, float *L, float *R, int n) {
  const HatP *p = (const HatP *)T->p; uint32_t rs = e->seed; Dec d; dec_init(&d, L, R, n);
  float base = (p->base > 0 ? p->base : 420) * (e->pp[0] > 0 ? mtof(e->pp[0]) / 440.f : 1), ph[6], dt[6];
  for (int k = 0; k < 6; k++) { ph[k] = rnd01(&rs); dt[k] = base * HR6[k] / FS; }
  float mt = p->metal, nz = p->noise; if (mt == 0 && nz == 0) { mt = 1; nz = .3f; }
  float cmod = exp2f(cv(&T->c[CUT], e->t, 0));
  float gb = gco(clampf((p->bp > 0 ? p->bp : 10000) * cmod, 800, 19000), FS);
  float kb = 1.f / (p->q > 0 ? p->q : 1.2f);
  float gh = gco(clampf((p->hp > 0 ? p->hp : 7000) * clampf(cmod, 0.5f, 1.5f), 500, 16000), FS);
  float dec = p->dec * (e->b > 0 ? e->b : 1), w = p->wid;
  Svf b1 = {0}, b2 = {0}, h1 = {0}, h2 = {0};
  for (int i = 0; i < n * OS; i++) {
    float t = i * (1.f / FS), m = 0;
    for (int k = 0; k < 6; k++) { ph[k] += dt[k]; ph[k] -= (int)ph[k]; m += osc_sq(ph[k], dt[k], 0.5f); }
    m *= mt * (1.f / 6);
    float n0 = rnd(&rs), n1 = rnd(&rs);
    float xl = m + nz * (n0 + w * n1), xr = m + nz * (n0 - w * n1);
    float env = expf(-t / dec) * (p->att > 0 ? 1 - expf(-t / p->att) : 1 - expf(-t / 0.0002f));
    xl = svf(&h1, svf(&b1, xl, gb, kb, 1), gh, 1.3f, 2) * env * e->vel * 4;
    xr = svf(&h2, svf(&b2, xr, gb, kb, 1), gh, 1.3f, 2) * env * e->vel * 4;
    dec_push(&d, xl, xr);
  }
}

/* ================================================================ MODAL: struck / bowed resonators (with optional glide) */
typedef struct {
  float set;        /* 0 bell, 1 bar, 2 glass, 3 plate, 4 membrane, 5 gamelan, 6 bowl, 7 marimba/wood, 8 tabla */
  float nm;
  float dec;
  float slope;
  float bright;
  float hard;
  float inh;
  float beat;
  float wid;
  float bow, bowa;
  float trem, tremr;
  float jit;
  float damp;
  float pdrop;
  float ptime;
} ModalP;
static const float MS_BELL[12] = {0.25f, 0.5f, 0.5915f, 0.753f, 1, 1.257f, 1.331f, 1.5055f, 2.083f, 2.7165f, 3.398f, 4.1075f};
static const float MA_BELL[12] = {0.5f, 0.8f, 0.7f, 0.45f, 1, 0.45f, 0.35f, 0.3f, 0.3f, 0.2f, 0.15f, 0.1f};
static const float MS_BAR[6] = {1, 2.756f, 5.404f, 8.933f, 13.344f, 18.638f};
static const float MS_GLASS[6] = {1, 2.32f, 4.25f, 6.63f, 9.38f, 12.6f};
static const float MS_MEMB[10] = {1, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.501f, 3.6f, 4.06f};
static const float MS_GAM[7] = {1, 2.61f, 2.94f, 4.86f, 5.47f, 7.83f, 10.9f};
static const float MS_BOWL[6] = {1, 2.71f, 5.03f, 7.98f, 11.6f, 15.8f};
static const float MS_MAR[5] = {1, 3.99f, 9.38f, 15.8f, 23.1f};
static const float MS_TABLA[7] = {1, 2.01f, 2.99f, 4.02f, 5.03f, 5.96f, 7.1f};

static void i_modal(const Ev *e, const Track *T, float *L, float *R, int n) {
  const ModalP *p = (const ModalP *)T->p; uint32_t rs = e->seed;
  float rat[128], amp[128]; int nm = 0, set = (int)p->set;
  const float *tab = 0; const float *at = 0; int tn = 0;
  switch (set) {
  case 0: tab = MS_BELL; at = MA_BELL; tn = 12; break;
  case 1: tab = MS_BAR; tn = 6; break;
  case 2: tab = MS_GLASS; tn = 6; break;
  case 4: tab = MS_MEMB; tn = 10; break;
  case 5: tab = MS_GAM; tn = 7; break;
  case 6: tab = MS_BOWL; tn = 6; break;
  case 7: tab = MS_MAR; tn = 5; break;
  case 8: tab = MS_TABLA; tn = 7; break;
  }
  if (tab) for (int k = 0; k < tn; k++) { rat[nm] = tab[k]; amp[nm] = at ? at[k] : 1; nm++; }
  else {
    int want = p->nm > 0 ? (int)p->nm : 48; float x0 = 0.31f + 0.05f * rnd(&rs), y0 = 0.43f + 0.05f * rnd(&rs);
    for (int m = 1; m <= 9; m++) for (int q = 1; q <= 9; q++) {
      float r = (m * m + 1.8769f * q * q) / 2.8769f;
      if (r > 60 || nm >= want) continue;
      rat[nm] = r; amp[nm] = sinf(PI * m * x0) * sinf(PI * q * y0); nm++;
    }
  }
  float f0 = mtof(e->pp[0]), W = (p->hard > 0 ? p->hard : 0.001f) * (1.4f - 0.5f * e->vel);
  int wn = (int)(W * SR) + 1; if (wn < 1) wn = 1;
  int twin = p->beat > 0, NM = 0;
  float pr[256], pi[256], rad0[256], wbase[256], yr[256], yi[256], gL[256], gR[256], nb[256], dmp[256];
  double ssum = 0;
  for (int k = 0; k < nm; k++) {
    float r = powf(rat[k], 1 + p->inh) * (1 + p->jit * rnd(&rs));
    for (int t2 = 0; t2 <= twin; t2++) {
      float f = f0 * r + (t2 ? p->beat * (0.7f + 0.6f * rnd01(&rs)) : 0);
      if (f > 0.45f * SR || f < 15) continue;
      float td = p->dec * powf(r, -p->slope); if (set == 0 && k == 0) td *= 1.6f;
      float a = amp[k] * powf(r, -p->bright), rad = expf(-1.f / (td * SR));
      float ws = p->wid * rnd(&rs), side = twin ? (t2 ? 0.6f : -0.6f) : 0;
      rad0[NM] = rad; wbase[NM] = TAU * f / SR;
      pr[NM] = rad * cosf(wbase[NM]); pi[NM] = rad * sinf(wbase[NM]);
      yr[NM] = yi[NM] = 0; gL[NM] = a * (1 - ws) * (1 - side); gR[NM] = a * (1 + ws) * (1 + side);
      nb[NM] = sqrtf(1 - rad * rad);
      dmp[NM] = p->damp > 0 && p->damp < td ? expf(-1.f / (p->damp * SR)) / rad : 1;
      ssum += a * a; NM++;
    }
  }
  float nrm = ssum > 0 ? 1.f / sqrtf((float)ssum) : 1, bl = 0, pd = p->pdrop;
  float ptc = p->ptime > 0 ? p->ptime : 0.03f;
  if (pd != 0) for (int k = 0; k < NM; k++) { float rr = sqrtf(pr[k] * pr[k] + pi[k] * pi[k]), w = fminf(atan2f(pi[k], pr[k]) * exp2f(pd / 12.f), PI * 0.9f); pr[k] = rr * cosf(w); pi[k] = rr * sinf(w); }
  for (int i = 0; i < n; i++) {
    float t = i * (1.f / SR);
    float x = i < wn ? sinf(PI * (i + 0.5f) / wn) * (0.5f * PI / wn) : 0.f;
    float xb = 0;
    if (p->bow > 0) { float be = adsr(t, e->len, p->bowa, 0, 1, 0.5f); bl += (rnd(&rs) - bl) * 0.5f; xb = bl * be * p->bow; }
    if (i == (int)(e->len * SR) + 1) for (int k = 0; k < NM; k++) if (dmp[k] != 1) { pr[k] *= dmp[k]; pi[k] *= dmp[k]; rad0[k] *= dmp[k]; }
    if (pd != 0 && i > 0 && t < 6 * ptc && (i & 31) == 0) {
      float s = exp2f(pd / 12.f * (expf(-t / ptc) - expf(-(t - 32.f / SR) / ptc)));
      for (int k = 0; k < NM; k++) { float rr = sqrtf(pr[k] * pr[k] + pi[k] * pi[k]), w = atan2f(pi[k], pr[k]) * s; pr[k] = rr * cosf(w); pi[k] = rr * sinf(w); }
    } else if (e->np > 1 && (i & 31) == 0) {
      float ratio = mtof(pitch_at(e, t, 0.35f, 0)) / f0;
      for (int k = 0; k < NM; k++) { float w = fminf(wbase[k] * ratio, PI * 0.92f); pr[k] = rad0[k] * cosf(w); pi[k] = rad0[k] * sinf(w); }
    }
    float ol = 0, orr = 0;
    for (int k = 0; k < NM; k++) {
      float in = x + nb[k] * xb, a = yr[k], b = yi[k];
      yr[k] = pr[k] * a - pi[k] * b + in; yi[k] = pr[k] * b + pi[k] * a;
      ol += gL[k] * yi[k]; orr += gR[k] * yi[k];
    }
    float g = 0.4f * nrm * e->vel; if (p->trem > 0) g *= 1 - p->trem * (0.5f + 0.5f * sinf(TAU * p->tremr * t));
    L[i] += ol * g; R[i] += orr * g;
  }
}

/* ================================================================ STRING: waveguide pluck / close-mic felt piano */
typedef struct {
  float t60;
  float bright;
  float pick;
  float disp;
  float body;       /* 0 none, 1 guitar, 2 oud, 3 soundboard, 4 sitar, 5 small box */
  float bodyg;
  float buzz;
  float det;        /* cents between L and R strings */
  float hammer;     /* 0 pluck, 1 hammer, >=1.5 intimate close-mic FELT hammer piano! */
  float damp;
  float exc;
} StrP;
static const float BODY[5][6][3] = {
  {{98, 12, 1}, {204, 18, .8f}, {390, 14, .5f}, {580, 10, .35f}, {1100, 8, .25f}, {2300, 6, .15f}},
  {{85, 10, 1}, {172, 14, .9f}, {290, 12, .6f}, {520, 9, .4f}, {900, 7, .3f}, {1800, 5, .15f}},
  {{60, 4, .6f}, {120, 5, .6f}, {250, 6, .5f}, {500, 6, .4f}, {1000, 5, .3f}, {2000, 4, .2f}},
  {{140, 15, 1}, {330, 20, .8f}, {700, 18, .7f}, {1500, 12, .6f}, {3000, 10, .4f}, {5200, 8, .25f}},
  {{250, 20, 1}, {520, 15, .6f}, {1300, 10, .4f}, {2600, 8, .3f}, {4500, 6, .2f}, {7000, 5, .1f}}};
static float pd_lp(float c, float w) { return atan2f(c * sinf(w), 1 - c * cosf(w)) / w; }
static float pd_ap(float a, float w) {
  float ph = atan2f(-sinf(w), a + cosf(w)) - atan2f(-a * sinf(w), 1 + a * sinf(w));
  if (ph > 0) ph -= TAU;
  return -ph / w;
}
static void i_string(const Ev *e, const Track *T, float *L, float *R, int n) {
  const StrP *p = (const StrP *)T->p; uint32_t rs = e->seed;
  enum { SZ = 16384, MK = SZ - 1, ND = 3 };
  float *buf = (float *)calloc(2 * SZ, sizeof(float));
  int felt = p->hammer >= 1.5f;
  float v01 = clampf(e->vel, 0.05f, 1.15f);
  float br = (p->bright > 0 ? p->bright : 0.5f) * (felt ? (0.64f + 0.42f * v01) : 1.f);
  float t60 = p->t60 > 0 ? p->t60 : 3.f;
  float pick = e->a > 0 ? e->a : (p->pick > 0 ? p->pick : 0.2f) * (1 + (felt ? 0.06f : 0.15f) * rnd(&rs));
  float bg = p->body > 0 ? (p->bodyg > 0 ? p->bodyg : 0.5f) : 0, ad = -clampf(p->disp, 0, 0.95f);
  int bt = (int)p->body - 1;
  float lps[2] = {0}, aps[2][ND][2] = {{{0}}}, dcx[2] = {0}, dcy[2] = {0};
  Svf bs[2][6]; memset(bs, 0, sizeof bs);
  float bg6[6], bk6[6]; if (bt >= 0) for (int k = 0; k < 6; k++) { bg6[k] = gco(BODY[bt][k][0], FS); bk6[k] = 1.f / BODY[bt][k][1]; }
  float aged_cents = felt ? 2.6f * rnd(&rs) : 0.f;
  float f0 = mtof(e->pp[0] + aged_cents * 0.01f); int P = (int)(FS / f0); if (P > SZ / 2) P = SZ / 2;
  float *ex = (float *)calloc(2 * P + 8, sizeof(float));
  float ef = p->exc > 0 ? p->exc : 2000 + 8000 * e->vel, eG = opG(ef, FS), es = 0;
  if (felt) {
    /* Soft felt muffler hammer: wide velocity-dependent Hann^2 pulse -> velvety warm tone */
    float contact = 0.0044f - 0.0023f * clampf(e->vel, 0, 1);
    int w = (int)(FS * contact) + 4;
    if (w > P - 1) w = P - 1;
    if (w < 4) w = 4;
    for (int i = 0; i < w; i++) { float s = 0.5f - 0.5f * cosf(TAU * i / w); ex[i] = s * s; }
  } else if (p->hammer > 0) {
    int w = (int)(FS * (0.0015f - 0.001f * e->vel)) + 2;
    for (int i = 0; i < w && i < P; i++) ex[i] = 0.5f - 0.5f * cosf(TAU * i / w);
  } else {
    for (int i = 0; i < P; i++) ex[i] = op_lp(&es, rnd(&rs), eG);
  }
  int pp = (int)(pick * P) + 1;
  for (int i = 2 * P + 7; i >= pp; i--) ex[i] -= ex[i - pp];
  int EXN = P + pp;
  float m = 0; for (int i = 0; i < EXN; i++) m = fmaxf(m, fabsf(ex[i]));
  if (m > 0) for (int i = 0; i < EXN; i++) ex[i] *= e->vel / m * (felt ? 0.42f : p->hammer > 0 ? 0.35f : 1.f);
  /* Subtle close-mic felt mechanical thump filter */
  Svf thf = {0}; float gth = gco(360.f + 220.f * v01, FS);
  float felt_amt = felt ? clampf((p->hammer - 1.5f) * 0.10f, 0.f, 0.08f) : 0.f;
  Dec d; dec_init(&d, L, R, n);
  int w = 0, gate = (int)(e->len * FS);
  float Dr[2] = {0}, gg[2] = {0}, c = 0, rel = p->damp > 0 ? p->damp : 0, dc = 1 - 20.f * TAU / FS;
  for (int i = 0; i < n * OS; i++) {
    if ((i & 15) == 0) {
      float tt = i * (1.f / FS), pit = pitch_at(e, tt, 0.012f, 0) + aged_cents * 0.01f;
      for (int s = 0; s < 2; s++) {
        float f = mtof(pit + (s ? 0.5f : -0.5f) * p->det * 0.01f), wv = TAU * f / FS;
        float fl = fminf(f * exp2f(1.f + br * 6.8f), 0.45f * FS);
        c = expf(-TAU * fl / FS);
        float D = FS / f - pd_lp(c, wv) - ND * pd_ap(ad, wv);
        Dr[s] = fmaxf(D, 2.f);
        float hm = (1 - c) / sqrtf(1 - 2 * c * cosf(wv) + c * c);
        float tdec = t60;
        if (p->hammer > 0) tdec *= clampf(powf(261.63f / f, 0.42f), 0.35f, 1.55f);
        if (i > gate && rel > 0) tdec = fminf(tdec, rel);
        gg[s] = powf(10.f, -3.f / (f * tdec)) / hm;
      }
    }
    float xin = i < EXN ? ex[i] : 0, out[2];
    float thump = 0;
    if (felt_amt > 0 && i < (int)(0.06f * FS)) {
      float t = i * (1.f / FS);
      thump = svf(&thf, rnd(&rs), gth, 0.9f, 1) * expf(-t / 0.014f) * (1.f - expf(-t / 0.0015f)) * felt_amt * (0.4f + 0.6f * v01);
    }
    for (int s = 0; s < 2; s++) {
      float *b = buf + s * SZ;
      float x = lag4(b, MK, w - 1, Dr[s] - 1);
      lps[s] = (1 - c) * x + c * lps[s]; x = lps[s] * gg[s];
      for (int k = 0; k < ND; k++) { float y = ad * x + aps[s][k][0] - ad * aps[s][k][1]; aps[s][k][0] = x; aps[s][k][1] = y; x = y; }
      if (p->buzz > 0) { float th = 0.25f * (1 - p->buzz) * e->vel; if (x < -th) x = -th + (x + th) * 0.15f; }
      float y = x - dcx[s] + dc * dcy[s]; dcx[s] = x; dcy[s] = y; x = y;
      b[w & MK] = x + xin * (s ? 0.96f : 1.f);
      float o = x;
      if (bt >= 0) { float bsum = 0; for (int k = 0; k < 6; k++) bsum += BODY[bt][k][2] * svf(&bs[s][k], x, bg6[k], bk6[k], 1); o = x * (1 - bg) + bsum * bg * 0.85f; }
      out[s] = o + thump;
    }
    w++;
    dec_push(&d, out[0] * 2.5f, out[1] * 2.5f);
  }
  free(buf); free(ex);
}

/* ================================================================ CHOIR: formant voices */
typedef struct {
  float voices;
  float v0, v1, vt;      /* 0 a, 1 e, 2 i, 3 o, 4 u */
  float breath;
  float vib;
  float a, r;
  float low;             /* 1 tenor/bass, 0 alto/soprano */
  float spread;
  float bright;
  float det;
} ChoirP;
static const short FMT[2][5][5][3] = {
  {{{800, 0, 80}, {1150, -4, 90}, {2800, -20, 120}, {3500, -36, 130}, {4950, -60, 140}},
   {{400, 0, 60}, {1600, -24, 80}, {2700, -30, 120}, {3300, -35, 150}, {4950, -60, 200}},
   {{350, 0, 50}, {1700, -20, 100}, {2700, -30, 120}, {3700, -36, 150}, {4950, -60, 200}},
   {{450, 0, 70}, {800, -9, 80}, {2830, -16, 100}, {3500, -28, 130}, {4950, -55, 135}},
   {{325, 0, 50}, {700, -12, 60}, {2530, -30, 170}, {3500, -40, 180}, {4950, -64, 200}}},
  {{{650, 0, 80}, {1080, -6, 90}, {2650, -7, 120}, {2900, -8, 130}, {3250, -22, 140}},
   {{400, 0, 70}, {1700, -14, 80}, {2600, -12, 100}, {3200, -14, 120}, {3580, -20, 120}},
   {{290, 0, 40}, {1870, -15, 90}, {2800, -18, 100}, {3250, -20, 120}, {3540, -30, 120}},
   {{400, 0, 40}, {800, -10, 80}, {2600, -12, 100}, {2800, -12, 120}, {3000, -26, 120}},
   {{350, 0, 40}, {600, -20, 60}, {2700, -17, 100}, {2900, -14, 120}, {3300, -26, 120}}}};
static void i_choir(const Ev *e, const Track *T, float *L, float *R, int n) {
  const ChoirP *p = (const ChoirP *)T->p; uint32_t rs = e->seed;
  int V = p->voices > 0 ? (int)p->voices : 6; if (V > 16) V = 16;
  float ph[16], dv[16], vr[16], vp[16], gl[16], gr[16], lr[16], lp[16], glp[16] = {0};
  float vib = p->vib > 0 ? p->vib : 0.25f, det = p->det > 0 ? p->det : 10, br = p->bright > 0 ? p->bright : 1000;
  float att = p->a > 0 ? p->a : 0.4f, rel = p->r > 0 ? p->r : 0.5f, bth = p->breath > 0 ? p->breath : 0.08f;
  int set = p->low > 0.5f;
  for (int v = 0; v < V; v++) {
    ph[v] = rnd01(&rs); dv[v] = det * rnd(&rs) * 0.01f; vr[v] = 4.6f + 1.3f * rnd01(&rs); vp[v] = rnd01(&rs);
    float pn = V > 1 ? (2.f * v / (V - 1) - 1) * p->spread : 0; gl[v] = sqrtf(1 - pn); gr[v] = sqrtf(1 + pn);
    lr[v] = 0.2f + 0.5f * rnd01(&rs); lp[v] = rnd01(&rs);
  }
  float G = opG(br, FS); Svf fl[5], fr[5]; memset(fl, 0, sizeof fl); memset(fr, 0, sizeof fr);
  float fg[5] = {0}, fk[5] = {0}, fa[5] = {0};
  Dec d; dec_init(&d, L, R, n);
  for (int i0 = 0; i0 < n * OS; i0 += 32) {
    float tt = i0 * (1.f / FS), tg = e->t + tt;
    float vw = p->v0 + (p->v1 - p->v0) * clampf(p->vt > 0 ? tt / p->vt : 1, 0, 1) + cv(&T->c[MOD], tg, 0);
    vw = clampf(vw, 0, 4); int a = (int)vw; if (a > 3) a = 3; float u = vw - a;
    for (int k = 0; k < 5; k++) {
      float f = FMT[set][a][k][0] * (1 - u) + FMT[set][a + 1][k][0] * u;
      float db = FMT[set][a][k][1] * (1 - u) + FMT[set][a + 1][k][1] * u;
      float bw = FMT[set][a][k][2] * (1 - u) + FMT[set][a + 1][k][2] * u;
      fg[k] = gco(f, FS); fk[k] = bw / f; fa[k] = dbl(db);
    }
    float env = adsr(tt, e->len, att, 0, 1, rel) * vel_at(e, tt);
    float pit = pitch_at(e, tt, 0.12f, 0);
    float dts[16], amps[16];
    for (int v = 0; v < V; v++) {
      float vb = vib * sinf(TAU * (vr[v] * tt + vp[v])) * clampf((tt - 0.3f) * 1.5f, 0.15f, 1);
      dts[v] = mtof(pit + dv[v] + vb) / FS;
      amps[v] = env * (1 + 0.15f * sinf(TAU * (lr[v] * tt + lp[v])));
    }
    for (int j = 0; j < 32; j++) {
      float sl = 0, sr = 0;
      for (int v = 0; v < V; v++) {
        ph[v] += dts[v]; ph[v] -= (int)ph[v];
        float g = op_lp(&glp[v], osc_saw(ph[v], dts[v]), G) * amps[v];
        sl += g * gl[v]; sr += g * gr[v];
      }
      float nb = rnd(&rs) * bth * env * 3;
      sl += nb; sr += nb;
      float ol = 0, orr = 0;
      for (int k = 0; k < 5; k++) { ol += fa[k] * svf(&fl[k], sl, fg[k], fk[k], 1); orr += fa[k] * svf(&fr[k], sr, fg[k], fk[k], 1); }
      float s = 2.5f / sqrtf((float)V);
      dec_push(&d, ol * s, orr * s);
    }
  }
}

/* ================================================================ FM: 2-op FM with LFO, folder, formant */
typedef struct {
  float ratio, idx, idec, isus;
  float fb;
  float r2, i2, i2dec;
  float lfoi, lfor;
  float fold, foldl;
  float f1a, f1b, f2a, f2b, fq, fmix;
  float cut, res, drive;
  float a, d, s, r;
  float det;
  float sub;
  float glide, sat, lfoc;
} FmP;
static void i_fm(const Ev *e, const Track *T, float *L, float *R, int n) {
  const FmP *p = (const FmP *)T->p; uint32_t rs = e->seed;
  int st = p->det > 0 ? 2 : 1; float pc[2] = {0, 0.3f}, pm[2] = {0, 0}, pm2[2] = {0}, mp[2] = {0}, psub = 0;
  Svf f1[2] = {{0}}, f2[2] = {{0}}; Ladder ld[2] = {{{0}}};
  float ratio = p->ratio > 0 ? p->ratio : 1, e0 = 0, fq = 1.f / (p->fq > 0 ? p->fq : 4);
  Dec d; dec_init(&d, L, R, n); (void)rs;
  for (int i0 = 0; i0 < n * OS; i0 += 16) {
    float tt = i0 * (1.f / FS), tg = e->t + tt, pit = pitch_at(e, tt, p->glide, 0), f = mtof(pit);
    float l = 0.5f - 0.5f * cosf(TAU * p->lfor * tt / (float)SPB);
    float I = p->idx * (p->isus + (1 - p->isus) * expf(-tt / (p->idec + 1e-4f))) + p->lfoi * l + cv(&T->c[MOD], tg, 0);
    float I2 = p->i2 * expf(-tt / (p->i2dec + 1e-4f));
    float fg = p->fold > 0 ? p->fold + p->foldl * l : 0;
    float g1 = gco(p->f1a + (p->f1b - p->f1a) * l, FS), g2 = gco(p->f2a + (p->f2b - p->f2a) * l, FS);
    float co = p->cut * exp2f(p->lfoc * l + cv(&T->c[CUT], tg, 0)), gl = gco(co, FS), G = gl / (1 + gl), kk = clampf(p->res, 0, 1) * 3.9f;
    float e1 = adsr(tt + 16.f / FS, e->len, p->a, p->d, p->s, p->r) * vel_at(e, tt), de = (e1 - e0) / 16;
    float dtc[2], dtm[2], dt2[2];
    for (int s = 0; s < st; s++) { float ff = f * exp2f((s ? 1 : -1) * p->det * 0.0005f * (st > 1)); dtc[s] = ff / FS; dtm[s] = ff * ratio / FS; dt2[s] = ff * p->r2 / FS; }
    for (int j = 0; j < 16; j++) {
      float o[2];
      for (int s = 0; s < st; s++) {
        pm[s] += dtm[s]; pm[s] -= (int)pm[s]; pm2[s] += dt2[s]; pm2[s] -= (int)pm2[s]; pc[s] += dtc[s]; pc[s] -= (int)pc[s];
        float m = sinf(TAU * pm[s] + p->fb * mp[s]); mp[s] = m;
        float x = sinf(TAU * pc[s] + I * m + (p->i2 > 0 ? I2 * sinf(TAU * pm2[s]) : 0));
        if (fg > 0) x = sinf(x * fg * PI * 0.5f);
        if (p->f1a > 0) { float y = svf(&f1[s], x, g1, fq, 1) + 0.6f * svf(&f2[s], x, g2, fq, 1); x = x * (1 - p->fmix) + y * p->fmix * 1.6f; }
        if (p->cut > 0) x = ladder(&ld[s], x * (p->drive > 0 ? p->drive : 1), G, kk);
        o[s] = x;
      }
      if (st == 1) o[1] = o[0];
      e0 += de;
      float sb = 0; if (p->sub > 0) { psub += dtc[0]; psub -= (int)psub; sb = p->sub * sinf(TAU * psub); }
      float l0 = o[0] * e0, r0 = o[1] * e0;
      if (p->sat > 0) { l0 = ftanh(l0 * p->sat) / p->sat; r0 = ftanh(r0 * p->sat) / p->sat; }
      dec_push(&d, l0 + sb * e0, r0 + sb * e0);
    }
  }
}

/* ================================================================ FX */
typedef struct {
  float type;      /* 0 riser, 1 downlifter, 2 impact, 3 reverse swell, 4 zap/bubble, 5 sweep */
  float f0, f1;
  float q;
  float curve;
  float tone;
  float noise;
  float wid;
  float dec;
  float fm;
} FxP;
static void i_fx(const Ev *e, const Track *T, float *L, float *R, int n) {
  const FxP *p = (const FxP *)T->p; uint32_t rs = e->seed; int ty = (int)p->type;
  float len = e->len > 0.01f ? e->len : 0.01f, cu = p->curve > 0 ? p->curve : 2, nz = p->noise > 0 ? p->noise : 1, q = 1.f / (p->q > 0 ? p->q : 2);
  float dec = p->dec > 0 ? p->dec : 0.8f, w = p->wid, ph[7] = {0}, pb = 0, pm = 0;
  for (int k = 0; k < 7; k++) ph[k] = rnd01(&rs);
  Svf a = {0}, b = {0}; Dec d; dec_init(&d, L, R, n);
  float f0 = p->f0 > 0 ? p->f0 : 200, f1 = p->f1 > 0 ? p->f1 : 8000, g = 0, lv = 0, pit = e->pp[0] > 0 ? e->pp[0] : 60, zs = exp2f((pit - 60) / 12.f);
  for (int i = 0; i < n * OS; i++) {
    float t = i * (1.f / FS), u = clampf(t / len, 0, 1), sl = 0, sr = 0;
    if ((i & 15) == 0) {
      float fc;
      switch (ty) {
      case 0: case 3: fc = f0 * powf(f1 / f0, u); lv = ty == 0 ? powf(u, cu) * (t < len ? 1 : expf(-(t - len) / 0.05f)) : (t < len ? powf(u, cu * 2) : expf(-(t - len) / 0.012f)); break;
      case 1: fc = f0 * powf(f1 / f0, u); lv = powf(1 - u, cu) * (1 - expf(-t / 0.005f)); break;
      case 2: fc = f1 * powf(f0 / f1, 1 - expf(-t / (dec * 0.3f))); lv = expf(-t / dec); break;
      case 5: fc = f0 * powf(f1 / f0, sinf(PI * u)); lv = sinf(PI * u); break;
      default: fc = f0 * powf(f1 / f0, 1 - expf(-t / (dec * 0.25f))); lv = expf(-t / dec) * (1 - expf(-t / 0.001f));
      }
      g = gco(fc, FS);
    }
    if (ty == 4) {
      float fc = (f1 + (f0 - f1) * expf(-t / (dec * 0.25f))) * zs;
      pm += fc * 1.5f / FS; pm -= (int)pm; pb += fc / FS; pb -= (int)pb;
      float x = sinf(TAU * pb + p->fm * sinf(TAU * pm)) * lv;
      sl = x; sr = x;
    } else {
      float n0 = rnd(&rs) * nz, n1 = rnd(&rs) * nz, xl = n0 + w * n1, xr = n0 - w * n1;
      int mode = ty == 3 ? 0 : 1;
      sl = svf(&a, xl, g, q, mode) * lv; sr = svf(&b, xr, g, q, mode) * lv;
      if (ty == 0 && p->tone > 0) {
        float fp = mtof(pit + 12 * u) / FS, s = 0;
        for (int k = 0; k < 7; k++) { float dt = fp * (1 + (k - 3) * 0.004f); ph[k] += dt; ph[k] -= (int)ph[k]; s += osc_saw(ph[k], dt); }
        s *= p->tone * lv * 0.22f; sl += s; sr += s;
      }
      if (ty == 2 && p->tone > 0) {
        float fb = mtof(pit) * (1 + 2.f * expf(-t / 0.04f)); pb += fb / FS; pb -= (int)pb;
        float boom = sinf(TAU * pb) * expf(-t / (dec * 0.7f)) * p->tone;
        sl += boom; sr += boom;
      }
    }
    dec_push(&d, sl * e->vel, sr * e->vel);
  }
}

/* ================================================================ GRAIN: organic vinyl/water crackle & granular clouds */
typedef struct {
  float d0, d1, dcurve;
  float f0, f1;
  float dec0, dec1;
  float rumble;
  float wid;
  float fall;
  float noisy;
  float spread;
} GrainP;
static void i_grain(const Ev *e, const Track *T, float *L, float *R, int n) {
  const GrainP *p = (const GrainP *)T->p; uint32_t rs = e->seed;
  float len = e->len > 0.05f ? e->len : 0.05f, t = 0, cu = p->dcurve > 0 ? p->dcurve : 1, sp = p->spread > 0 ? p->spread : 12;
  float d0 = p->d0 > 0 ? p->d0 : 10, d1 = p->d1 > 0 ? p->d1 : d0;
  while (t < len) {
    float u = t / len, dens = d0 * powf(d1 / d0, powf(u, cu)) * cv(&T->c[MOD], e->t + t, 1.f);
    if (dens < 0.01f) dens = 0.01f;
    t += -logf(rnd01(&rs) * 0.999f + 0.001f) / dens;
    if (t >= len) break;
    float fsh = exp2f(-p->fall * u), f = p->f0 * powf(p->f1 / p->f0, rnd01(&rs)) * fsh, dc = p->dec0 + (p->dec1 - p->dec0) * rnd01(&rs);
    float amp = 0.3f * dbl(-sp * rnd01(&rs)) * e->vel, pan = p->wid * rnd(&rs), gl = sqrtf(1 - pan), gr = sqrtf(1 + pan);
    int s0 = (int)(t * SR), ln = (int)(dc * 7 * SR) + 8;
    if (p->noisy > 0.5f) {
      Svf s = {0}; float g = gco(f, SR), k = 0.7f;
      for (int i = 0; i < ln && s0 + i < n; i++) { float tt = i * (1.f / SR), x = svf(&s, rnd(&rs), g, k, 1) * expf(-tt / dc) * (1 - expf(-tt / 0.0003f)) * amp; L[s0 + i] += x * gl; R[s0 + i] += x * gr; }
    } else {
      float r2 = 2.3f + 0.6f * rnd01(&rs), r3 = 4.1f + 1.4f * rnd01(&rs), fr[3] = {f, f * r2, f * r3}, am[3] = {1, 0.5f, 0.28f}, cr[3], ci[3], zr[3], zi[3];
      for (int k = 0; k < 3; k++) { float dd = dc / (1 + k * 0.8f), rad = expf(-1.f / (dd * SR)), w = TAU * fminf(fr[k], 0.45f * SR) / SR; cr[k] = rad * cosf(w); ci[k] = rad * sinf(w); zr[k] = 0; zi[k] = am[k]; }
      for (int i = 0; i < ln && s0 + i < n; i++) {
        float x = 0; for (int k = 0; k < 3; k++) { float a = zr[k], b = zi[k]; zr[k] = cr[k] * a - ci[k] * b; zi[k] = cr[k] * b + ci[k] * a; x += zi[k]; }
        x *= amp * fminf(1.f, i / 12.f); L[s0 + i] += x * gl; R[s0 + i] += x * gr;
      }
    }
  }
  if (p->rumble > 0) {
    float bl = 0, br2 = 0, s1 = 0, s2 = 0, G = opG(110, SR);
    for (int i = 0; i < n; i++) {
      float tt = i * (1.f / SR), u = clampf(tt / len, 0, 1), dens = d0 * powf(d1 / d0, powf(u, cu));
      float lv = p->rumble * sqrtf(dens / fmaxf(d0, d1)) * (tt < len ? 1 : expf(-(tt - len) / 0.4f)) * e->vel;
      bl = bl * 0.995f + rnd(&rs) * 0.1f; br2 = br2 * 0.995f + rnd(&rs) * 0.1f;
      L[i] += op_lp(&s1, bl, G) * lv; R[i] += op_lp(&s2, br2, G) * lv;
    }
  }
}

/* ================================================================ FLUTE: Raja Ram breathy bamboo Bansuri / Shakuhachi */
typedef struct {
  float breath;    /* sustained air turbulence (0.10..0.35) */
  float chiff;     /* embouchure attack breath puff (0.25..0.85) */
  float overblow;  /* nonlinear air-jet harmonic bloom (0.25..0.95) */
  float vib;       /* vibrato semitones (0.14..0.28) */
  float vibr;      /* vibrato rate Hz (4.6..5.8) */
  float vibd;      /* vibrato onset delay s (0.16..0.32) */
  float glide;     /* Indian meend portamento tc s (0.045..0.11) */
  float a, r;      /* breath attack s, release tc s */
  float warm;      /* tube warmth LP Hz (2800..5600) */
  float wid;       /* stereo air/bore spread (0..0.45) */
} FluteP;

static void i_flute(const Ev *e, const Track *T, float *L, float *R, int n) {
  const FluteP *p = (const FluteP *)T->p; uint32_t rs = e->seed;
  float att = p->a > 0 ? p->a : 0.065f, rel = p->r > 0 ? p->r : 0.24f;
  float vib = p->vib > 0 ? p->vib : 0.20f, vibr = p->vibr > 0 ? p->vibr : 5.1f;
  float vibd = p->vibd > 0 ? p->vibd : 0.20f, glt = p->glide > 0 ? p->glide : 0.065f;
  float brth = p->breath > 0 ? p->breath : 0.18f, chf = p->chiff > 0 ? p->chiff : 0.50f;
  float ovb = p->overblow > 0 ? p->overblow : 0.55f, warm = p->warm > 0 ? p->warm : 4200.f;
  float wid = clampf(p->wid, 0.f, 0.55f);
  float ph = 0, vph = rnd01(&rs), dph = rnd01(&rs), lpL = 0, lpR = 0, pinkL = 0, pinkR = 0;
  Svf colL = {0}, colR = {0}, edgL = {0}, edgR = {0}, b1L = {0}, b1R = {0}, b2L = {0}, b2R = {0};
  float gb1 = gco(840.f, FS), gb2 = gco(2150.f, FS);
  Dec d; dec_init(&d, L, R, n);
  for (int i0 = 0; i0 < n * OS; i0 += 16) {
    float tt = i0 * (1.f / FS), tg = e->t + tt;
    int k = 0;
    float pit = pitch_at(e, tt, glt, &k);
    float vel = vel_at(e, tt);
    float mod = cv(&T->c[MOD], tg, 0.f);
    float cmod = exp2f(cv(&T->c[CUT], tg, 0.f));
    /* Natural embouchure pitch scoop on initial attack + gentle organic breath drift */
    float scoop = (k == 0) ? -0.15f * expf(-tt / 0.032f) : 0.f;
    float ve = clampf((tt - vibd) * 2.8f, 0.f, 1.f);
    float vb = (vib + 0.08f * mod) * sinf(TAU * (vibr * tt + vph)) * ve;
    float dr = 0.045f * sinf(TAU * (0.67f * tg + dph));
    float f = mtof(pit + scoop + vb + dr), dt = f / FS;
    float pres = adsr(tt, e->len, att, 0.16f, 0.85f, rel) * vel;
    pres *= (1.f + 0.055f * sinf(TAU * (vibr * tt + vph + 0.18f)) * ve);
    float chiff_env = expf(-tt / 0.042f) * (1.f - expf(-tt / 0.0045f)) * vel;
    float drv = clampf((0.30f + ovb * (0.42f + 0.78f * pres)) * (1.f + 0.35f * mod), 0.15f, 1.65f);
    float gcol = gco(clampf(f, 80.f, 12000.f), FS);
    float gedg = gco(clampf(f * 3.05f * cmod, 1200.f, 8200.f), FS);
    float Glp = opG(clampf(warm * cmod * (0.78f + 0.35f * pres), 600.f, 14000.f), FS);
    for (int j = 0; j < 16; j++) {
      ph += dt; ph -= (int)ph;
      float s1 = sinf(TAU * ph), s2 = sinf(2.f * TAU * ph + 0.22f);
      float s3 = sinf(3.f * TAU * ph - 0.12f), s4 = sinf(4.f * TAU * ph);
      float jet = s1 + 0.33f * drv * s2 + 0.13f * drv * drv * s3 + 0.038f * drv * drv * s4;
      jet = ftanh(jet * (0.85f + 0.30f * drv)) * pres * 0.72f;
      /* Soft pink-weighted breath turbulence */
      float w0 = rnd(&rs), w1 = rnd(&rs);
      pinkL = pinkL * 0.84f + (w0 + wid * w1) * 0.32f;
      pinkR = pinkR * 0.84f + (w0 - wid * w1) * 0.32f;
      float al = svf(&colL, pinkL, gcol, 0.14f, 1) * (brth * 0.95f * pres + chf * 0.45f * chiff_env)
               + svf(&edgL, pinkL, gedg, 0.72f, 1) * (brth * 0.42f * pres + chf * 0.75f * chiff_env);
      float ar = svf(&colR, pinkR, gcol, 0.14f, 1) * (brth * 0.95f * pres + chf * 0.45f * chiff_env)
               + svf(&edgR, pinkR, gedg, 0.72f, 1) * (brth * 0.42f * pres + chf * 0.75f * chiff_env);
      float xl = jet + al, xr = jet + ar;
      /* Warm bamboo bore resonance */
      float bl = 0.24f * svf(&b1L, xl, gb1, 0.45f, 1) + 0.14f * svf(&b2L, xl, gb2, 0.40f, 1);
      float br = 0.24f * svf(&b1R, xr, gb1, 0.45f, 1) + 0.14f * svf(&b2R, xr, gb2, 0.40f, 1);
      xl = op_lp(&lpL, xl * 0.80f + bl, Glp);
      xr = op_lp(&lpR, xr * 0.80f + br, Glp);
      dec_push(&d, xl, xr);
    }
  }
}

/* ================================================================ DIDG: circular-breathing didgeridoo / Shpongle talking formant reed */
typedef struct {
  float buzz;              /* lip-reed drive (1.0..4.0) */
  float f1a, f1b;          /* formant 1 sweep Hz (e.g. 290..780) */
  float f2a, f2b;          /* formant 2 sweep Hz (e.g. 880..2350) */
  float f3;                /* upper vocal-tract formant Hz (e.g. 2650) */
  float q;                 /* formant resonance Q (4..12) */
  float lfor, lfo2r;       /* primary & cheek-flutter LFO rates (cycles per beat) */
  float sub;               /* eucalyptus tube fundamental weight (0.2..1.0) */
  float a, r, glide;
  float wid, sat;
} DidgP;

static void i_didg(const Ev *e, const Track *T, float *L, float *R, int n) {
  const DidgP *p = (const DidgP *)T->p; uint32_t rs = e->seed;
  float ph = 0, phs = 0, lph1 = rnd01(&rs) * 0.15f, lph2 = rnd01(&rs) * 0.25f;
  float att = p->a > 0 ? p->a : 0.18f, rel = p->r > 0 ? p->r : 0.35f;
  float buz = p->buzz > 0 ? p->buzz : 2.2f, kq = 1.f / (p->q > 0 ? p->q : 6.0f);
  float wid = clampf(p->wid, 0.f, 0.85f), f3 = p->f3 > 0 ? p->f3 : 2650.f;
  Svf s1L = {0}, s1R = {0}, s2L = {0}, s2R = {0}, s3L = {0}, s3R = {0};
  Dec d; dec_init(&d, L, R, n);
  for (int i0 = 0; i0 < n * OS; i0 += 16) {
    float tt = i0 * (1.f / FS), tg = e->t + tt;
    float pit = pitch_at(e, tt, p->glide > 0 ? p->glide : 0.06f, 0);
    float f = mtof(pit), dt = f / FS;
    float vel = vel_at(e, tt);
    float env = adsr(tt, e->len, att, 0.f, 1.f, rel) * vel;
    float mod = cv(&T->c[MOD], tg, 0.f);
    float cmod = exp2f(cv(&T->c[CUT], tg, 0.f));
    float l1 = 0.5f - 0.5f * cosf(TAU * (p->lfor * tg / (float)SPB + lph1));
    float l2 = 0.5f - 0.5f * cosf(TAU * (p->lfo2r * tg / (float)SPB + lph2));
    float u1 = clampf(l1 * 0.72f + l2 * 0.28f + 0.35f * mod, 0.f, 1.f);
    float u2 = clampf(l2 * 0.65f + (1.f - l1) * 0.35f + 0.35f * mod, 0.f, 1.f);
    float f1 = (p->f1a + (p->f1b - p->f1a) * u1) * cmod;
    float f2 = (p->f2a + (p->f2b - p->f2a) * u2) * cmod;
    float det = 1.f + 0.065f * wid;
    float g1L = gco(f1 / det, FS), g1R = gco(f1 * det, FS);
    float g2L = gco(f2 * det, FS), g2R = gco(f2 / det, FS);
    float g3L = gco(f3 * cmod / det, FS), g3R = gco(f3 * cmod * det, FS);
    float breath_pul = 0.82f + 0.26f * l2;
    for (int j = 0; j < 16; j++) {
      ph += dt; ph -= (int)ph;
      phs += dt; phs -= (int)phs;
      /* Lip-reed buzzing pulse + slight throat noise */
      float reed = osc_saw(ph, dt) + 0.62f * osc_sq(ph, dt, 0.20f) + 0.06f * rnd(&rs);
      reed = ftanh(reed * buz) / buz;
      float fl = 1.15f * svf(&s1L, reed, g1L, kq, 1) + 0.90f * svf(&s2L, reed, g2L, kq * 0.9f, 1) + 0.38f * svf(&s3L, reed, g3L, kq * 1.1f, 1);
      float fr = 1.15f * svf(&s1R, reed, g1R, kq, 1) + 0.90f * svf(&s2R, reed, g2R, kq * 0.9f, 1) + 0.38f * svf(&s3R, reed, g3R, kq * 1.1f, 1);
      float sb = p->sub * sinf(TAU * phs);
      float ol = (fl * breath_pul + sb) * env * 0.55f;
      float orr = (fr * breath_pul + sb) * env * 0.55f;
      if (p->sat > 0) { ol = ftanh(ol * p->sat) / p->sat; orr = ftanh(orr * p->sat) / p->sat; }
      dec_push(&d, ol, orr);
    }
  }
}

#define VA     i_va
#define BOWED  i_bowed
#define KICK   i_kick
#define SNARE  i_snare
#define HAT    i_hat
#define MODAL  i_modal
#define STRING i_string
#define CHOIR  i_choir
#define FM     i_fm
#define FX     i_fx
#define GRAIN  i_grain
#define FLUTE  i_flute
#define DIDG   i_didg
