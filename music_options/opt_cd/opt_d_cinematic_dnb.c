/* opt_d_cinematic_dnb.c - "THERMAL RIFT"
 * Camo & Krooked / Noisia / Etherwood inspired Atmospheric Ocean Liquid -> Neuro Drum & Bass
 * 172 BPM, E minor, 32 bars (~44.65 s)
 *
 * Structure:
 *   Bars  0-8  ( 0.0-11.2s): Ethereal Underwater Intro (waveguide harp & modal glass arpeggios in cavernous hall,
 *                             lush Em9->Cmaj9->Am9->Bsus4 pads, distant whale-like sub swells, granular rain droplets)
 *   Bars  8-16 (11.2-22.3s): Halftime Ocean Build (deep halftime sub & dark filtered Reese growl, slow halftime
 *                             kick on 1 & cavernous reverberant snare on 3, fast 16th break shaker under HP sweep
 *                             60->450 Hz, accelerating tight snare roll + pitch riser -> half-bar silence + lone glass chime!)
 *   Bars 16-30 (22.3-41.9s): Explosive 172 BPM Liquid-Neuro DnB Drop (razor-sharp swinging two-step breakbeat with
 *                             100 Hz punchy kick, 210 Hz acoustic-layered snare, intricate ghost-note shuffle snares,
 *                             sizzling hats & ride; massive 41 Hz sine sub + evolving Reese & FM Neuro Growl trading
 *                             phrases with euphoric liquid-DnB chorused Rhodes, pads, harp & glass harmonics!)
 *   Bars 30-32 (41.9-44.7s): Atmospheric Impact Tail (final sub-drop impact + echoing liquid Em9 pad & glass fade)
 */
#include "synth.h"

/* ---- Patches ---- */
/* Tight punchy DnB kick (~100 Hz punch, fast decay to leave massive 41 Hz E1 sub crystal clear) */
static const KickP  P_KICK   = {.f1 = 55.f, .a1 = 165, .t1 = .017f, .a2 = 620, .t2 = .0026f,
                                .hold = .009f, .dec = .092f, .drive = 2.15f, .click = .28f, .tone = 5800};

/* Snappy 210 Hz acoustic-layered DnB snare + higher tight ghost-note shuffle snare */
static const SnareP P_SNARE  = {.f0 = 212, .bend = .48f, .bdec = .064f, .body = .96f,
                                .ndec = .105f, .noise = 1.0f, .nbp = 2650, .nq = .92f,
                                .sizz = .54f, .sdec = .072f, .nhp = 6400, .drive = 2.15f, .tone = 14800, .wid = .34f};
static const SnareP P_GHOST  = {.f0 = 248, .bend = .30f, .bdec = .026f, .body = .44f,
                                .ndec = .044f, .noise = .88f, .nbp = 3400, .nq = .85f,
                                .sizz = .34f, .sdec = .036f, .nhp = 7200, .drive = 1.35f, .tone = 13500, .wid = .28f};

/* Sizzling DnB breakbeat hats, open lift hats, fast shaker, driving metallic ride, crash */
static const HatP   P_HAT    = {.base = 440, .dec = .026f, .bp = 9800, .q = 1.0f, .hp = 7200,
                                .noise = .55f, .metal = .75f, .wid = .28f};
static const HatP   P_OHAT   = {.base = 460, .dec = .095f, .bp = 9200, .q = .85f, .hp = 6200,
                                .noise = .55f, .metal = .80f, .wid = .36f};
static const HatP   P_SHAK   = {.dec = .028f, .bp = 7800, .q = .75f, .hp = 5200,
                                .noise = 1.0f, .att = .005f, .wid = .45f};
static const HatP   P_RIDE   = {.base = 560, .dec = .36f, .bp = 7800, .q = .82f, .hp = 5600,
                                .noise = .32f, .metal = 1.0f, .wid = .36f};
static const HatP   P_CRASH  = {.base = 340, .dec = 1.45f, .bp = 6200, .q = .52f, .hp = 2900,
                                .noise = .80f, .metal = .78f, .wid = .78f};

/* Massive clean 41 Hz sine sub (plays one octave below written MIDI note!) */
static const Va     P_SUB    = {.sub = 1.0f, .ft = 4, .a = .006f, .r = .055f, .glide = .045f};

/* Distant whale-like underwater sub swell */
static const Va     P_WHALE  = {.uni = 2, .det = .08f, .spread = .20f, .tri = .35f, .sub = .88f,
                                .ft = 0, .cut = 170, .res = .28f, .drive = 1.4f,
                                .a = 1.0f, .r = 1.4f, .glide = .36f, .vib = .16f, .vibr = 2.8f, .vibd = .4f};

/* Evolving dark modulated analog Reese bass (HP'd at 90 Hz so pure sine sub stays rock-solid mono!) */
static const Va     P_REESE  = {.uni = 5, .det = .34f, .spread = .58f, .saw = 1.0f, .sq = .32f, .pw = .44f, .pwm = .18f,
                                .ft = 0, .cut = 540, .res = .34f, .kt = .25f, .drive = 2.45f,
                                .lfo = .80f, .lfor = .25f, .a = .012f, .r = .09f, .sat = 1.65f, .glide = .065f};

/* Modulated Neuro FM Growl with wavefolder & dual swept vocal formants (e->a scales LFO rate, e->b scales formants!) */
static const FmP    P_GROWL  = {.ratio = 2.0f, .idx = 1.35f, .idec = .35f, .isus = .65f, .fb = .28f,
                                .lfoi = 4.6f, .lfor = 1.0f, .fold = 1.75f, .foldl = .65f,
                                .f1a = 340, .f1b = 1480, .f2a = 920, .f2b = 2750, .fq = 4.8f, .fmix = .72f,
                                .cut = 3200, .res = .26f, .drive = 1.85f, .lfoc = .95f,
                                .a = .005f, .s = 1.0f, .r = .06f, .det = 9.0f, .glide = .045f, .sat = 1.55f};

/* Euphoric Liquid-DnB Fender Rhodes chords (chorused, warm, velocity-sensitive tine sparkle) */
static const FmP    P_RHOD   = {.ratio = 1.0f, .idx = 1.55f, .idec = .48f, .isus = .14f, .fb = .05f,
                                .r2 = 14.0f, .i2 = .72f, .i2dec = .026f,
                                .cut = 3100, .res = .08f, .drive = 1.18f,
                                .a = .004f, .d = 2.0f, .s = .18f, .r = .68f, .det = 4.5f, .sat = 1.12f};

/* Lush suspended atmospheric ocean pads + airy distant choir */
static const Va     P_PAD    = {.uni = 7, .det = .20f, .spread = .92f,
                                .saw = .48f, .sq = .26f, .pw = .40f, .pwm = .18f, .tri = .40f,
                                .hpf = .6f, .cut = 960, .res = .12f, .kt = .25f,
                                .lfo = .35f, .lfor = 1.f / 16.f, .a = 1.15f, .r = 1.45f};
static const ChoirP P_CHOIR  = {.voices = 6, .v0 = 4.0f, .v1 = 2.6f, .vt = 4.0f,
                                .breath = .14f, .vib = .20f, .a = 1.25f, .r = 1.40f,
                                .spread = .88f, .bright = 1550, .det = 11};

/* Translucent Waveguide Harp & Modal Glass harmonics */
static const StrP   P_HARP   = {.t60 = 4.5f, .bright = .44f, .pick = .28f,
                                .body = 5, .bodyg = .38f, .det = 1.8f, .exc = 5400};
static const ModalP P_GLASS  = {.set = 2, .dec = 2.4f, .slope = .55f, .bright = .42f,
                                .hard = .00045f, .beat = 1.8f, .wid = .42f};

/* Delicate rain-like high-frequency granular droplets */
static const GrainP P_DROPS  = {.d0 = 14, .d1 = 36, .dcurve = 1.3f, .f0 = 2600, .f1 = 8800,
                                .dec0 = .004f, .dec1 = .018f, .wid = .92f, .fall = .22f, .noisy = 0, .spread = 10};

/* FX: sweeping pitch riser, reverse breath, deep sub-drop impact */
static const FxP    P_RISE   = {.type = 0, .f0 = 260, .f1 = 10500, .q = 3.0f, .curve = 2.2f, .tone = .32f, .wid = .72f};
static const FxP    P_SWELL  = {.type = 3, .f0 = 320, .f1 = 11000, .curve = 1.6f, .wid = .65f};
static const FxP    P_IMP    = {.type = 2, .f0 = 41, .f1 = 6800, .tone = 1.1f, .noise = .85f, .dec = 1.65f, .wid = .52f};

/* ---- Harmony: Em9 | Cmaj9 | Am9 | Bsus4 -> Bm7 ---- */
static const char *PAD_CH[4] = {
  "E3+G3+B3+D4+F#4/8",
  "C3+G3+B3+D4+E4/8",
  "E3+G3+B3+C4+E4/8",
  "F#3+A3+B3+E4/4 F#3+A3+B3+D4/4"
};
static const char *RH_CH[4] = {
  "E3+G3+B3+D4+F#4",
  "E3+G3+B3+D4+E4",
  "E3+G3+B3+C4+E4",
  "F#3+A3+B3+E4"
};
static const char *CHR_CH[4] = {
  "G3+B3+F#4/8",
  "G3+B3+E4/8",
  "G3+C4+E4/8",
  "F#3+B3+E4/4 F#3+B3+D4/4"
};
static const char *HARP_N[4] = {
  "E4 G4 B4 D5 F#5 B5",
  "C4 E4 G4 B4 D5 E5",
  "A3 C4 E4 G4 B4 E5",
  "B3 E4 F#4 A4 B4 E5"
};

/* Helper for expressive FM Neuro Growl note with custom LFO rate (rate_mult) & formant shift (fscale) */
static void growl_note(int tr, double beat, double dur, float pitch, float vel, float rate_mult, float fscale) {
  Ev *e = note(tr, beat, dur, pitch, vel);
  e->a = rate_mult;
  e->b = fscale;
}

static void song(void) {
  tempo(172);

  /* ---- Track setup ---- */
  int K   = TRACK(.fn = KICK,   .p = &P_KICK,  .name = "kick",   .bus = 1, .sc = 1, .tail = .9f,  .gain = 0.0f);
  int SN  = TRACK(.fn = SNARE,  .p = &P_SNARE, .name = "snare",  .bus = 1, .tail = 1.1f, .gain = -1.2f, .rev2 = .26f, .rev = .20f);
  int GH  = TRACK(.fn = SNARE,  .p = &P_GHOST, .name = "ghosts", .bus = 1, .tail = .45f, .gain = -5.0f, .pan = .15f, .swing = .08f, .hum = 3.2f, .rev2 = .20f);
  int HH  = TRACK(.fn = HAT,    .p = &P_HAT,   .name = "hat",    .bus = 1, .tail = .35f, .gain = -8.2f, .pan = .22f, .swing = .08f, .hum = 2.8f, .rev2 = .12f, .lp = 13500);
  int OH  = TRACK(.fn = HAT,    .p = &P_OHAT,  .name = "ohat",   .bus = 1, .tail = .95f, .gain = -10.2f, .pan = -.18f, .swing = .06f, .hum = 2.5f, .rev2 = .16f, .lp = 13000);
  int SH  = TRACK(.fn = HAT,    .p = &P_SHAK,  .name = "shaker", .bus = 1, .tail = .35f, .gain = -10.0f, .swing = .08f, .hum = 3.0f, .apan = .25f, .aprate = 4.f, .rev2 = .15f, .lp = 12500);
  int RI  = TRACK(.fn = HAT,    .p = &P_RIDE,  .name = "ride",   .bus = 1, .tail = 2.8f, .gain = -15.0f, .pan = -.24f, .lp = 12500, .rev = .14f, .rev2 = .16f);
  int CR  = TRACK(.fn = HAT,    .p = &P_CRASH, .name = "crash",  .bus = 1, .tail = 10.5f, .gain = -14.0f, .lp = 10200, .rev = .28f);

  /* Bass triad: pure mono 41 Hz sine sub + evolving Reese + talking FM Neuro Growl */
  int SB  = TRACK(.fn = VA,     .p = &P_SUB,   .name = "sub",    .tail = .55f, .gain = -7.0f, .duck = .62f, .gatel = .97f, .hp = 28, .lp = 125);
  int WH  = TRACK(.fn = VA,     .p = &P_WHALE, .name = "whale",  .tail = 9.0f, .gain = -10.5f, .rev = .22f, .gatel = 1.0f, .hp = 32, .lp = 260);
  int RE  = TRACK(.fn = VA,     .p = &P_REESE, .name = "reese",  .tail = .95f, .gain = -2.4f, .duck = .58f, .hp = 78, .lp = 6500, .gatel = .98f, .rev2 = .12f);
  int GR  = TRACK(.fn = FM,     .p = &P_GROWL, .name = "growl",  .tail = .65f, .gain = -1.6f, .duck = .56f, .hp = 92, .lp = 7200, .gatel = .97f, .dly = .14f, .rev2 = .16f);

  /* Euphoric liquid-DnB harmonic & underwater acoustic layer */
  int EP  = TRACK(.fn = FM,     .p = &P_RHOD,  .name = "rhodes", .tail = 5.5f, .gain = -11.2f, .chorus = .48f, .apan = .16f, .aprate = 4.f, .duck = .44f, .rev = .38f, .dly = .26f, .hp = 230, .lp = 7200, .gatel = .95f);
  int PD  = TRACK(.fn = VA,     .p = &P_PAD,   .name = "pad",    .tail = 10.5f, .gain = -13.8f, .chorus = .42f, .duck = .48f, .rev = .56f, .hp = 220, .lp = 5400, .gatel = 1.0f);
  int CH  = TRACK(.fn = CHOIR,  .p = &P_CHOIR, .name = "choir",  .tail = 10.5f, .gain = -15.5f, .chorus = .32f, .duck = .45f, .rev = .60f, .hp = 260, .lp = 4400, .gatel = 1.0f);
  int HP  = TRACK(.fn = STRING, .p = &P_HARP,  .name = "harp",   .tail = 19.0f, .gain = -7.2f, .apan = .45f, .aprate = 8.f, .duck = .34f, .rev = .56f, .dly = .42f, .hp = 240);
  int GL  = TRACK(.fn = MODAL,  .p = &P_GLASS, .name = "glass",  .tail = 15.0f, .gain = -7.2f, .duck = .25f, .rev = .65f, .dly = .46f, .hp = 380);
  int DR  = TRACK(.fn = GRAIN,  .p = &P_DROPS, .name = "drops",  .tail = 1.0f, .gain = -8.0f, .gatel = 1.0f, .rev = .55f, .dly = .32f, .hp = 1400, .lp = 11500);

  /* Transitions & Impacts */
  int RS  = TRACK(.fn = FX,     .p = &P_RISE,  .name = "riser",  .tail = .6f,  .gatel = 1.0f, .gain = -13.5f, .rev = .35f, .lp = 11000);
  int SW  = TRACK(.fn = FX,     .p = &P_SWELL, .name = "swell",  .tail = .5f,  .gatel = 1.0f, .gain = -13.5f, .rev = .25f, .lp = 11000);
  int IM  = TRACK(.fn = FX,     .p = &P_IMP,   .name = "impact", .tail = 11.5f, .gain = -5.5f, .rev = .38f);

  /* ============================================================================
   * BARS 0-8 (beats 0..32, 0.0-11.2s): ETHEREAL UNDERWATER INTRO
   * ============================================================================ */
  for (int c = 0; c < 4; c++) {
    double B = bars(c * 2);
    mel(PD, B, PAD_CH[c], .62f, 0);
    if (c >= 2) mel(CH, B, CHR_CH[c], .52f, 0);
    /* Shimmering underwater waveguide harp arpeggios */
    arp(HP, B, 8.0, HARP_N[c], 0.5, "0 2 3 4 5 4 3 1 0 2 4 5 3' 5 4 2", .68f, 1.0f);
    /* Translucent modal glass chime harmonics answering every 2 bars */
    static const char *GL_INTRO[4] = {"F#5/4 r/2 B5/2", "E5/4 r/2 D6/2", "E5/4 r/2 C6/2", "B5/4 F#6/4"};
    mel(GL, B, GL_INTRO[c], .70f, 0);
  }
  /* Distant whale-like underwater sub swells (written E2 -> plays E1 = 41.2 Hz!) */
  mel(WH, bars(0), "E2/6~ G2/2 | C2/6~ B1/2 | A1/6~ G1/2 | B1/6~ E2/2", .78f, 0);
  /* Delicate rain-like high-frequency granular water droplets */
  mel(DR, bars(0), "C4/32", .82f, 0);

  /* ============================================================================
   * BARS 8-16 (beats 32..64, 11.2-22.3s): HALFTIME OCEAN BUILD
   * ============================================================================ */
  hit(CR, bars(8), 0, .55f);
  /* Lush dark pads & choir carry tension through bar 15.5 (beat 62.0!) */
  mel(PD, bars(8),  PAD_CH[0], .68f, 0);
  mel(PD, bars(10), PAD_CH[1], .72f, 0);
  mel(PD, bars(12), PAD_CH[2], .76f, 0);
  mel(PD, bars(14), "F#3+A3+B3+E4/6", .80f, 0);   /* cuts dead cleanly at beat 62.0! */
  mel(CH, bars(10), CHR_CH[1], .58f, 0);
  mel(CH, bars(12), CHR_CH[2], .62f, 0);
  mel(CH, bars(14), "F#3+B3+E4/6", .66f, 0);

  /* Halftime percussion: bars 8-13 (kick on 1, cavernous reverberant snare on 3) */
  for (int b = 8; b < 14; b++) {
    double B = bars(b);
    drum(K,  B, 1, b % 2 ? "X.....x...x....." : "X...............", 33, .92f);
    drum(SN, B, 1, "........X.......", 0, .95f);
    if (b >= 10) {
      drum(GH, B, 1, "...3.......4..3.", 0, .75f);
      /* Fast shimmering 16th-note breakbeat shaker creeps in from bar 10! */
      drum(SH, B, 1, "4273428342735394", 0, .55f + (b - 10) * .12f);
    }
  }
  /* Deep rolling dark halftime sub-bass & filtered Reese growl (bars 8-13) */
  mel(RE, bars(8),  "E1/7.5~ G1/.5 | C2/6~ B1/2 | A1/6~ G1/2", .85f, 0);
  mel(SB, bars(8),  "E1/7.5~ G1/.5 | C2/6~ B1/2 | A1/6~ G1/2", .88f, 12);
  /* Teaser Neuro FM growl calls in bars 11 and 13 */
  growl_note(GR, bars(11) + 2.0, 1.0, 40, .82f, 1.0f, 0.90f);
  growl_note(GR, bars(11) + 3.0, 0.9, 43, .85f, 1.5f, 1.10f);
  growl_note(GR, bars(13) + 2.0, 0.75, 45, .86f, 1.5f, 1.05f);
  growl_note(GR, bars(13) + 2.75, 1.0, 47, .90f, 2.0f, 1.22f);

  /* Bars 14-15.5 (beats 56..62): Accelerating tight snare roll + sweeping riser + HP sweep 60->450 Hz! */
  mel(RE, bars(14), "B1/5.8", .90f, 0);
  mel(SB, bars(14), "B1/5.8", .84f, 12);
  drum(SH, bars(14), 1, "53845394649575X6", 0, .92f);
  drum(SH, bars(15), 1, "649575X6........", 0, .96f);   /* cuts dead at beat 62.0! */
  drum(K,  bars(14), 1, "X.......X.......", 33, .85f);
  drum(SN, bars(14), 1, "x...x...x.x.x.x.", 0, .62f);
  DSTEP = .125;
  drum(SN, bars(15), 1, "66778899XXXXXXXX................", 0, .92f);   /* 16 thirty-second hits -> beat 62.0, then SILENCE! */
  DSTEP = .25;
  mel(RS, bars(12), "E3/13.9", .92f, 0);               /* beats 48 -> 61.9 */
  mel(SW, bars(14) + 2.0, "E3/3.9", .85f, 0);          /* beats 58 -> 61.9 */

  /* Beats 62.0..64.0: CRISP HALF-BAR SILENCE WITH LONE HAUNTING GLASS CHIME! */
  note(GL, bars(15) + 2.15, 1.6, 83, 1.00f);           /* B5 lone crystal chime */
  note(GL, bars(15) + 2.90, 1.0, 90, 0.72f);           /* soft F#6 harmonic echo */

  /* ============================================================================
   * BARS 16-30 (beats 64..120, 22.3-41.9s): EXPLOSIVE 172 BPM LIQUID-NEURO DnB DROP
   * ============================================================================ */
  hit(IM, bars(16), 28, 1.00f);
  hit(CR, bars(16), 0, 1.00f);
  hit(CR, bars(20), 0, .82f);
  hit(CR, bars(24), 0, .96f);
  hit(CR, bars(28), 0, .80f);

  for (int b = 16; b < 30; b++) {
    double B = bars(b);
    int relb = b - 16;
    int fill = (relb % 4 == 3) || (b == 29);
    int lift = (b >= 22);     /* Ride cymbal + full euphoric liquid chords lift at bar 22! */

    /* RAZOR-SHARP TWO-STEP BREAKBEAT: tight 100 Hz kick, snappy 210 Hz snare, ghost shuffles, sizzling break hats */
    drum(K,  B, 1, fill ? "X.........X..x.." : (relb % 2 == 1 ? "X.........X....." : "X.........X....."), 33, 1.0f);
    drum(SN, B, 1, fill ? "....X.......X.xx" : "....X.......X...", 0, 1.0f);
    drum(GH, B, 1, relb % 2 ? ".4.....5.4..3..5" : ".......5.4.....4", 0, 1.0f);
    drum(HH, B, 1, "x3x2x4x2x3x2x5x3", 0, 1.0f);
    drum(OH, B, 1, relb % 2 ? "..5.......5...4." : "..5.......5.....", 0, lift ? .90f : .76f);
    drum(SH, B, 1, "3647365836474759", 0, lift ? .92f : .80f);
    if (lift) drum(RI, B, 1, "x.x.x.x.x.x.x.x.", 0, .86f);
  }

  /* ---- Drop Harmonic & Liquid Layer (Em9 -> Cmaj9 -> Am9 -> Bsus4/Bm7, 2 bars per chord!) ---- */
  /* Bars 16-23: First 8-bar Drop cycle (Neuro-forward + gleaming liquid Rhodes & glass punctuation) */
  for (int c = 0; c < 4; c++) {
    double B = bars(16 + c * 2);
    mel(PD, B, PAD_CH[c], .68f, 0);
    strum(EP, B, 5.5, RH_CH[c], .74f, 12.f);
    strum(EP, B + 5.5, 2.2, RH_CH[c], .54f, 10.f);
    /* Shimmering liquid glass motif accenting each chord change */
    static const float GL_DROP[4] = {78, 76, 79, 83};  /* F#5, E5, G5, B5 */
    note(GL, B, 2.0, GL_DROP[c], .76f);
    note(GL, B + 3.0, 1.5, GL_DROP[c] + 5, .52f);
  }

  /* Bars 24-29: Second 6-bar Euphoric Liquid-Neuro Climax (full Rhodes + pads + soaring choir + harp arps + glass!) */
  for (int c = 0; c < 3; c++) {
    double B = bars(24 + c * 2);
    mel(PD, B, PAD_CH[c], .82f, 0);
    mel(CH, B, CHR_CH[c], .72f, 0);
    strum(EP, B, 5.5, RH_CH[c], .86f, 12.f);
    strum(EP, B + 3.0, 2.2, RH_CH[c], .64f, 10.f);
    strum(EP, B + 5.5, 2.2, RH_CH[c], .72f, 10.f);
    arp(HP, B, 8.0, HARP_N[c], 0.5, "0 2 3 4 5 4 3 1 0 2 4 5 3' 5 4 2", .78f, 1.0f);
    static const float GL_CLIM[3] = {83, 88, 90};      /* B5, E6, F#6 */
    note(GL, B, 2.0, GL_CLIM[c], .84f);
    note(GL, B + 4.0, 2.0, GL_CLIM[c] - 5, .64f);
  }

  /* ---- Drop Massive 41-65 Hz Sub + Evolving Reese + Talking FM Neuro Growl Call & Response! ---- */
  /* Cycle 1: Bars 16-23 (Em9 -> Cmaj9 -> Am9 -> Bsus4) */
  /* Bars 16-17 (Em9): Reese rolling call + Neuro Growl snap answer */
  mel(RE, bars(16), "E1/1.5 E1/.5 G1/1~ F#1/1 | E1/1.5 B1/.5", .95f, 0);
  growl_note(GR, bars(17) + 2.0, 0.75, 40, .95f, 1.0f, 0.95f);
  growl_note(GR, bars(17) + 2.75, 0.50, 43, .98f, 2.0f, 1.20f);
  growl_note(GR, bars(17) + 3.25, 0.70, 42, .92f, 1.5f, 1.05f);
  mel(SB, bars(16), "E1/1.5 E1/.5 G1/1~ F#1/1 | E1/2 E1/1 G1/.5 F#1/.5", .96f, 12);

  /* Bars 18-19 (Cmaj9): Reese glide + Neuro Growl talking phrase */
  mel(RE, bars(18), "C2/1.5 C2/.5 B1/1~ G1/1 | C2/1.5 D2/.5", .95f, 0);
  growl_note(GR, bars(19) + 2.0, 0.50, 48, .96f, 1.5f, 1.15f);
  growl_note(GR, bars(19) + 2.50, 0.50, 47, .94f, 2.0f, 1.00f);
  growl_note(GR, bars(19) + 3.00, 0.95, 43, .98f, 1.0f, 0.88f);
  mel(SB, bars(18), "C2/1.5 C2/.5 B1/1~ G1/1 | C2/2 B1/1 G1/1", .96f, 12);

  /* Bars 20-21 (Am9): Heavy Neuro Growl leads + Reese responds */
  growl_note(GR, bars(20) + 0.0, 1.45, 45, .98f, 0.75f, 0.92f);
  growl_note(GR, bars(20) + 1.5, 0.50, 48, .94f, 2.0f, 1.25f);
  growl_note(GR, bars(20) + 2.0, 0.95, 47, .96f, 1.5f, 1.08f);
  growl_note(GR, bars(20) + 3.0, 0.95, 45, .95f, 1.0f, 0.95f);
  mel(RE, bars(21), "A1/1.5 G1/.5 E1/1~ G1/1", .95f, 0);
  mel(SB, bars(20), "A1/1.5 A1/.5 C2/1~ B1/1 | A1/1.5 G1/.5 E1/1~ G1/1", .96f, 12);

  /* Bars 22-23 (Bsus4): Rising tension Reese + rapid Neuro chatter into Bar 24 Euphoric Climax! */
  mel(RE, bars(22), "B1/1.5 B1/.5 D2/1~ C2/1 | B1/1.5 A1/.5", .95f, 0);
  growl_note(GR, bars(23) + 2.0, 0.50, 47, .98f, 2.0f, 1.10f);
  growl_note(GR, bars(23) + 2.5, 0.50, 50, .98f, 2.0f, 1.28f);
  growl_note(GR, bars(23) + 3.0, 0.50, 52, 1.00f, 3.0f, 1.38f);
  growl_note(GR, bars(23) + 3.5, 0.45, 47, .96f, 2.0f, 1.05f);
  mel(SB, bars(22), "B1/1.5 B1/.5 D2/1~ C2/1 | B1/2 A1/1 F#1/1", .96f, 12);

  /* Cycle 2: Bars 24-29 (Euphoric Liquid-Neuro Climax: Em9 -> Cmaj9 -> Am9->B1 turn!) */
  mel(RE, bars(24), "E1/1.5 E1/.5 G1/1~ F#1/1 | E1/1.5 B1/.5", .96f, 0);
  growl_note(GR, bars(25) + 2.0, 0.75, 40, .98f, 1.5f, 1.02f);
  growl_note(GR, bars(25) + 2.75, 0.50, 47, .98f, 2.5f, 1.30f);
  growl_note(GR, bars(25) + 3.25, 0.70, 43, .95f, 1.5f, 1.05f);
  mel(SB, bars(24), "E1/1.5 E1/.5 G1/1~ F#1/1 | E1/2 G1/1 F#1/1", .98f, 12);

  mel(RE, bars(26), "C2/1.5 C2/.5 B1/1~ G1/1 | C2/1.5 D2/.5", .96f, 0);
  growl_note(GR, bars(27) + 2.0, 0.50, 48, .98f, 2.0f, 1.18f);
  growl_note(GR, bars(27) + 2.5, 0.50, 50, .98f, 2.5f, 1.32f);
  growl_note(GR, bars(27) + 3.0, 0.95, 47, .98f, 1.0f, 0.96f);
  mel(SB, bars(26), "C2/1.5 C2/.5 B1/1~ G1/1 | C2/2 D2/1 B1/1", .98f, 12);

  /* Bars 28-29: Final triumphant Am9 -> B1 drive into the Impact Tail! */
  mel(RE, bars(28), "A1/1.5 A1/.5 C2/1~ B1/1 | B1/1.5 D2/.5", .96f, 0);
  growl_note(GR, bars(29) + 2.0, 0.50, 47, .98f, 2.0f, 1.15f);
  growl_note(GR, bars(29) + 2.5, 0.50, 45, .98f, 2.0f, 1.02f);
  growl_note(GR, bars(29) + 3.0, 0.95, 42, .98f, 1.5f, 0.90f);
  mel(SB, bars(28), "A1/1.5 A1/.5 C2/1~ B1/1 | B1/2 A1/1 F#1/1", .98f, 12);

  /* Subtle atmospheric granular rain mist weaving high over the euphoric drop */
  mel(DR, bars(24), "C4/24", .48f, 0);

  /* ============================================================================
   * BARS 30-32 (beats 120..128, 41.9-44.7s): ATMOSPHERIC IMPACT TAIL
   * ============================================================================ */
  hit(IM, bars(30), 28, 1.00f);
  hit(K,  bars(30), 33, .95f);
  hit(CR, bars(30), 0, .92f);
  mel(SB, bars(30), "E1/4.5", .92f, 12);
  mel(PD, bars(30), "E3+G3+B3+D4+F#4/6.5", .78f, 0);
  mel(CH, bars(30), "G3+B3+F#4/6", .65f, 0);
  strum(EP, bars(30), 6.0, "E3+G3+B3+D4+F#4", .80f, 20.f);
  note(GL, bars(30) + 0.5, 4.0, 83, .85f);
  note(GL, bars(30) + 1.5, 3.5, 90, .65f);
  note(HP, bars(30) + 0.25, 3.0, 64, .65f);
  note(HP, bars(30) + 1.00, 3.0, 71, .60f);
  note(HP, bars(30) + 1.75, 3.0, 78, .55f);

  /* ============================================================================
   * CONTINUOUS EXPRESSIVE AUTOMATION
   * ============================================================================ */
  /* Halftime build dynamics: keep intro ethereal & halftime build slightly held back so Drop explodes! */
  curve(K,  VOL, "0:-4.0 32:-3.5 55:-3.0 62:-4.0 63.9:-4.0 64:0.0");
  curve(SN, VOL, "0:-3.5 32:-2.5 55:-2.5 62:-1.5 63.9:-1.5 64:0.0");
  /* Cavernous halftime snare reverb throws in bars 8-13, razor-tight snap in DnB drop! */
  curve(SN, FXS, "32:2.6 55.5:2.6 56:0.9 64:0.65 120:2.2");

  /* Reese & Neuro Growl live movement */
  curve(RE, CUT, "32:-0.85 44:0.15 56:0.40 61.8:1.35 64:0.45 76:0.95 88:0.55 100:1.15 112:1.30 120:0.20");
  curve(RE, MOD, "32:0.00 56:0.18 61.5:0.32 64:0.10 80:0.22 96:0.15 110:0.26 120:0.05");
  curve(RE, VOL, "32:-4.5 55:-3.5 61.8:-1.5 64:0.0");
  curve(SB, VOL, "32:-3.0 55:-2.5 61.8:-1.5 64:0.0");
  curve(GR, MOD, "44:0.0 64:0.3 80:0.8 96:1.1 116:1.5");
  curve(GR, CUT, "44:-0.3 64:0.1 84:0.45 104:0.65 118:0.85");

  /* Pad & Rhodes breathing arc */
  curve(PD, CUT, "0:-0.5 16:0.1 32:-0.3 56:0.4 61.8:0.7 64:0.25 96:0.65 120:0.1");
  curve(EP, FXS, "64:1.0 119:1.0 120:2.2 128:2.2");

  /* Classic Build High-Pass Sweep on music bus (60 -> 450 Hz) dropping cleanly to 10 Hz at beat 64! */
  curve(MHP, 0, "0:10 46:10 52:60 58:240 61.8:450 63.9:450 64.0:10");

  /* ---- Master & Spatial Chain ---- */
  length_beats(bars(32));
  M.rt = 3.6f; M.size = 1.20f; M.damp = 5200; M.pre = 0.026f; M.rhp = 220; M.rlp = 10500; M.rduck = 0.45f; M.er = 0.30f;
  M.rt2 = 0.65f; M.size2 = 0.36f; M.damp2 = 7200; M.pre2 = 0.004f;
  M.dtime = 0.75f; M.dfb = 0.40f; M.dlp = 3800; M.dhp = 350; M.ddrive = 1.20f; M.dwid = 0.95f; M.dduck = 0.45f;
  M.drel = 0.28f; M.dshape = 1.8f;      /* Ultra-tight DnB sidechain for maximum punch & sub weight */
  M.dbus_drive = 1.48f;                  /* Punchy drum-bus glue saturation */
  M.side_hp = 145; M.hp = 28;
  M.ls_f = 75; M.ls_db = 0.0f;
  M.pk_f = 320; M.pk_db = -1.2f; M.pk_q = 0.85f;
  M.pk2_f = 2800; M.pk2_db = 1.2f; M.pk2_q = 0.7f;
  M.hs_f = 9500; M.hs_db = -0.8f;
  M.cthr = -13.0f; M.cratio = 2.2f; M.catt = 0.020f; M.crel = 0.18f;
  M.clip = 0.60f; M.ceil = -1.25f;
  M.t0 = (float)(bars(16) * SPB);
  M.t1 = (float)(bars(30) * SPB);
  M.lufs = -9.15f;
  M.fade = 2.6f;
}

#include "render.h"
