/* opt_c_bodzin_deep.c - "BIOLUMINESCENCE"
 * Stephan Bodzin / Ben Bohmer / RUFUS DU SOL inspired silky deep organic analog melodic techno
 * 122 BPM, F# minor, 24 bars (~47.2 s)
 *
 * Structure:
 *   Bars  0-8  ( 0.0-15.7s): Warm Hypnotic Groove (velvety kick, lush chorused Rhodes F#m9->Dmaj9->Bm9->C#m7/sus4,
 *                             swung organic shakers + muted hand bongo + wooden rim-clicks, breathy waveguide flute & vocal pad)
 *   Bars  8-12 (15.7-23.6s): Expressive Moog Filter Build (monophonic ZDF ladder Moog enters low-passed with
 *                             portamento slides, live cutoff + resonance sweeps, percussion swells -> silky minimal breath)
 *   Bars 12-22 (23.6-43.3s): Lush Hypnotic Analog Drop (deep rolling analog bass locked to kick sidechain,
 *                             intricate shakers + silky offbeat hats + warm woody stereo claps, muted acoustic
 *                             waveguide guitar pluck in dub delay, singing expressive Moog lead + soaring flute echo)
 *   Bars 22-24 (43.3-47.2s): Silky Dub Out (kick drops into echoing Rhodes chord, dub trails, breathy pad fade)
 */
#include "synth.h"

/* ---- Patches ---- */
/* Velvety warm analog kick tuned to F#1 (46.25 Hz) - rounded thump, zero harsh EDM click */
static const KickP  P_KICK  = {.f1 = 46.25f, .a1 = 112, .t1 = .030f, .a2 = 240, .t2 = .0038f,
                               .hold = .018f, .dec = .155f, .drive = 1.65f, .click = .075f, .tone = 2600};
static const KickP  P_SUBK  = {.f1 = 46.25f, .a1 = 80, .t1 = .038f, .hold = .012f, .dec = .22f,
                               .drive = 1.3f, .tone = 650};

/* Warm woody stereo clap with organic presence */
static const SnareP P_CLAP  = {.f0 = 235, .bdec = .028f, .body = .18f, .claps = 5, .cgap = .0105f,
                               .cdec = .0045f, .ndec = .145f, .noise = 1.0f, .nbp = 1550, .nq = .92f,
                               .sizz = .22f, .sdec = .065f, .nhp = 5600, .drive = 1.3f, .tone = 9200, .wid = .62f};

/* Organic percussion: wooden shaker, silky offbeat hat, soft closed hat, muted hand bongo, wood rim-click */
static const HatP   P_SHAK  = {.dec = .038f, .bp = 6200, .q = .72f, .hp = 3800, .noise = 1.0f, .att = .011f, .wid = .42f};
static const HatP   P_OHAT  = {.base = 460, .dec = .12f, .bp = 8400, .q = .85f, .hp = 5600,
                               .noise = .58f, .metal = .62f, .att = .0035f, .wid = .35f};
static const HatP   P_CHAT  = {.base = 490, .dec = .026f, .bp = 8800, .q = .95f, .hp = 6400,
                               .noise = .55f, .metal = .55f, .wid = .25f};
static const ModalP P_BONGO = {.set = 4, .dec = .22f, .slope = 1.1f, .bright = .55f, .hard = .0032f,
                               .pdrop = 2.6f, .ptime = .025f, .wid = .18f};
static const ModalP P_RIM   = {.set = 7, .dec = .052f, .slope = 1.3f, .bright = .28f, .hard = .0005f, .wid = .14f};

/* Lush warm Fender Rhodes electric piano (velocity-sensitive FM tine + body) */
static const FmP    P_RHOD  = {.ratio = 1.0f, .idx = 1.60f, .idec = .50f, .isus = .14f, .fb = .07f,
                               .r2 = 14.0f, .i2 = .68f, .i2dec = .028f,
                               .cut = 2800, .res = .08f, .drive = 1.22f,
                               .a = .005f, .d = 2.1f, .s = .18f, .r = .72f, .det = 4.2f, .sat = 1.15f};

/* Deep warm rolling analog sub-bass (locks tightly with kick via smooth sidechain) */
static const Va     P_BASS  = {.uni = 1, .saw = .60f, .tri = .42f, .sub = .80f,
                               .cut = 245, .res = .24f, .kt = .28f, .drive = 1.75f,
                               .fenv = 1.85f, .fa = .004f, .fd = .11f, .fs = .22f,
                               .a = .003f, .d = .24f, .s = .66f, .r = .055f, .acc = .90f, .glide = .028f, .sat = 1.35f};

/* Signature Stephan Bodzin singing Minimoog / Sub 37 analog lead/bass:
 * 3 focused slightly-detuned VCOs + sub warmth + ZDF ladder with live CUT & MOD(res) automation */
static const Va     P_MOOG  = {.uni = 3, .det = .095f, .spread = .22f,
                               .saw = .74f, .sq = .46f, .pw = .42f, .pwm = .12f, .tri = .24f, .sub = .36f,
                               .ft = 0, .cut = 380, .res = .36f, .kt = .55f, .drive = 2.40f,
                               .fenv = 2.15f, .fa = .024f, .fd = .44f, .fs = .38f, .fr = .30f,
                               .acc = 1.15f, .a = .014f, .d = .65f, .s = .80f, .r = .22f,
                               .glide = .078f, .vib = .14f, .vibr = 5.1f, .vibd = .26f,
                               .lfo = .16f, .lfor = .25f, .sat = 1.45f};

/* Warm lush backing pad (soft triangle/pulse cloud, dark low-passed, zero plastic harshness) */
static const Va     P_PAD   = {.uni = 5, .det = .18f, .spread = .88f,
                               .saw = .38f, .sq = .32f, .pw = .38f, .pwm = .18f, .tri = .45f,
                               .hpf = .6f, .cut = 880, .res = .12f, .kt = .25f,
                               .lfo = .30f, .lfor = 1.f / 16.f, .a = .95f, .r = 1.25f};

/* Breathy waveguide flute & airy distant vocal formant pad */
static const FluteP P_FLUTE = {.noise = .17f, .breath = .14f, .bright = 3200,
                               .vib = .055f, .vibr = 4.6f, .vibd = .30f, .scoop = .42f,
                               .chiff = .30f, .att = .085f, .rel = .18f, .wid = .55f};
static const ChoirP P_VOCAL = {.voices = 6, .v0 = 4.0f, .v1 = 3.0f, .vt = 3.5f,
                               .breath = .15f, .vib = .18f, .a = 1.20f, .r = 1.35f,
                               .spread = .85f, .bright = 1400, .det = 11};

/* Muted organic waveguide guitar / marimba counter-pluck for dub delay */
static const StrP   P_PLUCK = {.t60 = 1.85f, .bright = .45f, .pick = .25f,
                               .body = 1, .bodyg = .55f, .det = 2.6f, .damp = .16f, .exc = 4200};

/* Silky oceanic noise risers & breaths (no plastic sawtone!) */
static const FxP    P_RISE  = {.type = 0, .f0 = 200, .f1 = 5800, .q = 2.2f, .curve = 2.0f, .tone = 0.0f, .wid = .75f};
static const FxP    P_SWELL = {.type = 3, .f0 = 280, .f1 = 7000, .curve = 1.6f, .wid = .65f};
static const FxP    P_DOWN  = {.type = 1, .f0 = 4600, .f1 = 180, .q = 1.6f, .curve = 1.8f, .wid = .70f};
static const FxP    P_IMP   = {.type = 2, .f0 = 46, .f1 = 2200, .tone = .65f, .noise = .55f, .dec = 1.35f, .wid = .45f};

/* ---- Harmony: F#m9 | Dmaj9 | Bm9 | C#m7 -> C#7sus4 ---- */
static const char *CH_A[4] = {
  "F#3+A3+C#4+E4+G#4",
  "D3+F#3+A3+C#4+E4",
  "D3+F#3+A3+B3+C#4",
  "E3+G#3+B3+C#4+F#4"
};
static const char *CH_B[4] = {
  "F#3+A3+C#4+E4+G#4",
  "D3+F#3+A3+C#4+F#4",
  "D3+F#3+A3+C#4+F#4",
  "F#3+G#3+B3+C#4+E4"
};
static const char *PAD_CH[4] = {
  "F#3+A3+C#4+E4+G#4/4",
  "D3+F#3+A3+C#4+E4/4",
  "D3+F#3+A3+B3+C#4/4",
  "E3+G#3+B3+C#4/2 F#3+G#3+B3+C#4/2"
};
static const char *VOC_CH[4] = {
  "A3+C#4+F#4/4",
  "A3+C#4+E4/4",
  "A3+B3+D4/4",
  "G#3+B3+E4/2 G#3+C#4+F#4/2"
};
/* Bass roots in the golden 46-73 Hz club zone: F#1(30), D2(38), B1(35), C#2(37) */
static const float BROOT[4] = {30, 38, 35, 37};

/* Rolling deep analog bass step pattern: hypnotic syncopated 16th pulse leaving beat 1 punch clean */
static const signed char BPAT_A[16] = {-1, -1, 0, 0,  -1, 0, -1, 0,  -1, -1, 0, 0,  -1, 0, 12, 0};
static const signed char BPAT_B[16] = {-1, -1, 0, 0,  -1, 0, 12, 0,  -1, -1, 0, 0,  -1, 0,  7, 0};

/* Syncopated muted guitar pluck counter-rhythm bouncing in dub delay */
static void pluck_bar(int tr, double B, int ci, float vel) {
  static const float PNOTES[4][5] = {
    {61, 64, 68, 66, 61},  /* F#m9:  C#4 E4 G#4 F#4 C#4 */
    {61, 64, 66, 69, 64},  /* Dmaj9: C#4 E4 F#4 A4  E4  */
    {62, 66, 69, 61, 66},  /* Bm9:   D4  F#4 A4 C#4 F#4 */
    {64, 68, 71, 66, 68}   /* C#sus: E4  G#4 B4 F#4 G#4 */
  };
  static const double POS[5] = {0.5, 1.25, 2.0, 2.75, 3.5};
  static const float  VEL[5] = {0.74f, 0.94f, 0.64f, 0.88f, 0.80f};
  for (int i = 0; i < 5; i++) {
    note(tr, B + POS[i], 0.34, PNOTES[ci][i], vel * VEL[i]);
  }
}

/* Organic swung wooden shaker with per-step decay shading */
static void shaker_bar(int tr, double B, float vel, int dense) {
  static const float V16[16] = {.24f, .48f, .86f, .34f, .28f, .54f, .92f, .38f,
                                .24f, .50f, .88f, .36f, .30f, .58f, .95f, .44f};
  static const float D16[16] = {.70f, .85f, 1.25f, .65f, .70f, .90f, 1.32f, .72f,
                                .68f, .85f, 1.28f, .65f, .75f, .92f, 1.38f, .78f};
  for (int s = 0; s < 16; s++) {
    if (!dense && (s % 4 == 0)) continue;
    Ev *e = note(tr, B + s * 0.25, 0.22, 0, vel * V16[s]);
    e->b = D16[s];
  }
}

static void song(void) {
  tempo(122);

  /* ---- Track setup (carefully balanced across sub, low-mid, vocal presence, and silky air) ---- */
  int K   = TRACK(.fn = KICK,   .p = &P_KICK,  .name = "kick",   .bus = 1, .sc = 1, .tail = 1.4f, .gain = -0.5f);
  int RK  = TRACK(.fn = KICK,   .p = &P_SUBK,  .name = "subair", .tail = 1.8f, .gain = -15.5f, .irev = 1.15f, .drive = 1.8f, .hp = 36, .lp = 130, .duck = .88f);
  int CL  = TRACK(.fn = SNARE,  .p = &P_CLAP,  .name = "clap",   .bus = 1, .tail = 1.2f, .gain = -1.2f, .rev = .18f, .rev2 = .32f, .dly = .14f, .hum = 2.5f);
  int SH  = TRACK(.fn = HAT,    .p = &P_SHAK,  .name = "shaker", .bus = 1, .tail = .4f,  .gain = -9.8f, .swing = .19f, .hum = 4.5f, .apan = .22f, .aprate = 4.f, .rev2 = .18f, .lp = 11500);
  int OH  = TRACK(.fn = HAT,    .p = &P_OHAT,  .name = "ohat",   .bus = 1, .tail = 1.2f, .gain = -11.5f, .pan = -.18f, .swing = .11f, .hum = 3.0f, .rev2 = .18f, .lp = 12200);
  int CH  = TRACK(.fn = HAT,    .p = &P_CHAT,  .name = "chat",   .bus = 1, .tail = .3f,  .gain = -14.0f, .pan = .18f, .swing = .19f, .hum = 3.5f, .rev2 = .12f);
  int BG  = TRACK(.fn = MODAL,  .p = &P_BONGO, .name = "bongo",  .bus = 1, .tail = 1.8f, .gain = 5.5f, .pan = -.24f, .swing = .19f, .hum = 4.0f, .rev2 = .30f, .dly = .22f, .hp = 155, .lp = 3200);
  int RM  = TRACK(.fn = MODAL,  .p = &P_RIM,   .name = "rim",    .bus = 1, .tail = .9f,  .gain = 1.5f, .pan = .28f, .swing = .19f, .hum = 3.5f, .rev2 = .32f, .dly = .28f, .hp = 420, .lp = 6500);

  int BS  = TRACK(.fn = VA,     .p = &P_BASS,  .name = "bass",   .tail = .55f, .gain = 0.5f,  .duck = .66f, .gatel = .96f, .hp = 30, .lp = 950);
  int MG  = TRACK(.fn = VA,     .p = &P_MOOG,  .name = "moog",   .tail = 2.4f, .gain = -6.2f, .duck = .38f, .rev = .28f, .dly = .34f, .hp = 125, .lp = 6200, .gatel = .96f);
  int EP  = TRACK(.fn = FM,     .p = &P_RHOD,  .name = "rhodes", .tail = 5.6f, .gain = -13.2f, .chorus = .46f, .apan = .18f, .aprate = 2.0f, .duck = .48f, .rev = .34f, .dly = .28f, .hp = 215, .lp = 6600, .gatel = .95f);
  int PD  = TRACK(.fn = VA,     .p = &P_PAD,   .name = "pad",    .tail = 10.0f, .gain = -17.5f, .chorus = .32f, .duck = .56f, .rev = .48f, .hp = 225, .lp = 4400, .gatel = 1.0f);
  int FL  = TRACK(.fn = FLUTE,  .p = &P_FLUTE, .name = "flute",  .tail = 3.5f, .gain = -12.2f, .duck = .32f, .rev = .52f, .dly = .38f, .hp = 280, .lp = 6400, .gatel = .96f);
  int VO  = TRACK(.fn = CHOIR,  .p = &P_VOCAL, .name = "vocal",  .tail = 11.0f, .gain = -18.0f, .chorus = .30f, .duck = .52f, .rev = .58f, .hp = 270, .lp = 3600, .gatel = 1.0f);
  int PL  = TRACK(.fn = STRING, .p = &P_PLUCK, .name = "pluck",  .tail = 7.0f, .gain = -5.5f, .pan = .26f, .swing = .14f, .hum = 3.5f, .duck = .42f, .rev = .24f, .dly = .46f, .hp = 260, .lp = 6500);

  int RS  = TRACK(.fn = FX,     .p = &P_RISE,  .name = "riser",  .tail = .6f, .gatel = 1, .gain = -15.5f, .rev = .35f, .lp = 7200);
  int SW  = TRACK(.fn = FX,     .p = &P_SWELL, .name = "swell",  .tail = .5f, .gatel = 1, .gain = -14.5f, .rev = .25f, .lp = 7600);
  int DN  = TRACK(.fn = FX,     .p = &P_DOWN,  .name = "down",   .tail = 1.2f, .gatel = 1, .gain = -15.5f, .rev = .40f);
  int IM  = TRACK(.fn = FX,     .p = &P_IMP,   .name = "impact", .tail = 9.5f, .gain = -10.0f, .rev = .35f, .lp = 4200);

  /* ============================================================================
   * BARS 0-8 (beats 0..32, 0.0-15.7s): WARM HYPNOTIC GROOVE
   * ============================================================================ */
  for (int b = 0; b < 8; b++) {
    double B = bars(b);
    int ci = b % 4;
    drum(K,  B, 1, "x...x...x...x...", 30, b < 2 ? .84f : .92f);
    drum(RK, B, 1, "x...x...x...x...", 30, b < 2 ? .38f : .52f);

    strum(EP, B, 3.6, b < 4 ? CH_A[ci] : CH_B[ci], b < 4 ? .64f : .72f, 15.f);
    if (b >= 2) strum(EP, B + 2.5, 1.25, CH_B[ci], .42f, 11.f);
    if (ci == 3) strum(EP, B + 2.0, 1.8, "F#3+G#3+B3+C#4+F#4", .58f, 13.f);

    mel(PD, B, PAD_CH[ci], b < 4 ? .40f : .54f, 0);
    if (b >= 4) mel(VO, B, VOC_CH[ci], .48f, 0);

    shaker_bar(SH, B, b < 2 ? .64f : .80f, b >= 4);
    drum(BG, B, 1, b % 2 == 0 ? "..4..6....3..5.." : "..4..6..2....63.", 54, .75f);
    drum(BG, B, 1, b % 2 == 0 ? ".......5......4." : "......5....4....", 61, .66f);
    if (b >= 2) drum(RM, B, 1, b % 2 == 0 ? "......6.......5." : "...4........6...", 73, .66f);
    if (b >= 4) drum(CL, B, 1, "....x.......x...", 0, .70f);

    /* Subtle warm low-passed bass pulse in intro (full rolling bloom reserved for drop) */
    for (int s = 0; s < 16; s++) {
      signed char o = BPAT_A[s];
      if (o >= 0) note(BS, B + s * .25, .24, BROOT[ci] + (o == 12 ? 0 : o), (s % 4 == 2 ? .64f : .52f));
    }
  }
  /* Breathy distant waveguide flute drifting gently overhead (bars 2-7) */
  mel(FL, bars(2), "r/1 C#5/1.5~ E5/.5 F#5/1.5 r/.5 | E5/1~ C#5/1 A4/1.5 r/.5 | "
                   "B4/1.5~ C#5/.5 A4/1 F#4/1 | G#4/2.5 r/1.5", .74f, 0);
  mel(FL, bars(6), "r/.5 A4/.5~ B4/1~ C#5/1.5 E5/.5 | F#5/1.5~ E5/.5 C#5/2", .78f, 0);
  curve(FL, FXS, "0:1 22:1 23:2.2 25:2.2 26:1 30:1 31:2.4 33:1");

  /* ============================================================================
   * BARS 8-12 (beats 32..48, 15.7-23.6s): EXPRESSIVE MOOG FILTER BUILD
   * ============================================================================ */
  for (int b = 8; b < 12; b++) {
    double B = bars(b);
    int ci = b % 4;
    strum(EP, B, b == 11 ? 3.2 : 3.7, CH_B[ci], .66f, 14.f);
    mel(PD, B, PAD_CH[ci], b == 11 ? .66f : .60f, 0);
    mel(VO, B, VOC_CH[ci], .56f, 0);

    if (b < 10) drum(K, B, 1, "x.......x.......", 30, b == 8 ? .56f : .42f);

    if (b < 11) {
      shaker_bar(SH, B, .64f + (b - 8) * .10f, 1);
      drum(BG, B, 1, b == 10 ? "3.5.4.6.5.7.6.8." : "..4..6....5..7..", 54, .76f);
      drum(RM, B, 1, b == 10 ? "..5..6..7..8.89." : "......6.......5.", 73, .72f);
    } else {
      drum(BG, B, 1, "4566778899XX....", 54, .74f);
      drum(RM, B, 1, "..5.6.7.8.9.....", 73, .72f);
    }
  }
  mel(MG, bars(8),
      "F#2/1.5~ A2/.5~ C#3/1.5~ B2/.5 | A2/1.5~ F#2/.5~ D2/1~ F#2/1 | "
      "B2/1.5~ C#3/.5~ D3/1~ F#3>/1 | E3/1~ C#3/.5~ G#3>/1~ F#3/.75", .86f, 0);

  mel(RS, bars(8), "F#3/15.25", .84f, 0);
  mel(SW, bars(11), "F#3/3.25", .80f, 0);
  curve(MHP, 0, "0:10 38:10 43:160 47.0:360 47.75:420 48:10");

  /* ============================================================================
   * BARS 12-22 (beats 48..88, 23.6-43.3s): LUSH HYPNOTIC ANALOG DROP
   * ============================================================================ */
  hit(IM, bars(12), 30, .78f);
  mel(DN, bars(12), "F#3/4", .72f, 0);
  mel(DN, bars(16), "F#3/3", .50f, 0);

  for (int b = 12; b < 22; b++) {
    double B = bars(b);
    int ci = (b - 12) % 4;
    int lift = (b >= 16);

    drum(K,  B, 1, (b == 15 || b == 19) ? "x...x...x...x.6." : "x...x...x...x...", 30, 1.0f);
    drum(RK, B, 1, "x...x...x...x...", 30, .68f);

    drum(CL, B, 1, (b == 15 || b == 19) ? "....X.......X..5" : "....X.......X...", 0, .94f);
    shaker_bar(SH, B, lift ? .98f : .90f, 1);
    drum(OH, B, 1, "..x...x...x...x.", 0, lift ? .90f : .76f);
    if (lift) drum(CH, B, 1, "2.6.2.6.246.2.64", 0, .78f);
    drum(BG, B, 1, b % 2 == 0 ? "..4..7....4..6.." : "..4..7..3....74.", 54, .82f);
    drum(BG, B, 1, b % 2 == 0 ? ".......6......5." : "......6....5....", 61, .72f);
    drum(RM, B, 1, b % 2 == 0 ? "......6.......5." : "...5........6.4.", 73, .74f);

    /* Deep rolling analog sub-bass locking tightly with kick via smooth sidechain */
    const signed char *bp = (b % 2 == 0) ? BPAT_A : BPAT_B;
    for (int s = 0; s < 16; s++) {
      signed char o = bp[s];
      if (o >= 0) {
        float bv = (o > 0) ? .94f : (s % 4 == 2 ? .86f : .76f);
        Ev *e = note(BS, B + s * .25, .245, BROOT[ci] + o, bv);
        if (o == 12) e->pa[0] = 1;
      }
    }

    strum(EP, B, 3.6, lift ? CH_B[ci] : CH_A[ci], .74f, 13.f);
    strum(EP, B + 2.5, 1.3, CH_B[ci], .48f, 10.f);
    mel(PD, B, PAD_CH[ci], lift ? .76f : .66f, 0);
    if (lift) mel(VO, B, VOC_CH[ci], .62f, 0);

    pluck_bar(PL, B, ci, lift ? .88f : .78f);
  }

  /* ---- Signature Stephan Bodzin Singing Moog Lead (Bars 12-21) ---- */
  mel(MG, bars(12),
      "F#3/1.5~ A3/.5~ C#4>/1.5~ B3/.5 | A3/1.5~ F#3/.5~ E3/1~ F#3/1 | "
      "D3/1~ F#3/.5~ A3/.5~ B3>/1.5~ C#4/.5 | B3/1~ G#3/1~ E3/1.5 r/.5", .92f, 0);
  mel(MG, bars(16),
      "F#3/.5~ F#4>/1.5~ E4/.5~ C#4/1.5 | D4/1~ C#4/.5~ A3/.5~ F#3/1.5~ A3/.5 | "
      "B3/.5~ D4/.5~ F#4>/1.5~ E4/.5~ D4/1 | C#4/1.5~ E4/.5~ G#4>/1~ F#4/1", .95f, 0);
  mel(MG, bars(20),
      "A4>/1.5~ G#4/.5~ F#4/1~ E4/1 | F#4/1.5~ E4/.5~ C#4/1.5~ A3/.5", .92f, 0);

  mel(FL, bars(18), "r/2 F#5/1~ E5/1 | C#5/2.5 r/1.5 | r/1 A5/1.5~ G#5/.5 F#5/1 | E5/1.5~ C#5/2.5", .74f, 0);

  /* ============================================================================
   * BARS 22-24 (beats 88..96, 43.3-47.2s): SILKY DUB OUT
   * ============================================================================ */
  strum(EP, bars(22), 6.5, "F#3+A3+C#4+E4+G#4", .74f, 22.f);
  mel(PD, bars(22), "F#3+A3+C#4+E4+G#4/7", .65f, 0);
  mel(VO, bars(22), "A3+C#4+F#4/6.5", .58f, 0);
  mel(MG, bars(22), "F#3/2.5~ C#3/2", .72f, 0);
  mel(FL, bars(22) + 1.5, "C#5/1.5~ A4/2.5", .68f, 0);
  mel(DN, bars(22), "F#3/5", .52f, 0);
  note(PL, bars(22) + 0.5, 0.5, 68, .72f);
  note(PL, bars(22) + 1.25, 0.5, 66, .62f);
  note(PL, bars(22) + 2.0, 0.5, 61, .54f);

  /* ============================================================================
   * EXPRESSIVE CONTINUOUS AUTOMATION
   * ============================================================================ */
  curve(BS, CUT, "0:-1.0 16:-0.7 32:-0.5 48:0.05 64:0.30 80:0.20 88:-0.6");
  curve(BS, VOL, "0:-4.5 16:-3.0 31:-3.5 32:-30 47.9:-30 48:0.0 88:-30");
  curve(K,  VOL, "0:-3.2 16:-2.0 31.9:-2.0 32:-4.5 47.9:-4.5 48:0.0 87.9:0.0");

  /* Signature Bodzin Moog filter cutoff & live ZDF ladder resonance sweeps! */
  curve(MG, CUT, "32:-1.10 36:-0.45 40:0.15 44:0.80 47.2:1.15 48:0.45 54:0.95 60:0.65 64:1.15 72:1.45 78:1.10 84:1.30 88:0.50 93:-0.80");
  curve(MG, MOD, "32:0.00 40:0.18 46:0.32 48:0.12 56:0.24 64:0.18 74:0.28 84:0.20 88:0.05");
  curve(MG, FXS, "32:1.0 46:1.0 46.5:2.2 47.8:2.2 48.2:1.0 62:1.0 62.5:2.0 64:1.0 78:1.0 78.5:2.1 80:1.0 87:1.0 88:2.5 96:2.5");

  curve(EP, CUT, "0:-0.25 16:0.05 32:0.20 48:0.15 64:0.30 88:-0.10");
  curve(EP, VOL, "0:-1.0 31:-1.0 32:-0.5 47.9:-0.5 48:-2.2 87.5:-2.2 88:0.5");
  curve(EP, FXS, "0:1.0 86:1.0 88:2.2 96:2.2");
  curve(PD, CUT, "0:-0.8 16:-0.3 32:0.1 46:0.45 48:0.25 64:0.45 88:-0.3");
  curve(PL, FXS, "48:1.0 87:1.0 88:2.4 96:2.4");

  curve(MVOL, 0, "0:0 47.0:0 47.5:-4.8 47.95:-4.8 48.0:0 92.0:0 96.0:-6.0");

  /* ---- Master & Spatial Chain ---- */
  length_beats(bars(24));
  M.rt = 3.4f; M.size = 1.15f; M.damp = 4500; M.pre = 0.024f; M.rhp = 210; M.rlp = 8800; M.rduck = 0.36f; M.er = 0.28f;
  M.rt2 = 0.72f; M.size2 = 0.38f; M.damp2 = 6200; M.pre2 = 0.005f;
  M.dtime = 0.75f; M.dfb = 0.44f; M.dlp = 2800; M.dhp = 320; M.ddrive = 1.45f; M.dwid = 0.92f; M.dduck = 0.48f;
  M.drel = 0.50f; M.dshape = 1.6f;
  M.dbus_drive = 1.25f;
  M.side_hp = 145; M.hp = 26;
  M.ls_f = 85; M.ls_db = 0.3f;
  M.pk_f = 260; M.pk_db = -1.8f; M.pk_q = 0.85f;
  M.pk2_f = 3400; M.pk2_db = 1.8f; M.pk2_q = 0.65f;
  M.hs_f = 9000; M.hs_db = -0.6f;
  M.cthr = -13.5f; M.cratio = 2.0f; M.catt = 0.028f; M.crel = 0.22f;
  M.clip = 0.62f; M.ceil = -1.25f;
  M.t0 = (float)(bars(12) * SPB);
  M.t1 = (float)(bars(22) * SPB);
  M.lufs = -9.2f;
  M.fade = 3.0f;
}

#include "render.h"
