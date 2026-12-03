/* opt_f_abyssal_psytrance.c - "HALLUCINOGEN TRENCH" (Option F for HALOCLINE)
 * Deep Cinematic Psytrance: Shpongle x Hallucinogen x Infected Mushroom x Pelagic Cathedral.
 * 136 BPM, F# Phrygian Dominant (F# Hijaz: F#, G, A#, B, C#, D, E), 32 bars (56.47 s).
 * F#1 = 46.25 Hz subwoofer sweet spot!
 */
#include "synth.h"

/* ================================================================
 * 1. SIGNATURE PSYTRANCE x SHPONGLE x CATHEDRAL INSTRUMENT PATCHES
 * ================================================================ */

/* Precision surgical F#1 (46.25 Hz) psytrance kick — zero tail mud */
static const KickP psy_kick_p = {
  .f1 = 46.25f, .a1 = 220.f, .t1 = 0.022f, .a2 = 750.f, .t2 = 0.0022f,
  .hold = 0.012f, .dec = 0.105f, .click = 0.45f, .drive = 2.1f, .tone = 10800.f
};

/* Phase-locked rolling 16th-note psy-bass (mono, surgical K-b-b-b lock) */
static const Va psy_bass_p = {
  .phase_lock = 1.f, .uni = 1.f, .saw = 1.f, .ft = 0.f,
  .cut = 105.f, .res = 0.22f, .fenv = 3.9f, .fa = 0.001f, .fd = 0.052f, .fs = 0.0f, .fr = 0.024f,
  .a = 0.001f, .d = 0.08f, .s = 0.35f, .r = 0.018f,
  .acc = 0.55f, .drive = 2.0f, .sat = 1.35f
};

/* Screaming resonant TB-303 Acid squelch with slides & accents */
static const Va acid_p = {
  .phase_lock = 1.f, .uni = 1.f, .saw = 0.72f, .sq = 0.42f, .pw = 0.48f, .ft = 0.f,
  .cut = 300.f, .res = 0.81f, .kt = 0.30f, .fenv = 3.85f, .acc = 2.25f,
  .fa = 0.001f, .fd = 0.145f, .fs = 0.0f, .fr = 0.08f,
  .a = 0.001f, .d = 0.18f, .s = 0.18f, .r = 0.045f,
  .glide = 0.045f, .drive = 2.6f, .sat = 1.8f, .asym = 0.24f
};

/* Hallucinogen-style alien FM laser zaps & liquid squelches */
static const FmP fm_zap_p = {
  .ratio = 2.71f, .idx = 6.2f, .idec = 0.085f, .isus = 0.14f, .fb = 0.42f,
  .r2 = 0.5f, .i2 = 2.4f, .i2dec = 0.055f,
  .lfoi = 3.6f, .lfor = 4.0f, .fold = 1.75f, .foldl = 1.35f,
  .f1a = 420.f, .f1b = 2600.f, .f2a = 1400.f, .f2b = 4600.f, .fq = 4.8f, .fmix = 0.74f,
  .cut = 5400.f, .res = 0.46f, .drive = 2.0f,
  .a = 0.002f, .d = 0.16f, .s = 0.15f, .r = 0.10f,
  .det = 14.f, .glide = 0.055f, .sat = 1.50f
};

/* Psychedelic Goa/Shpongle shimmering FM formant arp */
static const FmP fm_arp_p = {
  .ratio = 2.0f, .idx = 3.2f, .idec = 0.070f, .isus = 0.24f, .fb = 0.26f,
  .lfoi = 2.0f, .lfor = 0.5f, .fold = 1.30f, .foldl = 0.80f,
  .f1a = 520.f, .f1b = 2200.f, .f2a = 1600.f, .f2b = 3900.f, .fq = 4.2f, .fmix = 0.66f,
  .cut = 4200.f, .res = 0.48f, .drive = 1.6f,
  .a = 0.002f, .d = 0.10f, .s = 0.10f, .r = 0.06f,
  .det = 12.f, .glide = 0.025f, .sat = 1.40f
};

/* Raja Ram breathy bamboo Bansuri flute with Indian meend glides */
static const FluteP flute_p = {
  .breath = 0.22f, .chiff = 0.58f, .overblow = 0.64f,
  .vib = 0.22f, .vibr = 5.15f, .vibd = 0.18f, .glide = 0.072f,
  .a = 0.058f, .r = 0.26f, .warm = 4800.f, .wid = 0.38f
};

/* Resonant buzzing Indian Sitar */
static const StrP sitar_p = {
  .t60 = 2.8f, .bright = 0.80f, .pick = 0.12f, .disp = 0.18f,
  .body = 4.f, .bodyg = 0.56f, .buzz = 0.72f, .det = 7.5f, .damp = 0.90f, .exc = 6400.f
};

/* Pelagic Cathedral bowed contrabass + dark cello + soaring octave strings */
static const BowedP cbass_p = {
  .voices = 6, .size = 2, .det = 18, .spread = 0.45f, .bright = 560, .rosin = 0.08f,
  .vib = 0.06f, .drift = 0.055f, .a = 1.25f, .r = 1.20f, .glide = 0.30f, .sub = 0.30f
};
static const BowedP cello_p = {
  .voices = 7, .size = 1, .det = 15, .spread = 0.84f, .bright = 2350, .rosin = 0.075f,
  .vib = 0.13f, .drift = 0.042f, .a = 0.24f, .r = 0.85f, .glide = 0.12f, .sub = 0.0f
};
static const BowedP str_hi_p = {
  .voices = 7, .size = 0, .det = 14, .spread = 0.92f, .bright = 3100, .rosin = 0.068f,
  .vib = 0.14f, .drift = 0.038f, .a = 0.30f, .r = 0.95f, .glide = 0.12f, .sub = 0.0f
};

/* Mystic Cathedral Choir (low tenor/bass + soaring soprano/alto) */
static const ChoirP ch_lo_p = {
  .voices = 8, .v0 = 4.0f, .v1 = 2.8f, .vt = 2.4f, .breath = 0.10f, .vib = 0.20f,
  .a = 0.80f, .r = 1.05f, .low = 1, .spread = 0.78f, .bright = 1480, .det = 14
};
static const ChoirP ch_hi_p = {
  .voices = 8, .v0 = 3.2f, .v1 = 0.3f, .vt = 2.2f, .breath = 0.10f, .vib = 0.24f,
  .a = 0.72f, .r = 1.00f, .low = 0, .spread = 0.92f, .bright = 2780, .det = 14
};

/* Shpongle circular-breathing eucalyptus Didgeridoo */
static const DidgP didg_p = {
  .buzz = 2.8f, .f1a = 240.f, .f1b = 760.f, .f2a = 840.f, .f2b = 2250.f, .f3 = 2650.f,
  .q = 5.4f, .lfor = 0.25f, .lfo2r = 1.0f, .sub = 0.45f,
  .a = 0.60f, .r = 0.60f, .glide = 0.08f, .wid = 0.60f, .sat = 1.65f
};

/* Pitched Baya (low) & Daya (high) Indian Tabla + Tibetan Singing Bowl */
static const ModalP baya_p = {
  .set = 8, .dec = 0.36f, .slope = 0.85f, .bright = 0.62f, .hard = 0.0022f,
  .wid = 0.26f, .jit = 0.005f, .pdrop = 2.6f, .ptime = 0.048f
};
static const ModalP daya_p = {
  .set = 8, .dec = 0.22f, .slope = 0.70f, .bright = 0.30f, .hard = 0.0007f,
  .wid = 0.32f, .jit = 0.004f, .pdrop = 0.8f, .ptime = 0.015f
};
static const ModalP bowl_p = {
  .set = 6, .dec = 5.4f, .slope = 0.45f, .bright = 0.44f, .hard = 0.0028f,
  .beat = 2.2f, .wid = 0.55f, .bow = 0.88f, .bowa = 1.9f, .jit = 0.004f
};

/* Crisp Psytrance 16th Hats, Driving Off-Beat Open Hat, Tight Layered Psy-Snare */
static const HatP hat_c_p = {
  .base = 465.f, .dec = 0.021f, .bp = 8600.f, .q = 1.25f, .hp = 5400.f,
  .noise = 0.72f, .metal = 0.55f, .wid = 0.44f
};
static const HatP hat_o_p = {
  .base = 490.f, .dec = 0.088f, .bp = 8000.f, .q = 1.15f, .hp = 4800.f,
  .noise = 0.78f, .metal = 0.46f, .wid = 0.58f
};
static const SnareP psy_snare_p = {
  .f0 = 215.f, .bend = 0.55f, .bdec = 0.052f, .body = 0.82f,
  .ndec = 0.128f, .noise = 0.96f, .nbp = 2900.f, .nq = 0.82f,
  .sizz = 0.46f, .sdec = 0.085f, .nhp = 6200.f,
  .claps = 3.f, .cgap = 0.0082f, .cdec = 0.024f,
  .drive = 1.90f, .tone = 12000.f, .wid = 0.52f
};

/* Cinematic Psy-FX: Riser, Reverse Vacuum Swell, Downlifter, Cavernous Sub-Impact, Liquid Bubbles */
static const FxP riser_p = {.type = 0, .f0 = 185.f, .f1 = 9200.f, .q = 3.2f, .curve = 2.4f, .tone = 0.30f, .wid = 0.76f};
static const FxP swell_p = {.type = 3, .f0 = 280.f, .f1 = 9800.f, .curve = 1.9f, .wid = 0.70f};
static const FxP down_p  = {.type = 1, .f0 = 7600.f, .f1 = 170.f, .q = 2.3f, .curve = 2.2f, .wid = 0.76f};
static const FxP imp_p   = {.type = 2, .f0 = 46.25f, .f1 = 6000.f, .tone = 0.92f, .dec = 1.65f, .wid = 0.54f};
static const FxP bub_p   = {.type = 4, .f0 = 1950.f, .f1 = 230.f, .dec = 0.15f, .fm = 3.2f};

/* ================================================================
 * 2. HELPER: AUTHENTIC 16TH-NOTE ROLLING PSY-BASS (K-b-b-b)
 * ================================================================ */
/* var: 0 = classic rolling, 1 = octave-pop groove, 2 = turnaround flick, 3 = climax overdrive */
static void psybass_bar(int tr, double B, float root, int var, float vel, int nbeats) {
  static const float gv[3] = {0.86f, 1.00f, 0.92f}; /* natural galloping velocity pocket */
  for (int bt = 0; bt < nbeats; bt++) {
    for (int s = 1; s <= 3; s++) {
      float p = root;
      float v = vel * gv[s - 1];
      int acc = 0;
      if (var == 1 && bt == 3 && s == 3) { p = root + 12.f; v = vel * 1.04f; acc = 1; }
      else if (var == 1 && bt == 1 && s == 3) { p = root + 12.f; v = vel * 0.96f; }
      else if (var == 2 && bt == 3 && s == 2) { p = root + 12.f; v = vel * 1.02f; acc = 1; }
      else if (var == 2 && bt == 3 && s == 3) { p = root + 7.f;  v = vel * 0.96f; }
      else if (var == 3) {
        if ((bt == 1 && s == 3) || (bt == 3 && s == 2)) { p = root + 12.f; v = vel * 1.05f; acc = 1; }
        else if (bt == 3 && s == 3) { p = root + 12.f; v = vel * 0.94f; }
      }
      Ev *e = note(tr, B + bt + s * 0.25, 0.25, p, v);
      e->pa[0] = (uint8_t)acc;
    }
  }
}

/* ================================================================
 * 3. HARMONIC & ARPEGGIO TABLES (F# Phrygian Dominant / Hijaz)
 * ================================================================ */
static const float DROP_ROOTS[4] = {30.f, 31.f, 30.f, 28.f}; /* F#1, G1, F#1, E1 */
static const float CLIM_ROOTS[8] = {30.f, 31.f, 35.f, 28.f,  30.f, 31.f, 30.f, 28.f}; /* F#1, G1, B1, E1 | F#1, G1, F#1, E1 */

static const char *CH_LO_4[4] = {
  "F#2+C#3/4", "G2+D3/4", "F#2+C#3/4", "E2+B2/4"
};
static const char *CH_HI_4[4] = {
  "A#3+C#4+F#4/4", "B3+D4+F#4/4", "A#3+C#4+E4/4", "G3+B3+F#4/4"
};

static const char *CH_LO_CLIM[8] = {
  "F#2+C#3/4", "G2+D3/4", "B2+F#3/4", "E2+B2/4",
  "F#2+C#3/4", "G2+D3/4", "F#2+C#3/4", "E2+B2/2 G2+D3/2"
};
static const char *CH_HI_CLIM[8] = {
  "A#3+C#4+F#4/4", "B3+D4+F#4/4", "D4+F#4+C#5/4", "G3+B3+F#4/4",
  "A#3+C#4+F#4/4", "B3+D4+G4/4",  "A#3+C#4+E4/4", "G3+B3+E4/2 B3+D4+G4/2"
};

static const char *FM_ARPS[4] = {
  "F#4 A#4 C#5 F#5 G5 F#5 C#5 A#4",
  "G4 B4 D5 F#5 G5 F#5 D5 B4",
  "B4 D5 F#5 A#5 B5 F#5 D5 C#5",
  "E4 G4 B4 E5 F#5 E5 B4 G4"
};

static void song(void) {
  tempo(136);

  /* ---- Studio Track Architecture (24 tracks, zero mud, 0 tail warnings) ---- */
  int K   = TRACK(.fn = KICK,   .p = &psy_kick_p,  .name = "psy_kick",   .bus = 1, .sc = 1, .tail = 1.0f,  .gain = -2.4f, .width = 0.0f);
  int PB  = TRACK(.fn = VA,     .p = &psy_bass_p,  .name = "psy_bass",   .tail = 0.45f, .gain = -1.6f, .hp = 28.f,  .width = 0.0f, .gatel = 0.78f, .duck = 0.25f);
  int AC  = TRACK(.fn = VA,     .p = &acid_p,      .name = "acid_303",   .tail = 0.9f,  .gain = -3.0f, .hp = 260.f, .dly = 0.46f, .rev = 0.16f, .cv = 0.16f, .gatel = 0.72f, .duck = 0.34f, .apan = 0.36f, .aprate = 3.0f);
  int FZ  = TRACK(.fn = FM,     .p = &fm_zap_p,    .name = "fm_zaps",    .tail = 1.2f,  .gain = +1.8f, .hp = 380.f, .dly = 0.72f, .rev = 0.24f, .cv = 0.28f, .duck = 0.34f, .apan = 0.82f, .aprate = 1.5f);
  int FA  = TRACK(.fn = FM,     .p = &fm_arp_p,    .name = "fm_arp",     .tail = 0.7f,  .gain = -5.2f, .hp = 480.f, .dly = 0.46f, .rev = 0.18f, .cv = 0.18f, .duck = 0.38f, .apan = 0.72f, .aprate = 2.0f, .gatel = 0.66f);

  int FL  = TRACK(.fn = FLUTE,  .p = &flute_p,     .name = "bansuri",    .tail = 2.6f,  .gain = -8.0f, .hp = 280.f, .dly = 0.46f, .rev = 0.28f, .cv = 0.44f, .pan = 0.14f, .duck = 0.24f, .gatel = 0.96f);
  int ST  = TRACK(.fn = STRING, .p = &sitar_p,     .name = "sitar",      .tail = 6.5f,  .gain = +2.0f, .hp = 240.f, .dly = 0.48f, .rev = 0.22f, .cv = 0.38f, .pan = -0.28f, .duck = 0.28f, .hum = 3.5f);

  int CB  = TRACK(.fn = BOWED,  .p = &cbass_p,     .name = "contrabass", .tail = 10.5f, .gain = -5.2f, .hp = 32.f,  .width = 0.44f, .rev = 0.22f, .cv = 0.40f, .gatel = 1.0f, .duck = 0.42f);
  int SM  = TRACK(.fn = BOWED,  .p = &cello_p,     .name = "bow_cello",  .tail = 7.2f,  .gain = +2.2f, .hp = 155.f, .rev = 0.28f, .cv = 0.42f, .gatel = 0.98f, .duck = 0.36f);
  int SH  = TRACK(.fn = BOWED,  .p = &str_hi_p,    .name = "bow_hi",     .tail = 8.0f,  .gain = +2.2f, .hp = 290.f, .rev = 0.30f, .cv = 0.46f, .gatel = 0.98f, .duck = 0.36f);
  int CHL = TRACK(.fn = CHOIR,  .p = &ch_lo_p,     .name = "choir_lo",   .tail = 8.5f,  .gain = -12.8f,.hp = 190.f, .rev = 0.26f, .cv = 0.44f, .gatel = 1.0f,  .duck = 0.42f);
  int CHH = TRACK(.fn = CHOIR,  .p = &ch_hi_p,     .name = "choir_hi",   .tail = 8.5f,  .gain = -14.4f,.hp = 300.f, .rev = 0.28f, .cv = 0.48f, .gatel = 1.0f,  .duck = 0.40f);
  int DG  = TRACK(.fn = DIDG,   .p = &didg_p,      .name = "didgeridoo", .tail = 5.0f,  .gain = +5.5f, .hp = 68.f,  .rev = 0.18f, .cv = 0.28f, .dly = 0.22f, .gatel = 1.0f, .duck = 0.48f);

  int TB  = TRACK(.fn = MODAL,  .p = &baya_p,      .name = "tabla_baya", .bus = 1, .tail = 3.0f,  .gain = +1.4f, .hp = 115.f, .rev2 = 0.24f, .cv = 0.20f, .dly = 0.16f, .pan = -0.20f, .hum = 3.0f);
  int TD  = TRACK(.fn = MODAL,  .p = &daya_p,      .name = "tabla_daya", .bus = 1, .tail = 2.0f,  .gain = +1.0f, .hp = 250.f, .rev2 = 0.26f, .cv = 0.22f, .dly = 0.24f, .pan = 0.24f,  .hum = 2.5f);
  int BWL = TRACK(.fn = MODAL,  .p = &bowl_p,      .name = "bowl",       .tail = 34.0f, .gain = -7.2f, .hp = 110.f, .cv = 0.56f, .gatel = 1.0f, .duck = 0.35f);

  int HC  = TRACK(.fn = HAT,    .p = &hat_c_p,     .name = "hat_16th",   .bus = 1, .tail = 0.25f, .gain = -6.8f, .rev2 = 0.14f, .dly = 0.14f, .pan = 0.22f,  .hum = 1.5f);
  int HO  = TRACK(.fn = HAT,    .p = &hat_o_p,     .name = "hat_open",   .bus = 1, .tail = 0.90f, .gain = -8.6f, .rev2 = 0.22f, .pan = -0.20f, .duck = 0.22f);
  int SN  = TRACK(.fn = SNARE,  .p = &psy_snare_p, .name = "psy_snare",  .bus = 1, .tail = 1.6f,  .gain = -4.4f, .rev2 = 0.28f, .cv = 0.24f, .dly = 0.20f);

  int RS  = TRACK(.fn = FX,     .p = &riser_p,     .name = "riser",      .tail = 0.9f,  .gain = -5.8f, .cv = 0.32f, .gatel = 1.0f);
  int SW  = TRACK(.fn = FX,     .p = &swell_p,     .name = "swell",      .tail = 0.6f,  .gain = -6.2f, .cv = 0.24f, .gatel = 1.0f);
  int DN  = TRACK(.fn = FX,     .p = &down_p,      .name = "downlift",   .tail = 0.8f,  .gain = -6.8f, .cv = 0.30f, .gatel = 1.0f);
  int IM  = TRACK(.fn = FX,     .p = &imp_p,       .name = "impact",     .tail = 11.5f, .gain = -5.4f, .cv = 0.38f);
  int BB  = TRACK(.fn = FX,     .p = &bub_p,       .name = "bubbles",    .tail = 1.5f,  .gain = -5.8f, .dly = 0.58f, .cv = 0.36f, .apan = 0.85f, .aprate = 1.25f);

  /* ================================================================
   * BARS 0-8 (0.00 - 14.12 s): CAVERNOUS ABYSSAL OPENING
   * ================================================================ */
  mel(CB,  0, "F#1+C#2/32", 0.86f, 0);
  mel(DG,  0, "F#1/32", 0.84f, 0);
  mel(BWL, 0, "F#3/28", 0.78f, 0);
  hit(BWL, bars(4), 61, 0.55f); /* C#4 resonant fifth overtone */

  curve(CB, CUT, "0:-0.8 16:-0.2 32:0.1 45.5:0.3 46.2:-2.0");
  curve(CB, VOL, "0:-2.5 12:0 45.5:0 46.2:-32 111.5:-28 112.0:-1.5");
  curve(DG, MOD, "0:-0.3 16:0.0 32:0.25 45.5:0.85 46.1:-0.4");
  curve(DG, VOL, "0:-3.5 10:0 45.5:0.5 46.2:-34 111.5:-34 112.0:-4.0");

  /* Echoing F# Hijaz Sitar motif across the abyssal trench */
  mel(ST, bars(0) + 1.0,
      "F#3/1.5 G3/.5~ A#3/1.5 G3/.5 | F#3/2 C#3/1.5 F#3/.5 | "
      "G3/1.5 A#3/.5~ C#4/1.5 B3/.5 | A#3/1.5 G3/.5~ F#3/2 | "
      "C#4/1 D4/.5~ C#4/.5 B3/1 A#3/1 | G3/1.5 A#3/.5~ F#3/2 | "
      "F#3/.75 G3/.75 A#3/1 C#4/1.5 | D4/1 C#4/1 A#3/.5~ G3/.5~ F#3/1",
      0.78f, 0);

  /* Haunting Raja Ram Bansuri bamboo flute call answering the sitar */
  mel(FL, bars(2) + 2.0,
      "C#5/2.5~ D5/.5~ C#5/1 | A#4/1.5~ G4/.5~ F#4/2.5 | r/1.5 "
      "F#5/1.5~ G5/.5~ F#5/1~ E5/1 | D5/1~ C#5/1~ A#4/1.5~ G4/.5~ F#4/1.5",
      0.76f, 0);

  /* Distant Mystic Choir swelling into the depths (Bars 4-8) */
  mel(CHL, bars(4), "F#2+C#3/8 | G2+D3/4 | F#2+C#3/4", 0.62f, 0);
  mel(CHH, bars(6), "A#3+C#4+F#4/4 | B3+D4+F#4/4", 0.56f, 0);

  /* Distant organic Indian Tabla calls (Bars 2-8) */
  drum(TB, bars(2), 1, "x.......o.....x.", 42, 0.60f);
  drum(TD, bars(2), 1, "....o..x..o....x", 54, 0.52f);
  drum(TB, bars(3), 1, "x.....o...x...o.", 42, 0.65f);
  drum(TD, bars(3), 1, "..x...o.x...o.x.", 61, 0.56f);
  for (int b = 4; b < 8; b++) {
    double B = bars(b);
    float vel = 0.66f + 0.05f * (b - 4);
    drum(TB, B, 1, (b & 1) ? "X..o..x...o.x..o" : "X.....o.x...o.x.", (b == 5) ? 43 : 42, vel);
    drum(TD, B, 1, (b & 1) ? "..x.o..x..x.o.xx" : "..x..o.x..x..ox.", (b & 1) ? 61 : 54, vel * 0.90f);
  }

  /* Eerie panning FM alien bubbles & aquatic chirps in intro */
  hit(BB, bars(1) + 0.5, 66, 0.72f);
  hit(BB, bars(2) + 3.25, 73, 0.66f);
  hit(BB, bars(4) + 1.5, 67, 0.76f);
  hit(BB, bars(5) + 2.75, 78, 0.70f);
  hit(BB, bars(6) + 3.5, 70, 0.80f);
  mel(FZ, bars(3) + 2.5, "C#5/.25~ F#4/.35", 0.55f, 0);
  mel(FZ, bars(6) + 1.0, "G5/.25~ A#4/.35", 0.62f, 0);
  mel(FZ, bars(7) + 2.5, "A#4/.20~ F#5/.30~ C#5/.25", 0.68f, 0);

  /* ================================================================
   * BARS 8-12 (14.12 - 21.18 s): PSYCHEDELIC TENSION BUILD
   * ================================================================ */
  for (int b = 8; b < 12; b++) {
    int c = b - 8;
    double B = bars(b);
    int last = (b == 11);

    /* Filtered rolling 16th psy-bass fades in, stops dead at Bar 11.5 (beat 46.0)! */
    psybass_bar(PB, B, DROP_ROOTS[c], (b == 10) ? 1 : 0, 0.74f + 0.06f * c, last ? 2 : 4);

    /* Deep bowed contrabass + didg carry tension into beat 46.0 */
    note(CB, B, last ? 1.95 : 3.95, DROP_ROOTS[c], 0.76f + 0.05f * c);
    note(DG, B, last ? 1.95 : 3.95, 30.f, 0.78f + 0.05f * c);

    /* Rising Mystic Choir cuts cleanly at beat 46.0 */
    if (!last) {
      mel(CHL, B, CH_LO_4[c], 0.72f + 0.07f * c, 0);
      mel(CHH, B, CH_HI_4[c], 0.66f + 0.08f * c, 0);
    } else {
      mel(CHL, B, "E2+B2/1.9", 0.92f, 0);
      mel(CHH, B, "G3+B3+F#4/1.9", 0.86f, 0);
    }

    /* Rising 303 Acid squelch riff cutting cleanly at beat 46.0 */
    if (b == 8)
      mel(AC, B, "F#3/.25> F#3/.25 G3/.25~ A#3/.25 F#3/.25 r/.25 C#4/.25> A#3/.25 "
                 "G3/.25 F#3/.25 F#3/.25> G3/.25~ A#3/.25 C#4/.25~ A#3/.25 G3/.25", 0.72f, 0);
    else if (b == 9)
      mel(AC, B, "G3/.25> G3/.25 B3/.25~ D4/.25 G3/.25 r/.25 F#4/.25> D4/.25 "
                 "B3/.25 G3/.25 G3/.25> A#3/.25~ B3/.25 D4/.25~ B3/.25 G3/.25", 0.78f, 0);
    else if (b == 10)
      mel(AC, B, "F#3/.25> F#4/.25~ C#4/.25 A#3/.25 G3/.25> F#3/.25 A#3/.25 C#4/.25 "
                 "D4/.25> C#4/.25~ A#3/.25 G3/.25 F#3/.25> G3/.25 A#3/.25 C#4/.25", 0.86f, 0);
    else
      mel(AC, B, "E3/.25> G3/.25~ B3/.25 E4/.25> G4/.25~ F#4/.25> E4/.25 D4/.25>", 0.94f, 0);

    /* Accelerating Snare + Tabla Build Roll (8ths -> 16ths -> 32nds!) stopping dead at beat 46.0 */
    if (b == 8) {
      drum(SN, B, 1, "x...x...x...x...", 0, 0.52f);
      drum(TB, B, 1, "X..ox..xX..ox..x", 42, 0.78f);
      drum(TD, B, 1, "..x..xx...x..xxx", 61, 0.72f);
      drum(HC, B, 1, "x.x.x.x.x.x.x.x.", 0, 0.56f);
    } else if (b == 9) {
      drum(SN, B, 1, "x.x.x.x.x.x.x.x.", 0, 0.62f);
      drum(TB, B, 1, "X.oxX.oxX.oxX.xx", 43, 0.84f);
      drum(TD, B, 1, "x.xxx.xxx.xxxxxx", 61, 0.78f);
      drum(HC, B, 1, "x3x5x3x5x3x5x4x6", 0, 0.68f);
    } else if (b == 10) {
      drum(SN, B, 1, "455666777888999X", 0, 0.76f);
      drum(TB, B, 1, "XxxXxxXxxXxxXxxx", 42, 0.88f);
      drum(TD, B, 1, "xxXxxxXxxxXxxxXX", 66, 0.84f);
      drum(HC, B, 1, "x4x6x5x7x5x8x6x9", 0, 0.80f);
    } else {
      /* Final 2 beats (beats 44.0 - 46.0): blazing 32nd-note snare/tabla crescendo, then TOTAL SILENCE! */
      DSTEP = 0.125;
      drum(SN, B, 1, "556677888999XXXX................", 0, 0.88f);
      drum(TD, B, 1, "6677888999XXXXXX................", 66, 0.82f);
      DSTEP = 0.25;
    }
  }

  /* Build FX Riser (Bars 9-11.5) -> Razor-Sharp 2-Beat Silence (beats 46-48) -> Lone Dub-Echoed FM Laser Ping! */
  note(RS, bars(9), 9.70, 54, 0.90f);
  mel(FZ, bars(11) + 2.0, "F#5/.30~ C#4/.25", 1.10f, 0); /* Iconic dub-echoed alien laser ping in the vacuum! */
  hit(BB, bars(11) + 2.75, 78, 0.72f);
  note(SW, bars(11) + 3.25, 0.73, 54, 0.88f);            /* Razor vacuum suction right into Bar 12 Drop! */

  /* Clean cliff-edge choke on Choir & Snare at beat 46.0 so the 2-beat silence is surgical! */
  curve(CHL, VOL, "0:0 45.85:0 46.15:-28 79.8:-28 80.0:0");
  curve(CHH, VOL, "0:0 45.85:0 46.15:-28 79.8:-28 80.0:0");
  curve(SN,  VOL, "0:0 45.9:0 46.15:-30 47.95:-30 48.0:0");

  /* Automation Curves for Build -> Drop -> Climax */
  curve(PB, CUT, "32:-1.9 40:-0.8 45.9:0.25 48.0:0.08 78:0.18 80:0.28 108:0.42 112:-1.0");
  curve(PB, VOL, "32:-6.0 40:-1.2 45.9:0.0 46.15:-36 47.95:-36 48.0:0.0 111.9:0.4 112.2:-30");
  curve(AC, CUT, "32:-1.6 40:-0.4 45.9:0.80 48.0:0.15 64:0.55 78:0.95 80:1.05 96:1.45 108:1.60 112:-1.0");
  curve(AC, VOL, "32:-4.5 42:-0.5 45.9:0.5 46.2:-32 47.95:-32 48.0:0.0 80:0.5 111.8:0.6 112.2:-30");
  curve(CHL, MOD, "16:0.2 32:-0.3 45.8:-1.5 80:-1.8 96:-2.6 112:-1.2");
  curve(CHH, MOD, "24:0.0 45.8:-1.6 80:-2.0 96:-2.8 112:-1.2");

  /* ================================================================
   * BARS 12-20 (21.18 - 35.29 s): FULL-ON ROLLING 136 BPM PSYTRANCE DROP
   * ================================================================ */
  hit(IM,  bars(12), 30, 1.00f); /* F#1 cavernous impact! */
  note(DN, bars(12), 6.0, 66, 0.88f);

  for (int b = 12; b < 20; b++) {
    int c = (b - 12) % 4;
    int cyc = (b - 12) / 4; /* 0 = first 4 bars, 1 = second 4 bars (adds FM arp + fills) */
    double B = bars(b);
    int pre_clim = (b == 19);

    /* Surgical 4-on-the-floor F#1 psytrance kick (brief 1-beat drop at end of Bar 19 for climax fill!) */
    drum(K, B, 1, pre_clim ? "X...X...X......." : "X...X...X...X...", 0, 1.0f);

    /* Phase-locked rolling 16th psy-bass: F#1 -> G1 -> F#1 -> E1 */
    int bvar = (b == 15) ? 2 : (b == 17 || b == 18) ? 1 : (pre_clim ? 2 : 0);
    psybass_bar(PB, B, DROP_ROOTS[c], bvar, 1.0f, pre_clim ? 3 : 4);

    /* Crisp 16th psy-hats + driving off-beat open psy-hat */
    drum(HC, B, 1, cyc ? "x4x6x4x7x4x6x5x8" : "x3x5x3x6x3x5x4x7", 0, 0.92f);
    drum(HO, B, 1, pre_clim ? "..X...X...X....." : "..X...X...X...X.", 0, cyc ? 0.96f : 0.86f);

    /* Tight psy-snare / layered clap on beats 2 & 4 + Bar 15 & 19 climax fills */
    if (pre_clim) {
      drum(SN, B, 1, "....X.......x68X", 0, 1.00f);
    } else if (b == 15) {
      drum(SN, B, 1, "....X.......X.oX", 0, 0.96f);
    } else {
      drum(SN, B, 1, "....X.......X...", 0, 0.94f);
    }

    /* Interlocking organic Indian Tabla groove weaving through the psy-engine */
    drum(TB, B, 1, (b & 1) ? "..o...x...o.x..o" : "..x...o...x..o..", (c == 1) ? 43 : 42, 0.78f);
    drum(TD, B, 1, pre_clim ? "..x.o.xx..x.XXXX" : "..x..o.x..x.o.xx", (c == 3) ? 59 : 61, 0.76f);

    /* Hypnotic twisting 303 Acid lines (with slides ~ and accents >) */
    if (c == 0)
      mel(AC, B, cyc
          ? "F#3/.25> F#4/.25~ C#4/.25 A#3/.25 G3/.25> F#3/.25~ A#3/.25 C#4/.25 "
            "F#3/.25 G3/.25> A#3/.25~ C#4/.25 D4/.25> C#4/.25 A#3/.25 G3/.25"
          : "F#3/.25> F#3/.25 G3/.25~ A#3/.25 r/.25 F#3/.25 C#4/.25> A#3/.25 "
            "G3/.25 F#3/.25> F#3/.25 G3/.25~ A#3/.25 C#4/.25> A#3/.25 G3/.25",
          0.90f, 0);
    else if (c == 1)
      mel(AC, B, cyc
          ? "G3/.25> G4/.25~ D4/.25 B3/.25 G3/.25> B3/.25~ D4/.25 F#4/.25> "
            "G4/.25~ D4/.25 B3/.25 G3/.25 D4/.25> B3/.25 A#3/.25 G3/.25"
          : "G3/.25> G3/.25 B3/.25~ D4/.25 r/.25 G3/.25 F#4/.25> D4/.25 "
            "B3/.25 G3/.25> G3/.25 B3/.25~ D4/.25 B3/.25> A#3/.25 G3/.25",
          0.92f, 0);
    else if (c == 2)
      mel(AC, B, cyc
          ? "F#3/.25> A#3/.25 C#4/.25~ F#4/.25> E4/.25 D4/.25~ C#4/.25 A#3/.25 "
            "G3/.25> A#3/.25~ C#4/.25 D4/.25> C#4/.25 A#3/.25 G3/.25 F#3/.25"
          : "F#3/.25> C#4/.25~ A#3/.25 G3/.25 F#3/.25 r/.25 A#3/.25> C#4/.25 "
            "D4/.25~ C#4/.25> A#3/.25 G3/.25 F#3/.25> G3/.25 A#3/.25 C#4/.25",
          0.92f, 0);
    else
      mel(AC, B, pre_clim
          ? "E3/.25> G3/.25 B3/.25~ E4/.25> G4/.25 F#4/.25~ E4/.25 D4/.25> "
            "C#4/.25~ D4/.25> E4/.25~ F#4/.25> r/1.0"
          : "E3/.25> E3/.25 G3/.25~ B3/.25 r/.25 E3/.25 F#4/.25> E4/.25 "
            "D4/.25 B3/.25> G3/.25 B3/.25~ E4/.25 D4/.25> B3/.25 G3/.25",
          0.94f, 0);

    /* Rhythmic psychedelic Sitar stabs locking into the offbeats */
    if (c == 0) mel(ST, B, "r/.5 F#4/.25* r/.75 A#4/.25* C#5/.25* r/.5 G4/.25* r/.75 F#4/.5", 0.84f, 0);
    if (c == 1) mel(ST, B, "r/.5 G4/.25* r/.75 B4/.25* D5/.25* r/.5 F#5/.25* r/.75 D5/.5", 0.84f, 0);
    if (c == 2) mel(ST, B, "r/.5 C#5/.25* r/.75 A#4/.25* G4/.25* r/.5 F#4/.25* r/.75 C#5/.5", 0.86f, 0);
    if (c == 3) mel(ST, B, "r/.5 E4/.25* r/.75 G4/.25* B4/.25* r/.5 D5/.25* r/.25 C#5/.25* B4/.5", 0.88f, 0);

    /* Panning FM Alien Zaps & Laser Squelches (call-and-response!) */
    if (b == 12) mel(FZ, B + 2.5,  "F#5/.25~ A#3/.25", 0.90f, 0);
    if (b == 13) mel(FZ, B + 1.5,  "G5/.20~ D4/.25~ B4/.20", 0.88f, 0);
    if (b == 14) mel(FZ, B + 3.0,  "C#5/.20~ G5/.25~ F#4/.25", 0.92f, 0);
    if (b == 15) mel(FZ, B + 2.25, "E5/.20~ B3/.25 r/.25 G5/.20~ F#4/.25", 0.96f, 0);
    if (b == 16) mel(FZ, B + 1.75, "A#5/.20~ F#4/.30", 0.92f, 0);
    if (b == 17) mel(FZ, B + 2.5,  "D5/.20~ G5/.20~ B3/.30", 0.94f, 0);
    if (b == 18) mel(FZ, B + 1.5,  "F#5/.20~ C#4/.25 r/.5 G5/.20~ A#4/.25", 0.96f, 0);
    if (b == 19) mel(FZ, B + 3.0,  "C#4/.20~ F#5/.25~ A#5/.25", 1.02f, 0); /* Launch zap into Climax! */

    /* Second half of Drop (Bars 16-20): Shimmering FM Formant Arp enters! */
    if (cyc == 1) {
      int aidx = (c == 0 || c == 2) ? 0 : (c == 1 ? 1 : 3);
      arp(FA, B, pre_clim ? 3.0 : 4.0, FM_ARPS[aidx], 0.25, "0 1 2 3 4 5 6 7", 0.78f + 0.05f * c, 0.90f);
    }
  }
  /* Reverse swell on last beat of Bar 19 launching into Bar 20 Euphoric Climax */
  note(SW, bars(19) + 3.0, 0.98, 66, 0.92f);

  /* ================================================================
   * BARS 20-28 (35.29 - 49.41 s): SHPONGLE x CATHEDRAL EUPHORIC CLIMAX
   * ================================================================ */
  hit(IM,  bars(20), 30, 1.00f);
  note(DN, bars(20), 5.0, 73, 0.85f);

  for (int b = 20; b < 28; b++) {
    int c = b - 20;
    double B = bars(b);

    /* Unstoppable 4-on-the-floor psy-kick */
    drum(K, B, 1, "X...X...X...X...", 0, 1.0f);

    /* Overdrive rolling 16th psy-bass with euphoric octave-pop accents! */
    if (b == 27) {
      /* Bar 27: E1 for 2 beats -> G1 for 2 beats dramatic Phrygian climax cadence! */
      psybass_bar(PB, B,       28.f, 1, 1.02f, 2);
      psybass_bar(PB, B + 2.0, 31.f, 3, 1.04f, 2);
    } else {
      int bvar = (c % 2 == 1) ? 3 : 1;
      psybass_bar(PB, B, CLIM_ROOTS[c], bvar, 1.02f, 4);
    }

    /* Full psy-hats + snappy clap/snare + ecstatic Indian tabla fills */
    drum(HC, B, 1, "x5x7x5x8x5x7x6x9", 0, 0.96f);
    drum(HO, B, 1, "..X...X...X...X.", 0, 0.98f);
    drum(SN, B, 1, (b == 23 || b == 27) ? "....X.......X.oX" : "....X.......X...", 0, 0.98f);
    drum(TB, B, 1, (b & 1) ? "X.o.x.o.X.o.x.xx" : "..x.o.x...x.o.xx", (c == 1 || c == 5) ? 43 : 42, 0.86f);
    drum(TD, B, 1, (b == 23 || b == 27) ? "x.xxx.xxx.xxXXXX" : "x.x.o.xxx.x.o.xx", (c == 2) ? 59 : 66, 0.84f);

    /* Screaming wide-open 303 Acid dancing underneath the orchestral climax */
    if (c == 0 || c == 4)
      mel(AC, B, "F#3/.25> F#4/.25~ C#4/.25 A#3/.25 G3/.25> A#3/.25~ C#4/.25 F#4/.25> "
                 "G4/.25~ F#4/.25 C#4/.25 A#3/.25 G3/.25> A#3/.25 C#4/.25 A#3/.25", 0.94f, 0);
    else if (c == 1 || c == 5)
      mel(AC, B, "G3/.25> G4/.25~ D4/.25 B3/.25 G3/.25> B3/.25~ D4/.25 G4/.25> "
                 "F#4/.25~ D4/.25 B3/.25 G3/.25 B3/.25> D4/.25 F#4/.25 D4/.25", 0.95f, 0);
    else if (c == 2)
      mel(AC, B, "B3/.25> B4/.25~ F#4/.25 D4/.25 B3/.25> D4/.25~ F#4/.25 B4/.25> "
                 "A#4/.25~ F#4/.25 D4/.25 C#4/.25 B3/.25> D4/.25 F#4/.25 D4/.25", 0.96f, 0);
    else if (c == 6)
      mel(AC, B, "F#3/.25> C#4/.25~ F#4/.25> A#4/.25 G4/.25~ F#4/.25 E4/.25 D4/.25> "
                 "C#4/.25~ A#3/.25 G3/.25> A#3/.25 C#4/.25> E4/.25 D4/.25 C#4/.25", 0.96f, 0);
    else
      mel(AC, B, "E3/.25> E4/.25~ B3/.25 G3/.25 E3/.25> G3/.25~ B3/.25 E4/.25> "
                 "G4/.25> F#4/.25~ D4/.25 B3/.25 G3/.25> B3/.25 D4/.25 F#4/.25>", 0.98f, 0);

    /* Shimmering FM Formant Arp orbiting the climax harmony */
    int aidx = (c == 0 || c == 4 || c == 6) ? 0 : (c == 1 || c == 5) ? 1 : (c == 2 ? 2 : 3);
    arp(FA, B, 4.0, FM_ARPS[aidx], 0.25, "0 2 1 3 4 2 5 7", 0.88f, 0.90f);

    /* Psychedelic FM Alien Zaps punctuating every 2nd bar */
    if (b == 21) mel(FZ, B + 2.5, "G5/.20~ D4/.25~ B5/.20", 0.92f, 0);
    if (b == 23) mel(FZ, B + 3.0, "E5/.20~ B3/.25~ G5/.20", 0.96f, 0);
    if (b == 25) mel(FZ, B + 2.5, "A#5/.20~ G4/.25~ D5/.20", 0.96f, 0);
    if (b == 27) mel(FZ, B + 3.0, "G5/.20~ F#4/.25~ C#5/.25", 1.00f, 0);

    /* Massive Pelagic Cathedral Mystic Choir blooming overhead! */
    mel(CHL, B, CH_LO_CLIM[c], 0.95f, 0);
    mel(CHH, B, CH_HI_CLIM[c], 0.94f, 0);
  }

  /* Soaring Pelagic Cathedral Bowed String Octave Theme (Bars 20-28) */
  static const char *CLIM_STR =
      "F#4/2.5~ G4/.5~ F#4/1 | D4/2~ B3/2 | "
      "D4/1.5~ F#4/1.5~ C#5/1 | B4/2.5~ G4/1.5 | "
      "A#4/2~ C#5/1~ F#5/1 | G5/2~ D5/2 | "
      "C#5/1.5~ A#4/.5~ G4/1~ A#4/1 | B4/2~ D5/2";
  mel(SM, bars(20), CLIM_STR, 0.96f, 0);
  mel(SH, bars(20), CLIM_STR, 0.92f, 12);

  /* Ecstatic Raja Ram Bansuri Bamboo Flute soaring over the cathedral & psytrance storm! */
  mel(FL, bars(20),
      "C#5/1.5~ F#5/1.5~ G5/.5~ F#5/.5 | D5/1.5~ B4/.5~ D5/1~ F#5/1 | "
      "F#5/1.5~ D5/.5~ C#5/1~ B4/1 | G4/1~ B4/1~ E5/1.5~ D5/.5 | "
      "C#5/1~ F#5/1~ A#5/1.5~ G5/.5 | G5/1.5~ F#5/.5~ D5/1~ B4/1 | "
      "A#4/.5~ C#5/.5~ F#5/1~ E5/1~ D5/1 | E5/1.5~ G5/.5~ F#5/2",
      0.98f, 0);

  /* Sitar ecstatic counter-flourishes in the climax */
  mel(ST, bars(20),
      "r/2 A#4/.5 C#5/.5 F#5/1 | r/2 B4/.5 D5/.5 G5/1 | "
      "r/2 D5/.5 F#5/.5 B5/1 | r/2 G4/.5 B4/.5 E5/1 | "
      "r/2 C#5/.5 F#5/.5 A#5/1 | r/2 D5/.5 G5/.5 B5/1 | "
      "r/2 C#5/.5 E5/.5 G5/1 | r/2 B4/.5 D5/.5 G5/1",
      0.86f, 0);

  /* ================================================================
   * BARS 28-32 (49.41 - 56.47 s): PSY-DUB ABYSSAL OUTRO
   * ================================================================ */
  hit(IM,  bars(28), 30, 0.96f);  /* Kick & rolling bass drop out into cavernous sub-impact! */
  hit(K,   bars(28), 0,  0.90f);  /* One final resonant F#1 downbeat punch */
  mel(CB,  bars(28), "F#1+C#2/15.0", 0.78f, 0);
  mel(DG,  bars(28), "F#1/13.0", 0.65f, 0);
  mel(BWL, bars(28), "F#3/15.5", 0.84f, 0);
  mel(CHL, bars(28), "F#2+C#3/11.5", 0.70f, 0);
  mel(CHH, bars(28), "A#3+C#4+F#4/10.5", 0.66f, 0);
  mel(SM,  bars(28), "F#4/9.5", 0.72f, 0);

  /* Echoing dub-delayed Sitar farewell dissolving into space */
  mel(ST, bars(28) + 0.5,
      "F#4/1.0 C#4/.5 A#3/.5 G3/1.5 F#3/.5 | "
      "r/1.0 C#4/.75 A#3/.75 G3/1.5 | F#3/4.0",
      0.74f, 0);

  /* One last distant dub-echoed alien bubble & final whispering Bansuri flute fade */
  hit(BB, bars(28) + 2.5, 66, 0.58f);
  mel(FZ, bars(29) + 1.0, "C#5/.25~ F#4/.35", 0.48f, 0);
  mel(FL, bars(29) + 1.5, "C#5/2.0~ A#4/1.0~ G4/1.0~ | F#4/4.5", 0.64f, 0);

  /* Master dramatic breath curve: NEVER exceeds 0.0 dB so True Peak stays <= -1.2 dBTP! */
  curve(MVOL, 0, "0:-2.2 28:-1.4 45.8:-0.4 46.15:-1.0 47.95:-0.4 48.0:-0.2 80:0.0 111.8:0.0 112.0:-0.8 122:-2.8 128:-5.0");

  /* ================================================================
   * 4. MASTER, SHPONGLE DUB DELAY, CATHEDRAL SPACE & LOUDNESS
   * ================================================================ */
  length_beats(bars(32)); /* 128 beats @ 136 BPM = 56.47 s */

  /* Procedural Abyssal Cathedral IR */
  ir_make_cathedral(4.2f, 3800.f, 0xF6136A5Cu);
  M.irg = -1.8f; M.irpre = 0.022f; M.ihp = 200.f; M.ilp = 8400.f;

  /* Hall + Tight Drum Room + Iconic Shpongle Dotted-8th Dub Delay */
  M.rt = 2.8f; M.size = 1.15f; M.damp = 4600.f; M.pre = 0.024f; M.rhp = 220.f; M.rlp = 9200.f; M.rduck = 0.46f; M.er = 0.32f;
  M.rt2 = 0.72f; M.size2 = 0.46f; M.damp2 = 6800.f; M.pre2 = 0.006f;
  M.dtime = 0.75f; M.dfb = 0.50f; M.dlp = 3900.f; M.dhp = 320.f; M.ddrive = 1.35f; M.dduck = 0.42f; M.dwid = 1.0f; M.d2r = 0.25f;

  /* Tight 136 BPM Psytrance Sidechain & Drum Bus Analog Glue */
  M.drel = 0.40f; M.dshape = 2.1f;
  M.dbus_drive = 1.32f;

  /* Master Spectral Sculpting, Mono Sub, Glue & True-Peak Limiting */
  M.side_hp = 155.f; M.hp = 28.f;
  M.pk_f = 580.f;  M.pk_db = -1.6f; M.pk_q = 0.70f;  /* Clear 500-900 Hz so strings, acid, sitar & bass pop */
  M.pk2_f = 2850.f; M.pk2_db = 2.2f; M.pk2_q = 0.70f; /* Acid / Sitar / FM Zap / Violin presence */
  M.hs_f = 10500.f; M.hs_db = -0.5f;                  /* Crisp psy-hat air with silky controlled top end */

  M.cthr = -13.0f; M.cratio = 2.2f; M.catt = 0.020f; M.crel = 0.18f;
  M.clip = 0.62f; M.ceil = -1.25f;

  /* Target Climax Window (Bars 20-28): -9.1 LUFS (within -8.8 to -9.5 LUFS!) */
  M.t0 = (float)(bars(20) * SPB);
  M.t1 = (float)(bars(28) * SPB);
  M.lufs = -9.1f;
  M.fade = 3.2f;
}
#include "render.h"
