/* synth.h - HALOCLINE 64K Ultra-Compact 3-Engine Shpongle Reef Synth.
 *
 * Precomputed bandlimited wavetable + 3 branch-light unified parametric engines:
 *   0 (HL_V_OSC):   Flag-driven 24dB SVF + 3-Band Formant (VA/Sub/PsyBass/Acid, FM/Bansuri, Didg, Choir, Bowed)
 *   1 (HL_V_MODAL): Waveguide Jawari Sitar/Oud + 4-Mode Phase-Accum Resonator Bowl/Glass/Tabla
 *   2 (HL_V_PERC):  Unified Pitch-Swept Tonal + Stereo SVF Noise (Kick/Bubbles/Rim/Hat/Shaker/Riser/Swell/Impact)
 * Spatial & Master: In-Place 8-line Modulated FDN Cathedral + Dotted-8th Tape Dub Delay + Master Bus
 */
#ifndef HALOCLINE_SYNTH_H
#define HALOCLINE_SYNTH_H

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef _OPENMP
#include <omp.h>
#else
static inline double omp_get_wtime(void) { return 0.0; }
#endif
#if (defined(__x86_64__) || defined(_M_X64) || defined(__i386__)) && defined(__SSE_MATH__)
#include <xmmintrin.h>
#include <pmmintrin.h>
static inline void hl_ftz(void) { _mm_setcsr(_mm_getcsr() | 0x8040u); }
#else
static inline void hl_ftz(void) {}
#endif

/* ---------------------------------------------------------------- Public API */
#define AUDIO_SR   48000
#define SONG_BPM   128.0f
#define SONG_BARS  96
#define SONG_SEC   180
#define AUDIO_NFR  (AUDIO_SR * SONG_SEC)
#define SYNC_HZ    100
#define SYNC_CH    12
#define NSYNC      (SONG_SEC * SYNC_HZ)

static float *audio_pcmf;
static short *audio_pcm16;
static float  audio_sync[SYNC_CH][NSYNC];

#define HL_SR    AUDIO_SR
#define HL_ISR   (1.f / 48000.f)
#define HL_NS    AUDIO_NFR
#define HL_PI    3.14159265f
#define HL_TAU   6.28318530f
#define SPB      0.46875f /* exact 60/128 in IEEE float32 */
#define HL_MAXTR 26
#define HL_MAXBP 24
#define HL_MAXCV 28
#define WT_N     2048
#define WT_M     (WT_N - 1)
#define WT_OCT   10

#ifdef HALOCLINE_SHIP
#define HL_FN static __attribute__((noinline))
#else
#define HL_FN static inline
#endif

/* ---------------------------------------------------------------- 1. Core DSP & Wavetable */
#define hl_exp2(x) expf((x) * 0.69314718f)
HL_FN float hl_clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
HL_FN float hl_sin(float p) { return sinf(HL_TAU * p); }
HL_FN float hl_mtof(float m) { return 440.f * hl_exp2((m - 69.f) * (1.f / 12.f)); }
HL_FN float dbl(float d) { return hl_exp2(d * 0.16609640f); }
HL_FN float hl_hz(uint8_t u) { return u ? 20.f * hl_exp2(u * (1.f / 24.f)) : 0.f; }
HL_FN float hl_tm(uint8_t u) { return u ? 0.001f * hl_exp2(u * 0.05f) : 0.f; }
HL_FN float hl_rnd(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; *s = x; return (int32_t)x * (1.f / 2147483648.f); }
HL_FN float hl_rnd01(uint32_t *s) { return hl_rnd(s) * 0.5f + 0.5f; }
HL_FN float hl_ftanh(float x) { x = hl_clampf(x, -3.f, 3.f); float x2 = x * x; return x * (27.f + x2) / (27.f + 9.f * x2); }
HL_FN float hl_gco(float f) { float a = HL_PI * hl_clampf(f, 5.f, 21000.f) * HL_ISR; return sinf(a) / cosf(a); }

static float HL_WT[WT_OCT][WT_N];
HL_FN int hl_wt_oct(float f) { int o = 0; while (o < WT_OCT - 1 && f > 42.f * (1 << o)) o++; return o; }
HL_FN float hl_dread(const float *b, int t, int mask, float d) {
  int di = (int)d; float fr = d - (float)di;
  return b[(t - di) & mask] * (1.f - fr) + b[(t - di - 1) & mask] * fr;
}
HL_FN float hl_wt(int o, float ph) { return hl_dread(HL_WT[o], 0, WT_M, (2.f - ph) * WT_N); }

typedef struct { float ic1, ic2; } HlSvf;
HL_FN float hl_svf(HlSvf *s, float v0, float g, float k, int m) {
  if (k < 0.04f) k = 0.04f;
  float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
  float v3 = v0 - s->ic2, v1 = a1 * s->ic1 + a2 * v3, v2 = s->ic2 + a2 * s->ic1 + a3 * v3;
  s->ic1 = 2.f * v1 - s->ic1; s->ic2 = 2.f * v2 - s->ic2;
  return m == 0 ? v2 : m == 1 ? k * v1 : v0 - k * v1 - v2;
}
HL_FN float hl_adsr(float t, float len, float a, float d, float s, float r) {
  a += 0.001f; r += 0.001f;
  float u = t < len ? t : len, v = u < a ? u / a : d > 0.f ? s + (1.f - s) * expf(-(u - a) / d) : 1.f;
  return t < len ? v : v * expf(-(t - len) / r);
}

/* ---------------------------------------------------------------- 2. Engine Data & Events */
enum { HL_V_OSC = 0, HL_V_MODAL = 1, HL_V_PERC = 2 };
enum { HL_CUT = 0, HL_VOL = 1, HL_FXS = 2, HL_MOD = 3 };

typedef struct { uint8_t vs, a[10]; } HlP;
typedef struct { HlP p; int8_t sch, gain4, pan; uint8_t tail4, rev, dly, gate_h; } HlTrCfg;
typedef struct { int n; float t[HL_MAXCV], v[HL_MAXCV]; } HlCurve;
typedef struct { float t, len, vel, pt[HL_MAXBP], pp[HL_MAXBP], pv[HL_MAXBP]; uint8_t pa[HL_MAXBP]; int np, tr; uint32_t seed; } HlEv;
typedef struct { HlTrCfg cfg; int last; HlCurve c[4]; } HlTrack;

static HlTrack HL_TR[HL_MAXTR];
static int     NTR = 0, HL_NEV = 0, HL_CEV = 0;
static HlEv   *HL_EV = 0;
static HlCurve HL_MVOL;
#define HL_SHIP_GAIN (-6.086f)

#ifndef HALOCLINE_SHIP
static double      HL_TM[5];
static float       HL_MGAIN, HL_FXDB[3], HL_TRPK[HL_MAXTR], HL_TRRMS[HL_MAXTR];
static const char *HL_TRNAMES[HL_MAXTR];
static int         HL_TAILWARN[HL_MAXTR];
#endif

HL_FN float hl_cv(const HlCurve *c, float t, float def) {
  if (!c->n) return def;
  if (t <= c->t[0]) return c->v[0];
  for (int i = 1; i < c->n; i++)
    if (t < c->t[i]) return c->v[i - 1] + (c->v[i] - c->v[i - 1]) * (t - c->t[i - 1]) / (c->t[i] - c->t[i - 1]);
  return c->v[c->n - 1];
}

HL_FN HlEv *hl_note(int tr, float beat, float dur, float pitch, float vel) {
  if (HL_NEV == HL_CEV) { HL_CEV = HL_CEV ? HL_CEV * 2 : 2048; HL_EV = (HlEv *)realloc(HL_EV, sizeof(HlEv) * (size_t)HL_CEV); }
  HlTrack *T = &HL_TR[tr]; HlEv *e = &HL_EV[HL_NEV++]; memset(e, 0, sizeof *e);
  uint32_t h = ((uint32_t)HL_NEV * 2654435761u + (uint32_t)tr * 131u) | 1u;
  uint8_t gh = T->cfg.gate_h;
  float sw = ((gh & 0x80) && ((int)(beat * 4.f + 0.01f) & 1)) ? 0.025f : 0.f;
  e->t = fmaxf(0.f, (beat + sw) * SPB + (gh & 15) * 0.0005f * hl_rnd(&h));
  e->len = dur * SPB * (1.f - ((gh >> 4) & 7) * 0.02f);
  e->vel = vel; e->pp[0] = pitch; e->pv[0] = vel; e->np = 1; e->tr = tr; e->seed = h; T->last = HL_NEV - 1;
  return e;
}

HL_FN void hl_slide_to(int tr, float beat, float dur, float pitch, float vel, int acc) {
  HlTrack *T = &HL_TR[tr];
  if (T->last < 0 || HL_EV[T->last].np >= HL_MAXBP) { hl_note(tr, beat, dur, pitch, vel)->pa[0] = (uint8_t)acc; return; }
  HlEv *e = &HL_EV[T->last]; float t0 = beat * SPB - e->t;
  e->pt[e->np] = t0; e->pp[e->np] = pitch; e->pv[e->np] = vel; e->pa[e->np] = (uint8_t)acc; e->np++;
  e->len = t0 + dur * SPB * (1.f - ((T->cfg.gate_h >> 4) & 7) * 0.02f);
}

/* ---------------------------------------------------------------- 3. Unified 3 Synthesis Engines */

/* ENGINE 0: Flag-Driven 24dB SVF + 3-Band Formant Engine
 * vs&15: b0=stereo2, b1=FM(incl. Bansuri), b2=formant3, b3=vibrato */
static const uint8_t HL_FRM[8][3] = {
  {128,141,171},{104,152,170},{99,154,170},{108,128,172}, /* 0..3 Choir vowels */
  {42,70,98},{64,90,130},{90,130,165},{126,164,178}       /* 4=CB, 5=CEL, 6..7=Didg */
};

HL_FN void hl_v_osc(const HlEv *e, float *L, int n) {
  const HlTrack *T = &HL_TR[e->tr]; const HlP *p = &T->cfg.p; uint32_t rs = e->seed; int fl = p->vs & 15, st = fl & 1, is_fm = fl & 2, is_frm = fl & 4, wm = p->a[9];
  int dsub = (wm >= 100 && wm < 200), r0 = p->a[8];
  float att = hl_tm(p->a[0]), dec = hl_tm(p->a[1]), sus = p->a[2] * 0.01f, rel = hl_tm(p->a[3]), glt = hl_tm(p->a[4]);
  float cut0 = hl_hz(p->a[5]), k1 = p->a[6] * 0.01f, pw = wm < 100 ? wm * 0.01f : 0.f;
  float sub_g = dsub ? (wm - 100) * 0.01f : is_frm ? p->a[7] * 0.01f : 0.f, br_g = wm >= 200 ? (wm - 200) * 0.01f : 0.f;
  float ph[2] = {0, 0}, pm[2] = {0, 0}, e0 = 0.f;
  if (st) for (int v = 0; v < 2; v++) ph[v] = hl_rnd01(&rs);
  HlSvf fm[2][3]; memset(fm, 0, sizeof fm);

  for (int i0 = 0; i0 < n; i0 += 16) {
    float tt = i0 * HL_ISR, tg = e->t + tt; int k = 0, len16 = i0 + 16 <= n ? 16 : n - i0;
    while (k + 1 < e->np && e->pt[k + 1] <= tt) k++;
    float pit = (k == 0 || glt <= 0.f) ? e->pp[k] : e->pp[k] + (e->pp[k - 1] - e->pp[k]) * expf(-(tt - e->pt[k]) / glt);
    float mod = hl_cv(&T->c[HL_MOD], tg, 0.f), cmod = hl_exp2(hl_cv(&T->c[HL_CUT], tg, 0.f));
    float acc = e->pa[k] ? 1.f : 0.f, e1 = hl_adsr(tt + 16.f * HL_ISR, e->len, att, dec, sus, rel) * e->pv[k] * (1.f + 0.3f * acc);
    float de = (e1 - e0) * 0.0625f;
    if (fl & 8) pit += (0.15f + 0.1f * mod) * hl_sin(5.f * tt) * hl_clampf(tt * 2.5f - 0.5f, 0.f, 1.f);
    float f = hl_mtof(pit), dt = f * HL_ISR, lfo = 0.5f - 0.5f * hl_sin((is_fm ? 2.f * tt : 0.75f * tg) / SPB);
    int oct = hl_wt_oct(f);
    float fm_i = is_fm ? (r0 * 0.05f + (st ? 2.5f * lfo + mod : 0.f)) * 0.2f : 0.f, fd = hl_tm(p->a[7]);
    float fe = (!is_frm && !is_fm && r0) ? hl_adsr(tt, e->len, 0.001f, fd, 0.05f, fd) : 0.f;
    float g0 = hl_gco(cut0 * cmod * hl_exp2(is_fm && st ? 2.f * lfo : r0 * 0.04f * fe + 1.4f * acc)), fg[3] = {0, 0, 0};
    float fk = r0 == 0 ? 0.1f : r0 == 6 ? 0.18f : 0.25f;
    if (is_frm) {
      float u = r0 == 0 ? hl_clampf(tt + mod, 0.f, 2.99f) : r0 == 6 ? hl_clampf(lfo + 0.35f * mod, 0.f, 0.99f) : 0.f;
      int rr = r0 + (int)u; float fu = u - (int)u;
      for (int m = 0; m < 3; m++) fg[m] = hl_gco((hl_hz(HL_FRM[rr][m]) * (1.f - fu) + hl_hz(HL_FRM[rr + 1][m]) * fu) * (r0 == 6 ? cmod : 1.f));
    }

    for (int j = 0; j < len16; j++) {
      e0 += de; float x[2] = {0, 0};
      for (int v = 0; v <= st; v++) {
        float dv = st ? (v ? 1.f : -1.f) : 0.f; ph[v] += dt * (1.f + dv * 0.003f); ph[v] -= (int)ph[v];
        float s;
        if (is_fm) { pm[v] += dt * (p->a[7] * 0.05f); pm[v] -= (int)pm[v]; s = hl_sin((st ? 0.6f + 0.35f * lfo : 0.22f) * hl_sin(ph[v] + fm_i * hl_sin(pm[v]))); }
        else s = (dsub ? 0.25f : 1.f) * hl_wt(oct, ph[v]) - pw * hl_wt(oct, ph[v] - 0.35f);
        x[0] += s * (1.f - dv * 0.6f); x[1] += s * (1.f + dv * 0.6f);
      }
      float sb = sub_g ? hl_sin(ph[0]) * sub_g : 0.f;
      for (int c = 0; c <= st; c++) {
        float y = x[c] + (is_frm ? 0.f : sb) + (br_g ? hl_rnd(&rs) * br_g : 0.f);
        if (!is_frm) y = hl_svf(&fm[c][1], hl_ftanh(hl_svf(&fm[c][0], y * 1.5f, g0, k1, 0) * 1.5f) * 0.7f, g0, 1.414f, 0);
        else {
          float b = 0.f;
          for (int m = 0; m < 3; m++) b += (1.f - 0.3f * m) * hl_svf(&fm[c][m], y, fg[m], fk, 1);
          y = r0 == 0 ? b * 1.4f : r0 == 6 ? hl_ftanh((b + sb) * 1.5f) * 0.4f : (b * 0.75f + sb * 1.4f) * 0.4f;
        }
        x[c] = y * e0;
      }
      L[i0 + j] += x[0]; L[n + i0 + j] += st ? x[1] : x[0];
    }
  }
}

/* ENGINE 1: Waveguide Jawari Sitar/Oud (sub=0) + 4-Mode Phase-Accum Resonator Bowl/Glass/Tabla (sub=1..3) */
static const uint8_t HL_MRAT[3][4] = {{16,43,80,128},{16,37,68,106},{16,32,48,64}};

HL_FN void hl_v_modal(const HlEv *e, float *L, int n) {
  const HlP *p = &HL_TR[e->tr].cfg.p; uint32_t rs = e->seed; int sub = p->vs & 15;
  float f0 = hl_clampf(hl_mtof(e->pp[0]), 40.f, 4000.f);
  if (sub == 0) {
    enum { SZ = 2048, MK = SZ - 1 };
    float buf[SZ]; memset(buf, 0, sizeof buf);
    float bg = p->a[4] * 0.01f, buzz = p->a[5] * 0.01f, bg2 = hl_gco(hl_hz(p->a[3])), lps = 0.f, Dr = HL_SR / f0;
    int P = (int)Dr, gate = (int)(e->len * HL_SR);
    for (int i = 0; i < P; i++) buf[SZ - P + i] = hl_rnd(&rs) * e->vel * 1.1f;
    HlSvf bs = {0, 0};
    float c = hl_clampf(HL_TAU * f0 * hl_exp2(1.f + p->a[1] * 0.06f) * HL_ISR, 0.001f, 0.95f), gg = hl_clampf(expf(-7.f / (f0 * hl_tm(p->a[0]))), 0.f, 0.999f);
    for (int i = 0; i < n; i++) {
      lps += (hl_dread(buf, i, MK, Dr) - lps) * c;
      float x = lps * (i > gate ? gg * 0.996f : gg);
      if (buzz) { float th = 0.25f * (1.f - buzz) * e->vel; if (x < -th) x = -th + (x + th) * 0.15f; }
      buf[i & MK] = x;
      float o = (x * (1.f - bg) + hl_svf(&bs, x, bg2, 0.15f, 1) * bg) * 2.f;
      L[i] += o; L[n + i] += o;
    }
    return;
  }
  const uint8_t *tab = HL_MRAT[sub - 1];
  float dec = hl_tm(p->a[0]), slope = p->a[1] * 0.01f, br = p->a[2] * 0.01f, wid = p->a[5] * 0.01f;
  float bow = p->a[6] * 0.01f, pd = p->a[8] * 0.1f, ptc = hl_tm(p->a[9]) + 0.001f;
  float ph[4] = {0}, df[4], dm[4], ev[4], amp[4];
  for (int k = 0; k < 4; k++) {
    df[k] = f0 * tab[k] * 0.0625f * (1.f + 0.004f * hl_rnd(&rs)) * HL_ISR;
    dm[k] = expf(-HL_ISR * (1.f + slope * k) / dec);
    ev[k] = bow ? 0.35f : 1.f; amp[k] = 0.3f * e->vel / (1.f + br * k);
  }
  for (int i = 0; i < n; i++) {
    float t = i * HL_ISR, sc = pd ? hl_exp2(pd * (1.f / 12.f) * expf(-t / ptc)) : 1.f, atk = fminf(1.f, t * 400.f);
    float be = bow ? hl_adsr(t, e->len, hl_tm(p->a[7]), 0.f, 1.f, 0.5f) * bow : 0.f;
    for (int k = 0; k < 4; k++) {
      ph[k] += df[k] * sc; ph[k] -= (int)ph[k]; ev[k] *= dm[k];
      float x = hl_sin(ph[k]) * (ev[k] * atk + be) * amp[k], s = (k & 1 ? wid : -wid);
      L[i] += x * (1.f - s); L[n + i] += x * (1.f + s);
    }
  }
}

/* ENGINE 2: Unified Kick/Bubbles(0), Rim(1), Hat/Shaker(2), Riser/Swell/Impact(3..5) */
HL_FN void hl_v_perc(const HlEv *e, float *L, int n) {
  const HlP *p = &HL_TR[e->tr].cfg.p; uint32_t rs = e->seed; int sub = p->vs & 15, bub = (sub == 0 && p->a[1] == 255);
  float f0 = (sub == 0 && e->pp[0] > 0.f) ? hl_mtof(e->pp[0]) : hl_hz(p->a[0]), f1 = hl_hz(p->a[1]);
  float dec = hl_tm(p->a[2]) + 0.001f, t1 = hl_tm(p->a[3]) + 0.001f, len = fmaxf(e->len, 0.05f);
  float drv = p->a[7] ? p->a[7] * 0.01f : 1.f, nd = 1.f / hl_ftanh(drv), w = sub ? p->a[8] * 0.01f : 0.f;
  float gb = hl_gco(sub == 1 ? hl_hz(p->a[5]) : (sub == 2 ? f1 : f0));
  float gh = (sub == 1 || sub == 2) ? hl_gco(hl_hz(sub == 1 ? p->a[6] : p->a[3])) : 0.f;
  float pit = e->pp[0] > 0.f ? hl_mtof(e->pp[0]) : 145.f, ph = 0.f, np = 0.f, lv = 1.f;
  float pan = bub ? 0.85f * hl_rnd(&rs) : 0.f, gl = sqrtf(1.f - pan), gr = sqrtf(1.f + pan);
  HlSvf sv[2][2]; memset(sv, 0, sizeof sv);

  for (int i = 0; i < n; i++) {
    float t = i * HL_ISR, u = hl_clampf(t / len, 0.f, 1.f), n0 = hl_rnd(&rs), n1 = hl_rnd(&rs), env = expf(-t / dec), atk = fminf(1.f, t * 400.f), body = 0.f;
    if (sub >= 3 && (i & 15) == 0) {
      gb = hl_gco(sub == 5 ? f0 + (f1 - f0) * expf(-t / (dec * 0.3f)) : f0 + (f1 - f0) * u * u);
      lv = sub == 3 ? u * u * (t < len ? 1.f : expf(-(t - len) * 20.f)) : sub == 4 ? (t < len ? u * u * u : expf(-(t - len) * 80.f)) : env;
    }
    if (sub != 4) {
      float f = bub ? f0 * (1.45f - 0.45f * env) : sub == 0 ? f0 + p->a[1] * 3.f * expf(-t / t1)
              : sub == 1 ? f0 * (1.f + 0.35f * expf(-t * 80.f)) : sub == 2 ? f0 : pit * (sub == 3 ? 1.f + u : 1.f + 2.f * expf(-t * 20.f));
      ph += f * HL_ISR; ph -= (int)ph; int o = (sub == 2 || sub == 3) ? hl_wt_oct(f) : 0;
      body = sub == 2 ? (hl_wt(o, ph) - hl_wt(o, ph - 0.35f)) * p->a[5] * 0.01f
           : sub == 3 ? hl_wt(o, ph) * 0.25f * lv
           : hl_sin(ph) * (bub ? env * atk : sub == 0 ? env : sub == 1 ? expf(-t / t1) * 0.8f : expf(-t / (dec * 0.7f)) * 0.95f);
      if (sub == 0 && !bub) body = hl_ftanh(body * drv) * nd + p->a[9] * 0.01f * (n0 - np) * expf(-t * 800.f);
      np = n0;
    }
    if (sub == 0) { L[i] += body * e->vel * gl; L[n + i] += body * e->vel * gr; }
    else {
      float nzg = sub == 2 ? p->a[4] * 0.01f : 1.f, ne = sub == 2 ? env * atk * 3.8f : sub == 1 ? env * 0.8f : lv;
      for (int c = 0; c < 2; c++) {
        float y = hl_svf(&sv[c][0], (sub == 2 ? body : 0.f) + nzg * (n0 + (c ? -w : w) * n1), gb, sub >= 3 ? 0.4f : 0.8f, sub == 4 ? 0 : 1);
        if (gh) y = hl_svf(&sv[c][1], y, gh, 1.3f, 2);
        y = y * ne + (sub == 2 ? 0.f : body);
        if (sub == 1) y = hl_ftanh(y * drv) * nd;
        L[c * n + i] += y * e->vel;
      }
    }
  }
}

/* ---------------------------------------------------------------- 4. In-Place Spatial FX & Master Bus */
static void hl_fdn8(float *L, int n) {
  enum { FN = 8, BS = 8192, BM = BS - 1 };
  static const uint16_t DL[FN] = {1175, 1410, 1697, 2026, 2407, 2894, 3433, 4112};
  float *buf = (float *)calloc((size_t)FN * BS, 4), g[FN], lp[FN] = {0}, hp[2] = {0, 0};
  for (int i = 0; i < FN; i++) g[i] = expf(-4.3e-5f * DL[i]);
  for (int t = 0; t < n; t++) {
    float x[2] = {L[t], L[n + t]}, y[FN], sum = 0.f, o[2] = {0, 0}, lfo = 4.5f * hl_sin(0.25f * t * HL_ISR);
    for (int i = 0; i < FN; i++) {
      lp[i] += (hl_dread(buf + (size_t)i * BS, t, BM, (float)DL[i] + ((i & 1) ? lfo : -lfo)) - lp[i]) * 0.5625f;
      y[i] = lp[i] * g[i]; sum += y[i];
    }
    sum *= 0.25f;
    for (int i = 0; i < FN; i++) {
      float xi = x[i & 1] * 0.55f;
      buf[(size_t)i * BS + (t & BM)] = y[i] - sum + ((i & 2) ? xi : -xi);
      o[0] += (i & 1) ? y[i] : -y[i]; o[1] += (i & 2) ? y[i] : -y[i];
    }
    for (int s = 0; s < 2; s++) { float v = o[s] * 0.35f; hp[s] += (v - hp[s]) * 0.025f; L[s * n + t] = v - hp[s]; }
  }
#ifndef HALOCLINE_SHIP
  free(buf);
#endif
}

static void hl_delayfx(float *L, int n) {
  enum { DS = 32768, DM = DS - 1, D = 16875 };
  float *b = (float *)calloc(2 * DS, 4), la[2] = {0, 0}, ha[2] = {0, 0};
  for (int t = 0; t < n; t++) {
    float y[2], f[2];
    for (int c = 0; c < 2; c++) {
      y[c] = b[c * DS + ((t - D) & DM)];
      la[c] += (y[c] - la[c]) * 0.45f; ha[c] += (la[c] - ha[c]) * 0.04f;
      f[c] = hl_ftanh((la[c] - ha[c]) * 1.5f) * 0.7f;
    }
    b[t & DM] = 0.5f * (L[t] + L[n + t]) + 0.5f * f[1]; b[DS + (t & DM)] = 0.5f * f[0];
    L[t] = y[0]; L[n + t] = y[1];
  }
#ifndef HALOCLINE_SHIP
  free(b);
#endif
}

static void hl_master_dyn(float *L, int n, float gain, float ceil_lin) {
  float env = 1.f, pwr = 0.f, hp[2] = {0, 0}, *g = (float *)malloc((size_t)n * 4);
  for (int i = 0; i < n; i++) {
    float s2 = 0.f;
    for (int c = 0; c < 2; c++) { float *p = L + c * n + i, u = *p * gain; *p = u; hp[c] += (u - hp[c]) * 0.01f; float v = u - hp[c]; s2 += v * v; }
    pwr = 0.996f * pwr + 0.004f * 0.5f * s2;
    float rms = sqrtf(pwr + 1e-12f), tg = rms > 0.16f ? sqrtf(0.16f / rms) : 1.f;
    float a = tg < env ? 0.999f : 0.9999f; env = a * env + (1.f - a) * tg;
    for (int c = 0; c < 2; c++) {
      float x = L[c * n + i] * env, ax = fabsf(x);
      if (ax > 0.6f) { float y = 0.6f + 0.4f * hl_ftanh((ax - 0.6f) * 2.5f); x = x < 0.f ? -y : y; }
      L[c * n + i] = x;
    }
  }
  for (int i = 0; i < n; i++) {
    float pk = 0.f;
    for (int c = 0; c < 2; c++) {
      float *p = L + c * n + i;
      pk = fmaxf(pk, fabsf(*p));
      if (i >= 2 && i + 1 < n) pk = fmaxf(pk, fabsf(0.5625f * (p[0] + p[-1]) - 0.0625f * (p[1] + p[-2])));
    }
    g[i] = pk > ceil_lin ? ceil_lin / pk : 1.f;
  }
  for (int i = n - 2; i >= 0; i--) g[i] = fminf(g[i], g[i + 1] + 0.006944f);
  for (int i = 0; i < n; i++) {
    if (i) g[i] = fminf(g[i], g[i - 1] + 0.0001894f);
    L[i] *= g[i]; L[n + i] *= g[i];
  }
#ifndef HALOCLINE_SHIP
  free(g);
#endif
}

#ifndef HALOCLINE_SHIP
static float hl_lufs(const float *L, const float *R, int a, int b) {
  if (b - a < HL_SR / 2) return -99.f;
  static const double B1[3] = {1.53512485958697, -2.69169618940638, 1.19839281085285}, A1[2] = {-1.69065929318241, 0.73248077421585};
  static const double B2[3] = {1.0, -2.0, 1.0}, A2[2] = {-1.99004745483398, 0.99007225036621};
  int n = b - a, hop = HL_SR / 10, nb = (n - 4 * hop) / hop + 1;
  double *ms = (double *)calloc((size_t)nb, sizeof(double)), *sq = (double *)calloc((size_t)(n / hop + 2), sizeof(double));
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
  for (int k = 0; k < nb; k++) if (-0.691 + 10.0 * log10(ms[k] + 1e-20) > -70.0) { s += ms[k]; c++; }
  if (!c) { free(ms); free(sq); return -99.f; }
  double rel = -0.691 + 10.0 * log10(s / c) - 10.0; s = 0; c = 0;
  for (int k = 0; k < nb; k++) {
    double lv = -0.691 + 10.0 * log10(ms[k] + 1e-20);
    if (lv > rel && lv > -70.0) { s += ms[k]; c++; }
  }
  free(ms); free(sq);
  return c ? (float)(-0.691 + 10.0 * log10(s / c)) : -99.f;
}

static double hl_bessi0(double x) {
  double s = 1.0, t = 1.0;
  for (int k = 1; k < 28; k++) { double r = x / (2.0 * k); t *= r * r; s += t; }
  return s;
}
static void truepeak(const float *L, const float *R, float *pk, int n) {
  enum { NT = 81, OS = 4, NP = 21 };
  float fir[NT], hp[OS][NP];
  double fc = 21600.0 / (HL_SR * OS), ib = hl_bessi0(9.0), sum = 0.0;
  for (int i = 0; i < NT; i++) {
    double x = i - (NT - 1) * 0.5, r = 2.0 * i / (NT - 1) - 1.0;
    double s = x == 0.0 ? 2.0 * fc : sin(2.0 * 3.14159265358979323846 * fc * x) / (3.14159265358979323846 * x);
    fir[i] = (float)(s * hl_bessi0(9.0 * sqrt(fmax(0.0, 1.0 - r * r))) / ib); sum += fir[i];
  }
  for (int i = 0; i < NT; i++) fir[i] /= (float)sum;
  for (int p = 0; p < OS; p++) for (int j = 0; j < NP; j++) {
    int t = p + OS * (NP - 1 - j); hp[p][j] = t < NT ? fir[t] * OS : 0.f;
  }
  float *lp = (float *)calloc((size_t)n + NP + 32, 4), *rp = (float *)calloc((size_t)n + NP + 32, 4);
  memcpy(lp + NP, L, (size_t)n * 4); memcpy(rp + NP, R, (size_t)n * 4);
#ifdef _OPENMP
  #pragma omp parallel for schedule(static)
#endif
  for (int i = 0; i < n; i++) {
    const float *a = lp + i + 11, *b = rp + i + 11;
    float mx = fmaxf(fabsf(L[i]), fabsf(R[i]));
    for (int p = 0; p < OS; p++) {
      float sl = 0.f, sr = 0.f;
      for (int j = 0; j < NP; j++) { sl += hp[p][j] * a[j]; sr += hp[p][j] * b[j]; }
      mx = fmaxf(mx, fmaxf(fabsf(sl), fabsf(sr)));
    }
    pk[i] = mx;
  }
  free(lp); free(rp);
}
#endif

#ifndef _OPENMP
typedef struct { float *bus; int hop, ev_next; volatile int ev_lock; } SynthParCtx;
static void hl_ev_worker(int tid, void *ud) {
  (void)tid;
  SynthParCtx *ctx = (SynthParCtx *)ud;
  float *bus = ctx->bus; int hop = ctx->hop;
  hl_ftz();
  float *b = 0; int bcap = 0;
  for (;;) {
    int j = __sync_fetch_and_add(&ctx->ev_next, 1);
    if (j >= HL_NEV) break;
    const HlEv *e = &HL_EV[j]; const HlTrack *T = &HL_TR[e->tr]; const HlTrCfg *C = &T->cfg;
    int n = (int)((e->len + C->tail4 * 0.25f) * HL_SR) + 1, s0 = (int)(e->t * HL_SR);
    if (s0 >= HL_NS || n <= 0) continue;
    if (s0 + n > HL_NS) n = HL_NS - s0;
    if (n > bcap) b = (float *)realloc(b, (size_t)2 * (size_t)(bcap = n) * 4);
    memset(b, 0, (size_t)2 * (size_t)n * 4);
    int eng = C->p.vs >> 4;
    if (eng == HL_V_OSC) hl_v_osc(e, b, n);
    else if (eng == HL_V_MODAL) hl_v_modal(e, b, n);
    else hl_v_perc(e, b, n);
    float gn = dbl(C->gain4 * 0.25f), pn = C->pan * 0.01f, pl = pn < 0 ? 1.f : 1.f - pn, pr = pn > 0 ? 1.f : 1.f + pn;
    float fs = hl_cv(&T->c[HL_FXS], e->t, 1.f), g3[3] = {1.f, C->rev * 0.01f * fs, C->dly * 0.01f * fs}, vg = gn;
    while (__sync_lock_test_and_set(&ctx->ev_lock, 1)) while (ctx->ev_lock) __asm__("pause");
    for (int i = 0; i < n; i++) {
      if ((i & 63) == 0) vg = gn * dbl(hl_cv(&T->c[HL_VOL], (s0 + i) * HL_ISR, 0.f));
      int idx = s0 + i; float s[2] = {b[i] * vg * pl, b[n + i] * vg * pr};
      for (int k = 0; k < 6; k++) bus[(size_t)k * HL_NS + idx] += s[k & 1] * g3[k >> 1];
      audio_sync[C->sch][idx / hop] += 0.5f * (s[0] * s[0] + s[1] * s[1]);
    }
    __sync_lock_release(&ctx->ev_lock);
  }
}
#endif

/* ---------------------------------------------------------------- 5. Direct-to-Bus Render Pipeline */
static void synth_render_all(void (*score_fn)(void)) {
#ifndef HALOCLINE_SHIP
  double t0 = omp_get_wtime(), tA;
  memset(HL_TAILWARN, 0, sizeof HL_TAILWARN);
  double tr_sm[HL_MAXTR] = {0}; float tr_pk[HL_MAXTR] = {0};
#endif
  hl_ftz();
  for (int o = 0; o < WT_OCT; o++)
    for (int i = 0; i < WT_N; i++) {
      float s = 0.f;
      for (int h = 1; h <= (512 >> o); h++) s += hl_sin((float)i * h * (1.f / WT_N)) * (0.64f / h);
      HL_WT[o][i] = s;
    }
#ifndef HALOCLINE_SHIP
  NTR = HL_NEV = 0;
  memset(HL_TR, 0, sizeof HL_TR); memset(&HL_MVOL, 0, sizeof HL_MVOL); memset(audio_sync, 0, sizeof audio_sync);
#endif
  score_fn();

  /* 1. Direct-to-Bus Parallel Event Synthesis (lock-free work-stealing + spinlock; zero GOMP_loop/critical symbols!) */
  float *bus = (float *)calloc((size_t)HL_NS * 6, 4);
  int hop = HL_SR / SYNC_HZ;
#ifndef HALOCLINE_SHIP
  tA = omp_get_wtime();
#endif
#ifdef _OPENMP
  int ev_next = 0;
  volatile int ev_lock = 0;
  #pragma omp parallel
  {
    hl_ftz();
    float *b = 0; int bcap = 0;
    for (;;) {
      int j = __sync_fetch_and_add(&ev_next, 1);
      if (j >= HL_NEV) break;
      const HlEv *e = &HL_EV[j]; const HlTrack *T = &HL_TR[e->tr]; const HlTrCfg *C = &T->cfg;
      int n = (int)((e->len + C->tail4 * 0.25f) * HL_SR) + 1, s0 = (int)(e->t * HL_SR);
      if (s0 >= HL_NS || n <= 0) continue;
      if (s0 + n > HL_NS) n = HL_NS - s0;
      if (n > bcap) b = (float *)realloc(b, (size_t)2 * (size_t)(bcap = n) * 4);
      memset(b, 0, (size_t)2 * (size_t)n * 4);
      int eng = C->p.vs >> 4;
      if (eng == HL_V_OSC) hl_v_osc(e, b, n);
      else if (eng == HL_V_MODAL) hl_v_modal(e, b, n);
      else hl_v_perc(e, b, n);
      float gn = dbl(C->gain4 * 0.25f), pn = C->pan * 0.01f, pl = pn < 0 ? 1.f : 1.f - pn, pr = pn > 0 ? 1.f : 1.f + pn;
      float fs = hl_cv(&T->c[HL_FXS], e->t, 1.f), g3[3] = {1.f, C->rev * 0.01f * fs, C->dly * 0.01f * fs}, vg = gn;
      while (__sync_lock_test_and_set(&ev_lock, 1)) {}
      for (int i = 0; i < n; i++) {
        if ((i & 63) == 0) vg = gn * dbl(hl_cv(&T->c[HL_VOL], (s0 + i) * HL_ISR, 0.f));
        int idx = s0 + i; float s[2] = {b[i] * vg * pl, b[n + i] * vg * pr};
        for (int k = 0; k < 6; k++) bus[(size_t)k * HL_NS + idx] += s[k & 1] * g3[k >> 1];
        audio_sync[C->sch][idx / hop] += 0.5f * (s[0] * s[0] + s[1] * s[1]);
#ifndef HALOCLINE_SHIP
        tr_pk[e->tr] = fmaxf(tr_pk[e->tr], fmaxf(fabsf(s[0]), fabsf(s[1]))); tr_sm[e->tr] += (double)s[0] * s[0] + (double)s[1] * s[1];
#endif
      }
      __sync_lock_release(&ev_lock);
    }
#ifndef HALOCLINE_SHIP
    free(b);
#endif
  }
#else
  SynthParCtx sctx = { bus, hop, 0, 0 };
  par_for(16, 16, hl_ev_worker, &sctx);
#endif
#ifndef HALOCLINE_SHIP
  for (int t = 0; t < NTR; t++) { HL_TRPK[t] = 20.f * log10f(tr_pk[t] + 1e-9f); HL_TRRMS[t] = (float)(10.0 * log10(tr_sm[t] / (2.0 * HL_NS) + 1e-12)); }
  HL_TM[0] = omp_get_wtime() - tA; HL_TM[1] = 0.0; tA = omp_get_wtime();
  free(HL_EV);
  HL_EV = 0; HL_NEV = HL_CEV = 0;
#endif

  /* 2. In-Place Tape Dub Delay -> Cathedral FDN8 */
  hl_delayfx(bus + (size_t)4 * HL_NS, HL_NS);
  for (int i = 0; i < HL_NS * 2; i++) bus[(size_t)2 * HL_NS + i] += bus[(size_t)4 * HL_NS + i] * 0.25f;
  hl_fdn8(bus + (size_t)2 * HL_NS, HL_NS);
#ifndef HALOCLINE_SHIP
  HL_TM[2] = omp_get_wtime() - tA; tA = omp_get_wtime();
#endif

  /* 3. Master Bus Sum (In-Place in bus[0..2*HL_NS]) + M/S Mono <145 Hz + Studio Mastering EQ */
  {
    static const float EQ[6] = {165.f, 750.f, 7500.f, 0.22f, -0.18f, -0.22f};
    HlSvf sh = {0, 0}, eq[2][3]; memset(eq, 0, sizeof eq);
    float gsh = hl_gco(145.f), geq[3], dc[2] = {0, 0};
    for (int e = 0; e < 3; e++) geq[e] = hl_gco(EQ[e]);
    for (int i = 0; i < HL_NS; i++) {
      float l = bus[i] + bus[(size_t)2 * HL_NS + i] + bus[(size_t)4 * HL_NS + i];
      float r = bus[HL_NS + i] + bus[(size_t)3 * HL_NS + i] + bus[(size_t)5 * HL_NS + i];
      float m = 0.5f * (l + r), s = hl_svf(&sh, 0.5f * (l - r), gsh, 1.414f, 2), x[2] = {m + s, m - s};
      for (int c = 0; c < 2; c++) {
        dc[c] += (x[c] - dc[c]) * 0.003f; float y = x[c] - dc[c];
        for (int e = 0; e < 3; e++) y += EQ[3 + e] * hl_svf(&eq[c][e], y, geq[e], 1.414f, e);
        bus[(size_t)c * HL_NS + i] = y;
      }
    }
  }
#ifndef HALOCLINE_SHIP
  {
    double e0 = 0.0, e1 = 0.0, e2 = 0.0;
    for (int i = 0; i < HL_NS * 2; i++) { e0 += (double)bus[i] * bus[i]; e1 += (double)bus[(size_t)2 * HL_NS + i] * bus[(size_t)2 * HL_NS + i]; e2 += (double)bus[(size_t)4 * HL_NS + i] * bus[(size_t)4 * HL_NS + i]; }
    HL_FXDB[0] = (float)(10.0 * log10(e0 / (2.0 * HL_NS) + 1e-12)); HL_FXDB[1] = (float)(10.0 * log10(e1 / (2.0 * HL_NS) + 1e-12)); HL_FXDB[2] = (float)(10.0 * log10(e2 / (2.0 * HL_NS) + 1e-12));
  }
#endif

  float ceil_lin = dbl(-1.75f), G;
#ifdef HALOCLINE_SHIP
  G = HL_SHIP_GAIN;
#else
  {
    int a = 90 * HL_SR, b = 120 * HL_SR, a2 = a - 3 * HL_SR, nn = b - a2;
    float *tl = (float *)malloc((size_t)nn * 8), *tr = tl + nn;
    float target = -9.8f, lu0 = hl_lufs(bus + a, bus + HL_NS + a, 0, b - a), slope = 1.f; G = target - lu0; float Gp = 0.f, lp = lu0;
    for (int it = 0; it < 8; it++) {
      memcpy(tl, bus + a2, (size_t)nn * 4); memcpy(tr, bus + HL_NS + a2, (size_t)nn * 4);
      hl_master_dyn(tl, nn, dbl(G), ceil_lin); float lu = hl_lufs(tl, tr, a - a2, nn);
      if (fabsf(lu - target) < 0.02f) break;
      if (it > 0 && fabsf(G - Gp) > 1e-3f) slope = hl_clampf((lu - lp) / (G - Gp), 0.15f, 1.5f);
      Gp = G; lp = lu; G += (target - lu) / slope; if (G > 36.f) G = 36.f;
    }
    free(tl); HL_MGAIN = G; (void)HL_SHIP_GAIN;
  }
#endif
  hl_master_dyn(bus, HL_NS, dbl(G), ceil_lin);

  /* 4. Master Volume Arc + 3.8s Fade + Sync[0..11] + TPDF S16LE Dither */
  audio_pcm16 = (short *)malloc((size_t)HL_NS * 2 * sizeof(short));
#ifndef HALOCLINE_SHIP
  audio_pcmf = (float *)malloc((size_t)HL_NS * 2 * sizeof(float));
#endif
  {
    enum { END_SIL = HL_NS - HL_SR / 2, FADE_N = 182400, FADE_ST = END_SIL - FADE_N };
    float sb = 0.f; uint32_t drng = 0x12345678u;
    for (int k = 0; k < NSYNC; k++) {
      int s0 = k * hop; float psub = 0.f, ptot = 0.f, mv = 1.f;
      for (int j = 0; j < hop; j++) {
        int i = s0 + j; if ((i & 31) == 0) mv = dbl(hl_cv(&HL_MVOL, i * HL_ISR, 0.f));
        float f = i >= END_SIL ? 0.f : mv * (i > FADE_ST ? 0.5f - 0.5f * hl_sin(0.5f * (float)(END_SIL - i) * (1.f / FADE_N) + 0.25f) : 1.f);
        float ch[2] = {bus[i] * f, bus[HL_NS + i] * f}; sb += (0.5f * (ch[0] + ch[1]) - sb) * 0.015f;
        psub += sb * sb; ptot += 0.5f * (ch[0] * ch[0] + ch[1] * ch[1]);
        for (int c = 0; c < 2; c++) {
#ifndef HALOCLINE_SHIP
          if (!(ch[c] == ch[c])) ch[c] = 0.f;
          audio_pcmf[2 * i + c] = ch[c];
#endif
          audio_pcm16[2 * i + c] = i >= END_SIL ? 0 : (short)hl_clampf(ch[c] * 32767.f + 0.5f * (hl_rnd(&drng) + hl_rnd(&drng)), -32767.f, 32767.f);
        }
      }
      audio_sync[10][k] = psub; audio_sync[11][k] = ptot;
    }
    for (int c = 0; c < 12; c++) {
      float *y = audio_sync[c], mx = 1e-6f, ca = c >= 6 ? 0.82f : 0.51f, cr = c >= 6 ? 0.955f : 0.92f, st = 0.f;
      for (int k = 0; k < NSYNC; k++) { float x = sqrtf(y[k] * (1.f / 480.f)); st = x > st ? ca * st + (1.f - ca) * x : cr * st + (1.f - cr) * x; y[k] = st; if (st > mx) mx = st; }
      for (int k = 0; k < NSYNC; k++) y[k] *= 0.96f / mx;
    }
  }
#ifndef HALOCLINE_SHIP
  free(bus);
  HL_TM[3] = omp_get_wtime() - tA; HL_TM[4] = omp_get_wtime() - t0;
#endif
}

#endif /* HALOCLINE_SYNTH_H */
