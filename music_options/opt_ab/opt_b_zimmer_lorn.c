/* opt_b_zimmer_lorn.c - "PELAGIC CATHEDRAL" (Option B for HALOCLINE)
 * Hans Zimmer / Lorn / Blade Runner 2049 style:
 * Monumental Dark Cinematic Bass & Slow-Burn Electronic Hybrid, 110 BPM (halftime feel),
 * D Dorian / Phrygian hybrid, 22 bars (48.00 s).
 */
#include "synth.h"

/* ---- Physical, Choral & Monumental Tape-Analog Patches ---- */
static const BowedP cbass_p   = {.voices = 6, .size = 2, .det = 18, .spread = 0.45f, .bright = 640, .rosin = 0.085f,
                                 .vib = 0.06f, .drift = 0.065f, .a = 1.5f, .r = 1.5f, .glide = 0.35f, .sub = 0.38f};
static const BowedP str_mel_p = {.voices = 7, .size = 1, .det = 15, .spread = 0.82f, .bright = 2150, .rosin = 0.080f,
                                 .vib = 0.13f, .drift = 0.045f, .a = 0.28f, .r = 0.90f, .glide = 0.15f, .sub = 0.14f};
static const BowedP str_hi_p  = {.voices = 7, .size = 0, .det = 14, .spread = 0.90f, .bright = 2900, .rosin = 0.070f,
                                 .vib = 0.14f, .drift = 0.040f, .a = 0.36f, .r = 1.05f, .glide = 0.15f, .sub = 0.0f};
static const ModalP bowl_p    = {.set = 6, .dec = 7.5f, .slope = 0.42f, .bright = 0.45f, .hard = 0.003f,
                                 .beat = 2.4f, .wid = 0.55f, .bow = 0.95f, .bowa = 2.2f, .jit = 0.005f};
static const ModalP whale_p   = {.set = 3, .nm = 36, .dec = 4.6f, .slope = 0.65f, .bright = 0.60f, .hard = 0.0035f,
                                 .beat = 1.8f, .wid = 0.72f, .bow = 0.90f, .bowa = 1.6f, .jit = 0.008f};
static const ModalP glass_p   = {.set = 2, .dec = 3.4f, .slope = 0.52f, .bright = 0.44f, .hard = 0.0007f, .beat = 1.4f, .wid = 0.50f};
static const StrP   harp_p    = {.t60 = 4.6f, .bright = 0.46f, .pick = 0.28f, .disp = 0.12f, .body = 5, .bodyg = 0.38f, .det = 2.0f};
static const StrP   spic_p    = {.t60 = 0.48f, .bright = 0.84f, .pick = 0.10f, .disp = 0.12f, .body = 3, .bodyg = 0.55f, .det = 5.0f, .damp = 0.32f};

static const ChoirP ch_lo_p   = {.voices = 10, .v0 = 4.0f, .v1 = 2.6f, .vt = 2.8f, .breath = 0.11f, .vib = 0.20f,
                                 .a = 1.05f, .r = 1.25f, .low = 1, .spread = 0.75f, .bright = 1400, .det = 14};
static const ChoirP ch_hi_p   = {.voices = 10, .v0 = 3.5f, .v1 = 0.3f, .vt = 2.6f, .breath = 0.10f, .vib = 0.24f,
                                 .a = 0.88f, .r = 1.15f, .low = 0, .spread = 0.90f, .bright = 2650, .det = 14};

/* Lorn-style wobbly tape-drifting analog Reese & dark cinematic brass Braams */
static const Va     lorn_sw_p = {.uni = 7, .det = 0.34f, .spread = 0.85f, .saw = 0.9f, .sq = 0.35f, .pw = 0.38f, .pwm = 0.18f,
                                 .ft = 0, .cut = 180, .res = 0.32f, .drive = 2.2f,
                                 .lfo = 0.35f, .lfor = 0.25f, .a = 0.65f, .r = 0.70f,
                                 .sat = 1.85f, .asym = 0.35f, .drift = 0.16f};
static const Va     reese_p   = {.uni = 6, .det = 0.38f, .spread = 0.65f, .saw = 1.0f, .sq = 0.38f, .pw = 0.44f,
                                 .ft = 0, .cut = 540, .res = 0.30f, .kt = 0.28f, .drive = 2.7f,
                                 .lfo = 0.72f, .lfor = 0.1875f, .a = 0.04f, .r = 0.35f, .glide = 0.08f,
                                 .sat = 2.20f, .asym = 0.38f, .drift = 0.15f};
static const Va     braam_p   = {.uni = 8, .det = 0.28f, .spread = 0.65f, .saw = 1.0f, .o2 = -12, .o2lev = 0.55f,
                                 .ft = 0, .cut = 175, .res = 0.32f, .drive = 3.2f,
                                 .fenv = 3.55f, .fa = 0.20f, .fd = 0.92f, .fs = 0.32f, .fr = 0.75f,
                                 .a = 0.035f, .r = 1.05f, .penv = 0.28f, .pdec = 0.45f,
                                 .sat = 2.25f, .asym = 0.40f, .drift = 0.11f};
static const Va     sub_p     = {.sub = 1.0f, .tri = 0.15f, .ft = 0, .cut = 128, .res = 0.05f, .a = 0.06f, .r = 0.50f};

/* Cavernous thunder-kick, taiko war-drums, shotgun stadium snare, metallic clockwork ticks */
static const KickP  tkick_p   = {.f1 = 44.0f, .a1 = 138, .t1 = 0.040f, .a2 = 550, .t2 = 0.0036f, .hold = 0.026f,
                                 .dec = 0.26f, .drive = 2.5f, .click = 0.35f, .tone = 4500, .sub = 0.40f, .sdec = 0.44f};
static const KickP  taiko_p   = {.f1 = 55.0f, .a1 = 92, .t1 = 0.052f, .a2 = 310, .t2 = 0.0030f, .hold = 0.012f,
                                 .dec = 0.36f, .drive = 1.45f, .tone = 2800, .noise = 0.55f, .ndec = 0.055f, .nbp = 760};
static const SnareP shot_p    = {.f0 = 165, .bend = 0.48f, .bdec = 0.095f, .body = 0.95f, .ndec = 0.24f, .noise = 1.0f,
                                 .nbp = 2600, .nq = 0.70f, .sizz = 0.65f, .sdec = 0.16f, .nhp = 5000,
                                 .drive = 2.20f, .tone = 13000, .wid = 0.48f};
static const HatP   clock_p   = {.base = 390, .dec = 0.028f, .bp = 6600, .q = 1.35f, .hp = 3400, .noise = 0.50f, .metal = 1.0f, .wid = 0.44f};
static const FxP    riser_p   = {.type = 0, .f0 = 180, .f1 = 7200, .q = 2.8f, .curve = 2.4f, .tone = 0.28f, .wid = 0.72f};
static const FxP    swell_p   = {.type = 3, .f0 = 260, .f1 = 9400, .curve = 1.85f, .wid = 0.68f};
static const FxP    imp_p     = {.type = 2, .f0 = 38, .f1 = 5400, .tone = 1.10f, .dec = 2.0f, .wid = 0.52f};

/* ---- Composition Data: Dm(add9) -> EbMaj7#11/D -> Csus2 -> A7sus4 ---- */
static const float ROOTS[4]   = {38, 38, 36, 33};
static const float REESE_N[4] = {38, 39, 36, 33};
static const char *CH_LO[4]   = {"D3+A3/4", "Eb3+G3+A3/4", "C3+G3/4", "A2+E3+G3/4"};
static const char *CH_HI[4]   = {"F4+A4+E5/4", "G4+Bb4+D5/4", "G4+C5+D5/4", "D4+E4+A4/4"};
static const char *SPIC[4]    = {
  "D3 A3 D4 E4 F4 E4 D4 A3",
  "D3 Eb3 G3 A3 Bb3 A3 G3 Eb3",
  "C3 G3 C4 D4 G4 D4 C4 G3",
  "A2 E3 A3 D4 E4 D4 A3 E3"
};

static void song(void) {
  tempo(110);

  /* ---- Carefully Balanced Studio Tracks (0 tail warnings) ---- */
  int CB  = TRACK(.fn = BOWED,  .p = &cbass_p,   .name = "contrabass",.tail = 12.0f, .gain = -9.5f,  .rev = 0.24f, .cv = 0.42f, .hp = 32, .width = 0.45f, .gatel = 1, .duck = 0.35f);
  int SM  = TRACK(.fn = BOWED,  .p = &str_mel_p, .name = "bow_mel",   .tail = 7.0f,  .gain = +0.5f,  .rev = 0.30f, .cv = 0.36f, .hp = 135, .gatel = 0.98f, .duck = 0.24f);
  int SH  = TRACK(.fn = BOWED,  .p = &str_hi_p,  .name = "bow_hi",    .tail = 8.0f,  .gain = -1.0f,  .rev = 0.32f, .cv = 0.40f, .hp = 260, .gatel = 0.98f, .duck = 0.26f);
  int BWL = TRACK(.fn = MODAL,  .p = &bowl_p,    .name = "bowl",      .tail = 35.0f, .gain = -7.5f,  .cv = 0.58f, .hp = 95, .gatel = 1, .duck = 0.30f);
  int WHL = TRACK(.fn = MODAL,  .p = &whale_p,   .name = "whale_plt", .tail = 26.0f, .gain = -6.0f,  .cv = 0.65f, .dly = 0.30f, .hp = 120, .gatel = 1);
  int GLS = TRACK(.fn = MODAL,  .p = &glass_p,   .name = "glass",     .tail = 22.0f, .gain = -2.0f,  .cv = 0.58f, .dly = 0.35f, .hp = 420, .hum = 6.0f);
  int HRP = TRACK(.fn = STRING, .p = &harp_p,    .name = "harp",      .tail = 16.0f, .gain = -5.5f,  .cv = 0.48f, .dly = 0.26f, .hp = 190, .hum = 7.0f, .pan = -0.22f);
  int SPI = TRACK(.fn = STRING, .p = &spic_p,    .name = "spiccato",  .tail = 3.2f,  .gain = -1.5f,  .rev2 = 0.26f, .cv = 0.26f, .hp = 180, .duck = 0.28f, .hum = 3.5f, .gatel = 0.55f);

  int CHL = TRACK(.fn = CHOIR,  .p = &ch_lo_p,   .name = "choir_lo",  .tail = 9.0f,  .gain = -10.5f, .rev = 0.28f, .cv = 0.45f, .hp = 110, .gatel = 1, .duck = 0.32f);
  int CHH = TRACK(.fn = CHOIR,  .p = &ch_hi_p,   .name = "choir_hi",  .tail = 9.0f,  .gain = -11.0f, .rev = 0.30f, .cv = 0.48f, .hp = 240, .gatel = 1, .duck = 0.30f);

  int LSW = TRACK(.fn = VA,     .p = &lorn_sw_p, .name = "lorn_swell",.tail = 5.5f,  .gain = -9.5f,  .rev = 0.32f, .cv = 0.32f, .hp = 100, .gatel = 1);
  int REE = TRACK(.fn = VA,     .p = &reese_p,   .name = "lorn_reese",.tail = 2.8f,  .gain = -3.8f,  .rev = 0.16f, .hp = 95, .gatel = 0.96f, .duck = 0.62f);
  int BRM = TRACK(.fn = VA,     .p = &braam_p,   .name = "braam",     .tail = 7.5f,  .gain = -5.8f,  .rev = 0.22f, .cv = 0.28f, .hp = 85, .gatel = 1, .duck = 0.36f);
  int SUB = TRACK(.fn = VA,     .p = &sub_p,     .name = "sub",       .tail = 3.5f,  .gain = -8.0f,  .gatel = 0.96f, .duck = 0.55f, .width = 0.0f);

  int K   = TRACK(.fn = KICK,   .p = &tkick_p,   .name = "kick",      .bus = 1, .sc = 1, .tail = 3.2f, .gain = -4.2f, .cv = 0.08f);
  int TK  = TRACK(.fn = KICK,   .p = &taiko_p,   .name = "taiko",     .bus = 1, .tail = 3.0f, .gain = -10.5f,.rev2 = 0.26f, .cv = 0.38f, .hum = 6.5f, .pan = -0.14f);
  int SN  = TRACK(.fn = SNARE,  .p = &shot_p,    .name = "snare",     .bus = 1, .tail = 2.0f, .gain = -1.2f, .rev2 = 0.34f, .cv = 0.45f);
  int CLK = TRACK(.fn = HAT,    .p = &clock_p,   .name = "clock_hat", .bus = 1, .tail = 0.4f, .gain = -4.0f, .rev2 = 0.18f, .dly = 0.18f, .pan = 0.20f, .swing = 0.08f, .hum = 3.0f);
  int RS  = TRACK(.fn = FX,     .p = &riser_p,   .name = "riser",     .tail = 1.0f,  .gain = -13.0f,.cv = 0.35f, .gatel = 1);
  int SW  = TRACK(.fn = FX,     .p = &swell_p,   .name = "swell",     .tail = 0.6f,  .gain = -12.0f,.cv = 0.25f, .gatel = 1);
  int IM  = TRACK(.fn = FX,     .p = &imp_p,     .name = "impact",    .tail = 11.0f, .gain = -6.2f, .cv = 0.40f);

  /* ================================================================
   * BARS 0-6 (0.0 - 13.1 s): VAST DEEP-OCEAN CINEMA
   * ================================================================ */
  mel(CB, 0, "D1+A1/24", 0.85f, 0);
  mel(CB, 0, "D2/12~ Eb2/4~ D2/8", 0.56f, 0);
  curve(CB, CUT, "0:-0.7 12:-0.1 24:0.2 37.5:0.4 38.5:-1.5");
  curve(CB, VOL, "0:-2.5 18:0 37.5:0 38.5:-24 80:-16 81:-4");

  mel(BWL, 0, "D3/24", 0.78f, 0);
  mel(WHL, bars(1) + 1.0, "A3/3.5~ F3/4.5", 0.80f, 0);
  mel(WHL, bars(4) + 0.5, "Eb3/3.0~ D3/4.0", 0.84f, 0);

  mel(HRP, bars(0) + 1.5, "D4/.75 A4/.75 E5/2.5 | F5/1.5 r/1.5 A4/1 | "
                          "Eb5/1.5 D5/1.5 A4/1 | G4/1.5 F4/1.5 D4/1 | "
                          "D4/.75 A4/.75 E5/1.5 F5/1 | G5/1.5 E5/2.5", 0.72f, 0);
  hit(GLS, bars(0) + 0.5,  81, 0.58f);
  hit(GLS, bars(1) + 2.5,  77, 0.54f);
  hit(GLS, bars(2) + 3.0,  75, 0.60f);
  hit(GLS, bars(3) + 2.0,  74, 0.56f);
  hit(GLS, bars(4) + 3.5,  76, 0.62f);
  hit(GLS, bars(5) + 2.0,  81, 0.66f);

  /* Distant cavernous taiko booms */
  hit(TK, bars(0),       38, 0.72f);
  hit(TK, bars(2),       38, 0.78f);
  hit(TK, bars(4),       38, 0.84f);
  hit(TK, bars(5) + 2.5, 36, 0.68f);
  hit(TK, bars(5) + 3.5, 38, 0.86f);

  /* ================================================================
   * BARS 6-10 (13.1 - 21.8 s): RISING ABYSSAL PRESSURE
   * ================================================================ */
  for (int b = 6; b < 10; b++) {
    int c = b - 6;
    double B = bars(b);
    int last = (b == 9);
    if (!last) {
      mel(CHL, B, CH_LO[c], 0.70f + 0.06f * c, 0);
      if (b >= 7) mel(CHH, B, CH_HI[c], 0.60f + 0.08f * (b - 7), 0);
    } else {
      /* Cut cleanly at beat 38.0 (full 2-beat cliff-edge silence before bar 10!) */
      mel(CHL, B, "A2+E3+G3/2.0", 0.90f, 0);
      mel(CHH, B, "D4+E4+A4/2.0", 0.82f, 0);
    }

    arp(SPI, B, last ? 2.0 : 4.0, SPIC[c], 0.25, "0 1 2 3 4 5 6 7", 0.55f + 0.11f * c, 1.0f);

    if (b == 6) drum(TK, B, 1, "X.......x.....o.", 38, 0.76f);
    if (b == 7) drum(TK, B, 1, "X.....o.x...x.o.", 38, 0.82f);
    if (b == 8) drum(TK, B, 1, "X..o..x.X..ox.xx", 38, 0.86f);
    if (b == 9) {
      /* Controlled crescendo taiko roll stopping dead at beat 38.0! */
      DSTEP = 0.125;
      drum(TK, B, 1, "3344556666778899................", 38, 0.76f);
      DSTEP = 0.25;
    }

    note(SUB, B, last ? 2.0 : 3.9, ROOTS[c], 0.62f + 0.08f * c);
  }
  curve(CHL, MOD, "24:0.4 32:-0.4 38.0:-1.6 40:-1.2 56:-2.4 76:-2.0");
  curve(CHH, MOD, "28:0.2 38.0:-1.8 40:-1.2 56:-2.8 76:-2.2");
  curve(SPI, VOL, "24:-6 32:-1 37.8:1.5 40:-4 56:0.5 79:0");

  /* Deep Lorn-style wobbly tape-saturated analog synth swell climbing to beat 38.0! */
  mel(LSW, bars(6), "D2+A2+E3/4 | D2+Eb2+Bb2/4 | C2+G2+D3/4 | A1+E2+A2/2.0", 0.82f, 0);
  curve(LSW, CUT, "24:-0.9 32:0.35 37.9:2.2 38.4:-2.0");
  curve(LSW, VOL, "24:-8 34:-1 37.9:1.5 38.4:-32");

  note(RS, bars(7), 9.9, 50, 0.85f);
  /* Razor-sharp vacuum suction only in the final 1.0 beat before Drop! */
  note(SW, bars(9) + 3.0, 0.98, 50, 0.90f);
  hit(GLS, bars(9) + 2.35, 81, 0.72f);   /* Lone icy glass ping hanging in the abyssal silence! */

  /* Master dramatic breath curve: spacious intro, cliff-edge silence at beats 38.2-39.7, massive drop! */
  curve(MVOL, 0, "0:-2.5 22:-1.5 37.8:0.0 38.3:-9.5 39.5:-7.0 39.95:0.0 80:0.0 82:-2.5 88:-5.0");

  /* ================================================================
   * BARS 10-20 (21.8 - 43.6 s): CRUSHING HALF-TIME CINEMATIC DROP
   * ================================================================ */
  hit(IM,  bars(10), 38, 1.0f);
  hit(WHL, bars(10), 50, 0.76f);

  for (int b = 10; b < 20; b++) {
    int c = (b - 10) % 4;
    double B = bars(b);
    int climax = (b >= 14);

    note(BRM, B, 3.6, ROOTS[c] + 12, (b == 10 || b == 14 || b == 18) ? 1.0f : 0.88f);

    note(REE, B, 2.5, REESE_N[c], 0.96f);
    slide_to(REE, B + 2.5, 1.45, (c == 1) ? 38.f : REESE_N[c] + ((c == 3) ? 3.f : 0.f), 0.90f, 0);

    note(SUB, B, 2.5, ROOTS[c], 0.96f);
    note(SUB, B + 2.5, 1.45, REESE_N[c], 0.86f);

    const char *kpat = (b == 13 || b == 17) ? "X.....x.....x.x."
                     : (b == 19)            ? "X.....x...x.x..."
                     :                        "X......x......x.";
    drum(K,  B, 1, kpat, 34, 1.0f);
    drum(SN, B, 1, (b == 13 || b == 17) ? "........X.....oX" : "........X.......", 0, 1.0f);
    drum(TK, B, 1, climax ? "..o...x...o.x.ox" : "..o.......o...x.", 38, 0.82f);
    drum(CLK, B, 1, climax ? "x3x5x3x6x3x5x4x8" : "x.3.x.5.x.3.x.63", 0, 0.92f);

    if (climax) {
      arp(SPI, B, 4.0, SPIC[c], 0.25, "0 1 2 3 4 5 6 7", 0.82f, 1.0f);
    }

    mel(CHL, B, CH_LO[c], climax ? 0.94f : 0.82f, 0);
    mel(CHH, B, CH_HI[c], climax ? 0.90f : 0.72f, 0);
  }
  curve(REE, CUT, "40:0.0 48:0.35 56:0.60 68:0.70 78:0.30");

  /* Soaring tragic bowed-string melody with genuine goosebump gravitas */
  mel(SM, bars(10),
      "A4/2.5~ Bb4/.5~ A4/1 | G4/1.5~ F4/.5 E4/2 | "
      "G4/2 F4/1 E4/1 | D4/2.5~ E4/1.5",
      0.95f, 0);
  static const char *CLIMAX_MEL =
      "D5/2~ Eb5/1~ D5/1 | C5/1.5~ Bb4/.5 A4/2 | "
      "G4/1.5 A4/1.5 Bb4/1 | A4/2.5~ G4/1.5 | "
      "F4/1.5~ E4/.5 D4/2 | E4/2~ A4/2";
  mel(SM, bars(14), CLIMAX_MEL, 0.96f, -12);
  mel(SH, bars(14), CLIMAX_MEL, 0.94f, 0);

  hit(GLS, bars(14), 86, 0.70f);
  hit(GLS, bars(18), 81, 0.66f);

  /* ================================================================
   * BARS 20-22 (43.6 - 48.0 s): SUB-OCEANIC TAIL
   * ================================================================ */
  hit(IM,  bars(20), 38, 0.92f);
  hit(K,   bars(20), 34, 0.92f);
  note(BRM, bars(20), 4.5, 50, 0.88f);
  note(SUB, bars(20), 4.5, 38, 0.84f);
  mel(CB,  bars(20), "D1+A1/7.5", 0.72f, 0);
  mel(BWL, bars(20), "D3/7.5", 0.80f, 0);
  mel(CHL, bars(20), "D3+A3/6.5", 0.68f, 0);
  mel(SM,  bars(20), "D4/6.5", 0.72f, 0);
  hit(GLS, bars(20) + 0.5,  86, 0.68f);
  hit(GLS, bars(20) + 2.25, 81, 0.58f);
  hit(GLS, bars(21) + 0.5,  77, 0.48f);
  hit(GLS, bars(21) + 2.0,  74, 0.40f);

  /* ---- Master, Abyssal Cathedral Space & Loudness ---- */
  length_beats(bars(22)); /* 88 beats @ 110 BPM = 48.00 s */

  ir_make_cathedral(4.6f, 3600.f, 0xD4E5F607u);
  M.irg = -1.5f; M.irpre = 0.024f; M.ihp = 165; M.ilp = 8400;

  M.rt = 3.6f; M.size = 1.25f; M.damp = 4400; M.pre = 0.028f; M.rhp = 185; M.rlp = 9000; M.rduck = 0.36f; M.er = 0.35f;
  M.rt2 = 1.15f; M.size2 = 0.62f; M.damp2 = 6000; M.pre2 = 0.008f;
  M.dtime = 0.75f; M.dfb = 0.40f; M.dlp = 3000; M.dhp = 300; M.ddrive = 1.35f; M.dduck = 0.45f; M.dwid = 0.92f;
  M.drel = 0.65f; M.dshape = 1.5f; M.dbus_drive = 1.38f;
  M.side_hp = 155; M.hp = 26;
  M.pk_f = 260; M.pk_db = -1.4f; M.pk_q = 0.85f;
  M.pk2_f = 2700; M.pk2_db = 2.6f; M.pk2_q = 0.65f;
  M.hs_f = 6000; M.hs_db = 2.0f;
  M.cthr = -13.5f; M.cratio = 2.0f; M.catt = 0.026f; M.crel = 0.24f;
  M.clip = 0.60f; M.ceil = -1.25f;
  M.t0 = (float)(bars(10) * SPB); M.t1 = (float)(bars(20) * SPB); M.lufs = -9.8f;
  M.fade = 3.4f;
}
#include "render.h"
