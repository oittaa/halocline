/* synth.h - compact precalc softsynth engine for HALOCLINE auditions (opt_cd).
 * Adapted from the 64k intro softsynth library with expressive upgrades:
 *   - stereo BBD chorus per track
 *   - velocity-sensitive VA filter & FM tine expressiveness
 *   - live MOD -> ladder resonance automation (Stephan Bodzin Moog sweeps)
 *   - organic strum() helper for humanized Rhodes/harp chord voicings
 */
#ifndef SYNTH_H
#define SYNTH_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <omp.h>
#include <xmmintrin.h>
#include <pmmintrin.h>

#define SR    48000
#define OS    4
#define FS    (SR*OS)
#define PI    3.14159265f
#define TAU   6.2831853f
#define NT    193
#define MAXTR 48
#define MAXBP 48

/* ------------------------------------------------------------------ 1. DSP core */
static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float mtof(float m) { return 440.f * exp2f((m - 69.f) * (1.f / 12.f)); }
static inline float dbl(float d) { return exp2f(d * 0.16609640f); }
static inline float rnd(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; *s = x; return (int32_t)x * (1.f / 2147483648.f); }
static inline float rnd01(uint32_t *s) { return rnd(s) * 0.5f + 0.5f; }
static inline float ftanh(float x) { x = clampf(x, -3.f, 3.f); float x2 = x * x; return x * (27.f + x2) / (27.f + 9.f * x2); }
static inline uint32_t hash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16; return x | 1; }

static float H[NT];
static double bessi0(double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }
static void fir_init(void) {
  double fc = 22000.0 / FS, b = 9.0, sum = 0;
  for (int i = 0; i < NT; i++) {
    double x = i - (NT - 1) / 2.0, s = x == 0 ? 2 * fc : sin(2 * M_PI * fc * x) / (M_PI * x), r = 2.0 * i / (NT - 1) - 1;
    H[i] = (float)(s * bessi0(b * sqrt(fmax(0, 1 - r * r))) / bessi0(b)); sum += H[i];
  }
  for (int i = 0; i < NT; i++) H[i] /= (float)sum;
}
typedef struct { float b[2][512]; int p, ph, o, n; float *L, *R; } Dec;
static inline void dec_init(Dec *d, float *L, float *R, int n) { memset(d->b, 0, sizeof d->b); d->p = d->ph = d->o = 0; d->L = L; d->R = R; d->n = n; }
static inline void dec_push(Dec *d, float l, float r) {
  int p = d->p; d->b[0][p] = d->b[0][p + 256] = l; d->b[1][p] = d->b[1][p + 256] = r; d->p = (p + 1) & 255;
  if (++d->ph == OS) {
    d->ph = 0; if (d->o >= d->n) return;
    const float *x0 = d->b[0] + d->p + 256 - NT, *x1 = d->b[1] + d->p + 256 - NT; float a = 0, c = 0;
    for (int k = 0; k < NT; k++) { a += H[k] * x0[k]; c += H[k] * x1[k]; }
    d->L[d->o] += a; d->R[d->o] += c; d->o++;
  }
}
typedef struct { float ic1, ic2; } Svf;
static inline float svf(Svf *s, float v0, float g, float k, int m) {
  float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
  float v3 = v0 - s->ic2, v1 = a1 * s->ic1 + a2 * v3, v2 = s->ic2 + a2 * s->ic1 + a3 * v3;
  s->ic1 = 2 * v1 - s->ic1; s->ic2 = 2 * v2 - s->ic2;
  return m == 0 ? v2 : m == 1 ? k * v1 : m == 2 ? v0 - k * v1 - v2 : v1;
}
static inline float gco(float f, float fs) { return tanf(PI * clampf(f, 5.f, fs * 0.49f) / fs); }
static inline float op_lp(float *s, float x, float G) { float v = (x - *s) * G, y = v + *s; *s = y + v; return y; }
static inline float opG(float f, float fs) { float g = gco(f, fs); return g / (1 + g); }

typedef struct { float s[4]; } Ladder;
static inline float ladder(Ladder *l, float x, float G, float k) {
  float b = 1.f - G, G2 = G * G, G4 = G2 * G2;
  float S = G2 * G * b * l->s[0] + G2 * b * l->s[1] + G * b * l->s[2] + b * l->s[3];
  float y4 = (G4 * x + S) / (1.f + k * G4);
  float u = ftanh(x * (1.f + 0.5f * k) - k * y4);
  for (int j = 0; j < 4; j++) { float v = (u - l->s[j]) * G, y = v + l->s[j]; l->s[j] = y + v; u = y; }
  return u;
}

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } Bq;
static void bq_set(Bq *q, int type, float f, float Q, float gdb) {
  double A = pow(10, gdb / 40), w = 2 * M_PI * f / SR, c = cos(w), s = sin(w), al = s / (2 * Q), b0, b1, b2, a0, a1, a2, sq = 2 * sqrt(A) * al;
  switch (type) {
  case 0: b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
  case 1: b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
  case 2: b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; break;
  case 3: b0 = A * ((A + 1) - (A - 1) * c + sq); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - sq);
          a0 = (A + 1) + (A - 1) * c + sq; a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - sq; break;
  default: b0 = A * ((A + 1) + (A - 1) * c + sq); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - sq);
          a0 = (A + 1) - (A - 1) * c + sq; a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - sq; break;
  }
  q->b0 = b0 / a0; q->b1 = b1 / a0; q->b2 = b2 / a0; q->a1 = a1 / a0; q->a2 = a2 / a0; q->z1 = q->z2 = 0;
}
static inline float bq(Bq *q, float x) { float y = q->b0 * x + q->z1; q->z1 = q->b1 * x - q->a1 * y + q->z2; q->z2 = q->b2 * x - q->a2 * y; return y; }

static inline float blep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
  if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
  return 0.f;
}
static inline float osc_saw(float ph, float dt) { return 2.f * ph - 1.f - blep(ph, dt); }
static inline float osc_sq(float ph, float dt, float pw) {
  float p2 = ph + 1.f - pw; p2 -= (int)p2;
  return (ph < pw ? 1.f : -1.f) + blep(ph, dt) - blep(p2, dt);
}
static inline float adsr(float t, float len, float a, float d, float s, float r) {
  a += 1e-4f; r += 2e-3f;
  float u = t < len ? t : len, v = u < a ? u / a : d > 0 ? s + (1 - s) * expf(-(u - a) / d) : 1.f;
  return t < len ? v : v * expf(-(t - len) / r);
}
static inline float lag4(const float *b, int mask, int w, float d) {
  int i = (int)d; float f = d - i;
  float x0 = b[(w - i + 1) & mask], x1 = b[(w - i) & mask], x2 = b[(w - i - 1) & mask], x3 = b[(w - i - 2) & mask];
  float fm1 = f - 1, fm2 = f - 2, fp1 = f + 1;
  return -x0 * f * fm1 * fm2 * (1.f / 6) + x1 * fp1 * fm1 * fm2 * 0.5f - x2 * fp1 * f * fm2 * 0.5f + x3 * fp1 * f * fm1 * (1.f / 6);
}

/* ------------------------------------------------------------------ 2. engine data */
typedef struct { int n; float t[64], v[64]; } Curve;
static float cv(const Curve *c, float t, float def) {
  if (!c->n) return def;
  if (t <= c->t[0]) return c->v[0];
  for (int i = 1; i < c->n; i++) if (t < c->t[i]) return c->v[i - 1] + (c->v[i] - c->v[i - 1]) * (t - c->t[i - 1]) / (c->t[i] - c->t[i - 1]);
  return c->v[c->n - 1];
}
typedef struct {
  float t, len, vel, a, b;
  float pt[MAXBP], pp[MAXBP], pv[MAXBP];
  uint8_t pa[MAXBP];
  int np, tr; uint32_t seed;
} Ev;
typedef struct Track Track;
typedef void (*Inst)(const Ev *, const Track *, float *, float *, int);
enum { CUT, VOL, FXS, MOD };
struct Track {
  Inst fn; const void *p; const char *name;
  float tail;
  float gain;
  float pan, width;
  float rev, rev2, dly;
  float cv;
  float duck;
  float hp, lp;
  float drive;
  float irev;
  float chorus;        /* BBD/Juno stereo chorus wet amount (0..1) */
  float gatel;
  float swing, hum;
  float apan, aprate;
  int bus, sc;
  const char *gpat; float gdepth, gfrom, gto, gstep;
  Curve c[4];
  float *L, *R; omp_lock_t lk; int last; float vpos;
};
static Track TR[MAXTR]; static int NTR;
static Ev *EV; static int NEV, CEV;
static double BPM = 120, SPB = 0.5;
static float SONGLEN = 30; static int NS;
static double DSTEP = 0.25;

static struct {
  float rt, size, damp, pre, rhp, rlp, rduck, er;
  float rt2, size2, damp2, pre2;
  float dtime, dfb, dlp, dhp, ddrive, dduck, dwid;
  float drel, dshape;
  float dbus_drive, dbus_comp;
  float side_hp;
  float ls_f, ls_db, hs_f, hs_db, pk_f, pk_db, pk_q, pk2_f, pk2_db, pk2_q, hp;
  float cthr, cratio, catt, crel;
  float clip;
  float ceil;
  float lufs, t0, t1;
  float fade;
  Curve mlp, mhp, mvol;
  const char *irfile; float irg, irpre, ihp, ilp;
  float *irL, *irR; int irn;
} M;
enum { MLP = 100, MHP, MVOL };

/* ------------------------------------------------------------------ 3. score API */
static void tempo(double bpm) { BPM = bpm; SPB = 60.0 / bpm; }
static double bars(double b) { return b * 4; }
static void length_beats(double b) { SONGLEN = (float)(b * SPB); }
static int track_add(const Track *t) {
  Track *T = &TR[NTR]; *T = *t;
  if (T->tail <= 0) T->tail = 1.f;
  if (T->width == 0) T->width = 1.f;
  if (T->gatel == 0) T->gatel = 0.92f;
  if (T->gstep == 0) T->gstep = 0.25f;
  T->last = -1;
  return NTR++;
}
#define TRACK(...) track_add(&(Track){__VA_ARGS__})
static Ev *ev_new(void) {
  if (NEV == CEV) { CEV = CEV ? CEV * 2 : 1024; EV = (Ev *)realloc(EV, sizeof(Ev) * CEV); }
  Ev *e = &EV[NEV++]; memset(e, 0, sizeof *e); return e;
}
static Ev *note(int tr, double beat, double dur, float pitch, float vel) {
  Track *T = &TR[tr]; Ev *e = ev_new();
  uint32_t h = hash((uint32_t)NEV * 7919u + tr * 131u);
  double q = beat * 4, sw = 0;
  if (fabs(q - floor(q + 0.5)) < 1e-6 && ((long)floor(q + 0.5) & 1)) sw = T->swing * 0.25;
  e->t = (float)((beat + sw) * SPB) + T->hum * 0.001f * rnd(&h);
  if (e->t < 0) e->t = 0;
  e->len = (float)(dur * SPB * T->gatel);
  e->vel = clampf(vel * (1 + (T->hum > 0 ? 0.06f * rnd(&h) : 0)), 0, 1.2f);
  e->pp[0] = pitch; e->pv[0] = e->vel; e->np = 1; e->tr = tr; e->seed = h;
  T->last = NEV - 1;
  return e;
}
static void slide_to(int tr, double beat, double dur, float pitch, float vel, int acc) {
  Track *T = &TR[tr];
  if (T->last < 0) { note(tr, beat, dur, pitch, vel); return; }
  Ev *e = &EV[T->last];
  if (e->np >= MAXBP) { note(tr, beat, dur, pitch, vel)->pa[0] = acc; return; }
  float t0 = (float)(beat * SPB) - e->t;
  e->pt[e->np] = t0; e->pp[e->np] = pitch; e->pv[e->np] = vel; e->pa[e->np] = acc; e->np++;
  e->len = t0 + (float)(dur * SPB * T->gatel);
}
static void hit(int tr, double beat, float pitch, float vel) { note(tr, beat, 0.25, pitch, vel); }

static int parse_note(const char **ps, float *out) {
  const char *s = *ps; static const int pc[7] = {9, 11, 0, 2, 4, 5, 7};
  int c = *s | 32; if (c < 'a' || c > 'g') return 0;
  int n = pc[c - 'a']; s++;
  while (*s == '#' || *s == 'b') { n += *s == '#' ? 1 : -1; s++; }
  int neg = 0; if (*s == '-') { neg = 1; s++; }
  if (*s < '0' || *s > '9') return 0;
  int o = 0; while (*s >= '0' && *s <= '9') o = o * 10 + (*s++ - '0');
  if (neg) o = -o;
  *out = (float)(n + 12 * (o + 1)); *ps = s; return 1;
}
/* strum(): organic rolled chord with subtle timing spread (ms per voice) and top-note singing shading */
static void strum(int tr, double beat, double dur, const char *chord, float vel, float spread_ms) {
  float ps[12]; int nn = 0; const char *s = chord;
  while (*s && nn < 12) {
    while (*s == ' ' || *s == '+') s++;
    if (!parse_note(&s, &ps[nn])) break;
    nn++;
  }
  for (int i = 0; i < nn; i++) {
    double dt_beats = (i * spread_ms * 0.001) / SPB;
    float shade = (i == 0) ? 0.94f : (i == nn - 1) ? 1.06f : 0.84f + 0.14f * ((float)i / (nn > 1 ? nn - 1 : 1));
    double ndur = dur - dt_beats; if (ndur < 0.05) ndur = 0.05;
    note(tr, beat + dt_beats, ndur, ps[i], vel * shade);
  }
}
static double mel(int tr, double beat, const char *s, float vel, float transpose) {
  double dur = 1; int slide = 0;
  while (*s) {
    while (*s == ' ' || *s == '|' || *s == '\n' || *s == '\t') s++;
    if (!*s) break;
    float ps[8]; int nn = 0, rest = 0;
    if (*s == 'r' || *s == 'R' || *s == '-') { rest = 1; s++; }
    else { while (nn < 8 && parse_note(&s, &ps[nn])) { nn++; if (*s == '+') s++; else break; } }
    if (!rest && !nn) { fprintf(stderr, "mel: bad token near '%.10s'\n", s); while (*s && *s != ' ') s++; continue; }
    int acc = 0, stac = 0, sl = 0;
    for (;;) {
      if (*s == '/') { dur = strtod(s + 1, (char **)&s); }
      else if (*s == '>') { acc = 1; s++; }
      else if (*s == '~') { sl = 1; s++; }
      else if (*s == '*') { stac = 1; s++; }
      else break;
    }
    if (!rest) {
      float v = acc ? fminf(1.f, vel * 1.28f) : vel;
      if (slide && nn == 1) slide_to(tr, beat, dur, ps[0] + transpose, v, acc);
      else for (int i = 0; i < nn; i++) { Ev *e = note(tr, beat, stac ? dur * 0.5 : dur, ps[i] + transpose, v); e->pa[0] = acc; if (sl) e->len = (float)(dur * SPB * 1.02); }
      if (sl && nn == 1) { Ev *e = &EV[TR[tr].last]; e->len = e->pt[e->np - 1] + (float)(dur * SPB * 1.02); }
    }
    slide = sl && !rest;
    beat += dur;
  }
  return beat;
}
static double drum(int tr, double beat, int reps, const char *pat, float pitch, float vel) {
  for (int r = 0; r < reps; r++)
    for (const char *s = pat; *s; s++) {
      float v = *s == 'X' ? 1.f : *s == 'x' ? .75f : *s == 'o' ? .45f : (*s >= '1' && *s <= '9') ? (*s - '0') * .1f : -1.f;
      if (*s == ' ' || *s == '|') continue;
      if (v > 0) note(tr, beat, DSTEP, pitch, v * vel);
      beat += DSTEP;
    }
  return beat;
}
static void arp(int tr, double beat, double len, const char *notes, double step, const char *order, float vel, float gatef) {
  float ns[16]; int nn = 0; const char *s = notes;
  while (*s && nn < 16) { while (*s == ' ') s++; if (!parse_note(&s, &ns[nn])) break; nn++; }
  int ix[64], oc[64], no = 0;
  for (s = order; *s && no < 64; s++) if (*s >= '0' && *s <= '9') { ix[no] = *s - '0'; oc[no] = 0; while (s[1] == 39) { oc[no] += 12; s++; } no++; }
  if (!nn || !no) return;
  for (int k = 0; k * step < len - 1e-6; k++) { int j = k % no; note(tr, beat + k * step, step * gatef, ns[ix[j] % nn] + oc[j], vel); }
}
static uint32_t RSEED = 0x9e3779b9u;
static float frand(void) { return rnd01(&RSEED); }
static void curve(int tr, int which, const char *s) {
  Curve *c = tr == MLP ? &M.mlp : tr == MHP ? &M.mhp : tr == MVOL ? &M.mvol : &TR[tr].c[which];
  while (*s && c->n < 64) {
    char *e; double b = strtod(s, &e); if (e == s) { s++; continue; }
    s = e; if (*s == ':') s++;
    double v = strtod(s, &e); s = e;
    c->t[c->n] = (float)(b * SPB); c->v[c->n] = (float)v; c->n++;
  }
}
static void gate(int tr, double from, double to, const char *pat, float depth, double step) {
  Track *T = &TR[tr]; T->gpat = pat; T->gfrom = (float)from; T->gto = (float)to; T->gdepth = depth; T->gstep = (float)(step > 0 ? step : 0.25);
}

static float FLTUNE[MAXTR][128];
static void song(void);
#include "instruments.h"
#include "conv.h"
#include "master.h"
#endif
