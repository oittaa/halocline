/* opt_a_hopkins_idm.c - "ABYSSAL PRESSURE" (Option A for HALOCLINE)
 * Jon Hopkins / Rival Consoles / Max Cooper style:
 * Organic Minimal & Visceral Modular IDM Techno, 124 BPM, C minor, 24 bars (46.45 s).
 */
#include "synth.h"

/* ---- Physical & Warm Analog Patches ---- */
static const StrP   felt_lo_p = {.t60 = 5.6f, .bright = 0.36f, .pick = 0.132f, .disp = 0.26f, .body = 3, .bodyg = 0.56f, .hammer = 2.08f, .det = 2.4f, .damp = 0.55f};
static const StrP   felt_hi_p = {.t60 = 4.6f, .bright = 0.52f, .pick = 0.125f, .disp = 0.34f, .body = 3, .bodyg = 0.45f, .hammer = 2.12f, .det = 3.0f, .damp = 0.40f};
static const ModalP hydro_p   = {.set = 2, .dec = 4.6f, .slope = 0.55f, .bright = 0.45f, .hard = 0.0012f, .beat = 1.5f, .wid = 0.65f, .jit = 0.006f};
static const ModalP bowl_p    = {.set = 6, .dec = 7.5f, .slope = 0.45f, .bright = 0.50f, .hard = 0.003f, .beat = 2.1f, .wid = 0.55f, .bow = 0.75f, .bowa = 2.2f};
static const GrainP crackle_p = {.d0 = 16, .d1 = 26, .f0 = 1600, .f1 = 8200, .dec0 = 0.0012f, .dec1 = 0.0065f, .rumble = 0.04f, .wid = 0.92f, .noisy = 0, .spread = 14};
static const GrainP gbuild_p  = {.d0 = 18, .d1 = 460, .dcurve = 2.3f, .f0 = 1100, .f1 = 6800, .dec0 = 0.0035f, .dec1 = 0.018f, .rumble = 0.18f, .wid = 0.95f, .fall = 0.35f, .noisy = 0.2f, .spread = 9};

static const Va     subb_p    = {.sub = 0.95f, .tri = 0.32f, .ft = 0, .cut = 135, .res = 0.08f, .drive = 1.20f,
                                 .lfo = 0.42f, .lfor = 0.5f, .a = 0.32f, .r = 0.42f, .drift = 0.025f};
static const Va     modarp_p  = {.uni = 2, .det = 0.14f, .spread = 0.52f, .saw = 0.72f, .sq = 0.48f, .pw = 0.35f, .pwm = 0.16f,
                                 .ft = 0, .cut = 310, .res = 0.56f, .kt = 0.40f, .drive = 2.1f,
                                 .fenv = 2.85f, .fa = 0.002f, .fd = 0.085f, .fs = 0.16f, .acc = 1.25f,
                                 .a = 0.002f, .d = 0.16f, .s = 0.22f, .r = 0.08f, .glide = 0.024f,
                                 .sat = 1.75f, .asym = 0.24f, .drift = 0.068f};
static const Va     modbass_p = {.uni = 2, .det = 0.09f, .spread = 0.12f, .saw = 0.90f, .sq = 0.55f, .pw = 0.42f, .sub = 0.85f,
                                 .ft = 0, .cut = 195, .res = 0.38f, .kt = 0.24f, .drive = 2.65f,
                                 .fenv = 2.75f, .fa = 0.002f, .fd = 0.095f, .fs = 0.24f, .acc = 1.35f,
                                 .a = 0.002f, .d = 0.20f, .s = 0.62f, .r = 0.045f, .glide = 0.032f,
                                 .lfo = 0.40f, .lfor = 0.125f, .sat = 2.15f, .asym = 0.30f, .drift = 0.045f};
static const BowedP halo_p    = {.voices = 6, .size = 0, .det = 14, .spread = 0.92f, .bright = 2150, .rosin = 0.07f,
                                 .vib = 0.11f, .drift = 0.048f, .a = 0.85f, .r = 1.20f, .glide = 0.18f, .sub = 0.08f};

static const KickP  kick_p    = {.f1 = 49.0f, .a1 = 160, .t1 = 0.025f, .a2 = 560, .t2 = 0.0028f, .hold = 0.017f,
                                 .dec = 0.148f, .drive = 2.1f, .click = 0.26f, .tone = 4200};
static const KickP  rumble_p  = {.f1 = 49.0f, .a1 = 105, .t1 = 0.030f, .hold = 0.01f, .dec = 0.22f, .drive = 1.6f, .tone = 720};
static const ModalP wood_p    = {.set = 7, .dec = 0.056f, .slope = 1.35f, .bright = 0.55f, .hard = 0.00055f, .wid = 0.48f, .jit = 0.012f, .pdrop = 1.2f, .ptime = 0.010f};
static const HatP   shaker_p  = {.dec = 0.036f, .bp = 6200, .q = 0.80f, .hp = 3400, .noise = 1.0f, .metal = 0.12f, .att = 0.008f, .wid = 0.55f};
static const HatP   ohat_p    = {.base = 460, .dec = 0.115f, .bp = 7600, .q = 0.90f, .hp = 4800, .noise = 0.50f, .metal = 0.85f, .wid = 0.36f};
static const SnareP clap_p    = {.f0 = 240, .bdec = 0.028f, .body = 0.28f, .claps = 4, .cgap = 0.0102f, .cdec = 0.005f,
                                 .ndec = 0.140f, .noise = 1.0f, .nbp = 1950, .nq = 0.95f, .sizz = 0.32f, .sdec = 0.07f,
                                 .nhp = 4800, .drive = 1.55f, .tone = 9000, .wid = 0.55f};
static const FxP    swell_p   = {.type = 3, .f0 = 260, .f1 = 7800, .curve = 1.85f, .wid = 0.72f};
static const FxP    imp_p     = {.type = 2, .f0 = 44, .f1 = 4800, .tone = 0.95f, .dec = 1.80f, .wid = 0.5f};

/* ---- Composition Data: Cm9 -> Abmaj7#11 -> Fm9 -> G7alt ---- */
static const char *CH_LO[4] = {
  "C2 G2 D3 Eb3",
  "Ab1 Eb2 C3 D3",
  "F2 C3 G3 Ab3",
  "G1 F2 B2 Eb3"
};
static void felt_motif(int tr, double B, int c, float vel, int bright_var) {
  static const float N[4][6] = {
    {67, 62, 63, 67, 70, 65},   /* Cm9:       G4 D4 Eb4 G4 Bb4 F4 */
    {67, 62, 60, 67, 74, 72},   /* Abmaj7#11: G4 D4 C4  G4 D5  C5 */
    {67, 60, 63, 67, 68, 67},   /* Fm9:       G4 C4 Eb4 G4 Ab4 G4 */
    {65, 59, 62, 63, 68, 65}    /* G7alt:     F4 B3 D4  Eb4 Ab4 F4 */
  };
  static const double T[6] = {0.0, 0.75, 1.5, 2.25, 3.0, 3.5};
  static const double D[6] = {0.85, 0.85, 0.85, 0.85, 0.65, 0.60};
  static const float  V[6] = {0.94f, 0.56f, 0.80f, 0.54f, 0.90f, 0.48f};
  for (int i = 0; i < 6; i++) {
    note(tr, B + T[i], D[i], N[c][i], vel * V[i]);
  }
  if (bright_var >= 1) {
    static const float HI[4][2] = {
      {79, 74},  /* G5, D5 */
      {79, 74},  /* G5, D5 */
      {80, 75},  /* Ab5, Eb5 */
      {79, 77}   /* G5, F5 */
    };
    note(tr, B + 0.0,  1.6, HI[c][0], vel * (bright_var == 2 ? 0.92f : 0.72f));
    note(tr, B + 2.25, 1.5, HI[c][1], vel * (bright_var == 2 ? 0.82f : 0.62f));
  }
}

static void modular_arp_bar(int tr, double B, int c, float vel, int cut_tail) {
  static const float P[4][5] = {
    {48, 55, 62, 63, 58},   /* Cm9:  C3 G3 D4 Eb4 Bb3 */
    {44, 51, 60, 62, 55},   /* Ab#11:Ab2 Eb3 C4 D4 G3 */
    {41, 48, 55, 56, 63},   /* Fm9:  F2 C3 G3 Ab3 Eb4 */
    {43, 53, 59, 62, 63}    /* G7alt:G2 F3 B3 D4 Eb4 */
  };
  int nsteps = cut_tail ? 8 : 16;
  for (int s = 0; s < nsteps; s++) {
    int idx = (s + c * 2) % 5;
    float p = P[c][idx] + ((s % 7 == 5) ? 12.f : 0.f);
    int acc = (s % 5 == 0 || s == 11);
    float v = vel * (acc ? 1.08f : (s & 1) ? 0.62f : 0.80f);
    Ev *e = note(tr, B + s * 0.25, (s % 5 == 3) ? 0.36 : 0.22, p, v);
    e->pa[0] = acc;
  }
}

static void modular_bass_bar(int tr, double B, int c, int var) {
  static const char *PAT[4] = {
    "C1/.5 r/.25 C1/.25> C2/.25~ Bb1/.25 G1/.5 | r/.25 C1/.25> C1/.5 Eb1/.5 G1/.5",
    "Ab0/.5 r/.25 Ab0/.25> Eb1/.25~ D1/.25 Ab0/.5 | r/.25 Ab0/.25> Ab0/.5 C1/.5 Eb1/.5",
    "F1/.5 r/.25 F1/.25> C2/.25~ Bb1/.25 Ab1/.5 | r/.25 F1/.25> F1/.5 G1/.5 Ab1/.5",
    "G1/.5 r/.25 G1/.25> F1/.25~ Eb1/.25 D1/.5 | r/.25 G1/.25> G1/.5 B1/.25~ C2/.25 G1/.5"
  };
  static const char *PAT2[4] = {
    "C1/.75 C1/.25> Eb1/.5 G1/.5 | C1/.25> r/.25 C2/.25~ G1/.25 F1/.5 Eb1/.5",
    "Ab0/.75 Ab0/.25> C1/.5 Eb1/.5 | Ab0/.25> r/.25 Eb1/.25~ D1/.25 C1/.5 G0/.5",
    "F1/.75 F1/.25> Ab1/.5 C2/.5 | F1/.25> r/.25 Eb1/.25~ C1/.25 Ab0/.5 G0/.5",
    "G1/.75 G1/.25> D1/.5 F1/.5 | G1/.25> r/.25 Ab1/.25~ G1/.25 F1/.5 D1/.5"
  };
  mel(tr, B, var ? PAT2[c] : PAT[c], 0.94f, 0);
}

static void song(void) {
  tempo(124);

  /* ---- Carefully Balanced Studio Tracks (0 tail warnings) ---- */
  int FLO = TRACK(.fn = STRING, .p = &felt_lo_p, .name = "felt_lo",  .tail = 9.0f,  .gain = -5.5f,  .rev2 = 0.25f, .cv = 0.24f, .hp = 78, .width = 0.72f, .duck = 0.42f, .hum = 9.5f);
  int FHI = TRACK(.fn = STRING, .p = &felt_hi_p, .name = "felt_hi",  .tail = 8.0f,  .gain = -4.8f,  .rev2 = 0.28f, .cv = 0.26f, .dly = 0.20f, .hp = 175, .duck = 0.18f, .hum = 7.0f);
  int HYD = TRACK(.fn = MODAL,  .p = &hydro_p,   .name = "hydro",    .tail = 26.0f, .gain = +0.5f,  .cv = 0.52f, .dly = 0.40f, .hp = 380, .pan = -0.16f);
  int BWL = TRACK(.fn = MODAL,  .p = &bowl_p,    .name = "bowl",     .tail = 28.0f, .gain = -9.5f,  .cv = 0.48f, .hp = 110, .gatel = 1, .duck = 0.38f);
  int CRK = TRACK(.fn = GRAIN,  .p = &crackle_p, .name = "crackle",  .tail = 2.8f,  .gain = -11.5f, .rev2 = 0.18f, .hp = 750, .gatel = 1);
  int GBL = TRACK(.fn = GRAIN,  .p = &gbuild_p,  .name = "grain_bld",.tail = 3.2f,  .gain = -11.0f, .cv = 0.38f, .dly = 0.36f, .hp = 320, .gatel = 1);
  int SUB = TRACK(.fn = VA,     .p = &subb_p,    .name = "sub_intro",.tail = 3.5f,  .gain = -13.0f, .gatel = 0.96f, .width = 0.0f);
  int ARP = TRACK(.fn = VA,     .p = &modarp_p,  .name = "mod_arp",  .tail = 1.6f,  .gain = -4.2f,  .rev = 0.22f, .dly = 0.52f, .hp = 200, .duck = 0.52f, .swing = 0.10f, .hum = 3.0f);
  int BAS = TRACK(.fn = VA,     .p = &modbass_p, .name = "mod_bass", .tail = 0.9f,  .gain = -2.0f,  .rev2 = 0.08f, .duck = 0.80f, .gatel = 0.90f, .width = 0.20f);
  int HAL = TRACK(.fn = BOWED,  .p = &halo_p,    .name = "bow_halo", .tail = 8.0f,  .gain = -2.2f,  .rev = 0.36f, .cv = 0.30f, .hp = 220, .gatel = 1, .duck = 0.42f);

  int K   = TRACK(.fn = KICK,   .p = &kick_p,    .name = "kick",     .bus = 1, .sc = 1, .tail = 1.6f, .gain = -3.0f);
  int RMB = TRACK(.fn = KICK,   .p = &rumble_p,  .name = "rumble",   .bus = 1, .tail = 2.6f, .gain = -8.2f, .irev = 1.30f, .drive = 2.1f, .hp = 34, .lp = 130, .duck = 0.90f, .width = 0.0f);
  int WD  = TRACK(.fn = MODAL,  .p = &wood_p,    .name = "wood_tick",.bus = 1, .tail = 0.6f, .gain = +1.5f, .rev2 = 0.24f, .dly = 0.28f, .hp = 360, .swing = 0.16f, .hum = 4.5f, .apan = 0.38f, .aprate = 5.0f);
  int SH  = TRACK(.fn = HAT,    .p = &shaker_p,  .name = "shaker",   .bus = 1, .tail = 0.4f, .gain = -7.8f, .rev2 = 0.14f, .swing = 0.22f, .hum = 4.0f, .apan = 0.30f, .aprate = 6.0f);
  int OH  = TRACK(.fn = HAT,    .p = &ohat_p,    .name = "ohat",     .bus = 1, .tail = 0.8f, .gain = -9.2f, .rev = 0.16f, .pan = 0.18f, .hum = 3.0f);
  int CL  = TRACK(.fn = SNARE,  .p = &clap_p,    .name = "clap",     .bus = 1, .tail = 1.2f, .gain = -0.6f, .rev2 = 0.26f, .cv = 0.18f, .dly = 0.38f, .hum = 4.0f);
  int SW  = TRACK(.fn = FX,     .p = &swell_p,   .name = "rev_swell",.tail = 0.8f, .gain = -12.5f,.cv = 0.30f, .gatel = 1);
  int IM  = TRACK(.fn = FX,     .p = &imp_p,     .name = "impact",   .tail = 11.0f,.gain = -5.5f, .cv = 0.38f);

  /* ================================================================
   * BARS 0-8 (0.0 - 15.5 s): INTIMATE ORGANIC INTRO
   * ================================================================ */
  note(CRK, 0, bars(11.3), 60, 0.72f);
  curve(CRK, VOL, "0:-1 30:1 43:2 46.0:-20 48:-6 88:-5 90:-20");

  mel(BWL, 0, "C3/30", 0.55f, 0);

  /* Submarine hydrophone modal pings echoing across the cavernous space */
  hit(HYD, 0.5,  79, 0.62f);   /* G5 */
  hit(HYD, 6.25, 74, 0.56f);   /* D5 */
  hit(HYD, 13.5, 75, 0.60f);   /* Eb5 */
  hit(HYD, 21.0, 72, 0.64f);   /* C5 */
  hit(HYD, 28.5, 79, 0.68f);   /* G5 */
  hit(HYD, 46.4, 74, 0.78f);   /* D5 hanging alone in the beat-cut breath! */

  /* Bars 0-7: Intimate close-mic felt piano */
  for (int b = 0; b < 8; b++) {
    int c = b % 4;
    double B = bars(b);
    float vel_lo = (b < 4) ? (0.48f + 0.04f * b) : (0.62f + 0.03f * (b - 4));
    float vel_hi = (b < 4) ? (0.52f + 0.05f * b) : (0.70f + 0.04f * (b - 4));
    pchord(FLO, B, 3.85, CH_LO[c], vel_lo, 28.f);
    felt_motif(FHI, B, c, vel_hi, b >= 6 ? 1 : 0);

    /* Bar 2+: gentle warm breathing sub-bass pulse */
    static const float SUBR[4] = {36, 32, 41, 43};
    if (b >= 2) note(SUB, B, 3.9, SUBR[c], 0.55f + 0.06f * (b - 2));

    /* Bar 4+: subtle organic wood ticks, brushed shaker & breathing cello bed */
    if (b >= 4) {
      drum(SH, B, 1, "2.4.2.5.2.4.3.63", 0, 0.50f + 0.08f * (b - 4));
      static const float WDP[4] = {79, 84, 86, 82};
      note(WD, B + 0.75, 0.25, WDP[c], 0.44f);
      note(WD, B + 2.00, 0.25, WDP[(c + 1) % 4] - 5, 0.40f);
      note(WD, B + 3.25, 0.25, WDP[(c + 2) % 4], 0.50f);
    }
  }
  mel(HAL, bars(4), "G3+D4/4 | Eb3+C4/4 | C3+G3/4 | D3+G3/4", 0.45f, 0);
  curve(HAL, VOL, "16:-11 32:-5 45.8:-2 46.2:-14 48:-6 56:0 88:0");
  curve(SUB, VOL, "8:-5 24:-1 43:2 45.8:-18");
  curve(FLO, VOL, "0:-1 32:0 45.8:0 48:-6.5 88:-5"); /* lush in intro, clean tuck in drop */
  curve(FHI, VOL, "0:-3.2 16:-1.2 32:0.0 48:1.2 64:2.2 88:0.0");

  /* ================================================================
   * BARS 8-12 (15.5 - 23.2 s): HYPNOTIC TENSION BUILD
   * ================================================================ */
  for (int b = 8; b < 12; b++) {
    int c = b % 4;
    double B = bars(b);
    int last = (b == 11);
    pchord(FLO, B, last ? 2.0 : 3.85, CH_LO[c], 0.74f + 0.05f * (b - 8), 20.f);
    if (!last) {
      felt_motif(FHI, B, c, 0.78f + 0.04f * (b - 8), 1);
    } else {
      /* Bar 11: haunting phrase stopping at beat 46.0 for dramatic 2-beat breath! */
      note(FHI, B + 0.0,  0.85, 65, 0.86f);
      note(FHI, B + 0.75, 0.85, 62, 0.72f);
      note(FHI, B + 1.50, 0.90, 68, 0.90f);
      note(FHI, B + 2.25, 1.30, 74, 0.74f);
    }
    static const float SUBR[4] = {36, 32, 41, 43};
    note(SUB, B, last ? 2.0 : 3.9, SUBR[c], 0.76f);

    /* Muffled Berlin analog kick enters softly and opens up! Cuts clean at beat 46.0 */
    drum(K, B, 1, last ? "X...X..........." : "X...X...X...X...", 31, 0.88f);

    /* Gritty modular resonant arpeggiator rises organically */
    modular_arp_bar(ARP, B, c, 0.65f + 0.08f * (b - 8), last);

    drum(SH, B, 1, last ? "35643675........" : "2453256324534674", 0, 0.68f + 0.07f * (b - 8));
    if (!last) {
      drum(WD, B, 1, "...o..x...o..x.o", 79 + (c % 2) * 5, 0.58f);
      if (b >= 10) drum(CL, B, 1, "....o.......x...", 0, 0.68f);
    } else {
      drum(WD, B, 1, "..o.x.xX........", 84, 0.80f);
      drum(CL, B, 1, "....x..X........", 0, 0.84f);
    }
  }
  mel(HAL, bars(8), "G3+Eb4+D5/4 | G3+D4+C5/4 | Ab3+Eb4+C5/4 | B3+F4+D5/2.0", 0.66f, 0);

  /* Rising granular cloud stops at beat 46.2; razor-sharp reverse suction leads out of silence into beat 48! */
  note(GBL, bars(8), bars(3.55), 60, 0.84f);
  note(SW,  bars(11) + 2.6, 1.38, 60, 0.92f);

  curve(K,   CUT, "32:-3.2 40:-1.5 45.5:-0.25 48:0.0");
  curve(K,   VOL, "32:-7.5 40:-3.0 45.5:-0.8 48:0.0");
  curve(ARP, CUT, "32:-1.5 40:-0.3 46.0:0.85 48:0.15 64:0.65 80:0.85 88:-0.4");
  curve(ARP, FXS, "32:1.0 45.2:1.0 45.6:2.8 47.4:2.8 48.0:1.0 62.5:1.0 63.0:2.4 64.0:1.0 78.5:1.0 79.0:2.4 80.0:1.0");
  curve(CL,  FXS, "40:1.0 45.5:2.5 48.0:1.0 62.5:1.0 63.0:2.6 64.0:1.0 78.5:1.0 79.0:2.6 80.0:1.0");
  curve(FHI, FXS, "0:1.0 45.8:2.2 48.0:1.0 88.0:2.4");
  curve(MHP, 0,   "32:10 41:65 45.5:260 47.8:220 48.0:10");
  /* Dramatic beat-cut breath dip right before bar 12, snapping to full impact at beat 48! */
  curve(MVOL, 0,  "0:-2.6 24:-1.8 45.8:-0.6 46.2:-7.8 47.6:-5.8 47.95:0.0 88:0.0 90:-2.2 96:-4.5");

  /* ================================================================
   * BARS 12-22 (23.2 - 42.6 s): VISCERAL MODULAR DROP
   * ================================================================ */
  hit(IM, bars(12), 36, 0.95f);
  note(CRK, bars(12), bars(10), 60, 0.65f);

  for (int b = 12; b < 22; b++) {
    int c = (b - 12) % 4;
    double B = bars(b);
    int part2 = (b >= 16);
    int fillbar = (b == 15 || b == 19 || b == 21);

    const char *kpat = (b == 15 || b == 19) ? "X...X...X...X.o."
                     : (b == 21)            ? "X...X...X..x...."
                     :                        "X...X...X...X...";
    drum(K,   B, 1, kpat, 31, 1.0f);
    drum(RMB, B, 1, "X...X...X...X...", 31, 0.95f);

    modular_bass_bar(BAS, B, c, part2);
    modular_arp_bar(ARP, B, c, part2 ? 0.84f : 0.68f, b == 21);

    pchord(FLO, B, 3.6, CH_LO[c], 0.66f, 16.f);
    felt_motif(FHI, B, c, part2 ? 0.98f : 0.88f, part2 ? 2 : 1);

    drum(SH, B, 1, part2 ? "4758476947585879" : "3647364736474657", 0, 0.95f);
    drum(CL, B, 1, fillbar ? "....X..o....X.ox" : "....X.......X..o", 0, 0.98f);
    drum(WD, B, 1, (b & 1) ? "..o..x..o.x..o.x" : ".o..x..o..x.o..x", 79 + c * 2, 0.80f);

    if (part2) {
      drum(OH, B, 1, "..x...x...x...x9", 0, 0.92f);
    }
  }
  note(SW, bars(15) + 2.25, 1.72, 60, 0.72f);
  hit(HYD, bars(16), 84, 0.64f);
  hit(HYD, bars(20), 79, 0.60f);

  mel(HAL, bars(14),
      "G4+C5+Eb5/4 | D4+G4+D5/4 | "
      "G4+D5+G5/4 | G4+D5+C5/4 | "
      "Ab4+Eb5+G5/4 | B4+F5+D5/4 | "
      "G4+D5+Eb5/4 | G4+D5+C5/4",
      0.88f, 0);
  curve(BAS, CUT, "48:0.0 56:0.25 64:0.55 76:0.65 86:0.25 88:-0.4");

  /* ================================================================
   * BARS 22-24 (42.6 - 46.5 s): RESONANT ABYSSAL DECAY
   * ================================================================ */
  hit(IM,  bars(22), 36, 0.86f);
  hit(K,   bars(22), 31, 0.90f);
  pchord(FLO, bars(22), 6.0, "C2 G2 D3 Eb3 G3", 0.74f, 34.f);
  note(FHI, bars(22) + 0.15, 5.5, 74, 0.80f);
  note(FHI, bars(22) + 0.90, 5.0, 79, 0.74f);
  note(FHI, bars(22) + 1.85, 4.5, 70, 0.58f);
  hit(HYD, bars(22) + 1.25, 84, 0.66f);
  mel(HAL, bars(22), "C4+G4+D5/6", 0.62f, 0);

  /* ---- Master, Space & Loudness ---- */
  length_beats(bars(24)); /* 96 beats @ 124 BPM = 46.45 s */

  ir_make_cathedral(4.2f, 4000.f, 0xA1B2C3D4u);
  M.irg = -4.2f; M.irpre = 0.022f; M.ihp = 190; M.ilp = 8600;

  M.rt = 3.4f; M.size = 1.15f; M.damp = 4800; M.pre = 0.025f; M.rhp = 200; M.rlp = 9200; M.rduck = 0.42f; M.er = 0.34f;
  M.rt2 = 0.75f; M.size2 = 0.42f; M.damp2 = 6500; M.pre2 = 0.005f;
  M.dtime = 0.75f; M.dfb = 0.48f; M.dlp = 3400; M.dhp = 320; M.ddrive = 1.45f; M.dduck = 0.52f; M.dwid = 0.96f;
  M.drel = 0.50f; M.dshape = 1.6f; M.dbus_drive = 1.32f;
  M.side_hp = 150; M.hp = 26;
  M.pk_f = 270; M.pk_db = -1.2f; M.pk_q = 0.85f;
  M.pk2_f = 2800; M.pk2_db = 2.4f; M.pk2_q = 0.65f;
  M.hs_f = 6000; M.hs_db = 1.8f;
  M.cthr = -13.5f; M.cratio = 2.0f; M.catt = 0.024f; M.crel = 0.22f;
  M.clip = 0.62f; M.ceil = -1.25f;
  M.t0 = (float)(bars(12) * SPB); M.t1 = (float)(bars(22) * SPB); M.lufs = -9.7f;
  M.fade = 2.8f;
}
#include "render.h"
