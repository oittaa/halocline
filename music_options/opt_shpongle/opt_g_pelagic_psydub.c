/* opt_g_pelagic_psydub.c - "DIVINE HALOCLINE" (Option G for HALOCLINE)
 * Pelagic Cathedral x Shpongle Dark Cinematic Psy-Dub / Triplet Psy-Groove:
 * Evolutionary bridge between Hans Zimmer / Lorn abyssal cathedral gravitas and
 * Shpongle (Divine Moments of Truth / Dorset Perception / Nothing Is Something Worth Doing)
 * psychedelic ritual groove.
 *
 * Key: D Phrygian / Hijaz-Dorian hybrid (D, Eb, F/F#, G, A, Bb, C)
 * Tempo: 118 BPM, 28 bars (112 beats = 56.95 s)
 */
#include "synth.h"

/* ================================================================
 * 1. PELAGIC CATHEDRAL PHYSICAL & CHORAL PATCHES
 * ================================================================ */
static const BowedP cbass_p   = {.voices = 6, .size = 2, .det = 18, .spread = 0.44f, .bright = 620, .rosin = 0.085f,
                                 .vib = 0.06f, .drift = 0.060f, .a = 1.4f, .r = 1.4f, .glide = 0.32f, .sub = 0.36f};
static const BowedP str_mel_p = {.voices = 7, .size = 1, .det = 15, .spread = 0.80f, .bright = 2250, .rosin = 0.082f,
                                 .vib = 0.14f, .drift = 0.045f, .a = 0.24f, .r = 0.85f, .glide = 0.14f, .sub = 0.12f};
static const BowedP str_hi_p  = {.voices = 7, .size = 0, .det = 14, .spread = 0.88f, .bright = 3000, .rosin = 0.072f,
                                 .vib = 0.15f, .drift = 0.040f, .a = 0.30f, .r = 0.95f, .glide = 0.14f, .sub = 0.0f};

static const ModalP bowl_p    = {.set = 6, .dec = 6.8f, .slope = 0.42f, .bright = 0.44f, .hard = 0.003f,
                                 .beat = 2.4f, .wid = 0.56f, .bow = 0.94f, .bowa = 2.0f, .jit = 0.005f, .damp = 1.9f};
static const ModalP whale_p   = {.set = 3, .nm = 36, .dec = 4.4f, .slope = 0.65f, .bright = 0.58f, .hard = 0.0035f,
                                 .beat = 1.8f, .wid = 0.72f, .bow = 0.88f, .bowa = 1.5f, .jit = 0.008f, .damp = 1.6f};
static const ModalP glass_p   = {.set = 2, .dec = 2.8f, .slope = 0.52f, .bright = 0.40f, .hard = 0.0007f,
                                 .beat = 1.5f, .wid = 0.54f};

static const StrP   harp_p    = {.t60 = 4.2f, .bright = 0.48f, .pick = 0.26f, .disp = 0.12f, .body = 5,
                                 .bodyg = 0.40f, .det = 2.4f};
static const StrP   spic_p    = {.t60 = 0.46f, .bright = 0.86f, .pick = 0.10f, .disp = 0.12f, .body = 3,
                                 .bodyg = 0.55f, .det = 5.0f, .damp = 0.28f};

/* Mystic Cathedral Choir (morphs a -> o -> u via MOD curve) */
static const ChoirP ch_lo_p   = {.voices = 10, .v0 = 0.0f, .v1 = 3.0f, .vt = 3.6f, .breath = 0.11f, .vib = 0.20f,
                                 .a = 0.95f, .r = 1.15f, .low = 1, .spread = 0.76f, .bright = 1480, .det = 14};
static const ChoirP ch_hi_p   = {.voices = 10, .v0 = 0.0f, .v1 = 3.0f, .vt = 3.2f, .breath = 0.10f, .vib = 0.24f,
                                 .a = 0.82f, .r = 1.05f, .low = 0, .spread = 0.90f, .bright = 2750, .det = 14};

/* ================================================================
 * 2. SHPONGLE PSYCHEDELIC WORLD & ACID PATCHES
 * ================================================================ */
/* Raja Ram breathy bamboo Bansuri with expressive Indian meend glides */
static const FluteP bansuri_p = {.breath = 0.22f, .chiff = 0.62f, .overblow = 0.64f,
                                 .vib = 0.22f, .vibr = 5.2f, .vibd = 0.20f, .glide = 0.075f,
                                 .a = 0.070f, .r = 0.26f, .warm = 4600.f, .wid = 0.36f};

/* Resonant Jawari Sitar (body = 4, harmonic bridge buzz, chorus detune) */
static const StrP   sitar_p   = {.t60 = 3.4f, .bright = 0.82f, .pick = 0.14f, .disp = 0.18f,
                                 .body = 4, .bodyg = 0.68f, .buzz = 0.66f, .det = 6.5f, .exc = 7200.f};

/* Circular-breathing Didgeridoo with triplet breath LFO (lfor=1.5, lfo2r=3.0 cycles/beat) */
static const DidgP  didg_p    = {.buzz = 3.4f, .f1a = 250.f, .f1b = 820.f, .f2a = 920.f, .f2b = 2480.f,
                                 .f3 = 2850.f, .q = 6.2f, .lfor = 1.5f, .lfo2r = 3.0f,
                                 .sub = 0.48f, .a = 0.22f, .r = 0.34f, .glide = 0.08f, .wid = 0.50f, .sat = 1.65f};

/* Hypnotic TRIPLET Rolling Psy-Bass (phase_lock = 1, tight Moog ladder + phase-locked D1 sub, dead mono) */
static const Va     psybass_p = {.uni = 1, .saw = 1.0f, .sq = 0.16f, .pw = 0.50f, .sub = 0.21f, .phase_lock = 1.0f,
                                 .ft = 0, .cut = 152.f, .res = 0.28f, .kt = 0.20f, .drive = 2.55f,
                                 .fenv = 3.85f, .fa = 0.0012f, .fd = 0.088f, .fs = 0.07f, .fr = 0.045f,
                                 .a = 0.0015f, .d = 0.145f, .s = 0.52f, .r = 0.032f,
                                 .sat = 1.70f, .asym = 0.28f};

/* Bubbling underwater 303 Acid counter-melody (phase_lock = 1, squelchy resonant ladder) */
static const Va     acid303_p = {.uni = 1, .saw = 0.82f, .sq = 0.38f, .pw = 0.44f, .phase_lock = 1.0f,
                                 .ft = 0, .cut = 340.f, .res = 0.78f, .kt = 0.45f, .drive = 2.95f,
                                 .fenv = 3.65f, .fa = 0.0016f, .fd = 0.130f, .fs = 0.08f, .fr = 0.075f,
                                 .a = 0.0018f, .d = 0.21f, .s = 0.26f, .r = 0.070f,
                                 .acc = 1.45f, .glide = 0.052f, .lfo = 0.28f, .lfor = 0.375f,
                                 .sat = 2.00f, .asym = 0.35f};

/* Lorn / Shpongle wobbly dark tape-analog build swell */
static const Va     lorn_sw_p = {.uni = 7, .det = 0.34f, .spread = 0.85f, .saw = 0.90f, .sq = 0.36f, .pw = 0.38f, .pwm = 0.18f,
                                 .ft = 0, .cut = 175.f, .res = 0.34f, .drive = 2.25f,
                                 .lfo = 0.38f, .lfor = 0.375f, .a = 0.60f, .r = 0.65f,
                                 .sat = 1.85f, .asym = 0.35f, .drift = 0.16f};

/* Clean abyssal sub foundation for Build & Outro */
static const Va     sub_p     = {.sub = 1.0f, .tri = 0.14f, .ft = 0, .cut = 122.f, .res = 0.05f, .a = 0.06f, .r = 0.45f};

/* Talking FM Vowel-Formant Liquid Squelches (triplet formant sweep) */
static const FmP    fmsq_p    = {.ratio = 1.50f, .idx = 2.8f, .idec = 0.20f, .isus = 0.28f, .fb = 0.36f,
                                 .r2 = 3.0f, .i2 = 1.1f, .i2dec = 0.12f,
                                 .lfoi = 1.9f, .lfor = 1.5f, .fold = 1.35f, .foldl = 0.55f,
                                 .f1a = 310.f, .f1b = 960.f, .f2a = 1080.f, .f2b = 2780.f, .fq = 6.8f, .fmix = 0.80f,
                                 .cut = 1550.f, .res = 0.54f, .drive = 1.6f, .lfoc = 1.25f,
                                 .a = 0.008f, .d = 0.22f, .s = 0.48f, .r = 0.18f, .det = 10.f, .glide = 0.06f, .sat = 1.5f};

/* Panning FM Alien Underwater Droplets */
static const FmP    fmdrop_p  = {.ratio = 2.73f, .idx = 4.4f, .idec = 0.052f, .isus = 0.04f, .fb = 0.22f,
                                 .r2 = 5.17f, .i2 = 2.4f, .i2dec = 0.028f,
                                 .lfoi = 0.8f, .lfor = 3.0f,
                                 .f1a = 620.f, .f1b = 2450.f, .f2a = 2100.f, .f2b = 5100.f, .fq = 7.2f, .fmix = 0.68f,
                                 .cut = 5200.f, .res = 0.42f, .drive = 1.3f,
                                 .a = 0.0018f, .d = 0.14f, .s = 0.0f, .r = 0.12f, .det = 14.f, .sat = 1.3f};

/* Underwater Bubbling Granular Droplets (resonant liquid modes gently rising in pitch) */
static const GrainP bubble_p  = {.d0 = 5.5f, .d1 = 11.5f, .dcurve = 1.15f, .f0 = 380.f, .f1 = 2900.f,
                                 .dec0 = 0.022f, .dec1 = 0.095f, .rumble = 0.04f, .wid = 0.86f,
                                 .fall = -0.32f, .noisy = 0.0f, .spread = 10.f};

/* ================================================================
 * 3. PSY-DUB PERCUSSION & PITCHED TABLA PATCHES
 * ================================================================ */
/* Deep Punchy Psy-Kick (tight 140ms decay clears cleanly before triplet 2 at 169.5ms, deep 42Hz body!) */
static const KickP  psykick_p = {.f1 = 42.0f, .a1 = 250.f, .t1 = 0.029f, .a2 = 1020.f, .t2 = 0.0026f,
                                 .hold = 0.018f, .dec = 0.138f, .drive = 2.65f, .click = 0.58f,
                                 .tone = 6800.f, .sub = 0.34f, .sdec = 0.175f};

/* Cavernous Pelagic Taiko booms */
static const KickP  taiko_p   = {.f1 = 55.0f, .a1 = 92.f, .t1 = 0.052f, .a2 = 310.f, .t2 = 0.0030f, .hold = 0.012f,
                                 .dec = 0.36f, .drive = 1.45f, .tone = 2800.f, .noise = 0.55f, .ndec = 0.055f, .nbp = 760.f};

/* Cavernous Dub Snare (splashes into dotted-8th stereo dub delay + cathedral reverb) */
static const SnareP dubsn_p   = {.f0 = 182.f, .bend = 0.52f, .bdec = 0.085f, .body = 0.95f,
                                 .ndec = 0.21f, .noise = 1.0f, .nbp = 2850.f, .nq = 0.72f,
                                 .sizz = 0.75f, .sdec = 0.15f, .nhp = 5400.f,
                                 .drive = 2.15f, .tone = 14200.f, .wid = 0.46f};

/* Pitched Baya (low bass tabla with classic upward palm-press scoop) */
static const ModalP baya_p    = {.set = 8, .dec = 0.36f, .slope = 0.95f, .bright = 0.85f, .hard = 0.0022f,
                                 .wid = 0.22f, .pdrop = -3.4f, .ptime = 0.072f};

/* Pitched Daya (crisp singing harmonic treble tabla) */
static const ModalP daya_p    = {.set = 8, .dec = 0.19f, .slope = 0.58f, .bright = 0.34f, .hard = 0.00055f,
                                 .wid = 0.32f, .pdrop = 1.15f, .ptime = 0.016f};

/* Crisp Triplet Psy-Hats / Shakers & Open Psy-Hat */
static const HatP   psyhat_p  = {.base = 445.f, .dec = 0.025f, .bp = 8200.f, .q = 1.25f, .hp = 4200.f,
                                 .noise = 0.62f, .metal = 0.95f, .wid = 0.46f};
static const HatP   ohat_p    = {.base = 490.f, .dec = 0.145f, .bp = 9200.f, .q = 1.10f, .hp = 5200.f,
                                 .noise = 0.70f, .metal = 1.0f, .att = 0.003f, .wid = 0.58f};

/* Transitions & Abyssal Impacts */
static const FxP    riser_p   = {.type = 0, .f0 = 180.f, .f1 = 7800.f, .q = 2.8f, .curve = 2.3f, .tone = 0.28f, .wid = 0.74f};
static const FxP    swell_p   = {.type = 3, .f0 = 260.f, .f1 = 9600.f, .curve = 1.85f, .wid = 0.70f};
static const FxP    imp_p     = {.type = 2, .f0 = 36.7f, .f1 = 5600.f, .tone = 1.10f, .dec = 1.9f, .wid = 0.54f};

/* ================================================================
 * 4. HARMONIC & RHYTHMIC COMPOSITION TABLES (D Phrygian / Hijaz)
 * ================================================================ */
static const float ROOTS[4]   = {38, 38, 36, 33}; /* D2, D2(Eb/D), C2, A1 */
static const char *CH_LO[4]   = {"D3+A3/4", "Eb3+G3+A3/4", "C3+G3/4", "A2+E3+G3/4"};
static const char *CH_HI[4]   = {"F4+A4+E5/4", "G4+Bb4+D5/4", "G4+C5+D5/4", "D4+E4+A4/4"};
static const char *SPIC[4]    = {
  "D3 A3 D4 E4 F4 E4 D4 A3",
  "D3 Eb3 G3 A3 Bb3 A3 G3 Eb3",
  "C3 G3 C4 D4 G4 D4 C4 G3",
  "A2 E3 A3 D4 E4 D4 A3 E3"
};

/* Helper: Hypnotic Shpongle/Astrix Triplet Rolling Psy-Bass bar (K-b-b K-b-b K-b-b K-b-b) */
static void psybass_bar(int tr, double B, float root, float turn_note, int pop_oct, int climax) {
  const double T = 1.0 / 3.0;
  for (int q = 0; q < 4; q++) {
    float p1 = (q == 3 && turn_note > 0) ? turn_note : root;
    float p2 = p1;
    if (pop_oct && q == 1) p2 = root + 12.f;
    if (climax && q == 3 && turn_note > 0) p2 = turn_note + 12.f;
    /* Triplet 2 & Triplet 3 after every downbeat kick: irresistible rolling triplet momentum */
    note(tr, B + q + T,     T * 0.82, p1, 0.86f);
    note(tr, B + q + 2 * T, T * 0.86, p2, 0.99f);
  }
}

/* Helper: Triplet Rolling Psy-Hat bar */
static void triplet_hat_bar(int tr, int ohtr, double B, float vel, int open_acc) {
  const double T = 1.0 / 3.0;
  for (int q = 0; q < 4; q++) {
    note(tr, B + q,         0.18, 0, vel * 0.42f);
    note(tr, B + q + T,     0.18, 0, vel * 0.72f);
    if (open_acc && (q == 1 || q == 3))
      note(ohtr, B + q + 2 * T, 0.25, 0, vel * 0.76f);
    else
      note(tr, B + q + 2 * T, 0.18, 0, vel * 0.96f);
  }
}

/* Helper: Syncopated Shpongle Baya/Daya Tabla bar (16th + triplet polyrhythm) */
static void tabla_bar(int bya, int dya, double B, int style, float vel) {
  const double T = 1.0 / 3.0;
  /* Baya (low resonant palm-scoop) */
  if (style == 0) {
    /* Ritual build groove */
    hit(bya, B + 0.00, 38, vel * 0.92f);
    hit(bya, B + 1.50, 38, vel * 0.72f);
    hit(bya, B + 2.75, 39, vel * 0.80f);
    hit(bya, B + 3.50, 38, vel * 0.86f);
  } else if (style == 1) {
    /* Triplet psy-dub interlock */
    hit(bya, B + 0.00,      38, vel * 0.85f);
    hit(bya, B + 1.0 + T,   38, vel * 0.76f);
    hit(bya, B + 2.0 + 2*T, 39, vel * 0.88f);
    hit(bya, B + 3.0 + T,   36, vel * 0.78f);
  } else {
    /* Climax kinetic baya drive */
    hit(bya, B + 0.00,      38, vel * 0.92f);
    hit(bya, B + 0.0 + 2*T, 38, vel * 0.68f);
    hit(bya, B + 1.0 + T,   39, vel * 0.82f);
    hit(bya, B + 2.0 + 2*T, 38, vel * 0.92f);
    hit(bya, B + 3.0 + T,   36, vel * 0.78f);
    hit(bya, B + 3.0 + 2*T, 38, vel * 0.88f);
  }
  /* Daya (melodic high treble tabla tuned in D Phrygian/Hijaz) */
  static const float DP[8] = {62, 69, 66, 62, 63, 69, 67, 62}; /* D4 A4 F#4 D4 Eb4 A4 G4 D4 */
  if (style == 0) {
    hit(dya, B + 0.50, DP[0], vel * 0.75f);
    hit(dya, B + 0.75, DP[1], vel * 0.55f);
    hit(dya, B + 1.25, DP[2], vel * 0.82f);
    hit(dya, B + 2.00, DP[3], vel * 0.88f);
    hit(dya, B + 2.50, DP[4], vel * 0.65f);
    hit(dya, B + 3.25, DP[5], vel * 0.86f);
    hit(dya, B + 3.75, DP[6], vel * 0.70f);
  } else {
    hit(dya, B + T,         DP[0], vel * 0.72f);
    hit(dya, B + 2 * T,     DP[1], vel * 0.86f);
    hit(dya, B + 1.0 + 2*T, DP[2], vel * 0.80f);
    hit(dya, B + 2.0 + T,   DP[4], vel * 0.90f);
    hit(dya, B + 2.50,      DP[5], vel * 0.68f);
    hit(dya, B + 3.0 + T,   DP[6], vel * 0.84f);
    hit(dya, B + 3.0 + 2*T, DP[7], vel * 0.94f);
    if (style == 2) {
      hit(dya, B + 1.0 + T, DP[3], vel * 0.62f);
      hit(dya, B + 2.0 + 2*T, DP[1], vel * 0.78f);
    }
  }
}

static void song(void) {
  tempo(118);

  /* ================================================================
   * TRACKS (30 Studio-Balanced Tracks, 0 Tail Warnings)
   * ================================================================ */
  /* Pelagic Cathedral Core */
  int CB  = TRACK(.fn = BOWED,  .p = &cbass_p,   .name = "contrabass", .tail = 12.0f, .gain = -6.0f,  .rev = 0.28f, .cv = 0.46f, .hp = 28,  .width = 0.42f, .gatel = 1, .duck = 0.35f);
  int SM  = TRACK(.fn = BOWED,  .p = &str_mel_p, .name = "bow_cello",  .tail = 7.0f,  .gain = -0.2f,  .rev = 0.32f, .cv = 0.40f, .hp = 135, .gatel = 0.98f, .duck = 0.24f);
  int SH  = TRACK(.fn = BOWED,  .p = &str_hi_p,  .name = "bow_hi",     .tail = 7.5f,  .gain = -1.0f,  .rev = 0.34f, .cv = 0.44f, .hp = 260, .gatel = 0.98f, .duck = 0.24f);
  int BWL = TRACK(.fn = MODAL,  .p = &bowl_p,    .name = "bowl",       .tail = 15.0f, .gain = -6.0f,  .cv = 0.60f,  .hp = 95,  .gatel = 1,  .duck = 0.30f);
  int WHL = TRACK(.fn = MODAL,  .p = &whale_p,   .name = "whale_plt",  .tail = 13.0f, .gain = -4.0f,  .cv = 0.64f,  .dly = 0.36f, .hp = 120, .gatel = 1);
  int GLS = TRACK(.fn = MODAL,  .p = &glass_p,   .name = "glass",      .tail = 19.0f, .gain = -0.8f,  .cv = 0.56f,  .dly = 0.46f, .hp = 420, .hum = 5.5f);
  int HRP = TRACK(.fn = STRING, .p = &harp_p,    .name = "harp",       .tail = 15.0f, .gain = -3.8f,  .cv = 0.48f,  .dly = 0.36f, .hp = 190, .hum = 6.5f, .pan = -0.26f);
  int SPI = TRACK(.fn = STRING, .p = &spic_p,    .name = "spiccato",   .tail = 3.0f,  .gain = -2.5f,  .rev2 = 0.26f, .cv = 0.26f, .hp = 200, .duck = 0.28f, .hum = 3.0f, .gatel = 0.55f);
  int CHL = TRACK(.fn = CHOIR,  .p = &ch_lo_p,   .name = "choir_lo",   .tail = 9.0f,  .gain = -12.2f, .rev = 0.34f, .cv = 0.48f, .hp = 120, .gatel = 1, .duck = 0.32f);
  int CHH = TRACK(.fn = CHOIR,  .p = &ch_hi_p,   .name = "choir_hi",   .tail = 9.0f,  .gain = -14.2f, .rev = 0.36f, .cv = 0.50f, .hp = 260, .gatel = 1, .duck = 0.30f);

  /* Shpongle Psychedelic Soul & Electronic Layers */
  int FLT = TRACK(.fn = FLUTE,  .p = &bansuri_p, .name = "bansuri",    .tail = 3.0f,  .gain = -6.6f,  .rev = 0.30f, .cv = 0.48f, .dly = 0.58f, .hp = 220, .pan = 0.14f, .gatel = 0.98f, .duck = 0.16f);
  int SIT = TRACK(.fn = STRING, .p = &sitar_p,   .name = "sitar",      .tail = 12.0f, .gain = +5.6f,  .rev = 0.24f, .cv = 0.38f, .dly = 0.60f, .hp = 220, .pan = -0.24f, .hum = 4.5f, .duck = 0.18f);
  int DDG = TRACK(.fn = DIDG,   .p = &didg_p,    .name = "didgeridoo", .tail = 3.2f,  .gain = +0.4f,  .rev = 0.20f, .cv = 0.26f, .hp = 52,  .lp = 3800, .width = 0.58f, .gatel = 1, .duck = 0.50f);
  int PSB = TRACK(.fn = VA,     .p = &psybass_p, .name = "psybass",    .tail = 0.6f,  .gain = +0.2f,  .hp = 27,  .lp = 3400, .width = 0.0f, .gatel = 0.96f, .duck = 0.40f);
  int ACD = TRACK(.fn = VA,     .p = &acid303_p, .name = "acid_303",   .tail = 1.0f,  .gain = -0.4f,  .rev = 0.18f, .cv = 0.26f, .dly = 0.62f, .hp = 190, .pan = 0.26f, .apan = 0.40f, .aprate = 6.0f, .gatel = 0.88f, .duck = 0.26f);
  int FMS = TRACK(.fn = FM,     .p = &fmsq_p,    .name = "fm_squelch", .tail = 2.0f,  .gain = +0.2f,  .rev = 0.22f, .cv = 0.30f, .dly = 0.64f, .hp = 250, .apan = 0.72f, .aprate = 3.0f, .duck = 0.24f);
  int FMD = TRACK(.fn = FM,     .p = &fmdrop_p,  .name = "fm_droplet", .tail = 1.6f,  .gain = +2.8f,  .rev = 0.22f, .cv = 0.38f, .dly = 0.68f, .hp = 380, .apan = 0.86f, .aprate = 1.5f, .duck = 0.14f);
  int GRN = TRACK(.fn = GRAIN,  .p = &bubble_p,  .name = "water_grn",  .tail = 2.8f,  .gain = -0.2f,  .cv = 0.52f,  .dly = 0.34f, .hp = 260, .gatel = 1);
  int LSW = TRACK(.fn = VA,     .p = &lorn_sw_p, .name = "lorn_swell", .tail = 5.5f,  .gain = -7.5f,  .rev = 0.30f, .cv = 0.32f, .hp = 100, .gatel = 1);
  int SUB = TRACK(.fn = VA,     .p = &sub_p,     .name = "sub_drone",  .tail = 3.5f,  .gain = -6.8f,  .width = 0.0f, .gatel = 0.96f, .duck = 0.55f);

  /* Psy-Dub & Indian Percussion Bus */
  int K   = TRACK(.fn = KICK,   .p = &psykick_p, .name = "psykick",    .bus = 1, .sc = 1, .tail = 1.6f, .gain = -1.6f, .cv = 0.04f);
  int TK  = TRACK(.fn = KICK,   .p = &taiko_p,   .name = "taiko",      .bus = 1, .tail = 3.0f, .gain = -8.5f, .rev2 = 0.24f, .cv = 0.36f, .hum = 6.0f, .pan = -0.14f);
  int SN  = TRACK(.fn = SNARE,  .p = &dubsn_p,   .name = "dub_snare",  .bus = 1, .tail = 2.0f, .gain = -1.2f, .rev2 = 0.32f, .cv = 0.44f, .dly = 0.72f);
  int BYA = TRACK(.fn = MODAL,  .p = &baya_p,    .name = "tabla_baya", .bus = 1, .tail = 2.8f, .gain = +2.2f, .rev2 = 0.22f, .cv = 0.18f, .hp = 68,  .pan = -0.24f, .hum = 4.0f);
  int DYA = TRACK(.fn = MODAL,  .p = &daya_p,    .name = "tabla_daya", .bus = 1, .tail = 1.8f, .gain = +3.2f, .rev2 = 0.24f, .cv = 0.24f, .dly = 0.38f, .hp = 210, .pan = 0.26f, .hum = 3.5f);
  int HH  = TRACK(.fn = HAT,    .p = &psyhat_p,  .name = "psy_hat",    .bus = 1, .tail = 0.5f, .gain = -4.2f, .rev2 = 0.16f, .dly = 0.26f, .pan = 0.18f, .hum = 2.5f);
  int OH  = TRACK(.fn = HAT,    .p = &ohat_p,    .name = "open_hat",   .bus = 1, .tail = 1.4f, .gain = -4.8f, .rev2 = 0.22f, .dly = 0.34f, .pan = -0.22f, .hum = 3.0f);

  /* Transitions & Impacts */
  int RS  = TRACK(.fn = FX,     .p = &riser_p,   .name = "riser",      .tail = 1.0f,  .gain = -11.5f, .cv = 0.35f, .gatel = 1);
  int SW  = TRACK(.fn = FX,     .p = &swell_p,   .name = "swell",      .tail = 0.6f,  .gain = -10.5f, .cv = 0.26f, .gatel = 1);
  int IM  = TRACK(.fn = FX,     .p = &imp_p,     .name = "impact",     .tail = 12.5f, .gain = -5.2f,  .cv = 0.38f);

  /* ================================================================
   * BARS 0-6 (0.00 - 12.20 s): ABYSSAL CATHEDRAL & BANSURI INVOCATION
   * ================================================================ */
  /* Monumental bowed contrabass + singing bowl + whale resonance plate */
  mel(CB, 0, "D1+A1/24", 0.86f, 0);
  mel(CB, 0, "D2/12~ Eb2/4~ D2/8", 0.56f, 0);
  curve(CB, CUT, "0:-0.7 12:-0.1 24:0.2 37.5:0.4 38.5:-1.5 96:-0.5 110:-1.0");
  curve(CB, VOL, "0:-2.5 16:0 37.5:0 38.4:-26 95.5:-26 96:-3.5");

  mel(BWL, 0, "D3/23.5", 0.80f, 0);
  mel(WHL, bars(1) + 0.5, "A3/3.5~ F3/4.5", 0.80f, 0);
  mel(WHL, bars(4) + 0.0, "Eb3/3.0~ D3/4.0", 0.84f, 0);

  /* Bubbling underwater granular droplets floating across the abyss */
  note(GRN, 0.2, 23.0, 60, 0.82f);
  curve(GRN, MOD, "0:0.6 12:1.1 24:0.8 38:0.2 96:0.7 108:0.35");

  /* Delicate Harp & Resonant Sitar Hijaz/Phrygian call-and-response */
  mel(HRP, bars(0) + 1.0, "D4/.75 A4/.75 E5/2.5 | F5/1.5 r/1.5 A4/1 | "
                          "Eb5/1.5 D5/1.5 A4/1 | G4/1.5 F4/1.5 D4/1", 0.72f, 0);
  mel(SIT, bars(0) + 2.5, "D4/.5~ Eb4/.5~ F#4/1.5 A4/1.5 | r/2 Bb4/.5~ A4/.5~ G4/1~ F#4/2", 0.76f, 0);
  mel(SIT, bars(4) + 0.5, "D4/.5 F#4/.5 A4/.5 Bb4/.5 A4/1~ G4/.5 F#4/.5 | Eb4/1~ D4/2.5", 0.82f, 0);

  /* Shimmering underwater glass chimes */
  hit(GLS, bars(0) + 0.5, 81, 0.56f);
  hit(GLS, bars(2) + 2.5, 75, 0.58f);
  hit(GLS, bars(4) + 3.0, 78, 0.60f);
  hit(GLS, bars(5) + 2.5, 81, 0.64f);

  /* Distant cavernous taiko booms */
  hit(TK, bars(0),       38, 0.74f);
  hit(TK, bars(2),       38, 0.78f);
  hit(TK, bars(4),       38, 0.84f);
  hit(TK, bars(5) + 3.0, 38, 0.84f);

  /* Haunting Raja Ram Bansuri Flute lament with slow Indian meend glides & dub echoes */
  mel(FLT, bars(1) + 1.5,
      "A4/2.0~ Bb4/.5~ A4/1.5 | G4/1.0~ F#4/1.0~ G4/.5~ F#4/1.5 | "
      "Eb4/1.5~ D4/2.5 | r/0.5 D5/1.5~ Eb5/.5~ D5/1.0~ C5/1.0 | "
      "Bb4/1.5~ A4/2.0",
      0.84f, 0);
  curve(FLT, MOD, "6:0.1 14:0.45 22:0.25 72:0.4 88:0.75 98:0.15");
  curve(FLT, VOL, "0:-1.5 24:-1.5 64:0.0 72:0.8 95:0.8 96:-1.0");

  /* ================================================================
   * BARS 6-10 (12.20 - 20.34 s): PSYCHEDELIC RITUAL BUILD
   * ================================================================ */
  /* Circular-breathing Didgeridoo (D1/D2 layered eucalyptus depth, triplet breath LFO) */
  note(DDG, bars(6), 13.8, 38, 0.86f); /* Resonant D2 circular-breathing lip-reed + formants */
  note(SUB, bars(6), 13.8, 26, 0.70f); /* Tectonic D1 sub-octave weight underneath */
  curve(DDG, CUT, "24:-0.45 32:0.15 37.8:0.60 38.4:-1.8 40:-0.2 52:0.25 64:0.35 72:0.45");
  curve(DDG, MOD, "24:0.0 34:0.45 37.8:0.75 40:0.15 56:0.45 72:0.65");
  curve(DDG, VOL, "24:1.2 37.8:1.8 38.3:-28 39.8:-28 40:-0.6 72:0.6");
  curve(SUB, VOL, "24:0.0 37.8:0.0 38.3:-28 39.8:-28 96:0.0");

  /* Mystic Cathedral Choir (a -> o -> u), Spiccato Ostinato, Tabla, Sub, Taiko */
  for (int b = 6; b < 10; b++) {
    int c = b - 6;
    double B = bars(b);
    int last = (b == 9);

    if (!last) {
      mel(CHL, B, CH_LO[c], 0.72f + 0.06f * c, 0);
      if (b >= 7) mel(CHH, B, CH_HI[c], 0.62f + 0.08f * (b - 7), 0);
    } else {
      /* Cut cleanly at beat 38.0 for 2-beat abyssal drop-out! */
      mel(CHL, B, "A2+E3+G3/2.0", 0.90f, 0);
      mel(CHH, B, "D4+E4+A4/2.0", 0.82f, 0);
    }

    arp(SPI, B, last ? 2.0 : 4.0, SPIC[c], 0.25, "0 1 2 3 4 5 6 7", 0.56f + 0.11f * c, 1.0f);

    if (!last) {
      tabla_bar(BYA, DYA, B, 0, 0.72f + 0.09f * c);
    } else {
      /* Kinetic tabla roll stopping dead at beat 38.0 */
      const double T = 1.0 / 3.0;
      hit(BYA, B + 0.0, 38, 0.88f);
      hit(DYA, B + T, 62, 0.78f); hit(DYA, B + 2*T, 66, 0.84f);
      hit(BYA, B + 1.0, 39, 0.92f);
      hit(DYA, B + 1.0 + T, 69, 0.90f); hit(DYA, B + 1.0 + 2*T, 70, 0.96f);
      hit(BYA, B + 1.85, 38, 0.96f);
    }

    if (b == 6) drum(TK, B, 1, "X.......x.....o.", 38, 0.74f);
    if (b == 7) drum(TK, B, 1, "X.....o.x...x.o.", 38, 0.80f);
    if (b == 8) drum(TK, B, 1, "X..o..x.X..ox.xx", 38, 0.86f);
    if (b == 9) {
      DSTEP = 0.125;
      drum(TK, B, 1, "3344556666778899................", 38, 0.76f);
      DSTEP = 0.25;
    }

    note(SUB, B, last ? 2.0 : 3.9, ROOTS[c], 0.56f + 0.08f * c);
  }
  /* Choir morphing a(0) -> o(3) -> u(4) in Build, opening brilliantly in Climax! */
  curve(CHL, MOD, "24:0.0 30:0.4 36:1.0 38.0:1.0 48:0.8 72:-1.8 84:-0.4 96:1.0");
  curve(CHH, MOD, "28:0.0 34:0.6 38.0:1.0 72:-2.2 84:-0.8 94:0.5");
  curve(SPI, VOL, "24:-6 32:-1 37.8:1.5 38.4:-24 72:-2.5 84:0.5 95.8:0");

  /* Rising FM Vowel-Formant Liquid Squelches climbing toward beat 38.0 */
  mel(FMS, bars(7) + 0.5,
      "D3/.75~ Eb3/.75~ F#3/1.0~ A3/1.0 | G3/.5~ A3/.5~ Bb3/1.0~ D4/1.5 | "
      "Eb4/.75~ D4/.75~ F#4/.5",
      0.80f, 0);
  curve(FMS, CUT, "28:-0.7 34:0.3 37.8:1.4 38.4:-2.0 40:0.1 64:0.7 80:1.1");
  curve(FMS, MOD, "28:0.0 37.8:2.4 40:0.4 60:1.2 80:1.8");

  /* Sitar hypnotic build phrase */
  mel(SIT, bars(7), "D4/.5 A4/.5 F#4/.5 Eb4/.5 D4/.5 F#4/.5 A4/.5 Bb4/.5 | "
                    "A4/.5 G4/.5 F#4/.5 Eb4/.5 D4/.5 A4/.5 D5/1.0", 0.74f, 0);

  /* Dark Lorn/Shpongle tape-analog swell climbing to beat 38.0 */
  mel(LSW, bars(6), "D2+A2+E3/4 | D2+Eb2+Bb2/4 | C2+G2+D3/4 | A1+E2+A2/2.0", 0.82f, 0);
  curve(LSW, CUT, "24:-0.9 32:0.35 37.9:2.2 38.4:-2.0");
  curve(LSW, VOL, "24:-8 34:-1 37.9:1.5 38.4:-32");

  /* Riser -> 2-beat abyssal drop-out (beats 38.0 - 40.0) with single dripping dub-echoed glass+sitar ping! */
  note(RS, bars(7), 9.9, 50, 0.84f);
  note(SW, bars(9) + 3.0, 0.98, 50, 0.90f);
  hit(GLS, bars(9) + 2.25, 86, 0.80f);  /* High D6 glass droplet hanging in abyssal silence */
  note(SIT, bars(9) + 2.25, 0.5, 74, 0.88f); /* Matching D5 jawari sitar ping into dotted-8th dub echo! */

  /* Master dramatic breath curve (ALWAYS <= 0.0 dB so true-peak limiter ceiling is never exceeded!) */
  curve(MVOL, 0, "0:-2.6 22:-1.5 37.8:-0.3 38.3:-9.5 39.5:-7.0 39.95:0.0 95.8:0.0 96.5:-1.8 104:-3.6 112:-5.6");

  /* ================================================================
   * BARS 10-18 (20.34 - 36.61 s): HYPNOTIC TRIPLET PSY-DUB DROP
   * ================================================================ */
  hit(IM,  bars(10), 38, 1.0f);
  hit(WHL, bars(10), 50, 0.74f);

  for (int b = 10; b < 18; b++) {
    int i = b - 10;
    double B = bars(b);
    int second_half = (b >= 14);

    /* Heavy deep 4-on-the-floor Psy-Kick with syncopated psy-dub turnarounds */
    const char *kpat = (b == 13) ? "X...X...X...X.x."
                     : (b == 17) ? "X...X...X...x.x."
                     :             "X...X...X...X...";
    drum(K, B, 1, kpat, 0, 1.0f);

    /* Hypnotic TRIPLET Rolling Psy-Bass (K-b-b K-b-b K-b-b K-b-b) */
    float br = (i == 1 || i == 5) ? 38.f : (i == 2 || i == 6) ? 36.f : (i == 3 || i == 7) ? 38.f : 38.f;
    float bt = (i == 1 || i == 5) ? 39.f : (i == 2 || i == 6) ? 34.f : (i == 3 || i == 7) ? 33.f : 38.f;
    psybass_bar(PSB, B, br, bt, (i == 1 || i == 3 || i == 5 || i == 7), 0);

    /* Cavernous Dub Snare on beat 2 with huge dotted-8th dub echo + turnaround fills */
    const char *spat = (b == 13 || b == 17) ? "........X.....oX"
                     : second_half          ? "........X....o.."
                     :                        "........X.......";
    drum(SN, B, 1, spat, 0, 1.0f);

    /* Syncopated Pitched Baya/Daya Tabla polyrhythm */
    tabla_bar(BYA, DYA, B, second_half ? 2 : 1, second_half ? 0.94f : 0.86f);

    /* Crisp Triplet Psy-Hats & Open Hats right from Bar 10 for kinetic propulsion */
    triplet_hat_bar(HH, OH, B, (b == 10) ? 0.68f : second_half ? 0.96f : 0.82f, second_half);

    /* Pelagic Taiko dark sub-accents */
    if (b == 10 || b == 14) hit(TK, B, 38, 0.84f);
    if (second_half) drum(TK, B, 1, "..............x.", 38, 0.74f);
  }
  /* Psy-Bass filter opens richly from Drop -> Climax */
  curve(PSB, CUT, "40:0.0 48:0.20 56:0.35 68:0.50 72:0.60 88:0.80 95:0.50");

  /* Circular-breathing Didgeridoo weaving under bars 10-12 and 14-16 */
  note(DDG, bars(10), 7.8, 38, 0.72f);
  note(DDG, bars(14), 7.8, 38, 0.76f);

  /* Shimmering 303 Acid Counter-Melody (D Hijaz / Phrygian squelch with slides & accents!) */
  mel(ACD, bars(10),
      "D3/.5 r/.25 D3/.25> F#3/.5~ G3/.5 A3/.5> r/.25 G3/.25 F#3/.5~ Eb3/.5 | "
      "D3/.5 r/.25 Eb3/.25> G3/.5~ Bb3/.5 A3/.5> r/.25 G3/.25 F#3/.5~ Eb3/.5 | "
      "C3/.5 r/.25 C3/.25> G3/.5~ Bb3/.5 C4/.5> r/.25 Bb3/.25 G3/.5~ F3/.5 | "
      "A3/.5~ G3/.5 F#3/.5> Eb3/.5 D3/.5 r/.25 A2/.25> D3/.5~ A3/.5",
      0.86f, 0);
  mel(ACD, bars(14),
      "D4/.5> r/.25 D3/.25 F#3/.5~ A3/.5 Bb3/.5> r/.25 A3/.25 G3/.5~ F#3/.5 | "
      "Eb4/.5> r/.25 Eb3/.25 G3/.5~ Bb3/.5 D4/.5> r/.25 Bb3/.25 A3/.5~ G3/.5 | "
      "C4/.5> r/.25 C3/.25 G3/.5~ Bb3/.5 C4/.5> r/.25 Bb3/.25 G3/.5~ F3/.5 | "
      "Bb3/.5~ A3/.5> G3/.5 F#3/.5> Eb3/.5~ D3/.5 A3/.5> D4/.5",
      0.92f, 0);
  curve(ACD, CUT, "40:-0.2 48:0.35 56:0.75 68:1.25 72:1.45 88:1.75 95:1.20");

  /* Panning FM Alien Droplets & Talking Liquid Squelches dancing in the stereo field */
  for (int b = 10; b < 18; b++) {
    double B = bars(b);
    const double T = 1.0 / 3.0;
    static const float DRP[8] = {74, 78, 81, 82, 86, 75, 79, 81};
    note(FMD, B + 0.0 + 2*T, 0.22, DRP[(b * 2) & 7], 0.80f);
    note(FMD, B + 1.0 + T,   0.18, DRP[(b * 3 + 1) & 7], 0.72f);
    note(FMD, B + 2.0 + 2*T, 0.24, DRP[(b * 5 + 2) & 7], 0.86f);
    if (b & 1) {
      mel(FMS, B + 2.5, "A3/.5~ Bb3/.5~ F#3/.5", 0.78f, 0);
    } else {
      mel(FMS, B + 1.5, "D3/.5~ Eb3/.5~ A3/.5", 0.72f, 0);
    }
  }

  /* Pelagic Cathedral emotional spine returning in Drop second half (bars 12-18) */
  mel(SM, bars(12),
      "A4/2.5~ Bb4/.5~ A4/1 | G4/1.5~ F4/.5 E4/2 | "
      "D4/2.0~ Eb4/1.0~ D4/1.0 | C4/1.5~ Bb3/.5 A3/2 | "
      "G3/1.5 A3/1.5 Bb3/1 | A3/2.5~ D4/1.5",
      0.86f, 0);
  mel(CHL, bars(14), "D3+A3/4 | Eb3+G3+A3/4 | C3+G3/4 | A2+E3+G3/4", 0.80f, 0);
  /* Sitar & Bansuri teasing glimpses in bars 14-18 before the grand Climax */
  mel(SIT, bars(14) + 1.0, "D5/.5~ Eb5/.5 F#5/1.0 A5/1.0 | G5/.5 F#5/.5 Eb5/1.0 D5/1.0", 0.82f, 0);
  mel(FLT, bars(16) + 0.5, "A4/1.5~ Bb4/.5~ A4/1.0 G4/1.0 | F#4/1.5~ Eb4/.5~ D4/1.5", 0.84f, 0);

  /* Brief lift swell into Bar 18 Climax */
  note(SW, bars(17) + 3.0, 0.98, 50, 0.78f);

  /* ================================================================
   * BARS 18-24 (36.61 - 48.81 s): TRANSCENDENT CATHEDRAL x SHPONGLE CLIMAX
   * ================================================================ */
  hit(IM,  bars(18), 38, 0.95f);
  hit(GLS, bars(18), 86, 0.78f);
  hit(GLS, bars(22), 81, 0.74f);

  for (int b = 18; b < 24; b++) {
    int c = (b - 18) % 4;
    double B = bars(b);
    int peak = (b >= 22);

    /* Driving Psy-Kick */
    const char *kpat = (b == 21 || b == 23) ? "X...X...X...X.x." : "X...X...X...X...";
    drum(K, B, 1, kpat, 0, 1.0f);

    /* Epic Climax Triplet Rolling Psy-Bass tracing D -> Eb -> C -> Bb/A -> D -> Eb */
    static const float CL_R[6] = {38, 39, 36, 34, 38, 39};
    static const float CL_T[6] = {38, 38, 34, 33, 39, 38};
    psybass_bar(PSB, B, CL_R[b - 18], CL_T[b - 18], 1, 1);

    /* Huge Cavernous Dub Snare + Ghost Rim Accents */
    drum(SN, B, 1, (b == 21 || b == 23) ? "....o...X...o.xX" : "....o...X...o...", 0, 1.0f);

    /* Kinetic Full Tabla + Rolling Triplet Psy-Hats + Open Hats */
    tabla_bar(BYA, DYA, B, 2, 0.96f);
    triplet_hat_bar(HH, OH, B, 0.98f, 1);

    /* Pelagic Taiko + Urgent Spiccato Strings */
    drum(TK, B, 1, "..o...x...o.x.ox", 38, 0.78f);
    arp(SPI, B, 4.0, SPIC[c], 0.25, "0 1 2 3 4 5 6 7", 0.80f, 1.0f);

    /* Radiant Cathedral Choir */
    mel(CHL, B, CH_LO[c], peak ? 0.96f : 0.88f, 0);
    mel(CHH, B, CH_HI[c], peak ? 0.94f : 0.84f, 0);

    /* High-energy Panning FM Alien Droplets + Talking Squelches */
    const double T = 1.0 / 3.0;
    static const float CDRP[6] = {86, 82, 81, 78, 86, 87};
    note(FMD, B + T,         0.20, CDRP[(b - 18) % 6], 0.84f);
    note(FMD, B + 2.0 + 2*T, 0.22, CDRP[(b - 16) % 6], 0.88f);
    mel(FMS, B + 3.0, (b & 1) ? "D4/.5~ Eb4/.5" : "A3/.5~ F#4/.5", 0.82f, 0);
  }

  /* Circular-breathing Didgeridoo surging under the Climax */
  note(DDG, bars(18), 11.8, 38, 0.80f);
  note(DDG, bars(21), 11.8, 38, 0.84f);

  /* Soaring Climax 303 Acid Arp Counter-Melody */
  mel(ACD, bars(18),
      "D4/.5> A3/.5 F#3/.5~ G3/.5 A3/.5> D4/.5 Eb4/.5~ D4/.5 | "
      "Eb4/.5> Bb3/.5 G3/.5~ A3/.5 Bb3/.5> D4/.5 C4/.5~ Bb3/.5 | "
      "C4/.5> G3/.5 F3/.5~ G3/.5 Bb3/.5> C4/.5 D4/.5~ C4/.5 | "
      "Bb3/.5> A3/.5 G3/.5~ F#3/.5 Eb3/.5> D3/.5 A3/.5~ D4/.5 | "
      "D4/.5> F#4/.5 A4/.5~ G4/.5 F#4/.5> D4/.5 Eb4/.5~ F#4/.5 | "
      "G4/.5> Bb4/.5 A4/.5~ G4/.5 F#4/.5> Eb4/.5 D4/.5~ A3/.5",
      0.92f, 0);

  /* ---- SOARING OCTAVE MELODY: Bowed Cello/Strings <-> Raja Ram Bansuri <-> Sitar ---- */
  /* Bars 18-24: Bowed Cello (SM) & High Bowed Strings (SH) in glorious octave gravitas */
  static const char *CLIMAX_STR =
      "D5/2.0~ Eb5/1.0~ D5/1.0 | C5/1.5~ Bb4/.5~ A4/2.0 | "
      "G4/1.5 A4/1.5 Bb4/1.0 | A4/2.5~ G4/1.5 | "
      "D5/1.5~ Eb5/.5~ F#5/1.0~ G5/1.0 | A5/2.0~ Bb5/.5~ A5/1.5";
  mel(SM, bars(18), CLIMAX_STR, 0.96f, -12);
  mel(SH, bars(18), CLIMAX_STR, 0.94f, 0);

  /* Raja Ram Bansuri Flute answering & soaring in ecstatic unison/counterpoint */
  mel(FLT, bars(18) + 2.0,
      "F#5/1.0~ G5/.5~ F#5/.5 | Eb5/1.5~ D5/.5~ C5/1.0 r/1.0 | "
      "D5/1.5~ Eb5/.5~ F#5/1.0~ G5/1.0 | A5/2.0~ Bb5/.5~ A5/1.5 | "
      "D5/1.5~ Eb5/.5~ F#5/1.0~ G5/1.0 | A5/2.0~ Bb5/.5~ A5/1.5",
      0.94f, 0);

  /* Resonant Sitar dazzling Hijaz flourishes & ecstatic peak runs */
  mel(SIT, bars(18),
      "D4/.5 F#4/.5 A4/.5 D5/.5 r/2.0 | Eb4/.5 G4/.5 Bb4/.5 D5/.5 C5/.5 Bb4/.5 A4/1.0 | "
      "G4/.5 Bb4/.5 C5/.5 D5/.5 r/2.0 | A4/.5 G4/.5 F#4/.5 Eb4/.5 D4/.5 F#4/.5 A4/1.0 | "
      "D5/.25 Eb5/.25 F#5/.5 A5/.5 G5/.5 F#5/.5 Eb5/.5 D5/1.0 | "
      "Eb5/.5 G5/.5 Bb5/.5 A5/.5 G5/.5 F#5/.5 Eb5/.5 D5/.5",
      0.88f, 0);

  /* ================================================================
   * BARS 24-28 (48.81 - 56.95 s): OCEANIC HALOCLINE RESOLUTION
   * ================================================================ */
  /* Clean drop-out on Bar 24 into sub-oceanic impact */
  hit(IM,  bars(24), 38, 0.94f);
  hit(K,   bars(24), 0,  0.90f);
  note(SUB, bars(24), 5.0, 38, 0.80f);

  /* Bowed contrabass + Tibetan singing bowl + whale resonance + hushed choir */
  mel(CB,  bars(24), "D1+A1/15.0", 0.78f, 0);
  mel(BWL, bars(24), "D3/15.0", 0.84f, 0);
  mel(WHL, bars(24) + 1.0, "A3/3.5~ D3/6.5", 0.74f, 0);
  mel(CHL, bars(24), "D3+A3/12.5", 0.66f, 0);
  mel(SM,  bars(24), "D4/10.0", 0.68f, 0);

  /* Returning gentle underwater bubbles */
  note(GRN, bars(24) + 0.5, 14.5, 60, 0.76f);

  /* Shimmering glass chimes + delicate sitar & harp resolution */
  hit(GLS, bars(24) + 0.5,  86, 0.70f);
  hit(GLS, bars(25) + 0.5,  81, 0.60f);
  hit(GLS, bars(26) + 0.0,  78, 0.52f);
  hit(GLS, bars(26) + 2.5,  74, 0.44f);
  mel(HRP, bars(24) + 1.5, "D5/1.0 A4/1.0 F#4/1.0 D4/2.5", 0.66f, 0);
  mel(SIT, bars(25) + 1.0, "A4/1.0~ G4/.5~ F#4/1.5~ Eb4/1.0~ D4/3.0", 0.68f, 0);

  /* Final tender echoing Bansuri flute resolution floating into the cathedral */
  mel(FLT, bars(24) + 2.5, "A4/2.0~ G4/1.0~ F#4/1.5~ Eb4/1.0~ D4/5.5", 0.78f, 0);

  /* ================================================================
   * MASTER, ABYSSAL CATHEDRAL SPACE, DUB ECHOES & LOUDNESS
   * ================================================================ */
  length_beats(bars(28)); /* 112 beats @ 118 BPM = 56.95 s */

  /* Procedural Abyssal Cathedral Convolution IR */
  ir_make_cathedral(4.5f, 3800.f, 0x7A4B9C1Du);
  M.irg = -2.4f; M.irpre = 0.022f; M.ihp = 165; M.ilp = 8600;

  /* Lush FDN Hall + Percussion Room */
  M.rt = 3.5f; M.size = 1.24f; M.damp = 4500; M.pre = 0.026f; M.rhp = 185; M.rlp = 9200; M.rduck = 0.36f; M.er = 0.35f;
  M.rt2 = 1.05f; M.size2 = 0.58f; M.damp2 = 6200; M.pre2 = 0.007f;

  /* Dotted-8th Stereo Tape Dub Echo feeding into Cathedral & Hall (M.d2r = 0.28f!) */
  M.dtime = 0.75f; M.dfb = 0.48f; M.dlp = 3800; M.dhp = 280; M.ddrive = 1.45f;
  M.dduck = 0.38f; M.dwid = 0.95f; M.d2r = 0.28f;

  /* Tight Sidechain & Drum Bus Saturation */
  M.drel = 0.40f; M.dshape = 1.6f; M.dbus_drive = 1.38f;

  /* Master Sculpting: Rock-solid mono lows (<150Hz), warm silky -2.2 dB/oct psychedelic sheen */
  M.side_hp = 155; M.hp = 26;
  M.ls_f = 62; M.ls_db = 0.6f;
  M.pk_f = 680; M.pk_db = -0.9f; M.pk_q = 0.72f;
  M.pk2_f = 3200; M.pk2_db = 1.4f; M.pk2_q = 0.68f;
  M.hs_f = 7800; M.hs_db = 0.5f;

  /* Studio Glue Compression, Soft Clipping & True-Peak Limiting */
  M.cthr = -13.5f; M.cratio = 2.0f; M.catt = 0.024f; M.crel = 0.22f;
  M.clip = 0.62f; M.ceil = -1.25f;

  /* Loudness Target: Climax window [bars 18..24] at -9.65 LUFS (True Peak <= -1.20 dBTP!) */
  M.t0 = (float)(bars(18) * SPB);
  M.t1 = (float)(bars(24) * SPB);
  M.lufs = -9.65f;
  M.fade = 3.8f;
}
#include "render.h"
