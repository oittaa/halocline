/* synth.h - HALOCLINE Studio Physical-Modeling + FFT Cathedral Convolution Audio Engine.
 *
 * Designed for "SHPONGLE REEF" (3-minute 7-act Psychill -> Psy-Dub -> Rolling Psy-Groove):
 *   - 13 physical-modeling & warm analog voices (4x oversampled 192 kHz w/ 81-tap Kaiser FIR):
 *       VA (phase-locked psy-bass / 303 acid / tape-drift analog), BOWED (contrabass / cello),
 *       FLUTE (Raja Ram breathy bamboo Bansuri w/ Indian meend glides & embouchure chiff),
 *       DIDG (circular-breathing eucalyptus Didgeridoo / talking vocal-tract formant reed),
 *       STRING (waveguide Sitar w/ jawari bridge buzz, Oud, Harp),
 *       MODAL (pitched Baya/Daya Tabla, Tibetan Singing Bowl, Underwater Glass, Bell, Gamelan),
 *       CHOIR (10-voice 5-formant vowel-morphing choir), FM (dual-formant wavefolder squelches),
 *       KICK, SNARE, HAT, FX, GRAIN (underwater bubble droplets).
 *   - Procedural stereo abyssal cathedral IR + OpenMP-parallel FFT overlap-add convolution,
 *     dual 16-line Householder FDN (hall + room), dotted-8th stereo tape dub echo feeding cathedral.
 *   - Ryzen 7 9800X3D 96 MiB L3 V-Cache optimized: L3-tiled track mixing, L2-resident 4x
 *     oversampled mastering blocks, parallel FFT convolution, and L3-resident 69.1 MiB master bus.
 *   - 12 smooth 100 Hz visual sync channels (audio_sync[0..11]) locked to GPU shaders.
 */
#ifndef HALOCLINE_SYNTH_H
#define HALOCLINE_SYNTH_H

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifndef HALOCLINE_SHIP
#include <stdio.h>
#endif
#ifdef _OPENMP
#include <omp.h>
#define HL_LOCK_T        omp_lock_t
#define HL_LOCK_INIT(l)  omp_init_lock(l)
#define HL_LOCK_ACQ(l)   omp_set_lock(l)
#define HL_LOCK_REL(l)   omp_unset_lock(l)
#define HL_LOCK_DEST(l)  omp_destroy_lock(l)
#else
#define HL_LOCK_T        int
#define HL_LOCK_INIT(l)  ((void)(l))
#define HL_LOCK_ACQ(l)   ((void)(l))
#define HL_LOCK_REL(l)   ((void)(l))
#define HL_LOCK_DEST(l)  ((void)(l))
static inline double omp_get_wtime(void) { return 0.0; }
#endif
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__)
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

static float *audio_pcmf;                   /* interleaved stereo float [2 * AUDIO_NFR] */
static short *audio_pcm16;                  /* interleaved stereo S16LE [2 * AUDIO_NFR] */
static float  audio_sync[SYNC_CH][NSYNC];   /* 12 smooth 100 Hz visual sync envelopes   */

/* ---------------------------------------------------------------- Internal constants */
#define HL_SR    AUDIO_SR
#define HL_OS    4
#define HL_FS    (HL_SR * HL_OS)
#define HL_PI    3.14159265f
#define HL_TAU   6.2831853f
#define HL_NT    81       /* 81-tap Kaiser beta=9.0 FIR (>95 dB stopband, L1-hot) */
#define HL_NP    21
#define HL_MAXTR 40
#define HL_MAXBP 32
#define HL_MAXCV 96
#define HL_NS    AUDIO_NFR

/* ---------------------------------------------------------------- 1. DSP Core */
static inline float hl_clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float hl_mtof(float m) { return 440.f * exp2f((m - 69.f) * (1.f / 12.f)); }
static inline float dbl(float d) { return exp2f(d * 0.16609640f); }
static inline float hl_rnd(uint32_t *s) {
  uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; *s = x;
  return (int32_t)x * (1.f / 2147483648.f);
}
static inline float hl_rnd01(uint32_t *s) { return hl_rnd(s) * 0.5f + 0.5f; }
static inline float hl_ftanh(float x) {
  x = hl_clampf(x, -3.f, 3.f); float x2 = x * x;
  return x * (27.f + x2) / (27.f + 9.f * x2);
}
static inline uint32_t hl_hash(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
  return x | 1u;
}

static float HL_FIR[HL_NT], HL_HP4[HL_OS][HL_NP];
static double hl_bessi0(double x) {
  double s = 1.0, t = 1.0;
  for (int k = 1; k < 32; k++) { double r = x / (2.0 * k); t *= r * r; s += t; }
  return s;
}
static void hl_fir_init(void) {
  double fc = 21600.0 / HL_FS, beta = 9.0, ib = hl_bessi0(beta), sum = 0.0;
  for (int i = 0; i < HL_NT; i++) {
    double x = i - (HL_NT - 1) * 0.5;
    double s = x == 0.0 ? 2.0 * fc : sin(2.0 * 3.14159265358979323846 * fc * x) / (3.14159265358979323846 * x);
    double r = 2.0 * i / (HL_NT - 1) - 1.0;
    HL_FIR[i] = (float)(s * hl_bessi0(beta * sqrt(fmax(0.0, 1.0 - r * r))) / ib);
    sum += HL_FIR[i];
  }
  for (int i = 0; i < HL_NT; i++) HL_FIR[i] /= (float)sum;
  for (int p = 0; p < HL_OS; p++)
    for (int j = 0; j < HL_NP; j++) {
      int k = HL_NP - 1 - j, t = p + HL_OS * k;
      HL_HP4[p][j] = t < HL_NT ? HL_FIR[t] * HL_OS : 0.f;
    }
}

typedef struct { float b[2][256]; int p, ph, o, n; float *L, *R; } HlDec;
static inline void hl_dec_init(HlDec *d, float *L, float *R, int n) {
  memset(d->b, 0, sizeof d->b); d->p = d->ph = d->o = 0; d->L = L; d->R = R; d->n = n;
}
static inline void hl_dec_push(HlDec *d, float l, float r) {
  int p = d->p;
  d->b[0][p] = d->b[0][p + 128] = l;
  d->b[1][p] = d->b[1][p + 128] = r;
  d->p = (p + 1) & 127;
  if (++d->ph == HL_OS) {
    d->ph = 0;
    if (d->o >= d->n) return;
    const float *x0 = d->b[0] + d->p + 128 - HL_NT;
    const float *x1 = d->b[1] + d->p + 128 - HL_NT;
    float a = 0.f, c = 0.f;
    for (int k = 0; k < HL_NT; k++) { a += HL_FIR[k] * x0[k]; c += HL_FIR[k] * x1[k]; }
    d->L[d->o] += a; d->R[d->o] += c; d->o++;
  }
}

typedef struct { float ic1, ic2; } HlSvf;
static inline float hl_svf(HlSvf *s, float v0, float g, float k, int m) {
  float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
  float v3 = v0 - s->ic2, v1 = a1 * s->ic1 + a2 * v3, v2 = s->ic2 + a2 * s->ic1 + a3 * v3;
  s->ic1 = 2.f * v1 - s->ic1; s->ic2 = 2.f * v2 - s->ic2;
  return m == 0 ? v2 : m == 1 ? k * v1 : m == 2 ? v0 - k * v1 - v2 : v1;
}
static inline float hl_gco(float f, float fs) { return tanf(HL_PI * hl_clampf(f, 5.f, fs * 0.485f) / fs); }
static inline float hl_oplp(float *s, float x, float G) { float v = (x - *s) * G, y = v + *s; *s = y + v; return y; }
static inline float hl_opG(float f, float fs) { float g = hl_gco(f, fs); return g / (1.f + g); }

typedef struct { float s[4]; } HlLadder;
static inline float hl_ladder(HlLadder *l, float x, float G, float k) {
  float b = 1.f - G, G2 = G * G, G4 = G2 * G2;
  float S = G2 * G * b * l->s[0] + G2 * b * l->s[1] + G * b * l->s[2] + b * l->s[3];
  float y4 = (G4 * x + S) / (1.f + k * G4);
  float u = hl_ftanh(x * (1.f + 0.5f * k) - k * y4);
  for (int j = 0; j < 4; j++) { float v = (u - l->s[j]) * G, y = v + l->s[j]; l->s[j] = y + v; u = y; }
  return u;
}

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } HlBq;
static void hl_bq_set(HlBq *q, int type, float f, float Q, float gdb) {
  double A = pow(10.0, gdb / 40.0), w = 2.0 * 3.14159265358979323846 * hl_clampf(f, 8.f, HL_SR * 0.48f) / HL_SR;
  double c = cos(w), s = sin(w), al = s / (2.0 * Q), sq = 2.0 * sqrt(A) * al;
  double b0, b1, b2, a0, a1, a2;
  switch (type) {
  case 0: b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
  case 1: b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
  case 2: b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; break;
  case 3: b0 = A * ((A + 1) - (A - 1) * c + sq); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - sq);
          a0 = (A + 1) + (A - 1) * c + sq; a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - sq; break;
  default: b0 = A * ((A + 1) + (A - 1) * c + sq); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - sq);
          a0 = (A + 1) - (A - 1) * c + sq; a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - sq; break;
  }
  q->b0 = (float)(b0 / a0); q->b1 = (float)(b1 / a0); q->b2 = (float)(b2 / a0);
  q->a1 = (float)(a1 / a0); q->a2 = (float)(a2 / a0); q->z1 = q->z2 = 0.f;
}
static inline float hl_bq(HlBq *q, float x) {
  float y = q->b0 * x + q->z1;
  q->z1 = q->b1 * x - q->a1 * y + q->z2;
  q->z2 = q->b2 * x - q->a2 * y;
  return y;
}

static inline float hl_blep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
  if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
  return 0.f;
}
static inline float hl_saw(float ph, float dt) { return 2.f * ph - 1.f - hl_blep(ph, dt); }
static inline float hl_sq(float ph, float dt, float pw) {
  float p2 = ph + 1.f - pw; p2 -= (int)p2;
  return (ph < pw ? 1.f : -1.f) + hl_blep(ph, dt) - hl_blep(p2, dt);
}
static inline float hl_adsr(float t, float len, float a, float d, float s, float r) {
  a += 1e-4f; r += 2e-3f;
  float u = t < len ? t : len;
  float v = u < a ? u / a : d > 0.f ? s + (1.f - s) * expf(-(u - a) / d) : 1.f;
  return t < len ? v : v * expf(-(t - len) / r);
}
static inline float hl_lag4(const float *b, int mask, int w, float d) {
  int i = (int)d; float f = d - i;
  float x0 = b[(w - i + 1) & mask], x1 = b[(w - i) & mask];
  float x2 = b[(w - i - 1) & mask], x3 = b[(w - i - 2) & mask];
  float fm1 = f - 1.f, fm2 = f - 2.f, fp1 = f + 1.f;
  return -x0 * f * fm1 * fm2 * (1.f / 6.f) + x1 * fp1 * fm1 * fm2 * 0.5f
         - x2 * fp1 * f * fm2 * 0.5f + x3 * fp1 * f * fm1 * (1.f / 6.f);
}

/* ---------------------------------------------------------------- 2. Engine Data */
typedef struct { int n; float t[HL_MAXCV], v[HL_MAXCV]; } HlCurve;
static float hl_cv(const HlCurve *c, float t, float def) {
  if (!c->n) return def;
  if (t <= c->t[0]) return c->v[0];
  for (int i = 1; i < c->n; i++)
    if (t < c->t[i]) return c->v[i - 1] + (c->v[i] - c->v[i - 1]) * (t - c->t[i - 1]) / (c->t[i] - c->t[i - 1]);
  return c->v[c->n - 1];
}

typedef struct {
  float t, len, vel, a, b;
  float pt[HL_MAXBP], pp[HL_MAXBP], pv[HL_MAXBP];
  uint8_t pa[HL_MAXBP];
  int np, tr;
  uint32_t seed;
} HlEv;

typedef struct HlTrack HlTrack;
typedef void (*HlInst)(const HlEv *, const HlTrack *, float *, float *, int);
enum { HL_CUT = 0, HL_VOL = 1, HL_FXS = 2, HL_MOD = 3 };
enum { HL_MLP = 100, HL_MHP = 101, HL_MVOL = 102 };

struct HlTrack {
  HlInst fn; const void *p; const char *name;
  float tail, gain, pan, width;
  float rev, rev2, dly, cv;
  float duck, hp, lp, drive, irev;
  float gatel, swing, hum;
  float apan, aprate;
  int bus, sc, sch, mono; /* sch: sync channel 0..7, -1 = none; mono=1 forces width=0 */
  HlCurve c[4];
  float *L, *R;
  HL_LOCK_T lk;
  int last;
};

static HlTrack HL_TR[HL_MAXTR];
static int     NTR = 0;
static HlEv   *HL_EV = 0;
static int     HL_NEV = 0, HL_CEV = 0;
static double  SPB = 60.0 / (double)SONG_BPM;
static double  HL_DSTEP = 0.25;

static struct {
  float rt, size, damp, pre, rhp, rlp, rduck, er;
  float rt2, size2, damp2, pre2;
  float dtime, dfb, dlp, dhp, ddrive, dduck, dwid, d2r;
  float drel, dshape, dbus_drive;
  float side_hp, hp;
  float ls_f, ls_db, hs_f, hs_db, pk_f, pk_db, pk_q, pk2_f, pk2_db, pk2_q;
  float cthr, cratio, catt, crel;
  float clip, ceil, lufs, t0, t1, fade, ship_gain;
  HlCurve mlp, mhp, mvol;
  float irg, irpre, ihp, ilp;
  float *irL, *irR; int irn;
} HL_M;

#ifndef HALOCLINE_SHIP
static double      HL_TM[5];
static float       HL_MGAIN;
static float       HL_FXDB[3];
static const char *HL_TRNAMES[HL_MAXTR];
static float       HL_TRPK[HL_MAXTR], HL_TRRMS[HL_MAXTR];
static int         HL_TAILWARN[HL_MAXTR];
#endif

/* ---------------------------------------------------------------- 3. Score API */
static double hl_bars(double b) { return b * 4.0; }
static int hl_track_add(const HlTrack *t) {
  HlTrack *T = &HL_TR[NTR]; *T = *t;
  if (T->tail <= 0.f) T->tail = 1.f;
  if (T->mono) T->width = 0.f;
  else if (T->width == 0.f) T->width = 1.f;
  if (T->gatel == 0.f) T->gatel = 0.92f;
  T->last = -1;
#ifndef HALOCLINE_SHIP
  HL_TRNAMES[NTR] = T->name ? T->name : "?";
#endif
  return NTR++;
}
#define HL_TRACK(...) hl_track_add(&(HlTrack){ __VA_ARGS__ })

static HlEv *hl_ev_new(void) {
  if (HL_NEV == HL_CEV) {
    HL_CEV = HL_CEV ? HL_CEV * 2 : 2048;
    HL_EV = (HlEv *)realloc(HL_EV, sizeof(HlEv) * (size_t)HL_CEV);
  }
  HlEv *e = &HL_EV[HL_NEV++];
  memset(e, 0, sizeof *e);
  return e;
}

static HlEv *hl_note(int tr, double beat, double dur, float pitch, float vel) {
  HlTrack *T = &HL_TR[tr]; HlEv *e = hl_ev_new();
  uint32_t h = hl_hash((uint32_t)HL_NEV * 7919u + (uint32_t)tr * 131u);
  double q = beat * 4.0, sw = 0.0;
  if (fabs(q - floor(q + 0.5)) < 1e-6 && ((long)floor(q + 0.5) & 1)) sw = T->swing * 0.25;
  e->t = (float)((beat + sw) * SPB) + T->hum * 0.001f * hl_rnd(&h);
  if (e->t < 0.f) e->t = 0.f;
  e->len = (float)(dur * SPB * T->gatel);
  e->vel = hl_clampf(vel * (1.f + (T->hum > 0.f ? 0.07f * hl_rnd(&h) : 0.f)), 0.f, 1.25f);
  e->pp[0] = pitch; e->pv[0] = e->vel; e->np = 1; e->tr = tr; e->seed = h;
  T->last = HL_NEV - 1;
  return e;
}

static void hl_slide_to(int tr, double beat, double dur, float pitch, float vel, int acc) {
  HlTrack *T = &HL_TR[tr];
  if (T->last < 0) { hl_note(tr, beat, dur, pitch, vel); return; }
  HlEv *e = &HL_EV[T->last];
  if (e->np >= HL_MAXBP) { hl_note(tr, beat, dur, pitch, vel)->pa[0] = (uint8_t)acc; return; }
  float t0 = (float)(beat * SPB) - e->t;
  e->pt[e->np] = t0; e->pp[e->np] = pitch; e->pv[e->np] = vel; e->pa[e->np] = (uint8_t)acc; e->np++;
  e->len = t0 + (float)(dur * SPB * T->gatel);
}

static void hl_hit(int tr, double beat, float pitch, float vel) { hl_note(tr, beat, 0.25, pitch, vel); }

static int hl_parse_note(const char **ps, float *out) {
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

static double hl_mel(int tr, double beat, const char *s, float vel, float transpose) {
  double dur = 1.0; int slide = 0;
  while (*s) {
    while (*s == ' ' || *s == '|' || *s == '\n' || *s == '\t') s++;
    if (!*s) break;
    float ps[8]; int nn = 0, rest = 0;
    if (*s == 'r' || *s == 'R' || *s == '-') { rest = 1; s++; }
    else { while (nn < 8 && hl_parse_note(&s, &ps[nn])) { nn++; if (*s == '+') s++; else break; } }
    if (!rest && !nn) { while (*s && *s != ' ') s++; continue; }
    int acc = 0, stac = 0, sl = 0;
    for (;;) {
      if (*s == '/') { dur = strtod(s + 1, (char **)&s); }
      else if (*s == '>') { acc = 1; s++; }
      else if (*s == '~') { sl = 1; s++; }
      else if (*s == '*') { stac = 1; s++; }
      else break;
    }
    if (!rest) {
      float v = acc ? fminf(1.1f, vel * 1.28f) : vel;
      if (slide && nn == 1) hl_slide_to(tr, beat, dur, ps[0] + transpose, v, acc);
      else for (int i = 0; i < nn; i++) {
        HlEv *e = hl_note(tr, beat, stac ? dur * 0.5 : dur, ps[i] + transpose, v);
        e->pa[0] = (uint8_t)acc;
        if (sl) e->len = (float)(dur * SPB * 1.02);
      }
      if (sl && nn == 1) {
        HlEv *e = &HL_EV[HL_TR[tr].last];
        e->len = e->pt[e->np - 1] + (float)(dur * SPB * 1.02);
      }
    }
    slide = sl && !rest;
    beat += dur;
  }
  return beat;
}

static double hl_drum(int tr, double beat, int reps, const char *pat, float pitch, float vel) {
  for (int r = 0; r < reps; r++)
    for (const char *s = pat; *s; s++) {
      float v = *s == 'X' ? 1.f : *s == 'x' ? 0.75f : *s == 'o' ? 0.45f : (*s >= '1' && *s <= '9') ? (*s - '0') * 0.1f : -1.f;
      if (*s == ' ' || *s == '|') continue;
      if (v > 0.f) hl_note(tr, beat, HL_DSTEP, pitch, v * vel);
      beat += HL_DSTEP;
    }
  return beat;
}

static void hl_arp(int tr, double beat, double len, const char *notes, double step, const char *order, float vel, float gatef) {
  float ns[16]; int nn = 0; const char *s = notes;
  while (*s && nn < 16) { while (*s == ' ') s++; if (!hl_parse_note(&s, &ns[nn])) break; nn++; }
  int ix[64], oc[64], no = 0;
  for (s = order; *s && no < 64; s++)
    if (*s >= '0' && *s <= '9') { ix[no] = *s - '0'; oc[no] = 0; while (s[1] == 39) { oc[no] += 12; s++; } no++; }
  if (!nn || !no) return;
  for (int k = 0; k * step < len - 1e-6; k++) {
    int j = k % no;
    hl_note(tr, beat + k * step, step * gatef, ns[ix[j] % nn] + oc[j], vel);
  }
}

static void hl_curve(int tr, int which, const char *s) {
  HlCurve *c = tr == HL_MLP ? &HL_M.mlp : tr == HL_MHP ? &HL_M.mhp : tr == HL_MVOL ? &HL_M.mvol : &HL_TR[tr].c[which];
  while (*s && c->n < HL_MAXCV) {
    char *e; double b = strtod(s, &e); if (e == s) { s++; continue; }
    s = e; if (*s == ':') s++;
    double v = strtod(s, &e); s = e;
    c->t[c->n] = (float)(b * SPB); c->v[c->n] = (float)v; c->n++;
  }
}

static void hl_sync_pulse(int ch, double beat_start, double beats_len, float amp, int rise) {
  int k0 = (int)(beat_start * SPB * SYNC_HZ);
  int k1 = (int)((beat_start + beats_len) * SPB * SYNC_HZ);
  if (k0 < 0) k0 = 0;
  if (k1 > NSYNC) k1 = NSYNC;
  for (int k = k0; k < k1; k++) {
    float u = (float)(k - k0) / (float)(k1 - k0 + 1);
    float v = rise ? (u * u * amp) : (expf(-u * 4.5f) * amp);
    if (v > audio_sync[ch][k]) audio_sync[ch][k] = hl_clampf(v, 0.f, 1.f);
  }
}

/* ---------------------------------------------------------------- 4. Physical & Analog Instruments */
static float hl_pitch_at(const HlEv *e, float tt, float gl, int *kk) {
  int k = 0; while (k + 1 < e->np && e->pt[k + 1] <= tt) k++;
  if (kk) *kk = k;
  float tg = e->pp[k]; if (k == 0 || gl <= 0.f) return tg;
  return tg + (e->pp[k - 1] - tg) * expf(-(tt - e->pt[k]) / gl);
}
static float hl_vel_at(const HlEv *e, float tt) {
  int k = 0; while (k + 1 < e->np && e->pt[k + 1] <= tt) k++;
  return e->pv[k];
}

/* ---- VA: phase-locked psy-bass / 303 acid / tape-drifting analog ---- */
typedef struct {
  float uni, det, spread, saw, sq, pw, tri, sub, noise, o2, o2lev, hpf, ft;
  float cut, res, kt, drive, fenv, fa, fd, fs, fr;
  float a, d, s, r, acc, glide, vib, vibr, vibd, lfo, lfor, lfop, pwm;
  float sat, penv, pdec, drift, asym, phase_lock;
} HlVaP;

static void hl_i_va(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlVaP *p = (const HlVaP *)T->p; uint32_t rs = e->seed;
  int U = p->uni < 1 ? 1 : p->uni > 16 ? 16 : (int)p->uni;
  float ws = p->saw, wq = p->sq, wt = p->tri;
  if (ws == 0 && wq == 0 && wt == 0 && p->sub == 0 && p->noise == 0 && p->o2lev == 0) ws = 1.f;
  float pw0 = p->pw > 0 ? p->pw : 0.5f, ph[16], mu[16], gl[16], gr[16], dp[16], dr[16], nrm = 0.f;
  for (int u = 0; u < U; u++) {
    float x = U > 1 ? 2.f * u / (U - 1) - 1.f : 0.f;
    mu[u] = exp2f(p->det * 0.5f * x * (0.4f + 0.6f * fabsf(x)) / 12.f);
    ph[u] = p->phase_lock > 0.5f ? 0.f : hl_rnd01(&rs);
    dp[u] = hl_rnd01(&rs); dr[u] = 0.23f + 0.41f * hl_rnd01(&rs);
    float w = 1.f - 0.3f * fabsf(x), pn = U > 1 ? ((u & 1) ? 1.f : -1.f) * p->spread * (0.25f + 0.75f * fabsf(x)) : 0.f;
    gl[u] = w * sqrtf(1.f - pn); gr[u] = w * sqrtf(1.f + pn); nrm += w * w;
  }
  nrm = 1.f / sqrtf(nrm);
  float ph2 = p->phase_lock > 0.5f ? 0.f : hl_rnd01(&rs), phs = 0.f, hL = 0.f, hR = 0.f, e0 = 0.f, vcur = e->pv[0];
  float dcxL = 0.f, dcyL = 0.f, dcxR = 0.f, dcyR = 0.f, dc = 1.f - 14.f * HL_TAU / HL_FS;
  float note_dr = p->drift > 0 ? p->drift * 0.25f * hl_rnd(&rs) : 0.f;
  float twp1 = hl_rnd01(&rs), twp2 = hl_rnd01(&rs);
  HlLadder lL = {{0}}, lR = {{0}}; HlSvf sL = {0}, sR = {0}; HlDec d; hl_dec_init(&d, L, R, n);
  int ft = (int)p->ft; float res = hl_clampf(p->res, 0.f, 1.f), kL = res * 3.95f, ksv = 2.f - 1.96f * res;
  float cut0 = p->cut > 0 ? p->cut : 22000.f, drv = p->drive > 0 ? p->drive : 1.f;
  for (int i0 = 0; i0 < n * HL_OS; i0 += 16) {
    float tt = i0 * (1.f / HL_FS), tg = e->t + tt; int k;
    float pit = hl_pitch_at(e, tt, p->glide, &k) + p->penv * expf(-tt / (p->pdec + 1e-4f)) + note_dr;
    if (p->vib > 0) pit += p->vib * sinf(HL_TAU * p->vibr * tt) * hl_clampf((tt - p->vibd) * 2.f, 0.f, 1.f);
    if (p->drift > 0) pit += p->drift * (0.65f * sinf(HL_TAU * (0.41f * tg + twp1)) + 0.35f * sinf(HL_TAU * (1.13f * tg + twp2)));
    float f = hl_mtof(pit), dtb = f / HL_FS;
    float lf = sinf(HL_TAU * (p->lfor * tg / (float)SPB + p->lfop));
    float accv = e->pa[k] ? expf(-(tt - e->pt[k]) / (p->fd > 0 ? p->fd * 0.7f : 0.15f)) : 0.f;
    float fe = hl_adsr(tt, e->len, p->fa, p->fd, p->fs, p->fr);
    float co = cut0 * exp2f(p->fenv * fe + p->acc * accv + p->kt * (pit - 60.f) / 12.f + p->lfo * lf + hl_cv(&T->c[HL_CUT], tg, 0.f));
    float g = hl_gco(co, HL_FS), G = g / (1.f + g), hG = p->hpf > 0 ? hl_opG(f * p->hpf, HL_FS) : 0.f;
    float pw = hl_clampf(pw0 + p->pwm * lf, 0.05f, 0.95f), dt2 = dtb * exp2f(p->o2 / 12.f);
    vcur += (e->pv[k] - vcur) * 0.05f;
    float e1 = hl_adsr(tt + 16.f / HL_FS, e->len, p->a, p->d, p->s, p->r) * vcur * (1.f + 0.3f * accv);
    float de = (e1 - e0) * (1.f / 16.f), vmu[16];
    for (int u = 0; u < U; u++) {
      float ud = p->drift > 0 ? exp2f(p->drift * 0.45f * sinf(HL_TAU * (dr[u] * tg + dp[u])) / 12.f) : 1.f;
      vmu[u] = dtb * mu[u] * ud;
    }
    for (int j = 0; j < 16; j++) {
      float sl = 0.f, sr = 0.f;
      for (int u = 0; u < U; u++) {
        float dt = vmu[u], q = ph[u] + dt; q -= (int)q; ph[u] = q;
        float o = 0.f;
        if (ws != 0.f) o += ws * hl_saw(q, dt);
        if (wq != 0.f) o += wq * hl_sq(q, dt, pw);
        if (wt != 0.f) o += wt * (4.f * fabsf(q - 0.5f) - 1.f);
        sl += o * gl[u]; sr += o * gr[u];
      }
      sl *= nrm; sr *= nrm;
      float m = 0.f;
      if (p->o2lev != 0.f) { ph2 += dt2; ph2 -= (int)ph2; m += p->o2lev * hl_sq(ph2, dt2, 0.5f); }
      if (p->sub != 0.f) { phs += dtb * 0.5f; phs -= (int)phs; m += p->sub * sinf(HL_TAU * phs); }
      if (p->noise != 0.f) { float a = hl_rnd(&rs) * p->noise; sl += a; sr += a * 0.6f + hl_rnd(&rs) * p->noise * 0.4f; }
      sl += m; sr += m;
      if (hG > 0.f) { sl -= hl_oplp(&hL, sl, hG); sr -= hl_oplp(&hR, sr, hG); }
      if (ft == 0) { sl = hl_ladder(&lL, sl * drv, G, kL); sr = hl_ladder(&lR, sr * drv, G, kL); }
      else if (ft < 4) {
        if (p->drive > 0.f) { sl = hl_ftanh(sl * drv); sr = hl_ftanh(sr * drv); }
        sl = hl_svf(&sL, sl, g, ksv, ft - 1); sr = hl_svf(&sR, sr, g, ksv, ft - 1);
      }
      e0 += de; sl *= e0; sr *= e0;
      if (p->sat > 0.f) {
        if (p->asym > 0.f) {
          sl = hl_ftanh((sl + p->asym * sl * sl) * p->sat) / p->sat;
          sr = hl_ftanh((sr + p->asym * sr * sr) * p->sat) / p->sat;
          float yl = sl - dcxL + dc * dcyL; dcxL = sl; dcyL = yl; sl = yl;
          float yr = sr - dcxR + dc * dcyR; dcxR = sr; dcyR = yr; sr = yr;
        } else {
          sl = hl_ftanh(sl * p->sat) / p->sat; sr = hl_ftanh(sr * p->sat) / p->sat;
        }
      }
      hl_dec_push(&d, sl, sr);
    }
  }
}

/* ---- BOWED: physical wooden-body contrabass & cello ---- */
typedef struct {
  float voices, size, det, spread, bright, rosin, vib, drift, a, r, glide, sub;
} HlBowedP;

static const float HL_BOW_BODY[3][4][3] = {
  {{235.f, 4.2f, 0.85f}, {495.f, 4.5f, 0.90f}, {1120.f, 3.8f, 0.65f}, {2450.f, 3.5f, 0.35f}},
  {{128.f, 4.0f, 1.00f}, {268.f, 4.4f, 0.88f}, {590.f,  3.8f, 0.62f}, {1380.f, 3.4f, 0.30f}},
  {{68.f,  3.5f, 1.15f}, {152.f, 4.0f, 0.92f}, {335.f,  3.5f, 0.58f}, {740.f,  3.2f, 0.24f}}
};

static void hl_i_bowed(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlBowedP *p = (const HlBowedP *)T->p; uint32_t rs = e->seed;
  int V = p->voices > 0 ? (int)p->voices : 5; if (V > 10) V = 10;
  int sz = (int)hl_clampf(p->size, 0.f, 2.f);
  float det = p->det > 0 ? p->det : 14.f, br0 = p->bright > 0 ? p->bright : 1400.f;
  float ros = p->rosin > 0 ? p->rosin : 0.07f, vib = p->vib > 0 ? p->vib : 0.11f;
  float drf = p->drift > 0 ? p->drift : 0.045f, att = p->a > 0 ? p->a : 0.6f, rel = p->r > 0 ? p->r : 0.8f;
  float glt = p->glide > 0 ? p->glide : 0.14f;
  float ph[10], dv[10], vr[10], vp[10], brr[10], brp[10], gl[10], gr[10], stag[10], lpv[10] = {0};
  for (int v = 0; v < V; v++) {
    ph[v] = hl_rnd01(&rs); dv[v] = det * hl_rnd(&rs) * 0.01f;
    vr[v] = 4.3f + 1.3f * hl_rnd01(&rs); vp[v] = hl_rnd01(&rs);
    brr[v] = 0.18f + 0.38f * hl_rnd01(&rs); brp[v] = hl_rnd01(&rs);
    stag[v] = 0.08f * hl_rnd01(&rs);
    float pn = V > 1 ? (2.f * v / (V - 1) - 1.f) * p->spread : 0.f;
    gl[v] = sqrtf(1.f - pn); gr[v] = sqrtf(1.f + pn);
  }
  HlSvf bL[4] = {{0}}, bR[4] = {{0}}, rL = {0}, rR = {0};
  float bg[4], bk[4], ba[4];
  for (int k = 0; k < 4; k++) { bg[k] = hl_gco(HL_BOW_BODY[sz][k][0], HL_FS); bk[k] = 1.f / HL_BOW_BODY[sz][k][1]; ba[k] = HL_BOW_BODY[sz][k][2]; }
  float rg = hl_gco(sz == 2 ? 950.f : sz == 1 ? 1750.f : 2600.f, HL_FS);
  float phsub = 0.f, dlL = 0.f, dlR = 0.f, norm = 0.52f / sqrtf((float)V);
  HlDec d; hl_dec_init(&d, L, R, n);
  for (int i0 = 0; i0 < n * HL_OS; i0 += 32) {
    float tt = i0 * (1.f / HL_FS), tg = e->t + tt;
    float pit = hl_pitch_at(e, tt, glt, 0), vel = hl_vel_at(e, tt);
    float mod = hl_cv(&T->c[HL_MOD], tg, 0.f);
    float co = br0 * exp2f(hl_cv(&T->c[HL_CUT], tg, 0.f) + 0.35f * vel);
    float G = hl_opG(co, HL_FS), Gdir = hl_opG(co * 0.48f, HL_FS);
    float dts[10], amps[10];
    for (int v = 0; v < V; v++) {
      float tv = fmaxf(0.f, tt - stag[v]);
      float env = hl_adsr(tv, fmaxf(0.05f, e->len - stag[v]), att, 0.f, 1.f, rel) * vel;
      float vb = (vib + 0.06f * mod) * sinf(HL_TAU * (vr[v] * tt + vp[v])) * hl_clampf((tt - 0.35f) * 1.4f, 0.08f, 1.f);
      float wd = drf * sinf(HL_TAU * (brr[v] * tg + brp[v]));
      dts[v] = hl_mtof(pit + dv[v] + vb + wd) / HL_FS;
      amps[v] = env * (0.88f + 0.18f * sinf(HL_TAU * (brr[v] * 1.3f * tg + vp[v])));
    }
    float dt_sub = hl_mtof(pit) / HL_FS;
    float env_sub = hl_adsr(tt, e->len, att * 1.15f, 0.f, 1.f, rel) * vel;
    for (int j = 0; j < 32; j++) {
      float sl = 0.f, sr = 0.f;
      for (int v = 0; v < V; v++) {
        ph[v] += dts[v]; ph[v] -= (int)ph[v];
        float wv = 0.78f * hl_saw(ph[v], dts[v]) + 0.22f * sinf(HL_TAU * ph[v]);
        float g = hl_oplp(&lpv[v], wv, G) * amps[v];
        sl += g * gl[v]; sr += g * gr[v];
      }
      float n0 = hl_rnd(&rs), n1 = hl_rnd(&rs), rsc = ros * (1.f + 0.5f * mod) * env_sub * 1.6f;
      sl += hl_svf(&rL, n0 + 0.4f * n1, rg, 0.85f, 1) * rsc;
      sr += hl_svf(&rR, n0 - 0.4f * n1, rg, 0.85f, 1) * rsc;
      float bl = 0.f, br = 0.f;
      for (int k = 0; k < 4; k++) { bl += ba[k] * hl_svf(&bL[k], sl, bg[k], bk[k], 1); br += ba[k] * hl_svf(&bR[k], sr, bg[k], bk[k], 1); }
      float ol = (hl_oplp(&dlL, sl, Gdir) * 0.52f + bl * 0.48f) * norm;
      float orr = (hl_oplp(&dlR, sr, Gdir) * 0.52f + br * 0.48f) * norm;
      if (p->sub > 0.f) { phsub += dt_sub; phsub -= (int)phsub; float sb = sinf(HL_TAU * phsub) * p->sub * env_sub * 0.55f; ol += sb; orr += sb; }
      hl_dec_push(&d, ol, orr);
    }
  }
}

/* ---- FLUTE: Raja Ram breathy bamboo Bansuri ---- */
typedef struct {
  float breath, chiff, overblow, vib, vibr, vibd, glide, a, r, warm, wid;
} HlFluteP;

static void hl_i_flute(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlFluteP *p = (const HlFluteP *)T->p; uint32_t rs = e->seed;
  float att = p->a > 0 ? p->a : 0.065f, rel = p->r > 0 ? p->r : 0.24f;
  float vib = p->vib > 0 ? p->vib : 0.20f, vibr = p->vibr > 0 ? p->vibr : 5.1f;
  float vibd = p->vibd > 0 ? p->vibd : 0.20f, glt = p->glide > 0 ? p->glide : 0.065f;
  float brth = p->breath > 0 ? p->breath : 0.18f, chf = p->chiff > 0 ? p->chiff : 0.50f;
  float ovb = p->overblow > 0 ? p->overblow : 0.55f, warm = p->warm > 0 ? p->warm : 3800.f;
  float wid = hl_clampf(p->wid, 0.f, 0.55f);
  float ph = 0.f, vph = hl_rnd01(&rs), dph = hl_rnd01(&rs), lpL = 0.f, lpR = 0.f, pinkL = 0.f, pinkR = 0.f;
  HlSvf colL = {0}, colR = {0}, edgL = {0}, edgR = {0}, b1L = {0}, b1R = {0}, b2L = {0}, b2R = {0};
  float gb1 = hl_gco(840.f, HL_FS), gb2 = hl_gco(2150.f, HL_FS);
  HlDec d; hl_dec_init(&d, L, R, n);
  for (int i0 = 0; i0 < n * HL_OS; i0 += 16) {
    float tt = i0 * (1.f / HL_FS), tg = e->t + tt; int k = 0;
    float pit = hl_pitch_at(e, tt, glt, &k), vel = hl_vel_at(e, tt);
    float mod = hl_cv(&T->c[HL_MOD], tg, 0.f), cmod = exp2f(hl_cv(&T->c[HL_CUT], tg, 0.f));
    float scoop = (k == 0) ? -0.15f * expf(-tt / 0.032f) : 0.f;
    float ve = hl_clampf((tt - vibd) * 2.8f, 0.f, 1.f);
    float vb = (vib + 0.08f * mod) * sinf(HL_TAU * (vibr * tt + vph)) * ve;
    float dr = 0.045f * sinf(HL_TAU * (0.67f * tg + dph));
    float f = hl_mtof(pit + scoop + vb + dr), dt = f / HL_FS;
    float pres = hl_adsr(tt, e->len, att, 0.16f, 0.85f, rel) * vel;
    pres *= (1.f + 0.055f * sinf(HL_TAU * (vibr * tt + vph + 0.18f)) * ve);
    float chiff_env = expf(-tt / 0.042f) * (1.f - expf(-tt / 0.0045f)) * vel;
    float drv = hl_clampf((0.30f + ovb * (0.42f + 0.78f * pres)) * (1.f + 0.35f * mod), 0.15f, 1.65f);
    float gcol = hl_gco(hl_clampf(f, 80.f, 12000.f), HL_FS);
    float gedg = hl_gco(hl_clampf(f * 3.05f * cmod, 1200.f, 8200.f), HL_FS);
    float Glp = hl_opG(hl_clampf(warm * cmod * (0.78f + 0.35f * pres), 600.f, 14000.f), HL_FS);
    for (int j = 0; j < 16; j++) {
      ph += dt; ph -= (int)ph;
      float s1 = sinf(HL_TAU * ph), s2 = sinf(2.f * HL_TAU * ph + 0.22f);
      float s3 = sinf(3.f * HL_TAU * ph - 0.12f), s4 = sinf(4.f * HL_TAU * ph);
      float jet = s1 + 0.33f * drv * s2 + 0.13f * drv * drv * s3 + 0.038f * drv * drv * s4;
      jet = hl_ftanh(jet * (0.85f + 0.30f * drv)) * pres * 0.72f;
      float w0 = hl_rnd(&rs), w1 = hl_rnd(&rs);
      pinkL = pinkL * 0.84f + (w0 + wid * w1) * 0.32f;
      pinkR = pinkR * 0.84f + (w0 - wid * w1) * 0.32f;
      float al = hl_svf(&colL, pinkL, gcol, 0.14f, 1) * (brth * 0.95f * pres + chf * 0.45f * chiff_env)
               + hl_svf(&edgL, pinkL, gedg, 0.72f, 1) * (brth * 0.42f * pres + chf * 0.75f * chiff_env);
      float ar = hl_svf(&colR, pinkR, gcol, 0.14f, 1) * (brth * 0.95f * pres + chf * 0.45f * chiff_env)
               + hl_svf(&edgR, pinkR, gedg, 0.72f, 1) * (brth * 0.42f * pres + chf * 0.75f * chiff_env);
      float xl = jet + al, xr = jet + ar;
      float bl = 0.24f * hl_svf(&b1L, xl, gb1, 0.45f, 1) + 0.14f * hl_svf(&b2L, xl, gb2, 0.40f, 1);
      float br = 0.24f * hl_svf(&b1R, xr, gb1, 0.45f, 1) + 0.14f * hl_svf(&b2R, xr, gb2, 0.40f, 1);
      hl_dec_push(&d, hl_oplp(&lpL, xl * 0.80f + bl, Glp), hl_oplp(&lpR, xr * 0.80f + br, Glp));
    }
  }
}

/* ---- DIDG: circular-breathing didgeridoo / Shpongle vocal-tract formant reed ---- */
typedef struct {
  float buzz, f1a, f1b, f2a, f2b, f3, q, lfor, lfo2r, sub, a, r, glide, wid, sat;
} HlDidgP;

static void hl_i_didg(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlDidgP *p = (const HlDidgP *)T->p; uint32_t rs = e->seed;
  float ph = 0.f, phs = 0.f, lph1 = hl_rnd01(&rs) * 0.15f, lph2 = hl_rnd01(&rs) * 0.25f;
  float att = p->a > 0 ? p->a : 0.18f, rel = p->r > 0 ? p->r : 0.35f;
  float buz = p->buzz > 0 ? p->buzz : 2.2f, kq = 1.f / (p->q > 0 ? p->q : 6.0f);
  float wid = hl_clampf(p->wid, 0.f, 0.85f), f3 = p->f3 > 0 ? p->f3 : 2650.f;
  HlSvf s1L = {0}, s1R = {0}, s2L = {0}, s2R = {0}, s3L = {0}, s3R = {0};
  HlDec d; hl_dec_init(&d, L, R, n);
  for (int i0 = 0; i0 < n * HL_OS; i0 += 16) {
    float tt = i0 * (1.f / HL_FS), tg = e->t + tt;
    float pit = hl_pitch_at(e, tt, p->glide > 0 ? p->glide : 0.06f, 0);
    float f = hl_mtof(pit), dt = f / HL_FS;
    float env = hl_adsr(tt, e->len, att, 0.f, 1.f, rel) * hl_vel_at(e, tt);
    float mod = hl_cv(&T->c[HL_MOD], tg, 0.f), cmod = exp2f(hl_cv(&T->c[HL_CUT], tg, 0.f));
    float l1 = 0.5f - 0.5f * cosf(HL_TAU * (p->lfor * tg / (float)SPB + lph1));
    float l2 = 0.5f - 0.5f * cosf(HL_TAU * (p->lfo2r * tg / (float)SPB + lph2));
    float u1 = hl_clampf(l1 * 0.72f + l2 * 0.28f + 0.35f * mod, 0.f, 1.f);
    float u2 = hl_clampf(l2 * 0.65f + (1.f - l1) * 0.35f + 0.35f * mod, 0.f, 1.f);
    float f1 = (p->f1a + (p->f1b - p->f1a) * u1) * cmod;
    float f2 = (p->f2a + (p->f2b - p->f2a) * u2) * cmod;
    float det = 1.f + 0.065f * wid;
    float g1L = hl_gco(f1 / det, HL_FS), g1R = hl_gco(f1 * det, HL_FS);
    float g2L = hl_gco(f2 * det, HL_FS), g2R = hl_gco(f2 / det, HL_FS);
    float g3L = hl_gco(f3 * cmod / det, HL_FS), g3R = hl_gco(f3 * cmod * det, HL_FS);
    float bp = 0.82f + 0.26f * l2;
    for (int j = 0; j < 16; j++) {
      ph += dt; ph -= (int)ph; phs += dt; phs -= (int)phs;
      float reed = hl_ftanh((hl_saw(ph, dt) + 0.62f * hl_sq(ph, dt, 0.20f) + 0.06f * hl_rnd(&rs)) * buz) / buz;
      float fl = 1.15f * hl_svf(&s1L, reed, g1L, kq, 1) + 0.90f * hl_svf(&s2L, reed, g2L, kq * 0.9f, 1) + 0.38f * hl_svf(&s3L, reed, g3L, kq * 1.1f, 1);
      float fr = 1.15f * hl_svf(&s1R, reed, g1R, kq, 1) + 0.90f * hl_svf(&s2R, reed, g2R, kq * 0.9f, 1) + 0.38f * hl_svf(&s3R, reed, g3R, kq * 1.1f, 1);
      float sb = p->sub * sinf(HL_TAU * phs);
      float ol = (fl * bp + sb) * env * 0.55f, orr = (fr * bp + sb) * env * 0.55f;
      if (p->sat > 0.f) { ol = hl_ftanh(ol * p->sat) / p->sat; orr = hl_ftanh(orr * p->sat) / p->sat; }
      hl_dec_push(&d, ol, orr);
    }
  }
}

/* ---- KICK / SNARE / HAT ---- */
typedef struct { float f1, a1, t1, a2, t2, hold, dec, drive, click, tone, sub, sdec, noise, ndec, nbp; } HlKickP;
static void hl_i_kick(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlKickP *p = (const HlKickP *)T->p; uint32_t rs = e->seed; HlDec d; hl_dec_init(&d, L, R, n);
  float f1 = e->pp[0] > 0 ? hl_mtof(e->pp[0]) : p->f1, ph = 0.f, phs = 0.25f, lp = 0.f, np = 0.f;
  float tone_hz = (p->tone > 0 ? p->tone : 8000.f) * exp2f(hl_cv(&T->c[HL_CUT], e->t, 0.f));
  float tc = hl_opG(hl_clampf(tone_hz, 80.f, 20000.f), HL_FS);
  float drv = p->drive > 0 ? p->drive : 1.f, nd = 1.f / hl_ftanh(drv);
  float gb = hl_gco(p->nbp > 0 ? p->nbp : 900.f, HL_FS); HlSvf sv = {0};
  for (int i = 0; i < n * HL_OS; i++) {
    float t = i * (1.f / HL_FS);
    float f = f1 + p->a1 * expf(-t / (p->t1 + 1e-5f)) + p->a2 * expf(-t / (p->t2 + 1e-5f));
    ph += f / HL_FS; ph -= (int)ph;
    float env = t < p->hold ? 1.f : expf(-(t - p->hold) / p->dec);
    float x = hl_ftanh(sinf(HL_TAU * ph) * env * drv) * nd;
    if (p->sub > 0.f) { phs += f1 / HL_FS; phs -= (int)phs; x += p->sub * sinf(HL_TAU * phs) * expf(-t / (p->sdec + 1e-3f)) * (1.f - expf(-t / 0.02f)); }
    float nz = hl_rnd(&rs);
    if (p->click > 0.f) x += p->click * (nz - np) * expf(-t / 0.0012f);
    if (p->noise > 0.f) x += p->noise * hl_svf(&sv, nz, gb, 1.2f, 1) * expf(-t / (p->ndec + 1e-4f));
    np = nz;
    x = hl_oplp(&lp, x, tc) * e->vel;
    hl_dec_push(&d, x, x);
  }
}

typedef struct { float f0, bend, bdec, body, ndec, noise, nbp, nq, nhp, sizz, sdec, claps, cgap, cdec, drive, tone, wid; } HlSnareP;
static void hl_i_snare(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlSnareP *p = (const HlSnareP *)T->p; uint32_t rs = e->seed; HlDec d; hl_dec_init(&d, L, R, n);
  float ph1 = 0.f, ph2 = 0.f, lpl = 0.f, lpr = 0.f, f0 = p->f0 > 0 ? p->f0 : 185.f;
  if (e->pp[0] > 0) f0 *= hl_mtof(e->pp[0]) / hl_mtof(60.f);
  HlSvf bl = {0}, br = {0}, hl = {0}, hr = {0};
  float cmod = exp2f(hl_cv(&T->c[HL_CUT], e->t, 0.f));
  float gb = hl_gco(hl_clampf((p->nbp > 0 ? p->nbp : 3000.f) * cmod, 200.f, 18000.f), HL_FS);
  float kb = 1.f / (p->nq > 0 ? p->nq : 0.7f), gh = hl_gco(p->nhp > 0 ? p->nhp : 7000.f, HL_FS);
  float tc = hl_opG(hl_clampf((p->tone > 0 ? p->tone : 16000.f) * cmod, 300.f, 20000.f), HL_FS);
  float drv = p->drive > 0 ? p->drive : 1.f, nd = 1.f / hl_ftanh(drv), w = p->wid > 0 ? p->wid : 0.3f;
  int nc = (int)p->claps;
  for (int i = 0; i < n * HL_OS; i++) {
    float t = i * (1.f / HL_FS);
    float f = f0 * (1.f + p->bend * expf(-t / 0.012f));
    ph1 += f / HL_FS; ph1 -= (int)ph1; ph2 += f * 1.593f / HL_FS; ph2 -= (int)ph2;
    float b = (sinf(HL_TAU * ph1) + 0.45f * sinf(HL_TAU * ph2)) * expf(-t / (p->bdec + 1e-4f)) * p->body;
    float env;
    if (nc > 0) {
      env = 0.f;
      for (int k = 0; k < nc; k++) { float tk = t - k * p->cgap; if (tk >= 0.f) env += k < nc - 1 ? expf(-tk / p->cdec) : expf(-tk / p->ndec); }
    } else env = expf(-t / (p->ndec + 1e-4f));
    env *= 1.f - expf(-t / 0.0004f);
    float n0 = hl_rnd(&rs), n1 = hl_rnd(&rs), nl = n0 + w * n1, nr = n0 - w * n1;
    float sl = hl_svf(&bl, nl, gb, kb, 1) * env * p->noise, sr = hl_svf(&br, nr, gb, kb, 1) * env * p->noise;
    if (p->sizz > 0.f) { float se = expf(-t / (p->sdec + 1e-4f)) * p->sizz; sl += hl_svf(&hl, nl, gh, 1.4f, 2) * se; sr += hl_svf(&hr, nr, gh, 1.4f, 2) * se; }
    sl = hl_oplp(&lpl, hl_ftanh((sl + b) * drv) * nd, tc) * e->vel;
    sr = hl_oplp(&lpr, hl_ftanh((sr + b) * drv) * nd, tc) * e->vel;
    hl_dec_push(&d, sl, sr);
  }
}

typedef struct { float base, dec, bp, q, hp, noise, metal, att, wid; } HlHatP;
static const float HL_HR6[6] = {1.f, 1.4827f, 1.8003f, 2.5461f, 2.6303f, 3.8968f};
static void hl_i_hat(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlHatP *p = (const HlHatP *)T->p; uint32_t rs = e->seed; HlDec d; hl_dec_init(&d, L, R, n);
  float base = (p->base > 0 ? p->base : 420.f) * (e->pp[0] > 0 ? hl_mtof(e->pp[0]) / 440.f : 1.f), ph[6], dt[6];
  for (int k = 0; k < 6; k++) { ph[k] = hl_rnd01(&rs); dt[k] = base * HL_HR6[k] / HL_FS; }
  float mt = p->metal, nz = p->noise; if (mt == 0 && nz == 0) { mt = 1.f; nz = 0.3f; }
  float cmod = exp2f(hl_cv(&T->c[HL_CUT], e->t, 0.f));
  float gb = hl_gco(hl_clampf((p->bp > 0 ? p->bp : 10000.f) * cmod, 800.f, 19000.f), HL_FS);
  float kb = 1.f / (p->q > 0 ? p->q : 1.2f);
  float gh = hl_gco(hl_clampf((p->hp > 0 ? p->hp : 7000.f) * hl_clampf(cmod, 0.5f, 1.5f), 500.f, 16000.f), HL_FS);
  float dec = p->dec * (e->b > 0 ? e->b : 1.f), w = p->wid;
  HlSvf b1 = {0}, b2 = {0}, h1 = {0}, h2 = {0};
  for (int i = 0; i < n * HL_OS; i++) {
    float t = i * (1.f / HL_FS), m = 0.f;
    for (int k = 0; k < 6; k++) { ph[k] += dt[k]; ph[k] -= (int)ph[k]; m += hl_sq(ph[k], dt[k], 0.5f); }
    m *= mt * (1.f / 6.f);
    float n0 = hl_rnd(&rs), n1 = hl_rnd(&rs);
    float xl = m + nz * (n0 + w * n1), xr = m + nz * (n0 - w * n1);
    float env = expf(-t / dec) * (p->att > 0 ? 1.f - expf(-t / p->att) : 1.f - expf(-t / 0.0002f));
    xl = hl_svf(&h1, hl_svf(&b1, xl, gb, kb, 1), gh, 1.3f, 2) * env * e->vel * 4.f;
    xr = hl_svf(&h2, hl_svf(&b2, xr, gb, kb, 1), gh, 1.3f, 2) * env * e->vel * 4.f;
    hl_dec_push(&d, xl, xr);
  }
}

/* ---- MODAL: Tabla, Singing Bowl, Underwater Glass, Bell, Gamelan ---- */
typedef struct {
  float set, nm, dec, slope, bright, hard, inh, beat, wid, bow, bowa, trem, tremr, jit, damp, pdrop, ptime;
} HlModalP;
static const float HL_MS_BELL[12]  = {0.25f, 0.5f, 0.5915f, 0.753f, 1, 1.257f, 1.331f, 1.5055f, 2.083f, 2.7165f, 3.398f, 4.1075f};
static const float HL_MA_BELL[12]  = {0.5f, 0.8f, 0.7f, 0.45f, 1, 0.45f, 0.35f, 0.3f, 0.3f, 0.2f, 0.15f, 0.1f};
static const float HL_MS_GLASS[6]  = {1, 2.32f, 4.25f, 6.63f, 9.38f, 12.6f};
static const float HL_MS_GAM[7]    = {1, 2.61f, 2.94f, 4.86f, 5.47f, 7.83f, 10.9f};
static const float HL_MS_BOWL[6]   = {1, 2.71f, 5.03f, 7.98f, 11.6f, 15.8f};
static const float HL_MS_TABLA[7]  = {1, 2.01f, 2.99f, 4.02f, 5.03f, 5.96f, 7.1f};

static void hl_i_modal(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlModalP *p = (const HlModalP *)T->p; uint32_t rs = e->seed;
  float rat[64], amp[64]; int nm = 0, set = (int)p->set;
  const float *tab = 0, *at = 0; int tn = 0;
  switch (set) {
  case 0: tab = HL_MS_BELL; at = HL_MA_BELL; tn = 12; break;
  case 2: tab = HL_MS_GLASS; tn = 6; break;
  case 5: tab = HL_MS_GAM; tn = 7; break;
  case 6: tab = HL_MS_BOWL; tn = 6; break;
  case 8: tab = HL_MS_TABLA; tn = 7; break;
  default: tab = HL_MS_GLASS; tn = 6; break;
  }
  for (int k = 0; k < tn; k++) { rat[nm] = tab[k]; amp[nm] = at ? at[k] : 1.f; nm++; }
  float f0 = hl_mtof(e->pp[0]), W = (p->hard > 0 ? p->hard : 0.001f) * (1.4f - 0.5f * e->vel);
  int wn = (int)(W * HL_SR) + 1; if (wn < 1) wn = 1;
  int twin = p->beat > 0, NM = 0;
  float pr[64], pi[64], rad0[64], wbase[64], yr[64], yi[64], gL[64], gR[64], nb[64], dmp[64];
  double ssum = 0.0;
  for (int k = 0; k < nm; k++) {
    float r = powf(rat[k], 1.f + p->inh) * (1.f + p->jit * hl_rnd(&rs));
    for (int t2 = 0; t2 <= twin; t2++) {
      float f = f0 * r + (t2 ? p->beat * (0.7f + 0.6f * hl_rnd01(&rs)) : 0.f);
      if (f > 0.45f * HL_SR || f < 15.f) continue;
      float td = p->dec * powf(r, -p->slope); if (set == 0 && k == 0) td *= 1.6f;
      float a = amp[k] * powf(r, -p->bright), rad = expf(-1.f / (td * HL_SR));
      float ws = p->wid * hl_rnd(&rs), side = twin ? (t2 ? 0.6f : -0.6f) : 0.f;
      rad0[NM] = rad; wbase[NM] = HL_TAU * f / HL_SR;
      pr[NM] = rad * cosf(wbase[NM]); pi[NM] = rad * sinf(wbase[NM]);
      yr[NM] = yi[NM] = 0.f; gL[NM] = a * (1.f - ws) * (1.f - side); gR[NM] = a * (1.f + ws) * (1.f + side);
      nb[NM] = sqrtf(1.f - rad * rad);
      dmp[NM] = p->damp > 0 && p->damp < td ? expf(-1.f / (p->damp * HL_SR)) / rad : 1.f;
      ssum += (double)a * a; NM++;
    }
  }
  float nrm = ssum > 0 ? 1.f / sqrtf((float)ssum) : 1.f, bl = 0.f, pd = p->pdrop;
  float ptc = p->ptime > 0 ? p->ptime : 0.03f;
  if (pd != 0.f) for (int k = 0; k < NM; k++) {
    float rr = sqrtf(pr[k] * pr[k] + pi[k] * pi[k]), w = fminf(atan2f(pi[k], pr[k]) * exp2f(pd / 12.f), HL_PI * 0.9f);
    pr[k] = rr * cosf(w); pi[k] = rr * sinf(w);
  }
  for (int i = 0; i < n; i++) {
    float t = i * (1.f / HL_SR);
    float x = i < wn ? sinf(HL_PI * (i + 0.5f) / wn) * (0.5f * HL_PI / wn) : 0.f, xb = 0.f;
    if (p->bow > 0.f) { float be = hl_adsr(t, e->len, p->bowa, 0.f, 1.f, 0.5f); bl += (hl_rnd(&rs) - bl) * 0.5f; xb = bl * be * p->bow; }
    if (i == (int)(e->len * HL_SR) + 1) for (int k = 0; k < NM; k++) if (dmp[k] != 1.f) { pr[k] *= dmp[k]; pi[k] *= dmp[k]; rad0[k] *= dmp[k]; }
    if (pd != 0.f && i > 0 && t < 6.f * ptc && (i & 31) == 0) {
      float s = exp2f(pd / 12.f * (expf(-t / ptc) - expf(-(t - 32.f / HL_SR) / ptc)));
      for (int k = 0; k < NM; k++) { float rr = sqrtf(pr[k] * pr[k] + pi[k] * pi[k]), w = atan2f(pi[k], pr[k]) * s; pr[k] = rr * cosf(w); pi[k] = rr * sinf(w); }
    } else if (e->np > 1 && (i & 31) == 0) {
      float ratio = hl_mtof(hl_pitch_at(e, t, 0.35f, 0)) / f0;
      for (int k = 0; k < NM; k++) { float w = fminf(wbase[k] * ratio, HL_PI * 0.92f); pr[k] = rad0[k] * cosf(w); pi[k] = rad0[k] * sinf(w); }
    }
    float ol = 0.f, orr = 0.f;
    for (int k = 0; k < NM; k++) {
      float in = x + nb[k] * xb, a = yr[k], b = yi[k];
      yr[k] = pr[k] * a - pi[k] * b + in; yi[k] = pr[k] * b + pi[k] * a;
      ol += gL[k] * yi[k]; orr += gR[k] * yi[k];
    }
    float g = 0.4f * nrm * e->vel;
    L[i] += ol * g; R[i] += orr * g;
  }
}

/* ---- STRING: physical waveguide Sitar (jawari buzz), Oud, Harp ---- */
typedef struct { float t60, bright, pick, disp, body, bodyg, buzz, det, hammer, damp, exc; } HlStrP;
static const float HL_BODY[5][6][3] = {
  {{98, 12, 1}, {204, 18, .8f}, {390, 14, .5f}, {580, 10, .35f}, {1100, 8, .25f}, {2300, 6, .15f}},
  {{85, 10, 1}, {172, 14, .9f}, {290, 12, .6f}, {520, 9, .4f}, {900, 7, .3f}, {1800, 5, .15f}},
  {{60, 4, .6f}, {120, 5, .6f}, {250, 6, .5f}, {500, 6, .4f}, {1000, 5, .3f}, {2000, 4, .2f}},
  {{140, 15, 1}, {330, 20, .8f}, {700, 18, .7f}, {1500, 12, .6f}, {3000, 10, .4f}, {5200, 8, .25f}},
  {{250, 20, 1}, {520, 15, .6f}, {1300, 10, .4f}, {2600, 8, .3f}, {4500, 6, .2f}, {7000, 5, .1f}}
};
static float hl_pd_lp(float c, float w) { return atan2f(c * sinf(w), 1.f - c * cosf(w)) / w; }
static float hl_pd_ap(float a, float w) {
  float ph = atan2f(-sinf(w), a + cosf(w)) - atan2f(-a * sinf(w), 1.f + a * sinf(w));
  if (ph > 0.f) ph -= HL_TAU;
  return -ph / w;
}
static void hl_i_string(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlStrP *p = (const HlStrP *)T->p; uint32_t rs = e->seed;
  enum { SZ = 8192, MK = SZ - 1, ND = 3 };
  float *buf = (float *)calloc(2 * SZ, sizeof(float));
  float br = p->bright > 0 ? p->bright : 0.5f, t60 = p->t60 > 0 ? p->t60 : 3.f;
  float pick = (p->pick > 0 ? p->pick : 0.2f) * (1.f + 0.14f * hl_rnd(&rs));
  float bg = p->body > 0 ? (p->bodyg > 0 ? p->bodyg : 0.5f) : 0.f, ad = -hl_clampf(p->disp, 0.f, 0.95f);
  int bt = (int)p->body - 1;
  float lps[2] = {0}, aps[2][ND][2] = {{{0}}}, dcx[2] = {0}, dcy[2] = {0};
  HlSvf bs[2][6]; memset(bs, 0, sizeof bs);
  float bg6[6], bk6[6];
  if (bt >= 0) for (int k = 0; k < 6; k++) { bg6[k] = hl_gco(HL_BODY[bt][k][0], HL_FS); bk6[k] = 1.f / HL_BODY[bt][k][1]; }
  float f0 = hl_mtof(e->pp[0]); int P = (int)(HL_FS / f0); if (P > SZ / 2) P = SZ / 2;
  float *ex = (float *)calloc((size_t)(2 * P + 8), sizeof(float));
  float ef = p->exc > 0 ? p->exc : 2000.f + 8000.f * e->vel, eG = hl_opG(ef, HL_FS), es = 0.f;
  for (int i = 0; i < P; i++) ex[i] = hl_oplp(&es, hl_rnd(&rs), eG);
  int pp = (int)(pick * P) + 1;
  for (int i = 2 * P + 7; i >= pp; i--) ex[i] -= ex[i - pp];
  int EXN = P + pp; float mx = 0.f;
  for (int i = 0; i < EXN; i++) mx = fmaxf(mx, fabsf(ex[i]));
  if (mx > 0.f) for (int i = 0; i < EXN; i++) ex[i] *= e->vel / mx;
  HlDec d; hl_dec_init(&d, L, R, n);
  int w = 0, gate = (int)(e->len * HL_FS);
  float Dr[2] = {0}, gg[2] = {0}, c = 0.f, rel = p->damp > 0 ? p->damp : 0.f, dc = 1.f - 20.f * HL_TAU / HL_FS;
  for (int i = 0; i < n * HL_OS; i++) {
    if ((i & 15) == 0) {
      float tt = i * (1.f / HL_FS), pit = hl_pitch_at(e, tt, 0.012f, 0);
      for (int s = 0; s < 2; s++) {
        float f = hl_mtof(pit + (s ? 0.5f : -0.5f) * p->det * 0.01f), wv = HL_TAU * f / HL_FS;
        float fl = fminf(f * exp2f(1.f + br * 6.8f), 0.45f * HL_FS);
        c = expf(-HL_TAU * fl / HL_FS);
        Dr[s] = fmaxf(HL_FS / f - hl_pd_lp(c, wv) - ND * hl_pd_ap(ad, wv), 2.f);
        float hm = (1.f - c) / sqrtf(1.f - 2.f * c * cosf(wv) + c * c);
        float tdec = (i > gate && rel > 0.f) ? fminf(t60, rel) : t60;
        gg[s] = powf(10.f, -3.f / (f * tdec)) / hm;
      }
    }
    float xin = i < EXN ? ex[i] : 0.f, out[2];
    for (int s = 0; s < 2; s++) {
      float *b = buf + s * SZ;
      float x = hl_lag4(b, MK, w - 1, Dr[s] - 1.f);
      lps[s] = (1.f - c) * x + c * lps[s]; x = lps[s] * gg[s];
      for (int k = 0; k < ND; k++) { float y = ad * x + aps[s][k][0] - ad * aps[s][k][1]; aps[s][k][0] = x; aps[s][k][1] = y; x = y; }
      if (p->buzz > 0.f) { float th = 0.25f * (1.f - p->buzz) * e->vel; if (x < -th) x = -th + (x + th) * 0.15f; }
      float y = x - dcx[s] + dc * dcy[s]; dcx[s] = x; dcy[s] = y; x = y;
      b[w & MK] = x + xin * (s ? 0.96f : 1.f);
      float o = x;
      if (bt >= 0) {
        float bsum = 0.f;
        for (int k = 0; k < 6; k++) bsum += HL_BODY[bt][k][2] * hl_svf(&bs[s][k], x, bg6[k], bk6[k], 1);
        o = x * (1.f - bg) + bsum * bg * 0.85f;
      }
      out[s] = o;
    }
    w++;
    hl_dec_push(&d, out[0] * 2.5f, out[1] * 2.5f);
  }
  free(buf); free(ex);
}

/* ---- CHOIR: 10-voice 5-formant vowel-morphing choir ---- */
typedef struct { float voices, v0, v1, vt, breath, vib, a, r, low, spread, bright, det; } HlChoirP;
static const short HL_FMT[2][5][5][3] = {
  {{{800, 0, 80}, {1150, -4, 90}, {2800, -20, 120}, {3500, -36, 130}, {4950, -60, 140}},
   {{400, 0, 60}, {1600, -24, 80}, {2700, -30, 120}, {3300, -35, 150}, {4950, -60, 200}},
   {{350, 0, 50}, {1700, -20, 100}, {2700, -30, 120}, {3700, -36, 150}, {4950, -60, 200}},
   {{450, 0, 70}, {800, -9, 80}, {2830, -16, 100}, {3500, -28, 130}, {4950, -55, 135}},
   {{325, 0, 50}, {700, -12, 60}, {2530, -30, 170}, {3500, -40, 180}, {4950, -64, 200}}},
  {{{650, 0, 80}, {1080, -6, 90}, {2650, -7, 120}, {2900, -8, 130}, {3250, -22, 140}},
   {{400, 0, 70}, {1700, -14, 80}, {2600, -12, 100}, {3200, -14, 120}, {3580, -20, 120}},
   {{290, 0, 40}, {1870, -15, 90}, {2800, -18, 100}, {3250, -20, 120}, {3540, -30, 120}},
   {{400, 0, 40}, {800, -10, 80}, {2600, -12, 100}, {2800, -12, 120}, {3000, -26, 120}},
   {{350, 0, 40}, {600, -20, 60}, {2700, -17, 100}, {2900, -14, 120}, {3300, -26, 120}}}
};
static void hl_i_choir(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlChoirP *p = (const HlChoirP *)T->p; uint32_t rs = e->seed;
  int V = p->voices > 0 ? (int)p->voices : 6; if (V > 12) V = 12;
  float ph[12], dv[12], vr[12], vp[12], gl[12], gr[12], lr[12], lp[12], glp[12] = {0};
  float vib = p->vib > 0 ? p->vib : 0.25f, det = p->det > 0 ? p->det : 10.f, br = p->bright > 0 ? p->bright : 1000.f;
  float att = p->a > 0 ? p->a : 0.4f, rel = p->r > 0 ? p->r : 0.5f, bth = p->breath > 0 ? p->breath : 0.08f;
  int set = p->low > 0.5f;
  for (int v = 0; v < V; v++) {
    ph[v] = hl_rnd01(&rs); dv[v] = det * hl_rnd(&rs) * 0.01f; vr[v] = 4.6f + 1.3f * hl_rnd01(&rs); vp[v] = hl_rnd01(&rs);
    float pn = V > 1 ? (2.f * v / (V - 1) - 1.f) * p->spread : 0.f;
    gl[v] = sqrtf(1.f - pn); gr[v] = sqrtf(1.f + pn); lr[v] = 0.2f + 0.5f * hl_rnd01(&rs); lp[v] = hl_rnd01(&rs);
  }
  float G = hl_opG(br, HL_FS); HlSvf fl[5], fr[5]; memset(fl, 0, sizeof fl); memset(fr, 0, sizeof fr);
  float fg[5], fk[5], fa[5], sc = 2.5f / sqrtf((float)V);
  HlDec d; hl_dec_init(&d, L, R, n);
  for (int i0 = 0; i0 < n * HL_OS; i0 += 32) {
    float tt = i0 * (1.f / HL_FS), tg = e->t + tt;
    float vw = hl_clampf(p->v0 + (p->v1 - p->v0) * hl_clampf(p->vt > 0 ? tt / p->vt : 1.f, 0.f, 1.f) + hl_cv(&T->c[HL_MOD], tg, 0.f), 0.f, 4.f);
    int a = (int)vw; if (a > 3) a = 3; float u = vw - a;
    for (int k = 0; k < 5; k++) {
      float f = HL_FMT[set][a][k][0] * (1.f - u) + HL_FMT[set][a + 1][k][0] * u;
      float db = HL_FMT[set][a][k][1] * (1.f - u) + HL_FMT[set][a + 1][k][1] * u;
      float bw = HL_FMT[set][a][k][2] * (1.f - u) + HL_FMT[set][a + 1][k][2] * u;
      fg[k] = hl_gco(f, HL_FS); fk[k] = bw / f; fa[k] = dbl(db);
    }
    float env = hl_adsr(tt, e->len, att, 0.f, 1.f, rel) * hl_vel_at(e, tt), pit = hl_pitch_at(e, tt, 0.12f, 0);
    float dts[12], amps[12];
    for (int v = 0; v < V; v++) {
      float vb = vib * sinf(HL_TAU * (vr[v] * tt + vp[v])) * hl_clampf((tt - 0.3f) * 1.5f, 0.15f, 1.f);
      dts[v] = hl_mtof(pit + dv[v] + vb) / HL_FS;
      amps[v] = env * (1.f + 0.15f * sinf(HL_TAU * (lr[v] * tt + lp[v])));
    }
    for (int j = 0; j < 32; j++) {
      float sl = 0.f, sr = 0.f;
      for (int v = 0; v < V; v++) {
        ph[v] += dts[v]; ph[v] -= (int)ph[v];
        float g = hl_oplp(&glp[v], hl_saw(ph[v], dts[v]), G) * amps[v];
        sl += g * gl[v]; sr += g * gr[v];
      }
      float nb = hl_rnd(&rs) * bth * env * 3.f; sl += nb; sr += nb;
      float ol = 0.f, orr = 0.f;
      for (int k = 0; k < 5; k++) { ol += fa[k] * hl_svf(&fl[k], sl, fg[k], fk[k], 1); orr += fa[k] * hl_svf(&fr[k], sr, fg[k], fk[k], 1); }
      hl_dec_push(&d, ol * sc, orr * sc);
    }
  }
}

/* ---- FM: 2-op FM + wavefolder + dual vowel-formant + ladder (liquid squelches & Goa zaps) ---- */
typedef struct {
  float ratio, idx, idec, isus, fb, r2, i2, i2dec, lfoi, lfor, fold, foldl;
  float f1a, f1b, f2a, f2b, fq, fmix, cut, res, drive, a, d, s, r, det, sub, glide, sat, lfoc;
} HlFmP;
static void hl_i_fm(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlFmP *p = (const HlFmP *)T->p;
  int st = p->det > 0 ? 2 : 1;
  float pc[2] = {0, 0.3f}, pm[2] = {0, 0}, pm2[2] = {0, 0}, mp[2] = {0, 0}, psub = 0.f;
  HlSvf f1[2] = {{0}}, f2[2] = {{0}}; HlLadder ld[2] = {{{0}}};
  float ratio = p->ratio > 0 ? p->ratio : 1.f, e0 = 0.f, fq = 1.f / (p->fq > 0 ? p->fq : 4.f);
  HlDec d; hl_dec_init(&d, L, R, n);
  for (int i0 = 0; i0 < n * HL_OS; i0 += 16) {
    float tt = i0 * (1.f / HL_FS), tg = e->t + tt, pit = hl_pitch_at(e, tt, p->glide, 0), f = hl_mtof(pit);
    float l = 0.5f - 0.5f * cosf(HL_TAU * p->lfor * tt / (float)SPB);
    float I = p->idx * (p->isus + (1.f - p->isus) * expf(-tt / (p->idec + 1e-4f))) + p->lfoi * l + hl_cv(&T->c[HL_MOD], tg, 0.f);
    float I2 = p->i2 * expf(-tt / (p->i2dec + 1e-4f));
    float fg = p->fold > 0 ? p->fold + p->foldl * l : 0.f;
    float g1 = hl_gco(p->f1a + (p->f1b - p->f1a) * l, HL_FS), g2 = hl_gco(p->f2a + (p->f2b - p->f2a) * l, HL_FS);
    float co = p->cut * exp2f(p->lfoc * l + hl_cv(&T->c[HL_CUT], tg, 0.f)), gl = hl_gco(co, HL_FS), G = gl / (1.f + gl), kk = hl_clampf(p->res, 0.f, 1.f) * 3.9f;
    float e1 = hl_adsr(tt + 16.f / HL_FS, e->len, p->a, p->d, p->s, p->r) * hl_vel_at(e, tt), de = (e1 - e0) * (1.f / 16.f);
    float dtc[2], dtm[2], dt2[2];
    for (int s = 0; s < st; s++) { float ff = f * exp2f((s ? 1 : -1) * p->det * 0.0005f * (st > 1)); dtc[s] = ff / HL_FS; dtm[s] = ff * ratio / HL_FS; dt2[s] = ff * p->r2 / HL_FS; }
    for (int j = 0; j < 16; j++) {
      float o[2];
      for (int s = 0; s < st; s++) {
        pm[s] += dtm[s]; pm[s] -= (int)pm[s]; pm2[s] += dt2[s]; pm2[s] -= (int)pm2[s]; pc[s] += dtc[s]; pc[s] -= (int)pc[s];
        float m = sinf(HL_TAU * pm[s] + p->fb * mp[s]); mp[s] = m;
        float x = sinf(HL_TAU * pc[s] + I * m + (p->i2 > 0 ? I2 * sinf(HL_TAU * pm2[s]) : 0.f));
        if (fg > 0.f) x = sinf(x * fg * HL_PI * 0.5f);
        if (p->f1a > 0.f) { float y = hl_svf(&f1[s], x, g1, fq, 1) + 0.6f * hl_svf(&f2[s], x, g2, fq, 1); x = x * (1.f - p->fmix) + y * p->fmix * 1.6f; }
        if (p->cut > 0.f) x = hl_ladder(&ld[s], x * (p->drive > 0 ? p->drive : 1.f), G, kk);
        o[s] = x;
      }
      if (st == 1) o[1] = o[0];
      e0 += de;
      float sb = 0.f; if (p->sub > 0.f) { psub += dtc[0]; psub -= (int)psub; sb = p->sub * sinf(HL_TAU * psub); }
      float l0 = o[0] * e0, r0 = o[1] * e0;
      if (p->sat > 0.f) { l0 = hl_ftanh(l0 * p->sat) / p->sat; r0 = hl_ftanh(r0 * p->sat) / p->sat; }
      hl_dec_push(&d, l0 + sb * e0, r0 + sb * e0);
    }
  }
}

/* ---- FX: Risers, Reverse Swells, Dub Impacts ---- */
typedef struct { float type, f0, f1, q, curve, tone, noise, wid, dec, fm; } HlFxP;
static void hl_i_fx(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlFxP *p = (const HlFxP *)T->p; uint32_t rs = e->seed; int ty = (int)p->type;
  float len = e->len > 0.01f ? e->len : 0.01f, cu = p->curve > 0 ? p->curve : 2.f;
  float nz = p->noise > 0 ? p->noise : 1.f, q = 1.f / (p->q > 0 ? p->q : 2.f), dec = p->dec > 0 ? p->dec : 0.8f;
  float w = p->wid, ph[7], pb = 0.f; for (int k = 0; k < 7; k++) ph[k] = hl_rnd01(&rs);
  HlSvf a = {0}, b = {0}; HlDec d; hl_dec_init(&d, L, R, n);
  float f0 = p->f0 > 0 ? p->f0 : 200.f, f1 = p->f1 > 0 ? p->f1 : 8000.f, g = 0.f, lv = 0.f, pit = e->pp[0] > 0 ? e->pp[0] : 60.f;
  for (int i = 0; i < n * HL_OS; i++) {
    float t = i * (1.f / HL_FS), u = hl_clampf(t / len, 0.f, 1.f);
    if ((i & 15) == 0) {
      float fc;
      if (ty == 0 || ty == 3) { fc = f0 * powf(f1 / f0, u); lv = ty == 0 ? powf(u, cu) * (t < len ? 1.f : expf(-(t - len) / 0.05f)) : (t < len ? powf(u, cu * 2.f) : expf(-(t - len) / 0.012f)); }
      else if (ty == 1) { fc = f0 * powf(f1 / f0, u); lv = powf(1.f - u, cu) * (1.f - expf(-t / 0.005f)); }
      else { fc = f1 * powf(f0 / f1, 1.f - expf(-t / (dec * 0.3f))); lv = expf(-t / dec); }
      g = hl_gco(fc, HL_FS);
    }
    float n0 = hl_rnd(&rs) * nz, n1 = hl_rnd(&rs) * nz, xl = n0 + w * n1, xr = n0 - w * n1;
    int mode = ty == 3 ? 0 : 1;
    float sl = hl_svf(&a, xl, g, q, mode) * lv, sr = hl_svf(&b, xr, g, q, mode) * lv;
    if (ty == 0 && p->tone > 0.f) {
      float fp = hl_mtof(pit + 12.f * u) / HL_FS, s = 0.f;
      for (int k = 0; k < 7; k++) { float dt = fp * (1.f + (k - 3) * 0.004f); ph[k] += dt; ph[k] -= (int)ph[k]; s += hl_saw(ph[k], dt); }
      s *= p->tone * lv * 0.22f; sl += s; sr += s;
    }
    if (ty == 2 && p->tone > 0.f) {
      float fb = hl_mtof(pit) * (1.f + 2.f * expf(-t / 0.04f)); pb += fb / HL_FS; pb -= (int)pb;
      float boom = sinf(HL_TAU * pb) * expf(-t / (dec * 0.7f)) * p->tone;
      sl += boom; sr += boom;
    }
    hl_dec_push(&d, sl * e->vel, sr * e->vel);
  }
}

/* ---- GRAIN: Underwater Resonant Bubble Droplets ---- */
typedef struct { float d0, d1, dcurve, f0, f1, dec0, dec1, rumble, wid, fall, noisy, spread; } HlGrainP;
static void hl_i_grain(const HlEv *e, const HlTrack *T, float *L, float *R, int n) {
  const HlGrainP *p = (const HlGrainP *)T->p; uint32_t rs = e->seed;
  float len = e->len > 0.05f ? e->len : 0.05f, t = 0.f, cu = p->dcurve > 0 ? p->dcurve : 1.f, sp = p->spread > 0 ? p->spread : 12.f;
  float d0 = p->d0 > 0 ? p->d0 : 8.f, d1 = p->d1 > 0 ? p->d1 : d0;
  while (t < len) {
    float u = t / len, dens = d0 * powf(d1 / d0, powf(u, cu)) * hl_cv(&T->c[HL_MOD], e->t + t, 1.f);
    if (dens < 0.05f) dens = 0.05f;
    t += -logf(hl_rnd01(&rs) * 0.999f + 0.001f) / dens;
    if (t >= len) break;
    float fsh = exp2f(-p->fall * u), f = p->f0 * powf(p->f1 / p->f0, hl_rnd01(&rs)) * fsh;
    float dc = p->dec0 + (p->dec1 - p->dec0) * hl_rnd01(&rs);
    float amp = 0.3f * dbl(-sp * hl_rnd01(&rs)) * e->vel, pan = p->wid * hl_rnd(&rs);
    float gl = sqrtf(1.f - pan), gr = sqrtf(1.f + pan);
    int s0 = (int)(t * HL_SR), ln = (int)(dc * 7.f * HL_SR) + 8;
    float r2 = 2.3f + 0.6f * hl_rnd01(&rs), r3 = 4.1f + 1.4f * hl_rnd01(&rs);
    float fr[3] = {f, f * r2, f * r3}, am[3] = {1.f, 0.5f, 0.28f}, cr[3], ci[3], zr[3], zi[3];
    for (int k = 0; k < 3; k++) {
      float dd = dc / (1.f + k * 0.8f), rad = expf(-1.f / (dd * HL_SR)), w = HL_TAU * fminf(fr[k], 0.45f * HL_SR) / HL_SR;
      cr[k] = rad * cosf(w); ci[k] = rad * sinf(w); zr[k] = 0.f; zi[k] = am[k];
    }
    for (int i = 0; i < ln && s0 + i < n; i++) {
      float x = 0.f;
      for (int k = 0; k < 3; k++) { float a = zr[k], b = zi[k]; zr[k] = cr[k] * a - ci[k] * b; zi[k] = cr[k] * b + ci[k] * a; x += zi[k]; }
      x *= amp * fminf(1.f, i / 12.f);
      L[s0 + i] += x * gl; R[s0 + i] += x * gr;
    }
  }
}

/* ---------------------------------------------------------------- 5. Parallel FFT Cathedral Convolution, FDN & Dub Delay */
typedef struct { int n, lg; float *wr, *wi; } HlFftPlan;
static void hl_fft_plan(HlFftPlan *P, int n) {
  P->n = n; P->lg = 0; while ((1 << P->lg) < n) P->lg++;
  P->wr = (float *)malloc((size_t)n * 4); P->wi = (float *)malloc((size_t)n * 4);
  for (int st = 0, len = n, o = 0; st < P->lg; st++, o += len / 2, len >>= 1)
    for (int p = 0; p < len / 2; p++) {
      double a = -2.0 * 3.14159265358979323846 * p / len;
      P->wr[o + p] = (float)cos(a); P->wi[o + p] = (float)sin(a);
    }
}
static void hl_fft_free(HlFftPlan *P) { free(P->wr); free(P->wi); }
static void hl_fft_run(const HlFftPlan *P, float *xr, float *xi, float *tr, float *ti, int inv) {
  float *ar = xr, *ai = xi, *br = tr, *bi = ti, sg = inv ? -1.f : 1.f;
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

/* OpenMP-parallel L3-friendly FFT Overlap-Add Stereo Convolution */
static void hl_conv_ola(const float *x, int nx, const float *hL, const float *hR, int nh, float *yL, float *yR) {
  int lg = 10; while ((1 << lg) < 2 * nh) lg++;
  if (lg < 18) lg = 18;
  int N = 1 << lg, B = N - nh + 1, nblk = (nx + B - 1) / B;
  HlFftPlan P; hl_fft_plan(&P, N);
  float *gr = (float *)calloc((size_t)N, 4), *gi = (float *)calloc((size_t)N, 4);
  float *t0 = (float *)malloc((size_t)N * 4), *t1 = (float *)malloc((size_t)N * 4);
  memcpy(gr, hL, (size_t)nh * 4); memcpy(gi, hR, (size_t)nh * 4);
  hl_fft_run(&P, gr, gi, t0, t1, 0);
  free(t0); free(t1);
  float sc = 1.f / (float)N;
  HL_LOCK_T acc_lk; HL_LOCK_INIT(&acc_lk);
#ifdef _OPENMP
  #pragma omp parallel
#endif
  {
    hl_ftz();
    float *xr = (float *)malloc((size_t)N * 4), *xi = (float *)malloc((size_t)N * 4);
    float *tr = (float *)malloc((size_t)N * 4), *ti = (float *)malloc((size_t)N * 4);
#ifdef _OPENMP
    #pragma omp for schedule(dynamic, 1)
#endif
    for (int blk = 0; blk < nblk; blk++) {
      int b0 = blk * B, nb = nx - b0 < B ? nx - b0 : B;
      memset(xr, 0, (size_t)N * 4); memset(xi, 0, (size_t)N * 4);
      memcpy(xr, x + b0, (size_t)nb * 4);
      hl_fft_run(&P, xr, xi, tr, ti, 0);
      for (int k = 0; k < N; k++) {
        float a = xr[k], b = xi[k];
        xr[k] = (a * gr[k] - b * gi[k]) * sc;
        xi[k] = (a * gi[k] + b * gr[k]) * sc;
      }
      hl_fft_run(&P, xr, xi, tr, ti, 1);
      int ne = nb + nh - 1; if (b0 + ne > nx) ne = nx - b0;
      HL_LOCK_ACQ(&acc_lk);
      for (int i = 0; i < ne; i++) { yL[b0 + i] += xr[i]; yR[b0 + i] += xi[i]; }
      HL_LOCK_REL(&acc_lk);
    }
    free(xr); free(xi); free(tr); free(ti);
  }
  HL_LOCK_DEST(&acc_lk);
  free(gr); free(gi); hl_fft_free(&P);
}

static void hl_ir_make_cathedral(float rt_s, float dark_hz, uint32_t seed) {
  int n = (int)(rt_s * 1.15f * HL_SR); if (n > 5 * HL_SR) n = 5 * HL_SR;
  float *L = (float *)calloc((size_t)n, 4), *R = (float *)calloc((size_t)n, 4);
  uint32_t s1 = hl_hash(seed), s2 = hl_hash(seed ^ 0x51a7c3d9u);
  for (int k = 0; k < 18; k++) {
    float t_ms = 14.f + k * 7.2f + 4.5f * hl_rnd01(&s1);
    int idxL = (int)(t_ms * 0.001f * HL_SR);
    int idxR = (int)((t_ms + 1.8f + 3.2f * hl_rnd01(&s2)) * 0.001f * HL_SR);
    float a = 0.55f * expf(-t_ms / 85.f) * ((k & 1) ? 1.f : -1.f);
    if (idxL < n) L[idxL] += a * (0.7f + 0.3f * hl_rnd01(&s1));
    if (idxR < n) R[idxR] += a * (0.7f + 0.3f * hl_rnd01(&s2)) * ((k & 2) ? -1.f : 1.f);
  }
  float lpl = 0.f, lpr = 0.f, hpl = 0.f, hpr = 0.f, lfL = 0.f, lfR = 0.f;
  float Glf = hl_opG(dark_hz * 0.35f, HL_SR), Ghp = hl_opG(95.f, HL_SR);
  for (int i = (int)(0.018f * HL_SR); i < n; i++) {
    float t = (float)i / HL_SR, swell = 1.f - expf(-(t - 0.018f) / 0.065f);
    float env_lo = swell * expf(-6.9078f * t / rt_s), env_hi = swell * expf(-6.9078f * t / (rt_s * 0.38f));
    float nL = 0.5f * (hl_rnd(&s1) + hl_rnd(&s1)), nR = 0.5f * (hl_rnd(&s2) + hl_rnd(&s2));
    float G = hl_opG(fmaxf(380.f, dark_hz * expf(-t / (rt_s * 0.45f))), HL_SR);
    float yL = 0.65f * hl_oplp(&lfL, nL, Glf) * env_lo + 0.55f * hl_oplp(&lpl, nL, G) * env_hi;
    float yR = 0.65f * hl_oplp(&lfR, nR, Glf) * env_lo + 0.55f * hl_oplp(&lpr, nR, G) * env_hi;
    yL -= hl_oplp(&hpl, yL, Ghp); yR -= hl_oplp(&hpr, yR, Ghp);
    L[i] += yL; R[i] += yR;
  }
  int fd = HL_SR / 3; if (fd > n / 4) fd = n / 4;
  for (int i = 0; i < fd; i++) { float g = 0.5f - 0.5f * cosf(HL_PI * (float)i / fd); L[n - 1 - i] *= g; R[n - 1 - i] *= g; }
  double e = 0.0; for (int i = 0; i < n; i++) e += (double)L[i] * L[i] + (double)R[i] * R[i];
  float g = (float)(1.0 / sqrt(e * 0.5 + 1e-20));
  for (int i = 0; i < n; i++) { L[i] *= g; R[i] *= g; }
  HL_M.irL = L; HL_M.irR = R; HL_M.irn = n;
}

static void hl_fdn(const float *iL, const float *iR, float *oL, float *oR, int n, float rt, float size, float damp, float pre, float er) {
  enum { FN = 16, BS = 1 << 15, BM = BS - 1, AS = 2048, PS = 1 << 16, PM = PS - 1 };
  static const int DL[FN] = {1031, 1129, 1237, 1361, 1489, 1621, 1777, 1949, 2111, 2309, 2539, 2767, 3011, 3299, 3607, 3929};
  static const int AD[2][4] = {{142, 107, 379, 277}, {151, 113, 397, 293}};
  static const float ERT[2][6] = {{.0071f, .0113f, .0179f, .0233f, .0317f, .0411f}, {.0083f, .0137f, .0191f, .0271f, .0353f, .0439f}};
  float *buf = (float *)calloc((size_t)FN * BS, 4), *ap = (float *)calloc(8 * AS, 4), *pd = (float *)calloc(2 * PS, 4);
  float len[FN], g[FN], lp[FN] = {0}, mr[FN], mi[FN], cr[FN], ci[FN], c = expf(-HL_TAU * damp / HL_SR), md = 2.f + 4.f * size;
  int api[8] = {0}, apl[8];
  for (int i = 0; i < FN; i++) {
    len[i] = DL[i] * size; if (len[i] > BS - 64) len[i] = BS - 64;
    g[i] = powf(10.f, -3.f * len[i] / (rt * HL_SR));
    float f = 0.13f + 0.071f * i, ph = 0.37f * i;
    mr[i] = cosf(ph); mi[i] = sinf(ph); cr[i] = cosf(HL_TAU * f / HL_SR); ci[i] = sinf(HL_TAU * f / HL_SR);
  }
  for (int k = 0; k < 8; k++) apl[k] = (int)(AD[k >> 2][k & 3] * (0.6f + 0.4f * size));
  int P = (int)(pre * HL_SR) + 1, et[2][6];
  for (int s = 0; s < 2; s++) for (int k = 0; k < 6; k++) et[s][k] = (int)(ERT[s][k] * HL_SR * (0.5f + 0.5f * size)) + P;
  float on = 1.f / sqrtf((float)FN);
  for (int t = 0; t < n; t++) {
    pd[t & PM] = iL[t]; pd[PS + (t & PM)] = iR[t];
    float x[2] = {pd[(t - P) & PM], pd[PS + ((t - P) & PM)]}, e[2] = {0, 0};
    for (int s = 0; s < 2; s++) for (int k = 0; k < 6; k++) e[s] += pd[s * PS + ((t - et[s][k]) & PM)] * (0.5f - 0.06f * k) * ((k & 1) ? -1.f : 1.f);
    for (int s = 0; s < 2; s++) for (int k = 0; k < 4; k++) {
      int id = s * 4 + k; float *b = ap + id * AS, dd = b[api[id]], v = x[s] + 0.6f * dd;
      x[s] = dd - 0.6f * v; b[api[id]] = v; if (++api[id] >= apl[id]) api[id] = 0;
    }
    float y[FN], sum = 0.f;
    for (int i = 0; i < FN; i++) {
      float a = mr[i]; mr[i] = a * cr[i] - mi[i] * ci[i]; mi[i] = a * ci[i] + mi[i] * cr[i];
      float rp = (float)t - (len[i] + md * mi[i]); int r0 = (int)floorf(rp); float fr = rp - r0;
      float *b = buf + (size_t)i * BS, v = b[r0 & BM] * (1.f - fr) + b[(r0 + 1) & BM] * fr;
      lp[i] = v * (1.f - c) + lp[i] * c; y[i] = lp[i] * g[i]; sum += y[i];
    }
    sum *= 2.f / FN;
    float l = 0.f, r = 0.f;
    for (int i = 0; i < FN; i++) {
      buf[(size_t)i * BS + (t & BM)] = y[i] - sum + x[i & 1] * ((i & 2) ? 0.5f : -0.5f);
      l += y[i] * ((i & 1) ? 1.f : -1.f) * ((i & 4) ? 1.f : 0.8f);
      r += y[i] * ((i & 2) ? 1.f : -1.f) * ((i & 8) ? 1.f : 0.8f);
    }
    oL[t] = l * on + e[0] * er; oR[t] = r * on + e[1] * er;
  }
  free(buf); free(ap); free(pd);
}

static void hl_delayfx(const float *iL, const float *iR, float *oL, float *oR, int n) {
  enum { DS = 1 << 18, DM = DS - 1 };
  float *bl = (float *)calloc(DS, 4), *br = (float *)calloc(DS, 4);
  float D = HL_M.dtime * (float)SPB * HL_SR, la = 0.f, lb = 0.f, ha = 0.f, hb = 0.f;
  float Gl = hl_opG(HL_M.dlp, HL_SR), Gh = hl_opG(HL_M.dhp, HL_SR), dr = HL_M.ddrive;
  for (int t = 0; t < n; t++) {
    float dm = D * (1.f + 0.0011f * sinf(HL_TAU * 0.29f * t / HL_SR)), rp = (float)t - dm;
    int r0 = (int)floorf(rp); float fr = rp - r0;
    float yl = bl[r0 & DM] * (1.f - fr) + bl[(r0 + 1) & DM] * fr;
    float yr = br[r0 & DM] * (1.f - fr) + br[(r0 + 1) & DM] * fr;
    float fl = hl_oplp(&la, yl, Gl), fr2 = hl_oplp(&lb, yr, Gl);
    fl -= hl_oplp(&ha, fl, Gh); fr2 -= hl_oplp(&hb, fr2, Gh);
    if (dr > 0.f) { fl = hl_ftanh(fl * dr) / dr; fr2 = hl_ftanh(fr2 * dr) / dr; }
    float in = 0.5f * (iL[t] + iR[t]);
    bl[t & DM] = in + HL_M.dfb * fr2; br[t & DM] = HL_M.dfb * fl;
    float m = 0.5f * (yl + yr) * (1.f - HL_M.dwid);
    oL[t] = yl * HL_M.dwid + m; oR[t] = yr * HL_M.dwid + m;
  }
  free(bl); free(br);
}

/* ---- L2-Resident Tiled 4x Oversampled Soft-Clipper & True-Peak Detector ---- */
static inline float hl_poly4_dot(const float *xs, int p) {
  float s = 0.f; for (int j = 0; j < HL_NP; j++) s += HL_HP4[p][j] * xs[j]; return s;
}
static void hl_os4x(float *L, float *R, float *pk, int n, float knee) {
  float *lp = (float *)calloc((size_t)n + HL_NP + 64, 4);
  float *rp = (float *)calloc((size_t)n + HL_NP + 64, 4);
  memcpy(lp + HL_NP, L, (size_t)n * 4);
  memcpy(rp + HL_NP, R, (size_t)n * 4);
  enum { BLK = 4096, PAD = 24 };
  int nblk = (n + BLK - 1) / BLK;
#ifdef _OPENMP
  #pragma omp parallel for schedule(static)
#endif
  for (int b = 0; b < nblk; b++) {
    int i0 = b * BLK, ln = i0 + BLK < n ? BLK : n - i0;
    if (pk) {
      for (int j = 0; j < ln; j++) {
        int i = i0 + j; const float *a = lp + i + 11, *bb = rp + i + 11;
        float mx = fmaxf(fabsf(L[i]), fabsf(R[i]));
        for (int p = 0; p < HL_OS; p++) mx = fmaxf(mx, fmaxf(fabsf(hl_poly4_dot(a, p)), fabsf(hl_poly4_dot(bb, p))));
        pk[i] = mx;
      }
    } else {
      float yo[(BLK + 2 * PAD) * HL_OS + HL_NT];
      for (int c = 0; c < 2; c++) {
        const float *xp = c ? rp : lp; float *dst = c ? R : L;
        int m0 = i0 - PAD, m1 = i0 + ln + PAD;
        for (int m = m0; m < m1; m++) {
          const float *xs = xp + (m >= 0 ? m + 1 : 0);
          for (int p = 0; p < HL_OS; p++) {
            float s = m >= 0 ? hl_poly4_dot(xs, p) : 0.f, a = fabsf(s);
            if (a > knee) s = copysignf(knee + (1.f - knee) * hl_ftanh((a - knee) / (1.f - knee)), s);
            yo[(m - m0) * HL_OS + p] = s;
          }
        }
        for (int j = 0; j < ln; j++) {
          const float *ys = yo + (j + PAD + 20) * HL_OS - (HL_NT - 1);
          float s = 0.f; for (int k = 0; k < HL_NT; k++) s += HL_FIR[k] * ys[k];
          dst[i0 + j] = s;
        }
      }
    }
  }
  free(lp); free(rp);
}
static void truepeak(const float *L, const float *R, float *pk, int n) { hl_os4x((float *)L, (float *)R, pk, n, 0.f); }

static void hl_master_dyn(float *L, float *R, int n, float ceil) {
  float aa = expf(-1.f / (HL_M.catt * HL_SR)), ar = expf(-1.f / (HL_M.crel * HL_SR));
  float ap = expf(-1.f / (0.005f * HL_SR)), env = 0.f, p = 0.f;
  HlBq hl, hr; hl_bq_set(&hl, 1, 90.f, 0.7f, 0.f); hr = hl;
  for (int i = 0; i < n; i++) {
    float a = hl_bq(&hl, L[i]), b = hl_bq(&hr, R[i]);
    p = ap * p + (1.f - ap) * 0.5f * (a * a + b * b);
    float ov = 10.f * log10f(p + 1e-12f) + 3.f - HL_M.cthr;
    float gr = ov <= -3.f ? 0.f : ov < 3.f ? (1.f - 1.f / HL_M.cratio) * (ov + 3.f) * (ov + 3.f) / 12.f : (1.f - 1.f / HL_M.cratio) * ov;
    env = gr > env ? aa * env + (1.f - aa) * gr : ar * env + (1.f - ar) * gr;
    float gg = dbl(-env); L[i] *= gg; R[i] *= gg;
  }
  hl_os4x(L, R, 0, n, HL_M.clip);
  int LA = (int)(0.004f * HL_SR);
  float *g = (float *)malloc((size_t)n * 4), *h = (float *)malloc((size_t)n * 4);
  hl_os4x(L, R, g, n, 0.f);
  for (int i = 0; i < n; i++) g[i] = g[i] > ceil ? ceil / g[i] : 1.f;
  int *dq = (int *)malloc((size_t)(n + 1) * sizeof(int)), qh = 0, qt = 0;
  for (int i = n - 1; i >= 0; i--) {
    while (qt > qh && g[dq[qt - 1]] >= g[i]) qt--;
    dq[qt++] = i; while (dq[qh] >= i + LA) qh++; h[i] = g[dq[qh]];
  }
  float ra = 1.f - expf(-1.f / (0.08f * HL_SR)), r = 1.f;
  for (int i = 0; i < n; i++) { r += (1.f - r) * ra; if (h[i] < r) r = h[i]; h[i] = r; }
  double s = 0.0;
  for (int i = 0; i < n; i++) {
    s += h[i]; if (i >= LA) s -= h[i - LA];
    float gg = (float)(s / (i + 1 < LA ? i + 1 : LA)); if (i + 1 < LA) gg = fminf(gg, h[i]);
    L[i] *= gg; R[i] *= gg;
  }
  free(g); free(h); free(dq);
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
#endif

/* ---------------------------------------------------------------- 6. Render Pipeline */
static void hl_curve_fill(const HlCurve *c, float *dst, int n, float def, int isdb) {
  float prev = hl_cv(c, 0.f, def);
  for (int i0 = 0; i0 < n; i0 += 64) {
    float nx = hl_cv(c, (i0 + 64) * (1.f / HL_SR), def);
    for (int j = 0; j < 64 && i0 + j < n; j++) {
      float v = prev + (nx - prev) * j * (1.f / 64.f);
      dst[i0 + j] = isdb ? dbl(v) : v;
    }
    prev = nx;
  }
}

static void hl_ev_render(const HlEv *e) {
  hl_ftz();
  HlTrack *T = &HL_TR[e->tr];
  int n = (int)((e->len + T->tail) * HL_SR) + 1, s0 = (int)(e->t * HL_SR);
  if (s0 >= HL_NS || n <= 0) return;
  if (s0 + n > HL_NS) n = HL_NS - s0;
  float *b = (float *)calloc((size_t)2 * n, 4);
  T->fn(e, T, b, b + n, n);
  int fz = HL_SR / 100 < n ? HL_SR / 100 : n;
#ifndef HALOCLINE_SHIP
  float pk = 0.f, tl = 0.f; int bad = 0;
  for (int i = 0; i < 2 * n; i++) {
    if (!(b[i] == b[i]) || fabsf(b[i]) > 1e4f) { b[i] = 0.f; bad = 1; }
    pk = fmaxf(pk, fabsf(b[i]));
  }
#endif
  for (int i = n - fz; i < n; i++) {
#ifndef HALOCLINE_SHIP
    tl = fmaxf(tl, fmaxf(fabsf(b[i]), fabsf(b[n + i])));
#endif
    float w = 0.5f + 0.5f * cosf(HL_PI * (float)(i - (n - fz)) / (float)fz);
    b[i] *= w; b[n + i] *= w;
  }
#ifndef HALOCLINE_SHIP
  if (bad || (pk > 0.f && tl > pk * 0.005f && s0 + n < HL_NS)) {
    #pragma omp atomic
    HL_TAILWARN[e->tr]++;
  }
#endif
  HL_LOCK_ACQ(&T->lk);
  for (int i = 0; i < n; i++) { T->L[s0 + i] += b[i]; T->R[s0 + i] += b[n + i]; }
  HL_LOCK_REL(&T->lk);
  free(b);
}

static int hl_ev_cmp(const void *a, const void *b) {
  const HlEv *x = *(const HlEv *const *)a, *y = *(const HlEv *const *)b;
  float cx = x->len + HL_TR[x->tr].tail, cy = y->len + HL_TR[y->tr].tail;
  return cx < cy ? 1 : cx > cy ? -1 : 0;
}

static void hl_track_proc(HlTrack *T) {
  hl_ftz();
  float *L = T->L, *R = T->R; int n = HL_NS;
  if (T->drive > 0.f) {
    float k = T->drive, ik = 1.f / k;
    for (int i = 0; i < n; i++) { L[i] = hl_ftanh(L[i] * k) * ik; R[i] = hl_ftanh(R[i] * k) * ik; }
  }
  if (T->hp > 0.f) {
    HlBq a, b, c, d; hl_bq_set(&a, 1, T->hp, 0.5412f, 0.f); hl_bq_set(&b, 1, T->hp, 1.3066f, 0.f); c = a; d = b;
    for (int i = 0; i < n; i++) { L[i] = hl_bq(&b, hl_bq(&a, L[i])); R[i] = hl_bq(&d, hl_bq(&c, R[i])); }
  }
  if (T->lp > 0.f) {
    HlBq a, b, c, d; hl_bq_set(&a, 0, T->lp, 0.5412f, 0.f); hl_bq_set(&b, 0, T->lp, 1.3066f, 0.f); c = a; d = b;
    for (int i = 0; i < n; i++) { L[i] = hl_bq(&b, hl_bq(&a, L[i])); R[i] = hl_bq(&d, hl_bq(&c, R[i])); }
  }
  float *v = (float *)malloc((size_t)n * 4);
  hl_curve_fill(&T->c[HL_VOL], v, n, 0.f, 1);
  float gn = dbl(T->gain), pl = T->pan < 0 ? 1.f : 1.f - T->pan, pr = T->pan > 0 ? 1.f : 1.f + T->pan, w = T->width;
  float ap_fac = T->aprate > 0.f ? (HL_TAU / (float)(HL_SR * SPB * T->aprate)) : 0.f;
  for (int i = 0; i < n; i++) {
    float g = gn * v[i], l = L[i], r = R[i];
    if (w != 1.f) { float m = 0.5f * (l + r), s = 0.5f * (l - r) * w; l = m + s; r = m - s; }
    float ppl = pl, ppr = pr;
    if (T->apan > 0.f) { float a = T->apan * sinf(ap_fac * (float)i); ppl = fminf(1.f, 1.f - a) * pl; ppr = fminf(1.f, 1.f + a) * pr; }
    L[i] = l * g * ppl; R[i] = r * g * ppr;
  }
  free(v);
}

static void hl_smooth_sync(int ch, float att_s, float rel_s, float norm_pct) {
  float *y = audio_sync[ch], mx = 1e-6f;
  float ca = expf(-1.f / (att_s * SYNC_HZ)), cr = expf(-1.f / (rel_s * SYNC_HZ)), st = 0.f;
  for (int k = 0; k < NSYNC; k++) {
    float x = y[k]; st = x > st ? ca * st + (1.f - ca) * x : cr * st + (1.f - cr) * x;
    y[k] = st; if (st > mx) mx = st;
  }
  float sc = norm_pct / mx;
  for (int k = 0; k < NSYNC; k++) y[k] = hl_clampf(y[k] * sc, 0.f, 1.f);
}

static void synth_render_all(void (*score_fn)(void)) {
#ifndef HALOCLINE_SHIP
  double t0 = omp_get_wtime(), tA;
#endif
  hl_ftz(); hl_fir_init();
  NTR = 0; HL_NEV = 0; HL_DSTEP = 0.25;
  memset(&HL_M, 0, sizeof HL_M);
  memset(audio_sync, 0, sizeof audio_sync);
#ifndef HALOCLINE_SHIP
  memset(HL_TAILWARN, 0, sizeof HL_TAILWARN);
#endif
  score_fn();

  for (int i = 0; i < NTR; i++) {
    HL_TR[i].L = (float *)calloc((size_t)HL_NS, 4);
    HL_TR[i].R = (float *)calloc((size_t)HL_NS, 4);
    HL_LOCK_INIT(&HL_TR[i].lk);
  }
  float *duck = (float *)calloc((size_t)HL_NS, 4), rel = HL_M.drel * (float)SPB;
  for (int j = 0; j < HL_NEV; j++) if (HL_TR[HL_EV[j].tr].sc) {
    int s0 = (int)(HL_EV[j].t * HL_SR), ln = (int)((rel + 0.003f) * HL_SR);
    for (int i = 0; i < ln && s0 + i < HL_NS; i++) {
      float x = i * (1.f / HL_SR);
      float v = (x < 0.003f ? x * (1.f / 0.003f) : powf(fmaxf(0.f, 1.f - (x - 0.003f) / rel), HL_M.dshape)) * fminf(1.f, HL_EV[j].vel * 1.15f);
      if (v > duck[s0 + i]) duck[s0 + i] = v;
    }
  }

  /* 1. Longest-first OpenMP parallel event rendering */
#ifndef HALOCLINE_SHIP
  tA = omp_get_wtime();
#endif
  const HlEv **ord = (const HlEv **)malloc(sizeof(HlEv *) * (size_t)HL_NEV);
  for (int j = 0; j < HL_NEV; j++) ord[j] = &HL_EV[j];
  qsort(ord, (size_t)HL_NEV, sizeof(HlEv *), hl_ev_cmp);
#ifdef _OPENMP
  #pragma omp parallel for schedule(dynamic, 1)
#endif
  for (int j = 0; j < HL_NEV; j++) hl_ev_render(ord[j]);
  free(ord);
#ifndef HALOCLINE_SHIP
  HL_TM[0] = omp_get_wtime() - tA;
  tA = omp_get_wtime();
#endif

  /* 2. Parallel track processing + L3-Cache-Tiled bus summing & 100 Hz audio_sync[0..7] */
#ifdef _OPENMP
  #pragma omp parallel for schedule(dynamic, 1)
#endif
  for (int i = 0; i < NTR; i++) hl_track_proc(&HL_TR[i]);

  /* 11 buses: 0..1 music, 2..3 drums, 4..5 hall, 6..7 room, 8..9 delay, 10 conv(mono) */
  float *bus = (float *)calloc((size_t)HL_NS * 11, 4);
  int hop = HL_SR / SYNC_HZ;
#ifdef _OPENMP
  #pragma omp parallel for schedule(static)
#endif
  for (int k = 0; k < NSYNC; k++) {
    int s0 = k * hop; float tk = (float)k * (1.f / SYNC_HZ), pwr[8] = {0};
    for (int t = 0; t < NTR; t++) {
      HlTrack *T = &HL_TR[t];
      float f = hl_cv(&T->c[HL_FXS], tk, 1.f);
      float rv = T->rev * f, rv2 = T->rev2 * f, dl = T->dly * f, cv = T->cv * f, dk0 = T->duck;
      const float *tL = T->L + s0, *tR = T->R + s0, *dkp = duck + s0;
      float *bL = bus + (size_t)HL_NS * (2 * T->bus) + s0, *bR = bL + HL_NS;
      float *hL = bus + (size_t)HL_NS * 4 + s0, *hR = hL + HL_NS;
      float *rL = bus + (size_t)HL_NS * 6 + s0, *rR = rL + HL_NS;
      float *dL = bus + (size_t)HL_NS * 8 + s0, *dR = dL + HL_NS;
      float *cM = bus + (size_t)HL_NS * 10 + s0;
      float ep = 0.f;
      for (int i = 0; i < hop; i++) {
        float l = tL[i], r = tR[i], dk = 1.f - dk0 * dkp[i], ld = l * dk, rd = r * dk;
        bL[i] += ld; bR[i] += rd;
        if (rv > 0.f)  { hL[i] += l * rv;  hR[i] += r * rv; }
        if (rv2 > 0.f) { rL[i] += l * rv2; rR[i] += r * rv2; }
        if (dl > 0.f)  { dL[i] += l * dl;  dR[i] += r * dl; }
        if (cv > 0.f)  { cM[i] += 0.5f * (l + r) * cv; }
        ep += ld * ld + rd * rd;
      }
      if (T->sch >= 0 && T->sch < 8) pwr[T->sch] += 0.5f * ep;
    }
    for (int c = 0; c < 8; c++) audio_sync[c][k] = sqrtf(pwr[c] * (1.f / (float)hop));
  }
  static const uint8_t SA[8] = {12, 12, 15, 20, 18, 25, 80, 25}, SRR[8] = {95, 110, 85, 120, 130, 180, 250, 240};
  for (int c = 0; c < 8; c++) hl_smooth_sync(c, SA[c] * 0.001f, SRR[c] * 0.001f, 0.96f);

#ifndef HALOCLINE_SHIP
  for (int t = 0; t < NTR; t++) {
    float pk = 0.f; double sm = 0.0;
    for (int i = 0; i < HL_NS; i++) {
      float l = HL_TR[t].L[i], r = HL_TR[t].R[i];
      pk = fmaxf(pk, fmaxf(fabsf(l), fabsf(r))); sm += (double)l * l + (double)r * r;
    }
    HL_TRPK[t] = 20.f * log10f(pk + 1e-9f);
    HL_TRRMS[t] = (float)(10.0 * log10(sm / (2.0 * HL_NS) + 1e-12));
  }
#endif
  /* Free track buffers immediately so sends & master stay hot in the 96 MiB L3 cache! */
  for (int i = 0; i < NTR; i++) { free(HL_TR[i].L); free(HL_TR[i].R); HL_TR[i].L = HL_TR[i].R = 0; HL_LOCK_DEST(&HL_TR[i].lk); }
  free(HL_EV); HL_EV = 0; HL_NEV = HL_CEV = 0;
#ifndef HALOCLINE_SHIP
  HL_TM[1] = omp_get_wtime() - tA;
  tA = omp_get_wtime();
#endif

  /* 3. Tape Dub Delay -> Delay-to-Cathedral Wash -> Parallel FDN Hall, FDN Room & FFT Cathedral IR */
  float *fx = (float *)calloc((size_t)HL_NS * 8, 4);
  hl_delayfx(bus + (size_t)HL_NS * 8, bus + (size_t)HL_NS * 9, fx + (size_t)HL_NS * 4, fx + (size_t)HL_NS * 5, HL_NS);
  if (HL_M.d2r > 0.f) {
    float *hL = bus + (size_t)HL_NS * 4, *hR = hL + HL_NS, *cM = bus + (size_t)HL_NS * 10;
    const float *dL = fx + (size_t)HL_NS * 4, *dR = dL + HL_NS;
    for (int i = 0; i < HL_NS; i++) {
      float dl = dL[i] * HL_M.d2r, dr = dR[i] * HL_M.d2r;
      hL[i] += dl; hR[i] += dr; cM[i] += 0.5f * (dl + dr);
    }
  }
  /* Run parallel FFT cathedral convolution first (uses all 16 cores), then parallel FDN hall & room */
  if (HL_M.irn > 0) {
    int pd = (int)(HL_M.irpre * HL_SR); float g = dbl(HL_M.irg);
    float *x = (float *)calloc((size_t)HL_NS, 4);
    for (int i = 0; i + pd < HL_NS; i++) x[i + pd] = bus[(size_t)HL_NS * 10 + i] * g;
    hl_conv_ola(x, HL_NS, HL_M.irL, HL_M.irR, HL_M.irn, fx + (size_t)HL_NS * 6, fx + (size_t)HL_NS * 7);
    free(x); free(HL_M.irL); free(HL_M.irR); HL_M.irL = HL_M.irR = 0; HL_M.irn = 0;
  }
#ifdef _OPENMP
  #pragma omp parallel sections
#endif
  {
#ifdef _OPENMP
    #pragma omp section
#endif
    { hl_ftz(); if (HL_M.rt > 0.f) hl_fdn(bus + (size_t)HL_NS * 4, bus + (size_t)HL_NS * 5, fx, fx + HL_NS, HL_NS, HL_M.rt, HL_M.size, HL_M.damp, HL_M.pre, HL_M.er); }
#ifdef _OPENMP
    #pragma omp section
#endif
    { hl_ftz(); if (HL_M.rt2 > 0.f) hl_fdn(bus + (size_t)HL_NS * 6, bus + (size_t)HL_NS * 7, fx + (size_t)HL_NS * 2, fx + (size_t)HL_NS * 3, HL_NS, HL_M.rt2, HL_M.size2, HL_M.damp2, HL_M.pre2, 0.5f); }
  }
  {
    HlBq h1, h2, l1, l2; hl_bq_set(&h1, 1, HL_M.rhp, 0.7f, 0.f); h2 = h1; hl_bq_set(&l1, 0, HL_M.rlp, 0.7f, 0.f); l2 = l1;
    for (int i = 0; i < HL_NS; i++) { fx[i] = hl_bq(&l1, hl_bq(&h1, fx[i])); fx[HL_NS + i] = hl_bq(&l2, hl_bq(&h2, fx[HL_NS + i])); }
    HlBq h3, h4; hl_bq_set(&h3, 1, 150.f, 0.7f, 0.f); h4 = h3;
    for (int i = 0; i < HL_NS; i++) { fx[(size_t)HL_NS * 2 + i] = hl_bq(&h3, fx[(size_t)HL_NS * 2 + i]); fx[(size_t)HL_NS * 3 + i] = hl_bq(&h4, fx[(size_t)HL_NS * 3 + i]); }
    HlBq ch1, ch2, cl1, cl2; hl_bq_set(&ch1, 1, HL_M.ihp, 0.7f, 0.f); ch2 = ch1; hl_bq_set(&cl1, 0, HL_M.ilp, 0.7f, 0.f); cl2 = cl1;
    for (int i = 0; i < HL_NS; i++) {
      fx[(size_t)HL_NS * 6 + i] = hl_bq(&cl1, hl_bq(&ch1, fx[(size_t)HL_NS * 6 + i]));
      fx[(size_t)HL_NS * 7 + i] = hl_bq(&cl2, hl_bq(&ch2, fx[(size_t)HL_NS * 7 + i]));
    }
    if (HL_M.mhp.n) {
      HlSvf a = {0}, b = {0}; float gh = 0.f;
      for (int i = 0; i < HL_NS; i++) {
        if ((i & 63) == 0) gh = hl_gco(fmaxf(hl_cv(&HL_M.mhp, i * (1.f / HL_SR), 10.f), 10.f), HL_SR);
        bus[i] = hl_svf(&a, bus[i], gh, 1.25f, 2); bus[HL_NS + i] = hl_svf(&b, bus[HL_NS + i], gh, 1.25f, 2);
      }
    }
    if (HL_M.dbus_drive > 0.f) {
      float k = HL_M.dbus_drive, ik = 1.f / k;
      for (int i = 0; i < HL_NS * 2; i++) bus[(size_t)HL_NS * 2 + i] = hl_ftanh(bus[(size_t)HL_NS * 2 + i] * k) * ik;
    }
  }
#ifndef HALOCLINE_SHIP
  HL_TM[2] = omp_get_wtime() - tA;
  tA = omp_get_wtime();
#endif

  /* 4. L3-Resident 69.1 MiB Master Bus: Sum + M/S Mono Low-End + Sculpted Studio EQ + Dynamics */
  float *ML = (float *)malloc((size_t)HL_NS * 4), *MR = (float *)malloc((size_t)HL_NS * 4);
  {
    HlBq sh, e1[2], e2[2], e3[2], e4[2], e5[2], e6[2];
    hl_bq_set(&sh, 1, HL_M.side_hp, 0.7f, 0.f);
    for (int c = 0; c < 2; c++) {
      hl_bq_set(&e1[c], 1, HL_M.hp, 0.5412f, 0.f); hl_bq_set(&e2[c], 1, HL_M.hp, 1.3066f, 0.f);
      hl_bq_set(&e3[c], 3, HL_M.ls_f > 0 ? HL_M.ls_f : 120.f, 0.7f, HL_M.ls_db);
      hl_bq_set(&e4[c], 4, HL_M.hs_f > 0 ? HL_M.hs_f : 8000.f, 0.7f, HL_M.hs_db);
      hl_bq_set(&e5[c], 2, HL_M.pk_f > 0 ? HL_M.pk_f : 800.f, HL_M.pk_q > 0 ? HL_M.pk_q : 1.f, HL_M.pk_db);
      hl_bq_set(&e6[c], 2, HL_M.pk2_f > 0 ? HL_M.pk2_f : 2800.f, HL_M.pk2_q > 0 ? HL_M.pk2_q : 1.f, HL_M.pk2_db);
    }
    for (int i = 0; i < HL_NS; i++) {
      float dk = 1.f - HL_M.rduck * duck[i], dd = 1.f - HL_M.dduck * duck[i];
      float l = bus[i] + bus[(size_t)HL_NS * 2 + i] + (fx[i] + fx[(size_t)HL_NS * 2 + i] + fx[(size_t)HL_NS * 6 + i]) * dk + fx[(size_t)HL_NS * 4 + i] * dd;
      float r = bus[HL_NS + i] + bus[(size_t)HL_NS * 3 + i] + (fx[HL_NS + i] + fx[(size_t)HL_NS * 3 + i] + fx[(size_t)HL_NS * 7 + i]) * dk + fx[(size_t)HL_NS * 5 + i] * dd;
      float m = 0.5f * (l + r), s = hl_bq(&sh, 0.5f * (l - r));
      float x[2] = { m + s, m - s };
      for (int c = 0; c < 2; c++) x[c] = hl_bq(&e6[c], hl_bq(&e5[c], hl_bq(&e4[c], hl_bq(&e3[c], hl_bq(&e2[c], hl_bq(&e1[c], x[c]))))));
      ML[i] = x[0]; MR[i] = x[1];
    }
  }
#ifndef HALOCLINE_SHIP
  {
    double e0 = 0.0, e1 = 0.0, e2 = 0.0;
    for (int i = 0; i < HL_NS * 4; i++) e0 += (double)bus[i] * bus[i];
    for (int i = 0; i < HL_NS * 2; i++) e1 += (double)fx[i] * fx[i] + (double)fx[(size_t)HL_NS * 6 + i] * fx[(size_t)HL_NS * 6 + i];
    for (int i = 0; i < HL_NS * 2; i++) e2 += (double)fx[(size_t)HL_NS * 4 + i] * fx[(size_t)HL_NS * 4 + i];
    HL_FXDB[0] = (float)(10.0 * log10(e0 / (2.0 * HL_NS) + 1e-12));
    HL_FXDB[1] = (float)(10.0 * log10(e1 / (2.0 * HL_NS) + 1e-12));
    HL_FXDB[2] = (float)(10.0 * log10(e2 / (2.0 * HL_NS) + 1e-12));
  }
#endif
  free(bus); free(fx); free(duck);

  float ceil = dbl(HL_M.ceil), G;
#ifdef HALOCLINE_SHIP
  G = HL_M.ship_gain;
#else
  {
    int a = (int)(HL_M.t0 * HL_SR), b = HL_M.t1 > 0.f ? (int)(HL_M.t1 * HL_SR) : HL_NS;
    if (b > HL_NS) b = HL_NS;
    if (a < 0 || a >= b) a = 0;
    int a2 = a - 3 * HL_SR < 0 ? 0 : a - 3 * HL_SR, nn = b - a2;
    float *tl = (float *)malloc((size_t)nn * 4), *tr = (float *)malloc((size_t)nn * 4);
    float lu0 = hl_lufs(ML + a, MR + a, 0, b - a), slope = 1.f;
    G = HL_M.lufs - lu0; float Gp = 0.f, lp = lu0;
    for (int it = 0; it < 8; it++) {
      float g = dbl(G);
      for (int i = 0; i < nn; i++) { tl[i] = ML[a2 + i] * g; tr[i] = MR[a2 + i] * g; }
      hl_master_dyn(tl, tr, nn, ceil);
      float lu = hl_lufs(tl, tr, a - a2, nn);
      if (fabsf(lu - HL_M.lufs) < 0.02f) break;
      if (it > 0 && fabsf(G - Gp) > 1e-3f) slope = hl_clampf((lu - lp) / (G - Gp), 0.15f, 1.5f);
      Gp = G; lp = lu; G += (HL_M.lufs - lu) / slope;
      if (G > 36.f) G = 36.f;
    }
    free(tl); free(tr);
    HL_MGAIN = G;
  }
#endif
  { float g = dbl(G); for (int i = 0; i < HL_NS; i++) { ML[i] *= g; MR[i] *= g; } }
  hl_master_dyn(ML, MR, HL_NS, ceil);

  audio_pcm16 = (short *)malloc((size_t)HL_NS * 2 * sizeof(short));
#ifndef HALOCLINE_SHIP
  audio_pcmf  = (float *)malloc((size_t)HL_NS * 2 * sizeof(float));
#else
  audio_pcmf  = 0;
#endif
  {
    int end_sil = HL_NS - HL_SR / 2, fade_st = end_sil - (int)(HL_M.fade * HL_SR);
    HlBq sb1, sb2; hl_bq_set(&sb1, 0, 120.f, 0.707f, 0.f); sb2 = sb1;
    uint32_t drng = 0x12345678u;
    for (int k = 0; k < NSYNC; k++) {
      int s0 = k * hop; float psub = 0.f, ptot = 0.f, mv = 1.f;
      for (int j = 0; j < hop; j++) {
        int i = s0 + j;
        if ((i & 31) == 0) mv = dbl(hl_cv(&HL_M.mvol, i * (1.f / HL_SR), 0.f));
        float f = i >= end_sil ? 0.f : mv * (i > fade_st ? 0.5f - 0.5f * cosf(HL_PI * (float)(end_sil - i) / (float)(end_sil - fade_st)) : 1.f);
        float ch[2] = { ML[i] * f, MR[i] * f };
        float sb = hl_bq(&sb2, hl_bq(&sb1, 0.5f * (ch[0] + ch[1])));
        psub += sb * sb; ptot += 0.5f * (ch[0] * ch[0] + ch[1] * ch[1]);
        for (int c = 0; c < 2; c++) {
#ifndef HALOCLINE_SHIP
          if (!(ch[c] == ch[c])) ch[c] = 0.f;
          audio_pcmf[2 * i + c] = ch[c];
#endif
          audio_pcm16[2 * i + c] = i >= end_sil ? 0 : (short)lrintf(hl_clampf(ch[c] * 32767.f + hl_rnd01(&drng) - hl_rnd01(&drng), -32768.f, 32767.f));
        }
      }
      audio_sync[10][k] = sqrtf(psub * (1.f / (float)hop));
      audio_sync[11][k] = sqrtf(ptot * (1.f / (float)hop));
    }
    hl_smooth_sync(10, 0.025f, 0.140f, 0.96f);
    hl_smooth_sync(11, 0.085f, 0.350f, 0.98f);
  }
  free(ML); free(MR);
#ifndef HALOCLINE_SHIP
  HL_TM[3] = omp_get_wtime() - tA;
  HL_TM[4] = omp_get_wtime() - t0;
#endif
}

#endif /* HALOCLINE_SYNTH_H */
