/* opt_e_shpongle_psychill.c - "SHPONGLE REEF" (Option E for HALOCLINE)
 * Classic Shpongle Psychill / Psy-Dub -> Rolling Psy-Groove audition track.
 * Key: D Phrygian Dominant (D Hijaz: D Eb F# G A Bb C) with D Dorian shadows.
 * Tempo: 126 BPM, 28 bars (112 beats = 53.33 s).
 *
 * Sections:
 *   Bars  0-8  ( 0.00-15.24 s): Underwater Temple Psychill Intro
 *   Bars  8-16 (15.24-30.48 s): Psy-Dub Half-Time Groove + Bar 15 Vacuum Drop-Out
 *   Bars 16-24 (30.48-45.71 s): Full Shpongle Rolling Psy-Groove Climax
 *   Bars 24-28 (45.71-53.33 s): Liquid Dub Dissolution
 */
#include "synth.h"

/* ================================================================
 * 1. SIGNATURE SHPONGLE ACOUSTIC & PSYCHEDELIC PATCH PALETTE
 * ================================================================ */

/* Pelagic Cathedral warm bowed acoustic strings */
static const BowedP cbass_p = {
  .voices = 6, .size = 2, .det = 16, .spread = 0.45f, .bright = 760, .rosin = 0.080f,
  .vib = 0.06f, .drift = 0.055f, .a = 1.4f, .r = 1.3f, .glide = 0.30f, .sub = 0.24f
};
static const BowedP cello_p = {
  .voices = 6, .size = 1, .det = 14, .spread = 0.72f, .bright = 1850, .rosin = 0.068f,
  .vib = 0.12f, .drift = 0.040f, .a = 0.42f, .r = 0.90f, .glide = 0.16f, .sub = 0.12f
};

/* Circular-breathing eucalyptus Didgeridoo (rhythmic dotted-8th + triplet formants) */
static const DidgP didg_p = {
  .buzz = 2.85f, .f1a = 270, .f1b = 760, .f2a = 840, .f2b = 2250, .f3 = 2680,
  .q = 5.8f, .lfor = 0.75f, .lfo2r = 0.3333f, .sub = 0.25f,
  .a = 0.32f, .r = 0.35f, .glide = 0.07f, .wid = 0.74f, .sat = 1.40f
};

/* Raja Ram Bansuri Bamboo Flute (expressive Indian meend glides, breathy chiff) */
static const FluteP flute_p = {
  .breath = 0.24f, .chiff = 0.62f, .overblow = 0.56f,
  .vib = 0.22f, .vibr = 5.2f, .vibd = 0.17f, .glide = 0.068f,
  .a = 0.055f, .r = 0.26f, .warm = 3600, .wid = 0.36f
};

/* Sympathetic Sitar (body=4, jawari buzz=0.68) & warm Middle-Eastern Oud (body=2) */
static const StrP sitar_p = {
  .t60 = 2.8f, .bright = 0.72f, .pick = 0.15f, .disp = 0.18f,
  .body = 4, .bodyg = 0.68f, .buzz = 0.68f, .det = 6.5f, .damp = 0.55f, .exc = 5600
};
static const StrP oud_p = {
  .t60 = 2.2f, .bright = 0.54f, .pick = 0.22f, .disp = 0.10f,
  .body = 2, .bodyg = 0.62f, .buzz = 0.0f, .det = 4.2f, .damp = 0.45f, .exc = 3600
};

/* Tibetan Singing Bowl (set=6) & Underwater Glass Droplets (set=2) */
static const ModalP bowl_p = {
  .set = 6, .dec = 4.5f, .slope = 0.46f, .bright = 0.48f, .hard = 0.0032f,
  .beat = 2.3f, .wid = 0.60f, .bow = 0.85f, .bowa = 1.8f, .jit = 0.005f
};
static const ModalP glass_p = {
  .set = 2, .dec = 2.4f, .slope = 0.55f, .bright = 0.42f, .hard = 0.0007f,
  .beat = 1.5f, .wid = 0.52f
};

/* Underwater Granular Bubble Droplets (resonant harmonic water pops) */
static const GrainP bub_p = {
  .d0 = 4.5f, .d1 = 12.0f, .dcurve = 1.1f, .f0 = 420, .f1 = 2700,
  .dec0 = 0.014f, .dec1 = 0.062f, .rumble = 0.0f, .wid = 0.86f,
  .fall = -0.35f, .noisy = 0.0f, .spread = 11.0f
};

/* Mystic Cathedral Vowel Choir (a -> o -> u morph) */
static const ChoirP choir_p = {
  .voices = 10, .v0 = 0.0f, .v1 = 4.0f, .vt = 3.2f, .breath = 0.12f, .vib = 0.22f,
  .a = 0.85f, .r = 1.10f, .low = 0, .spread = 0.88f, .bright = 2450, .det = 14
};

/* Warm Dub Sub (half-time Psy-Dub) & Phase-Locked 16th-Note Rolling Psy-Bass */
static const Va dsub_p = {
  .uni = 1, .sub = 0.95f, .tri = 0.24f, .saw = 0.14f, .phase_lock = 1,
  .ft = 0, .cut = 135, .res = 0.10f, .drive = 1.35f,
  .a = 0.018f, .d = 0.22f, .s = 0.82f, .r = 0.32f, .glide = 0.045f, .sat = 1.35f
};
static const Va pbass_p = {
  .uni = 1, .saw = 1.0f, .phase_lock = 1,
  .ft = 0, .cut = 124, .res = 0.22f, .kt = 0.25f, .drive = 1.95f,
  .fenv = 3.45f, .fa = 0.0012f, .fd = 0.056f, .fs = 0.0f, .fr = 0.045f,
  .a = 0.0018f, .d = 0.074f, .s = 0.64f, .r = 0.042f, .sat = 1.45f
};

/* Bubbling 303 Acid Resonant Ladder Synth */
static const Va acid_p = {
  .uni = 1, .saw = 0.85f, .sq = 0.30f, .pw = 0.42f, .phase_lock = 1,
  .ft = 0, .cut = 320, .res = 0.68f, .kt = 0.35f, .drive = 2.35f,
  .fenv = 3.1f, .fa = 0.002f, .fd = 0.11f, .fs = 0.08f, .fr = 0.075f,
  .acc = 1.45f, .glide = 0.048f,
  .a = 0.002f, .d = 0.14f, .s = 0.48f, .r = 0.072f, .sat = 1.75f, .asym = 0.28f
};

/* FM Liquid Psychedelic Squelches & Vowel-Formant Morphs */
static const FmP sq1_p = {
  .ratio = 2.0f, .idx = 2.6f, .idec = 0.16f, .isus = 0.35f, .fb = 0.32f,
  .r2 = 3.5f, .i2 = 1.1f, .i2dec = 0.09f,
  .lfoi = 2.8f, .lfor = 1.5f, .fold = 1.85f, .foldl = 1.4f,
  .f1a = 340, .f1b = 1150, .f2a = 950, .f2b = 2900, .fq = 5.5f, .fmix = 0.82f,
  .cut = 1600, .res = 0.42f, .drive = 1.5f, .lfoc = 1.35f,
  .a = 0.014f, .d = 0.22f, .s = 0.55f, .r = 0.22f, .det = 9.0f, .glide = 0.065f, .sat = 1.4f
};
static const FmP sq2_p = {
  .ratio = 3.0f, .idx = 3.4f, .idec = 0.075f, .isus = 0.15f, .fb = 0.25f,
  .lfoi = 3.2f, .lfor = 3.0f, .fold = 2.2f, .foldl = 1.6f,
  .f1a = 620, .f1b = 2200, .f2a = 1800, .f2b = 4600, .fq = 6.2f, .fmix = 0.78f,
  .cut = 2800, .res = 0.48f, .drive = 1.4f, .lfoc = 1.5f,
  .a = 0.004f, .d = 0.11f, .s = 0.20f, .r = 0.14f, .det = 14.0f, .glide = 0.035f, .sat = 1.3f
};

/* Drums & Indian Tribal Percussion */
static const KickP kdub_p = {
  .f1 = 36.71f, .a1 = 128, .t1 = 0.036f, .a2 = 420, .t2 = 0.0032f,
  .hold = 0.022f, .dec = 0.19f, .drive = 1.85f, .click = 0.22f,
  .tone = 3800, .sub = 0.34f, .sdec = 0.30f
};
static const KickP kpsy_p = {
  .f1 = 36.71f, .a1 = 175, .t1 = 0.022f, .a2 = 780, .t2 = 0.0026f,
  .hold = 0.012f, .dec = 0.088f, .drive = 1.75f, .click = 0.34f,
  .tone = 6200, .sub = 0.0f, .sdec = 0.0f
};
static const ModalP baya_p = {
  .set = 8, .dec = 0.42f, .slope = 0.65f, .bright = 0.62f, .hard = 0.0020f,
  .wid = 0.26f, .jit = 0.004f, .pdrop = 3.5f, .ptime = 0.045f
};
static const ModalP daya_p = {
  .set = 8, .dec = 0.22f, .slope = 0.78f, .bright = 0.32f, .hard = 0.0007f,
  .wid = 0.30f, .jit = 0.005f, .pdrop = 0.55f, .ptime = 0.012f
};
static const SnareP rim_p = {
  .f0 = 390, .bend = 0.35f, .bdec = 0.042f, .body = 0.78f,
  .ndec = 0.115f, .noise = 0.75f, .nbp = 2800, .nq = 1.25f,
  .nhp = 5600, .sizz = 0.42f, .sdec = 0.085f,
  .drive = 1.65f, .tone = 12000, .wid = 0.42f
};
static const HatP shk_p = {
  .base = 580, .dec = 0.036f, .bp = 6200, .q = 1.25f, .hp = 3600,
  .noise = 0.92f, .metal = 0.24f, .att = 0.0045f, .wid = 0.52f
};
static const HatP ohat_p = {
  .base = 460, .dec = 0.080f, .bp = 8200, .q = 1.35f, .hp = 5200,
  .noise = 0.58f, .metal = 0.85f, .att = 0.0012f, .wid = 0.46f
};

/* Transitions & Dub Impacts */
static const FxP ris_p = {
  .type = 0, .f0 = 200, .f1 = 7600, .q = 3.2f, .curve = 2.3f, .tone = 0.26f, .wid = 0.76f
};
static const FxP swl_p = {
  .type = 3, .f0 = 280, .f1 = 9800, .q = 2.4f, .curve = 1.9f, .wid = 0.70f
};
static const FxP imp_p = {
  .type = 2, .f0 = 36.7f, .f1 = 4800, .tone = 0.95f, .dec = 1.8f, .wid = 0.56f
};

/* ================================================================
 * 2. HELPER PATTERNS (D Phrygian Dominant: D Eb F# G A Bb C)
 * ================================================================ */

/* Rolling 16th-note Psy-Bass helper: K-b-b-b on beats 0..3 with musical octave pops */
static void psy_bass_bar(int tr, double B, float r0, float r1, float r2, float r3, float vel, int pop_end) {
  float roots[4] = {r0, r1, r2, r3};
  for (int bt = 0; bt < 4; bt++) {
    double t0 = B + bt;
    float p = roots[bt];
    note(tr, t0 + 0.25, 0.22, p, vel * 0.84f);
    note(tr, t0 + 0.50, 0.22, p, vel * 0.98f);
    float p3 = (bt == 3 && pop_end) ? p + 12.f : p;
    note(tr, t0 + 0.75, 0.22, p3, vel * (pop_end && bt == 3 ? 0.96f : 0.91f));
  }
}

/* Tribal Indian Tabla pattern generator (Baya D2/G2/A2 + Daya D4/F#4/G4/A4) */
static void tabla_bar(int baya, int daya, double B, int style, float vel) {
  /* style 0: light psychill intro; 1: psy-dub syncopated; 2: full psy-groove tribal */
  if (style == 0) {
    /* Gentle meditative Keherwa groove */
    hit(baya, B + 0.00, 38, vel * 0.85f); /* D2 */
    hit(baya, B + 1.50, 43, vel * 0.62f); /* G2 */
    hit(baya, B + 2.75, 38, vel * 0.72f); /* D2 */
    hit(daya, B + 0.50, 62, vel * 0.68f); /* D4 */
    hit(daya, B + 1.00, 69, vel * 0.78f); /* A4 */
    hit(daya, B + 2.00, 62, vel * 0.72f); /* D4 */
    hit(daya, B + 2.50, 66, vel * 0.62f); /* F#4 */
    hit(daya, B + 3.25, 69, vel * 0.75f); /* A4 */
    hit(daya, B + 3.75, 62, vel * 0.58f); /* D4 */
  } else if (style == 1) {
    /* Rich Psy-Dub polyrhythm */
    hit(baya, B + 0.00, 38, vel * 0.94f);
    hit(baya, B + 0.75, 43, vel * 0.64f);
    hit(baya, B + 1.75, 38, vel * 0.84f);
    hit(baya, B + 2.50, 45, vel * 0.72f);
    hit(baya, B + 3.50, 38, vel * 0.82f);

    hit(daya, B + 0.25, 62, vel * 0.66f);
    hit(daya, B + 0.50, 69, vel * 0.82f);
    hit(daya, B + 1.25, 66, vel * 0.74f);
    hit(daya, B + 1.50, 62, vel * 0.68f);
    hit(daya, B + 2.00, 69, vel * 0.88f);
    hit(daya, B + 2.75, 67, vel * 0.72f);
    hit(daya, B + 3.00, 62, vel * 0.82f);
    hit(daya, B + 3.25, 66, vel * 0.65f);
    hit(daya, B + 3.75, 69, vel * 0.78f);
  } else {
    /* High-energy Shpongle tribal rolling tabla */
    hit(baya, B + 0.25, 38, vel * 0.82f);
    hit(baya, B + 0.75, 43, vel * 0.76f);
    hit(baya, B + 1.50, 38, vel * 0.88f);
    hit(baya, B + 2.25, 45, vel * 0.74f);
    hit(baya, B + 2.75, 43, vel * 0.84f);
    hit(baya, B + 3.50, 38, vel * 0.92f);

    hit(daya, B + 0.25, 69, vel * 0.74f);
    hit(daya, B + 0.50, 62, vel * 0.86f);
    hit(daya, B + 0.75, 66, vel * 0.68f);
    hit(daya, B + 1.25, 69, vel * 0.88f);
    hit(daya, B + 1.75, 62, vel * 0.74f);
    hit(daya, B + 2.25, 67, vel * 0.80f);
    hit(daya, B + 2.50, 62, vel * 0.84f);
    hit(daya, B + 3.00, 69, vel * 0.90f);
    hit(daya, B + 3.25, 66, vel * 0.72f);
    hit(daya, B + 3.75, 62, vel * 0.86f);
  }
}

/* ================================================================
 * 3. COMPOSITION: 28 BARS @ 126 BPM (53.33 s)
 * ================================================================ */
static void song(void) {
  tempo(126);

  /* ---- Carefully Balanced Studio Tracks (0 tail warnings) ---- */
  int CB   = TRACK(.fn = BOWED,  .p = &cbass_p, .name = "contrabass", .tail = 10.5f, .gain = -5.5f,  .rev = 0.24f, .cv = 0.44f, .hp = 32,  .width = 0.48f, .gatel = 1, .duck = 0.35f);
  int CEL  = TRACK(.fn = BOWED,  .p = &cello_p, .name = "cello",      .tail = 8.0f,  .gain = -0.8f,  .rev = 0.28f, .cv = 0.42f, .hp = 115, .width = 0.78f, .gatel = 0.98f, .duck = 0.32f);
  int DID  = TRACK(.fn = DIDG,   .p = &didg_p,  .name = "didgeridoo", .tail = 3.6f,  .gain = +8.5f,  .rev2 = 0.18f,.cv = 0.24f, .hp = 46,  .lp = 4200, .gatel = 0.98f, .duck = 0.50f);

  int BWL  = TRACK(.fn = MODAL,  .p = &bowl_p,  .name = "sing_bowl",  .tail = 28.0f, .gain = -3.0f,  .cv = 0.64f,  .hp = 110, .gatel = 1, .duck = 0.28f);
  int GLS  = TRACK(.fn = MODAL,  .p = &glass_p, .name = "aqua_glass", .tail = 15.5f, .gain = +1.0f,  .cv = 0.56f,  .dly = 0.48f, .hp = 480, .pan = 0.24f, .hum = 5.0f);
  int BUB  = TRACK(.fn = GRAIN,  .p = &bub_p,   .name = "bubbles",    .tail = 1.4f,  .gain = +2.2f,  .cv = 0.48f,  .dly = 0.44f, .hp = 320, .gatel = 1);

  int FLU  = TRACK(.fn = FLUTE,  .p = &flute_p, .name = "bansuri",    .tail = 2.8f,  .gain = -8.4f,  .rev = 0.22f, .cv = 0.48f, .dly = 0.68f, .hp = 240, .pan = 0.08f, .hum = 4.5f, .duck = 0.16f);
  int SIT  = TRACK(.fn = STRING, .p = &sitar_p, .name = "sitar",      .tail = 4.5f,  .gain = +4.8f,  .rev = 0.20f, .cv = 0.38f, .dly = 0.50f, .hp = 210, .pan = -0.34f,.hum = 4.5f, .duck = 0.20f);
  int OUD  = TRACK(.fn = STRING, .p = &oud_p,   .name = "oud",        .tail = 3.8f,  .gain = +2.2f,  .rev2 = 0.20f,.cv = 0.32f, .dly = 0.42f, .hp = 155, .pan = 0.34f, .hum = 4.5f, .duck = 0.22f);
  int CHO  = TRACK(.fn = CHOIR,  .p = &choir_p, .name = "choir_myst", .tail = 9.5f,  .gain = -12.6f, .rev = 0.30f, .cv = 0.56f, .hp = 220, .gatel = 1, .duck = 0.44f);

  int DSUB = TRACK(.fn = VA,     .p = &dsub_p,  .name = "dub_sub",    .tail = 3.0f,  .gain = -4.0f,  .hp = 28, .lp = 175, .width = 0.0f, .gatel = 0.94f, .duck = 0.50f);
  int PBAS = TRACK(.fn = VA,     .p = &pbass_p, .name = "psy_bass",   .tail = 0.7f,  .gain = -1.0f,  .hp = 28, .lp = 2600,.width = 0.0f, .gatel = 0.90f, .duck = 0.30f);
  int ACID = TRACK(.fn = VA,     .p = &acid_p,  .name = "acid_303",   .tail = 1.0f,  .gain = -4.0f,  .cv = 0.26f,  .dly = 0.48f, .hp = 185, .lp = 6600, .apan = 0.54f, .aprate = 6.0f, .duck = 0.26f);

  int SQ1  = TRACK(.fn = FM,     .p = &sq1_p,   .name = "fm_squelch", .tail = 2.4f,  .gain = +1.4f,  .cv = 0.32f,  .dly = 0.58f, .hp = 260, .lp = 7200, .apan = 0.78f, .aprate = 3.0f, .duck = 0.24f);
  int SQ2  = TRACK(.fn = FM,     .p = &sq2_p,   .name = "fm_zap",     .tail = 1.6f,  .gain = +1.0f,  .cv = 0.28f,  .dly = 0.54f, .hp = 480, .lp = 8200, .apan = 0.82f, .aprate = 1.5f, .duck = 0.20f);

  int KDUB = TRACK(.fn = KICK,   .p = &kdub_p,  .name = "dub_kick",   .bus = 1, .sc = 1, .tail = 2.8f, .gain = -2.8f, .rev2 = 0.08f, .cv = 0.06f);
  int KPSY = TRACK(.fn = KICK,   .p = &kpsy_p,  .name = "psy_kick",   .bus = 1, .sc = 1, .tail = 1.2f, .gain = -1.8f, .rev2 = 0.05f);
  int BAYA = TRACK(.fn = MODAL,  .p = &baya_p,  .name = "tabla_baya", .bus = 1, .tail = 3.2f, .gain = +3.3f, .rev2 = 0.26f, .cv = 0.18f, .hp = 55,  .pan = -0.26f, .hum = 4.5f, .duck = 0.14f);
  int DAYA = TRACK(.fn = MODAL,  .p = &daya_p,  .name = "tabla_daya", .bus = 1, .tail = 2.0f, .gain = +3.0f, .rev2 = 0.28f, .dly = 0.28f, .cv = 0.18f, .hp = 220, .pan = 0.28f, .hum = 4.0f);
  int RIM  = TRACK(.fn = SNARE,  .p = &rim_p,   .name = "dub_rim",    .bus = 1, .tail = 1.4f, .gain = -1.2f, .rev2 = 0.30f, .dly = 0.58f, .cv = 0.26f, .pan = -0.14f, .hum = 3.0f);
  int SHK  = TRACK(.fn = HAT,    .p = &shk_p,   .name = "shaker",     .bus = 1, .tail = 0.45f,.gain = -6.2f, .rev2 = 0.14f, .dly = 0.16f, .pan = 0.36f, .swing = 0.10f, .hum = 3.5f);
  int OHAT = TRACK(.fn = HAT,    .p = &ohat_p,  .name = "psy_hat",    .bus = 1, .tail = 0.85f,.gain = -4.4f, .rev2 = 0.16f, .dly = 0.16f, .pan = -0.32f,.hum = 2.5f);

  int RIS  = TRACK(.fn = FX,     .p = &ris_p,   .name = "riser",      .tail = 1.0f,  .gain = -6.0f,  .cv = 0.38f, .dly = 0.28f, .gatel = 1);
  int SWL  = TRACK(.fn = FX,     .p = &swl_p,   .name = "rev_swell",  .tail = 0.6f,  .gain = -8.5f,  .cv = 0.30f, .gatel = 1);
  int IMP  = TRACK(.fn = FX,     .p = &imp_p,   .name = "dub_impact", .tail = 12.5f, .gain = -4.8f,  .cv = 0.44f, .dly = 0.28f);

  /* ================================================================
   * BARS 0-8 (0.00 - 15.24 s): UNDERWATER TEMPLE PSYCHILL INTRO
   * ================================================================ */
  /* Warm Pelagic Cathedral contrabass & cello foundation */
  mel(CB,  bars(0), "D1+A1/16 | D1+A1/16", 0.84f, 0);
  curve(CB, VOL, "0:-4.0 8:0.0 28:0.0 32:-10.0 35:-28.0 95:-28.0 96:-2.0 108:-3.0");
  curve(CB, CUT, "0:-0.7 16:0.0 31:0.25 96:-0.3");

  mel(CEL, bars(4), "F#3/4~ G3/4 | Bb3/4~ A3/4", 0.72f, 0);
  curve(CEL, VOL, "16:-3.0 24:0.0 31:0.0 33:-3.5 60:-1.5 61.9:-1.5 62.15:-32.0 96:-2.0");

  /* Sacred Tibetan singing bowl & underwater bubble droplets */
  mel(BWL, bars(0), "D3/14", 0.82f, 0);
  mel(BWL, bars(4), "A3/12", 0.64f, 0);
  note(BUB, bars(0), 30.5, 60, 0.78f);
  curve(BUB, MOD, "0:0.45 12:0.95 28:1.15 32:0.55 60:0.40 62.1:0.10 64:0.75 94:0.85 96:1.10 106:0.45");

  /* Shimmering underwater glass chimes (Phrygian Dominant) */
  hit(GLS, bars(0) + 1.0, 81, 0.62f); /* A5 */
  hit(GLS, bars(1) + 2.5, 78, 0.56f); /* F#5 */
  hit(GLS, bars(2) + 3.0, 75, 0.60f); /* Eb5 */
  hit(GLS, bars(3) + 2.0, 74, 0.58f); /* D5 */
  hit(GLS, bars(5) + 1.5, 81, 0.60f); /* A5 */
  hit(GLS, bars(7) + 2.0, 82, 0.64f); /* Bb5 */

  /* Circular-breathing D1 Didgeridoo fading in smoothly at Bar 2 */
  note(DID, bars(2), 23.8, 26, 0.86f); /* D1 continuous circular-breathing through Intro -> Bar 8 */
  curve(DID, VOL, "8:-20.0 16:-3.0 28:0.0 32:0.8 60:1.2 61.9:1.2 62.15:-32.0 64:-6.0 80:-4.8 95.8:-32.0");
  curve(DID, MOD, "8:-0.4 20:0.1 32:0.35 48:0.65 60:0.85 64:0.45 84:0.75");

  /* Bansuri Flute expressive dynamics curve: intimate intro -> soaring climax -> gentle farewell */
  curve(FLU, VOL, "8:-2.0 24:-1.0 40:0.0 62.2:1.2 64:1.2 80:1.8 96:-1.5");

  /* Hypnotic Sitar Phrygian Dominant motif (Bars 0.5 - 8) */
  mel(SIT, bars(0) + 2.0,
      "D3/.5 A3/.5 D4/.5 Eb4/.5 | F#4/1.0 Eb4/.5 D4/.5 A3/1.0 D4/1.0 | "
      "Eb4/.5 F#4/.5 G4/.5 F#4/.5 Eb4/1.0 D4/1.0 | A3/.5 D4/.5 F#4/.5 A4/.5 G4/1.0 F#4/1.0 | "
      "D4/.5 Eb4/.5 F#4/.5 A4/.5 Bb4/1.0 A4/.5 G4/.5 | F#4/.5 Eb4/.5 D4/.5 A3/.5 D4/2.0 | "
      "Eb4/.5 G4/.5 Bb4/.5 A4/.5 G4/.5 F#4/.5 Eb4/.5 D4/.5 | F#4/.5 A4/.5 D5/.5 A4/.5 F#4/1.0 D4/1.0",
      0.76f, 0);

  /* HERO: Raja Ram Bansuri Flute Intro Solo (Bars 2 - 7.5) with Indian meend glides */
  mel(FLU, bars(2),
      "D5/1.25~ Eb5/.5~ F#5/1.75 r/.5 | G5/.75~ F#5/.75~ Eb5/.5 D5/2.0 | "
      "r/1.0 A4/.5~ D5/.75~ F#5/1.25 G5/.5 | A5/1.5~ Bb5/.5~ A5/1.0~ G5/1.0 | "
      "F#5/1.25~ Eb5/.5~ D5/1.5 r/.75 | D5/.5~ F#5/.5~ A5/1.25~ G5/.75~ F#5/1.0",
      0.86f, 0);

  /* Light pitched tabla enters at Bar 4; bamboo shaker fades in at Bar 6 */
  for (int b = 4; b < 8; b++) {
    tabla_bar(BAYA, DAYA, bars(b), 0, 0.62f + 0.08f * (b - 4));
  }
  for (int b = 6; b < 8; b++) {
    drum(SHK, bars(b), 1, "x.o.x.o.x.o.x.ox", 0, 0.55f + 0.14f * (b - 6));
  }
  /* First mysterious liquid FM squelch whisper teasing the drop at Bar 7 */
  mel(SQ1, bars(7) + 1.0, "D4/1.25~ F#4/1.25", 0.68f, 0);

  /* ================================================================
   * BARS 8-16 (15.24 - 30.48 s): PSY-DUB HALF-TIME GROOVE
   * ================================================================ */
  hit(IMP, bars(8), 38, 0.88f);
  note(DID, bars(8), 29.9, 26, 0.90f); /* Continuous circular-breathing through Bar 15.5 */

  /* Warm acoustic cello counter-melody in Psy-Dub */
  mel(CEL, bars(8),
      "D3/4 | Eb3/2.5~ G3/1.5 | Bb3/2~ A3/2 | G3/2~ F#3/2 | "
      "D3/4 | Eb3/2~ Bb3/2 | A3/2~ G3/2 | F#3/2.0",
      0.74f, 0);

  /* Mystic Choir a -> o -> u swells entering Bar 10, cutting dead at beat 62.0! */
  mel(CHO, bars(10),
      "G4+Bb4+D5/4 | Eb4+G4+Bb4/4 | D4+F#4+A4/4 | Eb4+G4+Bb4/4 | G4+Bb4+D5/4 | A4+C5+Eb5/2.0",
      0.78f, 0);
  curve(CHO, MOD, "40:0.0 48:-1.5 56:-2.8 62.0:-3.5 64:-0.5 76:-2.2 88:-3.4 96:-1.0");
  curve(CHO, VOL, "40:-4.0 52:0.0 61.9:1.0 62.15:-32.0 64:-1.5 80:0.5 96:-4.0");

  /* Dub delay throw automation on RIM: throw beats 3 of odd bars into dub echo! */
  curve(RIM, FXS, "32:0.35 34.0:0.35 34.2:1.25 35.0:0.35 42.0:0.35 42.2:1.30 43.0:0.35 "
                  "50.0:0.35 50.2:1.35 51.0:0.35 58.0:0.35 58.2:1.35 59.0:0.35 "
                  "64:0.45 78.5:1.30 80:0.45 94.5:1.40 96:0.45");

  for (int b = 8; b < 15; b++) {
    int c = (b - 8) % 4;
    double B = bars(b);

    /* Deep half-time Psy-Dub kick */
    const char *kpat = (b == 11 || b == 14) ? "X.........x..x.." : "X..........x....";
    drum(KDUB, B, 1, kpat, 0, 0.96f);

    /* Crisp dub rimshot on beat 3 (+ subtle ghost) */
    drum(RIM, B, 1, (b % 2 == 1) ? "........X.....o." : "........X.......", 0, 0.88f);

    /* Syncopated Indian Tabla polyrhythm */
    tabla_bar(BAYA, DAYA, B, 1, 0.84f + 0.02f * (b - 8));

    /* Organic 16th-note shaker */
    drum(SHK, B, 1, "x.oXx.o.x.oXx.ox", 0, 0.82f);

    /* Deep warm Dub Sub (D2 produces D1 36.7 Hz via sub osc!) */
    if (c == 0) mel(DSUB, B, "D2/1.75 r/.25 D2/.75 A1/1.25", 0.94f, 0);
    if (c == 1) mel(DSUB, B, "Eb2/1.75 r/.25 Eb2/1.0 D2/1.0", 0.92f, 0);
    if (c == 2) mel(DSUB, B, "G2/1.5 F#2/1.0 Eb2/1.5", 0.92f, 0);
    if (c == 3) mel(DSUB, B, "Eb2/1.5 D2/1.5 A1/1.0", 0.94f, 0);

    /* Middle-Eastern Oud dub skank & modal chords */
    if (c == 0) mel(OUD, B, "r/.5 D3+F#3+A3/.75 r/.75 D3+A3/.5 F#3/.5 D3+F#3+A3/1.0", 0.78f, 0);
    if (c == 1) mel(OUD, B, "r/.5 Eb3+G3+Bb3/.75 r/.75 Eb3+Bb3/.5 G3/.5 Eb3+G3+Bb3/1.0", 0.78f, 0);
    if (c == 2) mel(OUD, B, "r/.5 G3+Bb3+D4/.75 r/.75 G3+D4/.5 F#3/.5 Eb3+G3+Bb3/1.0", 0.78f, 0);
    if (c == 3) mel(OUD, B, "r/.5 Eb3+G3+Bb3/.75 r/.75 D3+F#3+A3/.75 A3/.75", 0.80f, 0);

    /* Interlocking Sitar arpeggios */
    if (c == 0) arp(SIT, B, 4.0, "D3 A3 D4 Eb4 F#4 A4", 0.5, "0 2 4 3 5 4 2 1", 0.72f, 1.1f);
    if (c == 1) arp(SIT, B, 4.0, "D3 Eb3 G3 Bb3 D4 F#4", 0.5, "0 1 3 2 4 5 3 1", 0.72f, 1.1f);
    if (c == 2) arp(SIT, B, 4.0, "G3 Bb3 D4 Eb4 F#4 G4", 0.5, "0 1 2 4 5 3 2 0", 0.74f, 1.1f);
    if (c == 3) arp(SIT, B, 4.0, "Eb3 G3 Bb3 A3 F#3 D3", 0.5, "0 1 2 3 4 5 4 3", 0.76f, 1.1f);
  }

  /* Psy-Dub Bansuri Flute soulful phrases (Bars 10 - 14) */
  mel(FLU, bars(10),
      "G5/1.0~ Bb5/.75~ A5/.75~ G5/.5 F#5/1.0 | Eb5/.75~ F#5/.75~ Eb5/.5 D5/2.0 | "
      "D5/.5~ F#5/.5~ A5/1.5~ Bb5/.5~ A5/1.0 | G5/.75~ F#5/.75~ Eb5/.5 D5/1.5 r/.5",
      0.88f, 0);

  /* Swirling auto-panned FM liquid alien squelches & water zaps in Psy-Dub */
  mel(SQ1, bars(9) + 1.5,  "Eb4/1.0~ G4/1.0~ D4/.75", 0.82f, 0);
  mel(SQ2, bars(11) + 2.0, "A5/.5~ F#5/.5~ Eb5/.5", 0.76f, 0);
  mel(SQ1, bars(12) + 2.5, "F#4/.75~ A4/.75~ Bb4/1.0", 0.84f, 0);
  mel(SQ2, bars(13) + 1.5, "D6/.25 Bb5/.25 A5/.5~ F#5/.5", 0.78f, 0);
  mel(SQ1, bars(14) + 1.0, "D4/.75~ Eb4/.75~ F#4/.75~ A4/.75", 0.86f, 0);

  /* ---- BAR 15 (Beats 60 - 64): TENSION BUILD + DRAMATIC VACUUM DROP-OUT! ---- */
  note(RIS, bars(14), 6.05, 50, 0.90f); /* Climbs from Bar 14.0 to Beat 62.05! */
  mel(DSUB, bars(15), "D2/2.0", 0.92f, 0);
  hit(KDUB, bars(15) + 0.0, 0, 0.92f);
  hit(KDUB, bars(15) + 1.0, 0, 0.94f);
  hit(KDUB, bars(15) + 1.75, 0, 0.96f);
  /* Rapid tribal Indian tabla roll accelerating to Beat 62.0 then STOPPING DEAD! */
  DSTEP = 0.25;
  drum(BAYA, bars(15), 1, "x.x.x.xX", 38, 0.92f);
  DSTEP = 0.125;
  drum(DAYA, bars(15), 1, "4566778899XX99XX", 62, 0.90f);
  drum(DAYA, bars(15) + 0.0625, 1, "..4.5.6.7.8.9.X.", 69, 0.76f);
  DSTEP = 0.25;
  mel(SQ1, bars(15), "D4/.5~ F#4/.5~ A4/.5~ D5/.5", 0.88f, 0);

  /* >>> VACUUM DROP-OUT (Beats 62.0 - 64.0): LONE ECHOING BANSURI FLUTE! <<< */
  mel(FLU, bars(15) + 2.35, "A5/.55~ F#5/.45", 0.90f, 0);
  note(SWL, bars(15) + 3.22, 0.76, 50, 0.92f);

  /* ================================================================
   * BARS 16-24 (30.48 - 45.71 s): FULL SHPONGLE ROLLING PSY-GROOVE CLIMAX!
   * ================================================================ */
  hit(IMP, bars(16), 38, 0.96f);
  note(DID, bars(16), 31.6, 26, 0.84f); /* Subtle tribal formant chugging underneath */
  note(BUB, bars(16), 31.0, 60, 0.66f);

  /* Psy-Bass filter smoothly opens across Bar 16 -> full laser-tight punch Bars 17-23 */
  curve(PBAS, CUT, "64:-0.65 68:0.0 76:0.22 80:0.35 92:0.42 96:0.0");
  curve(PBAS, VOL, "64:-2.0 66.5:0.0 95.8:0.0");

  /* 303 Acid Bubbler filter sweep curve (grows from bubbly to hypnotic climax!) */
  curve(ACID, CUT, "68:-0.6 76:0.25 80:0.55 88:1.10 94:1.35 96:-0.5");

  for (int b = 16; b < 24; b++) {
    int c = (b - 16) % 4;
    double B = bars(b);
    int peak = (b >= 20);

    /* Precision 4-on-the-floor D1 Psy-Kick (f1 = 36.71 Hz!) */
    const char *pk = (b == 19 || b == 23) ? "X...X...X...X.x." : "X...X...X...X...";
    drum(KPSY, B, 1, pk, 0, 1.0f);

    /* Razor-tight phase-locked 16th-note rolling Psy-Bass (K-b-b-b) in D Phrygian Dominant */
    /* D1=26 (36.7Hz), Eb1=27 (38.9Hz), F#1=30 (46.2Hz), G1=31 (49.0Hz), A1=33 (55.0Hz) */
    if (c == 0) psy_bass_bar(PBAS, B, 26, 26, 26, 26, 0.96f, 1);
    if (c == 1) psy_bass_bar(PBAS, B, 26, 26, 27, 27, 0.96f, 0);
    if (c == 2) psy_bass_bar(PBAS, B, 31, 31, 30, 27, 0.95f, 0);
    if (c == 3) psy_bass_bar(PBAS, B, 26, 26, 33, 27, 0.97f, 1);

    /* Full tribal Indian Baya + Daya polyrhythm dancing over 4/4 kick */
    tabla_bar(BAYA, DAYA, B, 2, peak ? 0.94f : 0.88f);

    /* Driving Psytrance offbeat Open Hi-Hat + 16th Bamboo Shaker + Backbeat Rim */
    drum(OHAT, B, 1, "..x...x...x...x.", 0, peak ? 0.94f : 0.84f);
    drum(SHK,  B, 1, "xoxXxoxXxoxXxoxX", 0, peak ? 0.90f : 0.82f);
    drum(RIM,  B, 1, (b == 19 || b == 23) ? "....X.......X.oX" : "....X.......X...", 0, 0.90f);

    /* Mystic Cathedral Choir soaring wide */
    if (c == 0) mel(CHO, B, "D4+F#4+A4/4",  peak ? 0.92f : 0.80f, 0);
    if (c == 1) mel(CHO, B, "Eb4+G4+Bb4/4", peak ? 0.92f : 0.80f, 0);
    if (c == 2) mel(CHO, B, "G4+Bb4+D5/4",  peak ? 0.94f : 0.82f, 0);
    if (c == 3) mel(CHO, B, "Eb4+F#4+A4/4", peak ? 0.94f : 0.82f, 0);

    /* Oud rhythmic modal harmonic drive */
    if (c == 0) mel(OUD, B, "D3+F#3+A3/.75 r/.25 D3+A3/.5 F#3/.5 D3+F#3+A3/.75 r/.25 A3/.5 F#3/.5", 0.72f, 0);
    if (c == 1) mel(OUD, B, "Eb3+G3+Bb3/.75 r/.25 Eb3+Bb3/.5 G3/.5 Eb3+G3+Bb3/.75 r/.25 Bb3/.5 G3/.5", 0.72f, 0);
    if (c == 2) mel(OUD, B, "G3+Bb3+D4/.75 r/.25 G3+D4/.5 Bb3/.5 F#3+A3+D4/.75 r/.25 Eb3+G3+Bb3/1.0", 0.72f, 0);
    if (c == 3) mel(OUD, B, "D3+F#3+A3/.75 r/.25 A3/.5 F#3/.5 Eb3+G3+Bb3/.75 r/.25 D3+F#3+A3/1.0", 0.74f, 0);

    /* Bubbling 303 Acid Phrygian Dominant line (enters Bar 17!) */
    if (b >= 17) {
      if (c == 0) mel(ACID, B, "D3/.25 D3/.25 F#3>/.25~ A3/.25 D4/.25 r/.25 A3/.25 F#3/.25 Eb3>/.25~ D3/.25 D3/.25 C4/.25 Bb3>/.25~ A3/.25 F#3/.25 Eb3/.25", 0.82f, 0);
      if (c == 1) mel(ACID, B, "Eb3/.25 Eb3/.25 G3>/.25~ Bb3/.25 D4/.25 r/.25 Bb3/.25 G3/.25 F#3>/.25~ Eb3/.25 G3/.25 Bb3/.25 A3>/.25~ G3/.25 F#3/.25 Eb3/.25", 0.82f, 0);
      if (c == 2) mel(ACID, B, "G3/.25 G3/.25 Bb3>/.25~ D4/.25 G4/.25 r/.25 F#4/.25 D4/.25 Eb4>/.25~ D4/.25 Bb3/.25 A3/.25 G3>/.25~ F#3/.25 Eb3/.25 D3/.25", 0.84f, 0);
      if (c == 3) mel(ACID, B, "D3/.25 F#3/.25 A3>/.25~ D4/.25 Eb4/.25~ D4/.25 C4/.25 Bb3/.25 A3>/.25 G3/.25 F#3/.25 Eb3/.25 D3>/.25 F#3/.25 A3/.25 C4/.25", 0.86f, 0);
    }
  }

  /* ---- ECSTATIC BANSURI FLUTE & SITAR CALL-AND-RESPONSE (Bars 16 - 24) ---- */
  /* Bars 16-18: Bansuri soars while Sitar drives underneath */
  mel(FLU, bars(16),
      "D5/.75~ F#5/.75~ A5/1.5 Bb5/1.0 | A5/.75~ G5/.75~ F#5/.5~ Eb5/1.0 D5/1.0",
      0.94f, 0);
  arp(SIT, bars(16), 4.0, "D4 Eb4 F#4 G4 A4 Bb4", 0.25, "0 2 4 2 1 2 4 5", 0.70f, 1.0f);
  arp(SIT, bars(17), 4.0, "Eb4 F#4 G4 A4 Bb4 D5", 0.25, "0 2 4 3 5 4 2 0", 0.72f, 1.0f);

  /* Bars 18-20: Sitar virtuosic Phrygian call -> Bansuri high ecstatic response! */
  mel(SIT, bars(18),
      "G4/.25 A4/.25 Bb4/.25 A4/.25 G4/.25 F#4/.25 Eb4/.25 D4/.25 F#4/.5 A4/.5 D5/.5 A4/.5 | "
      "Bb4/.25 A4/.25 G4/.25 F#4/.25 Eb4/.25 F#4/.25 A4/.25 G4/.25 F#4/.5 Eb4/.5 D4/1.0",
      0.86f, 0);
  mel(FLU, bars(18) + 2.0,
      "G5/.75~ Bb5/.75~ D6/.5 | C6/1.0~ Bb5/.5~ A5/1.0~ G5/.5~ F#5/1.0",
      0.94f, 0);

  /* Bars 20-24: PEAK SHPONGLE EUPHORIA — Bansuri soaring theme + shimmering Sitar counter-melody */
  mel(FLU, bars(20),
      "D6/1.0~ Eb6/.5~ D6/1.0~ C6/.5~ Bb5/1.0 | A5/1.25~ Bb5/.5~ A5/.75~ G5/.5~ F#5/1.0 | "
      "G5/.75~ A5/.75~ Bb5/1.0~ A5/.5~ G5/.5~ F#5/.5 | Eb5/.75~ F#5/.75~ A5/1.0~ F#5/.75~ D5/.75",
      0.98f, 0);
  mel(SIT, bars(20),
      "D4/.5 A4/.5 D5/.5 F#4/.5 A4/.5 D5/.5 Eb5/.5 D5/.5 | "
      "Eb4/.5 Bb4/.5 G4/.5 Bb4/.5 D5/.5 Bb4/.5 A4/.5 G4/.5 | "
      "G4/.5 D5/.5 Bb4/.5 D5/.5 F#5/.5 D5/.5 Eb5/.5 Bb4/.5 | "
      "A4/.5 F#4/.5 Eb4/.5 F#4/.5 A4/.5 D5/.5 F#5/.5 D5/.5",
      0.84f, 0);

  /* Swirling stereo FM liquid squelches & alien Goa zaps in Climax */
  mel(SQ1, bars(16) + 3.0, "F#4/.5~ A4/.5~ D5/.5", 0.84f, 0);
  mel(SQ2, bars(17) + 2.5, "Bb5/.25 A5/.25 F#5/.5~ Eb5/.5", 0.82f, 0);
  mel(SQ1, bars(18) + 3.0, "G4/.5~ Bb4/.5~ Eb5/.5", 0.86f, 0);
  mel(SQ2, bars(19) + 2.0, "D6/.25 C6/.25 Bb5/.25 A5/.25 F#5/.5", 0.86f, 0);
  mel(SQ1, bars(20) + 3.0, "D4/.5~ Eb4/.5~ F#4/.5~ A4/.5", 0.88f, 0);
  mel(SQ2, bars(21) + 2.5, "A5/.25 Bb5/.25 D6/.5~ A5/.5", 0.86f, 0);
  mel(SQ1, bars(22) + 3.0, "G4/.5~ F#4/.5~ Eb4/.5~ D4/.5", 0.88f, 0);
  mel(SQ2, bars(23) + 2.5, "F#5/.25 A5/.25 D6/.25 Eb6/.25 D6/.5", 0.90f, 0);

  /* Shimmering glass punctuation on climax downbeats */
  hit(GLS, bars(16), 86, 0.68f); /* D6 */
  hit(GLS, bars(20), 90, 0.72f); /* F#6 */

  /* ================================================================
   * BARS 24-28 (45.71 - 53.33 s): LIQUID DUB DISSOLUTION
   * ================================================================ */
  /* Kick, rolling bass, acid & hats drop out CLEANLY on Bar 24 into dub space! */
  hit(IMP,  bars(24), 38, 0.94f);
  note(DSUB, bars(24), 6.0, 38, 0.86f);
  mel(BWL,  bars(24), "D3/10", 0.84f, 0);
  mel(CB,   bars(24), "D1+A1/12", 0.76f, 0);
  mel(CEL,  bars(24), "A3/5.0~ F#3/5.0", 0.70f, 0);
  mel(CHO,  bars(24), "D4+A4/8", 0.64f, 0);
  note(BUB, bars(24), 12.0, 60, 0.76f);

  /* Final meditative Sitar descent & shimmering glass droplets */
  mel(SIT, bars(24) + 1.0, "A4/1.0 F#4/1.0 Eb4/1.0 D4/1.5 A3/1.5 D3/2.5", 0.72f, 0);
  hit(GLS, bars(24) + 0.5, 86, 0.64f);
  hit(GLS, bars(25) + 2.0, 81, 0.54f);
  hit(GLS, bars(26) + 1.5, 78, 0.46f);
  hit(GLS, bars(27) + 0.5, 74, 0.38f);

  /* Final haunting Raja Ram Bansuri Flute farewell drifting into dub delay */
  mel(FLU, bars(24) + 1.5,
      "A5/1.25~ G5/.5~ F#5/1.25~ Eb5/.5 | D5/2.5~ A4/2.0",
      0.82f, 0);

  /* Dynamic Master Volume arc: spacious temple intro (-6 dB contrast), real vacuum drop-out breath, massive Bar 16 drop */
  curve(MVOL, 0, "0:-4.5 16:-3.4 30:-2.4 32:-1.6 58:-0.2 61.95:0.0 62.25:-6.8 63.55:-4.8 63.95:0.0 96:0.0 98:-1.5 106:-4.0 112:-6.5");

  /* ================================================================
   * 4. MASTER, CATHEDRAL IR, DUB DELAY & LOUDNESS
   * ================================================================ */
  length_beats(bars(28)); /* 112 beats @ 126 BPM = 53.33 s */

  /* Procedural Underwater Temple Cathedral IR */
  ir_make_cathedral(4.2f, 3800.f, 0x540791E5u);
  M.irg = -2.6f; M.irpre = 0.022f; M.ihp = 185; M.ilp = 8400;

  /* FDN Hall + Wooden Temple Room */
  M.rt = 3.1f; M.size = 1.15f; M.damp = 4600; M.pre = 0.024f; M.rhp = 210; M.rlp = 9000; M.rduck = 0.36f; M.er = 0.32f;
  M.rt2 = 0.95f; M.size2 = 0.52f; M.damp2 = 6200; M.pre2 = 0.007f;

  /* Signature Dotted-8th Tape Dub Delay feeding into Cathedral IR & Hall! */
  M.dtime = 0.75f; M.dfb = 0.50f; M.dlp = 3500; M.dhp = 320; M.ddrive = 1.45f;
  M.dduck = 0.34f; M.dwid = 0.96f; M.d2r = 0.28f;

  /* Tight Psy-Groove Sidechain & Drum Bus Saturation */
  M.drel = 0.36f; M.dshape = 1.8f; M.dbus_drive = 1.32f;

  /* Master M/S Mono Low-End + Sculpted Studio EQ (warm analog Shpongle tilt) */
  M.side_hp = 145; M.hp = 26;
  M.ls_f = 165;  M.ls_db = 1.2f;
  M.pk_f = 750;  M.pk_db = -1.8f; M.pk_q = 0.80f;
  M.pk2_f = 2800; M.pk2_db = 0.6f; M.pk2_q = 0.70f;
  M.hs_f = 8000; M.hs_db = -2.2f;

  /* Glue, Oversampled Softclip, True-Peak Limiter & Climax LUFS Target */
  M.cthr = -13.5f; M.cratio = 2.0f; M.catt = 0.022f; M.crel = 0.20f;
  M.clip = 0.62f; M.ceil = -1.20f;
  M.t0 = (float)(bars(16) * SPB); M.t1 = (float)(bars(24) * SPB); M.lufs = -9.8f;
  M.fade = 3.2f;
}
#include "render.h"
