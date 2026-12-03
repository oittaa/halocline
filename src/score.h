/* score.h - "HALOCLINE: SHPONGLE REEF" — Full 96-Bar (180.0 s @ 128 BPM) 7-Act Psychill / Psy-Dub / Rolling Psy-Groove Epic.
 *
 * Key Center: D Phrygian Dominant (D Hijaz: D Eb F# G A Bb C) with D Dorian twilight shadows
 *             & luminous D Major-9th / Lydian sunrise resolution in Act VII.
 *
 * Exact 7-Act Visual Sync Alignment (1 bar = 1.875 s @ 128 BPM):
 *   Act I   PHOTIC     (Bars  0-16,   0.00- 30.00 s): Underwater Temple Psychill Awakening (Bansuri, Sitar, Didg, Bowls, Tabla)
 *   Act II  PELAGIA    (Bars 16-32,  30.00- 60.00 s): Kelp Cathedral Psy-Dub -> First Rolling Psy-Groove (Baitball & Mantas)
 *   Act III TWILIGHT   (Bars 32-48,  60.00- 90.00 s): Bioluminescent Abyssal Breakdown -> Volcanic Build + 2-Beat Vacuum Drop-Out
 *   Act IV  MAGMA      (Bars 48-64,  90.00-120.00 s): FULL-ON SHPONGLE ROLLING PSY-GROOVE CLIMAX (16th Psy-Bass, 303 Acid, FM Zaps, Bansuri+Sitar)
 *   Act V   HALOCLINE  (Bars 64-76, 120.00-142.50 s): Liquid Mirror Psy-Dub Interlude (Flute/Sitar Mirror Canon) -> Harmonic Pivot Lift
 *   Act VI  CRYOSPHERE (Bars 76-90, 142.50-168.75 s): Euphoric Crystalline Arctic Shpongle Ascent -> Grand Cathedral Summit
 *   Act VII EMERGENCE  (Bars 90-96, 168.75-180.00 s): Golden-Hour Arctic Fjord Dadd9 Resolution -> Bansuri Dub Farewell to Silence
 */
#ifndef HALOCLINE_SCORE_H
#define HALOCLINE_SCORE_H

#include "synth.h"

/* ================================================================
 * 1. SIGNATURE SHPONGLE REEF PATCH PALETTE
 * ================================================================ */
static const HlBowedP hl_cbass_p = {
  .voices = 6, .size = 2, .det = 16, .spread = 0.45f, .bright = 760, .rosin = 0.080f,
  .vib = 0.06f, .drift = 0.055f, .a = 1.4f, .r = 1.3f, .glide = 0.30f, .sub = 0.24f
};
static const HlBowedP hl_cello_p = {
  .voices = 6, .size = 1, .det = 14, .spread = 0.72f, .bright = 1850, .rosin = 0.068f,
  .vib = 0.12f, .drift = 0.040f, .a = 0.42f, .r = 0.90f, .glide = 0.16f, .sub = 0.12f
};
static const HlDidgP hl_didg_p = {
  .buzz = 2.85f, .f1a = 270, .f1b = 760, .f2a = 840, .f2b = 2250, .f3 = 2680,
  .q = 5.8f, .lfor = 0.75f, .lfo2r = 0.3333f, .sub = 0.25f,
  .a = 0.32f, .r = 0.35f, .glide = 0.07f, .wid = 0.74f, .sat = 1.40f
};
static const HlFluteP hl_flute_p = {
  .breath = 0.24f, .chiff = 0.62f, .overblow = 0.56f,
  .vib = 0.22f, .vibr = 5.2f, .vibd = 0.17f, .glide = 0.068f,
  .a = 0.055f, .r = 0.26f, .warm = 3600, .wid = 0.36f
};
static const HlStrP hl_sitar_p = {
  .t60 = 2.8f, .bright = 0.72f, .pick = 0.15f, .disp = 0.18f,
  .body = 4, .bodyg = 0.68f, .buzz = 0.68f, .det = 6.5f, .damp = 0.55f, .exc = 5600
};
static const HlStrP hl_oud_p = {
  .t60 = 2.2f, .bright = 0.54f, .pick = 0.22f, .disp = 0.10f,
  .body = 2, .bodyg = 0.62f, .buzz = 0.0f, .det = 4.2f, .damp = 0.45f, .exc = 3600
};
static const HlModalP hl_bowl_p = {
  .set = 6, .dec = 4.5f, .slope = 0.46f, .bright = 0.48f, .hard = 0.0032f,
  .beat = 2.3f, .wid = 0.60f, .bow = 0.85f, .bowa = 1.8f, .jit = 0.005f
};
static const HlModalP hl_glass_p = {
  .set = 2, .dec = 2.4f, .slope = 0.55f, .bright = 0.42f, .hard = 0.0007f,
  .beat = 1.5f, .wid = 0.52f
};
static const HlGrainP hl_bub_p = {
  .d0 = 4.5f, .d1 = 12.0f, .dcurve = 1.1f, .f0 = 420, .f1 = 2700,
  .dec0 = 0.014f, .dec1 = 0.062f, .rumble = 0.0f, .wid = 0.86f,
  .fall = -0.35f, .noisy = 0.0f, .spread = 11.0f
};
static const HlChoirP hl_choir_p = {
  .voices = 10, .v0 = 0.0f, .v1 = 4.0f, .vt = 3.2f, .breath = 0.12f, .vib = 0.22f,
  .a = 0.85f, .r = 1.10f, .low = 0, .spread = 0.88f, .bright = 2450, .det = 14
};
static const HlVaP hl_dsub_p = {
  .uni = 1, .sub = 0.95f, .tri = 0.24f, .saw = 0.14f, .phase_lock = 1,
  .ft = 0, .cut = 135, .res = 0.10f, .drive = 1.35f,
  .a = 0.018f, .d = 0.22f, .s = 0.82f, .r = 0.32f, .glide = 0.045f, .sat = 1.35f
};
static const HlVaP hl_pbass_p = {
  .uni = 1, .saw = 1.0f, .phase_lock = 1,
  .ft = 0, .cut = 124, .res = 0.22f, .kt = 0.25f, .drive = 1.95f,
  .fenv = 3.45f, .fa = 0.0012f, .fd = 0.056f, .fs = 0.0f, .fr = 0.045f,
  .a = 0.0018f, .d = 0.074f, .s = 0.64f, .r = 0.042f, .sat = 1.45f
};
static const HlVaP hl_acid_p = {
  .uni = 1, .saw = 0.85f, .sq = 0.30f, .pw = 0.42f, .phase_lock = 1,
  .ft = 0, .cut = 320, .res = 0.68f, .kt = 0.35f, .drive = 2.35f,
  .fenv = 3.1f, .fa = 0.002f, .fd = 0.11f, .fs = 0.08f, .fr = 0.075f,
  .acc = 1.45f, .glide = 0.048f,
  .a = 0.002f, .d = 0.14f, .s = 0.48f, .r = 0.072f, .sat = 1.75f, .asym = 0.28f
};
static const HlFmP hl_sq1_p = {
  .ratio = 2.0f, .idx = 2.6f, .idec = 0.16f, .isus = 0.35f, .fb = 0.32f,
  .r2 = 3.5f, .i2 = 1.1f, .i2dec = 0.09f,
  .lfoi = 2.8f, .lfor = 1.5f, .fold = 1.85f, .foldl = 1.4f,
  .f1a = 340, .f1b = 1150, .f2a = 950, .f2b = 2900, .fq = 5.5f, .fmix = 0.82f,
  .cut = 1600, .res = 0.42f, .drive = 1.5f, .lfoc = 1.35f,
  .a = 0.014f, .d = 0.22f, .s = 0.55f, .r = 0.22f, .det = 9.0f, .glide = 0.065f, .sat = 1.4f
};
static const HlFmP hl_sq2_p = {
  .ratio = 3.0f, .idx = 3.4f, .idec = 0.075f, .isus = 0.15f, .fb = 0.25f,
  .lfoi = 3.2f, .lfor = 3.0f, .fold = 2.2f, .foldl = 1.6f,
  .f1a = 620, .f1b = 2200, .f2a = 1800, .f2b = 4600, .fq = 6.2f, .fmix = 0.78f,
  .cut = 2800, .res = 0.48f, .drive = 1.4f, .lfoc = 1.5f,
  .a = 0.004f, .d = 0.11f, .s = 0.20f, .r = 0.14f, .det = 14.0f, .glide = 0.035f, .sat = 1.3f
};
static const HlKickP hl_kdub_p = {
  .f1 = 36.71f, .a1 = 128, .t1 = 0.036f, .a2 = 420, .t2 = 0.0032f,
  .hold = 0.022f, .dec = 0.19f, .drive = 1.85f, .click = 0.22f,
  .tone = 3800, .sub = 0.34f, .sdec = 0.30f
};
static const HlKickP hl_kpsy_p = {
  .f1 = 36.71f, .a1 = 175, .t1 = 0.022f, .a2 = 780, .t2 = 0.0026f,
  .hold = 0.012f, .dec = 0.088f, .drive = 1.75f, .click = 0.34f,
  .tone = 6200, .sub = 0.0f, .sdec = 0.0f
};
static const HlModalP hl_baya_p = {
  .set = 8, .dec = 0.42f, .slope = 0.65f, .bright = 0.62f, .hard = 0.0020f,
  .wid = 0.26f, .jit = 0.004f, .pdrop = 3.5f, .ptime = 0.045f
};
static const HlModalP hl_daya_p = {
  .set = 8, .dec = 0.22f, .slope = 0.78f, .bright = 0.32f, .hard = 0.0007f,
  .wid = 0.30f, .jit = 0.005f, .pdrop = 0.55f, .ptime = 0.012f
};
static const HlSnareP hl_rim_p = {
  .f0 = 390, .bend = 0.35f, .bdec = 0.042f, .body = 0.78f,
  .ndec = 0.115f, .noise = 0.75f, .nbp = 2800, .nq = 1.25f,
  .nhp = 5600, .sizz = 0.42f, .sdec = 0.085f,
  .drive = 1.65f, .tone = 12000, .wid = 0.42f
};
static const HlHatP hl_shk_p = {
  .base = 580, .dec = 0.036f, .bp = 6200, .q = 1.25f, .hp = 3600,
  .noise = 0.92f, .metal = 0.24f, .att = 0.0045f, .wid = 0.52f
};
static const HlHatP hl_ohat_p = {
  .base = 460, .dec = 0.080f, .bp = 8200, .q = 1.35f, .hp = 5200,
  .noise = 0.58f, .metal = 0.85f, .att = 0.0012f, .wid = 0.46f
};
static const HlFxP hl_ris_p = {
  .type = 0, .f0 = 200, .f1 = 7600, .q = 3.2f, .curve = 2.3f, .tone = 0.26f, .wid = 0.76f
};
static const HlFxP hl_swl_p = {
  .type = 3, .f0 = 280, .f1 = 9800, .q = 2.4f, .curve = 1.9f, .wid = 0.70f
};
static const HlFxP hl_imp_p = {
  .type = 2, .f0 = 36.7f, .f1 = 4800, .tone = 0.95f, .dec = 1.8f, .wid = 0.56f
};

/* ================================================================
 * 2. GROOVE & TRIBAL PATTERN HELPERS
 * ================================================================ */
static void hl_psy_bass_bar(int tr, double B, float r0, float r1, float r2, float r3, float vel, int pop_end) {
  float roots[4] = {r0, r1, r2, r3};
  for (int bt = 0; bt < 4; bt++) {
    double t0 = B + bt; float p = roots[bt];
    hl_note(tr, t0 + 0.25, 0.22, p, vel * 0.84f);
    hl_note(tr, t0 + 0.50, 0.22, p, vel * 0.98f);
    float p3 = (bt == 3 && pop_end) ? p + 12.f : p;
    hl_note(tr, t0 + 0.75, 0.22, p3, vel * (pop_end && bt == 3 ? 0.96f : 0.91f));
  }
}

static void hl_tabla_bar(int baya, int daya, double B, int style, float vel) {
  if (style == 0) {
    hl_hit(baya, B + 0.00, 38, vel * 0.85f);
    hl_hit(baya, B + 1.50, 43, vel * 0.62f);
    hl_hit(baya, B + 2.75, 38, vel * 0.72f);
    hl_hit(daya, B + 0.50, 62, vel * 0.68f);
    hl_hit(daya, B + 1.00, 69, vel * 0.78f);
    hl_hit(daya, B + 2.00, 62, vel * 0.72f);
    hl_hit(daya, B + 2.50, 66, vel * 0.62f);
    hl_hit(daya, B + 3.25, 69, vel * 0.75f);
    hl_hit(daya, B + 3.75, 62, vel * 0.58f);
  } else if (style == 1) {
    hl_hit(baya, B + 0.00, 38, vel * 0.94f);
    hl_hit(baya, B + 0.75, 43, vel * 0.64f);
    hl_hit(baya, B + 1.75, 38, vel * 0.84f);
    hl_hit(baya, B + 2.50, 45, vel * 0.72f);
    hl_hit(baya, B + 3.50, 38, vel * 0.82f);
    hl_hit(daya, B + 0.25, 62, vel * 0.66f);
    hl_hit(daya, B + 0.50, 69, vel * 0.82f);
    hl_hit(daya, B + 1.25, 66, vel * 0.74f);
    hl_hit(daya, B + 1.50, 62, vel * 0.68f);
    hl_hit(daya, B + 2.00, 69, vel * 0.88f);
    hl_hit(daya, B + 2.75, 67, vel * 0.72f);
    hl_hit(daya, B + 3.00, 62, vel * 0.82f);
    hl_hit(daya, B + 3.25, 66, vel * 0.65f);
    hl_hit(daya, B + 3.75, 69, vel * 0.78f);
  } else {
    hl_hit(baya, B + 0.25, 38, vel * 0.82f);
    hl_hit(baya, B + 0.75, 43, vel * 0.76f);
    hl_hit(baya, B + 1.50, 38, vel * 0.88f);
    hl_hit(baya, B + 2.25, 45, vel * 0.74f);
    hl_hit(baya, B + 2.75, 43, vel * 0.84f);
    hl_hit(baya, B + 3.50, 38, vel * 0.92f);
    hl_hit(daya, B + 0.25, 69, vel * 0.74f);
    hl_hit(daya, B + 0.50, 62, vel * 0.86f);
    hl_hit(daya, B + 0.75, 66, vel * 0.68f);
    hl_hit(daya, B + 1.25, 69, vel * 0.88f);
    hl_hit(daya, B + 1.75, 62, vel * 0.74f);
    hl_hit(daya, B + 2.25, 67, vel * 0.80f);
    hl_hit(daya, B + 2.50, 62, vel * 0.84f);
    hl_hit(daya, B + 3.00, 69, vel * 0.90f);
    hl_hit(daya, B + 3.25, 66, vel * 0.72f);
    hl_hit(daya, B + 3.75, 62, vel * 0.86f);
  }
}

static void hl_oud_hijaz_bar(int tr, double B, int c, float vel, int drive_mode) {
  if (!drive_mode) {
    if (c == 0) hl_mel(tr, B, "r/.5 D3+F#3+A3/.75 r/.75 D3+A3/.5 F#3/.5 D3+F#3+A3/1.0", vel, 0);
    if (c == 1) hl_mel(tr, B, "r/.5 Eb3+G3+Bb3/.75 r/.75 Eb3+Bb3/.5 G3/.5 Eb3+G3+Bb3/1.0", vel, 0);
    if (c == 2) hl_mel(tr, B, "r/.5 G3+Bb3+D4/.75 r/.75 G3+D4/.5 F#3/.5 Eb3+G3+Bb3/1.0", vel, 0);
    if (c == 3) hl_mel(tr, B, "r/.5 Eb3+G3+Bb3/.75 r/.75 D3+F#3+A3/.75 A3/.75", vel, 0);
  } else {
    if (c == 0) hl_mel(tr, B, "D3+F#3+A3/.75 r/.25 D3+A3/.5 F#3/.5 D3+F#3+A3/.75 r/.25 A3/.5 F#3/.5", vel, 0);
    if (c == 1) hl_mel(tr, B, "Eb3+G3+Bb3/.75 r/.25 Eb3+Bb3/.5 G3/.5 Eb3+G3+Bb3/.75 r/.25 Bb3/.5 G3/.5", vel, 0);
    if (c == 2) hl_mel(tr, B, "G3+Bb3+D4/.75 r/.25 G3+D4/.5 Bb3/.5 F#3+A3+D4/.75 r/.25 Eb3+G3+Bb3/1.0", vel, 0);
    if (c == 3) hl_mel(tr, B, "D3+F#3+A3/.75 r/.25 A3/.5 F#3/.5 Eb3+G3+Bb3/.75 r/.25 D3+F#3+A3/1.0", vel, 0);
  }
}

static void hl_acid_hijaz_bar(int tr, double B, int c, float vel) {
  if (c == 0) hl_mel(tr, B, "D3/.25 D3/.25 F#3>/.25~ A3/.25 D4/.25 r/.25 A3/.25 F#3/.25 Eb3>/.25~ D3/.25 D3/.25 C4/.25 Bb3>/.25~ A3/.25 F#3/.25 Eb3/.25", vel, 0);
  if (c == 1) hl_mel(tr, B, "Eb3/.25 Eb3/.25 G3>/.25~ Bb3/.25 D4/.25 r/.25 Bb3/.25 G3/.25 F#3>/.25~ Eb3/.25 G3/.25 Bb3/.25 A3>/.25~ G3/.25 F#3/.25 Eb3/.25", vel, 0);
  if (c == 2) hl_mel(tr, B, "G3/.25 G3/.25 Bb3>/.25~ D4/.25 G4/.25 r/.25 F#4/.25 D4/.25 Eb4>/.25~ D4/.25 Bb3/.25 A3/.25 G3>/.25~ F#3/.25 Eb3/.25 D3/.25", vel, 0);
  if (c == 3) hl_mel(tr, B, "D3/.25 F#3/.25 A3>/.25~ D4/.25 Eb4/.25~ D4/.25 C4/.25 Bb3/.25 A3>/.25 G3/.25 F#3/.25 Eb3/.25 D3>/.25 F#3/.25 A3/.25 C4/.25", vel, 0);
}

/* ================================================================
 * 3. FULL 96-BAR (180.0 s @ 128 BPM) 7-ACT SCORE
 * ================================================================ */
static void halocline_score(void) {
  /* ---- 25 Balanced Studio Tracks (mapped to GPU visual sync channels 0..7) ---- */
  int CB   = HL_TRACK(.fn = hl_i_bowed,  .p = &hl_cbass_p, .name = "contrabass", .sch = 3, .tail = 10.5f, .gain = -5.5f,  .rev = 0.24f, .cv = 0.44f, .hp = 32,  .width = 0.48f, .gatel = 1.0f, .duck = 0.35f);
  int CEL  = HL_TRACK(.fn = hl_i_bowed,  .p = &hl_cello_p, .name = "cello",      .sch = 6, .tail = 8.0f,  .gain = -0.8f,  .rev = 0.28f, .cv = 0.42f, .hp = 115, .width = 0.78f, .gatel = 0.98f,.duck = 0.32f);
  int DID  = HL_TRACK(.fn = hl_i_didg,   .p = &hl_didg_p,  .name = "didgeridoo", .sch = 3, .tail = 3.6f,  .gain = +8.2f,  .rev2 = 0.18f,.cv = 0.24f, .hp = 46,  .lp = 4200, .gatel = 0.98f, .duck = 0.50f);

  int BWL  = HL_TRACK(.fn = hl_i_modal,  .p = &hl_bowl_p,  .name = "sing_bowl",  .sch = 7, .tail = 28.0f, .gain = -3.0f,  .cv = 0.64f,  .hp = 110, .gatel = 1.0f, .duck = 0.28f);
  int GLS  = HL_TRACK(.fn = hl_i_modal,  .p = &hl_glass_p, .name = "aqua_glass", .sch = 7, .tail = 15.5f, .gain = +1.0f,  .cv = 0.56f,  .dly = 0.48f, .hp = 480, .pan = 0.24f, .hum = 5.0f);
  int BUB  = HL_TRACK(.fn = hl_i_grain,  .p = &hl_bub_p,   .name = "bubbles",    .sch = 7, .tail = 1.4f,  .gain = +2.0f,  .cv = 0.48f,  .dly = 0.44f, .hp = 320, .gatel = 1.0f);

  int FLU  = HL_TRACK(.fn = hl_i_flute,  .p = &hl_flute_p, .name = "bansuri",    .sch = 5, .tail = 2.8f,  .gain = -8.4f,  .rev = 0.22f, .cv = 0.48f, .dly = 0.68f, .hp = 240, .pan = 0.08f, .hum = 4.5f, .duck = 0.16f);
  int SIT  = HL_TRACK(.fn = hl_i_string, .p = &hl_sitar_p, .name = "sitar",      .sch = 4, .tail = 4.5f,  .gain = +4.8f,  .rev = 0.20f, .cv = 0.38f, .dly = 0.50f, .hp = 210, .pan = -0.34f,.hum = 4.5f, .duck = 0.20f);
  int OUD  = HL_TRACK(.fn = hl_i_string, .p = &hl_oud_p,   .name = "oud",        .sch = 4, .tail = 3.8f,  .gain = +2.2f,  .rev2 = 0.20f,.cv = 0.32f, .dly = 0.42f, .hp = 155, .pan = 0.34f, .hum = 4.5f, .duck = 0.22f);
  int CHO  = HL_TRACK(.fn = hl_i_choir,  .p = &hl_choir_p, .name = "choir_myst", .sch = 6, .tail = 9.5f,  .gain = -12.6f, .rev = 0.30f, .cv = 0.56f, .hp = 220, .gatel = 1.0f, .duck = 0.44f);

  int DSUB = HL_TRACK(.fn = hl_i_va,     .p = &hl_dsub_p,  .name = "dub_sub",    .sch = 3, .mono = 1, .tail = 3.0f,  .gain = -4.0f,  .hp = 28, .lp = 175, .gatel = 0.94f, .duck = 0.50f);
  int PBAS = HL_TRACK(.fn = hl_i_va,     .p = &hl_pbass_p, .name = "psy_bass",   .sch = 3, .mono = 1, .tail = 0.7f,  .gain = -1.0f,  .hp = 28, .lp = 2600,.gatel = 0.90f, .duck = 0.30f);
  int ACID = HL_TRACK(.fn = hl_i_va,     .p = &hl_acid_p,  .name = "acid_303",   .sch = 4, .tail = 1.0f,  .gain = -4.0f,  .cv = 0.26f,  .dly = 0.48f, .hp = 185, .lp = 6600, .apan = 0.54f, .aprate = 6.0f, .duck = 0.26f);

  int SQ1  = HL_TRACK(.fn = hl_i_fm,     .p = &hl_sq1_p,   .name = "fm_squelch", .sch = 4, .tail = 2.4f,  .gain = +1.4f,  .cv = 0.32f,  .dly = 0.58f, .hp = 260, .lp = 7200, .apan = 0.78f, .aprate = 3.0f, .duck = 0.24f);
  int SQ2  = HL_TRACK(.fn = hl_i_fm,     .p = &hl_sq2_p,   .name = "fm_zap",     .sch = 4, .tail = 1.6f,  .gain = +3.2f,  .cv = 0.28f,  .dly = 0.56f, .hp = 480, .lp = 8200, .apan = 0.82f, .aprate = 1.5f, .duck = 0.20f);

  int KDUB = HL_TRACK(.fn = hl_i_kick,   .p = &hl_kdub_p,  .name = "dub_kick",   .sch = 0, .bus = 1, .sc = 1, .tail = 2.8f, .gain = -2.8f, .rev2 = 0.08f, .cv = 0.06f);
  int KPSY = HL_TRACK(.fn = hl_i_kick,   .p = &hl_kpsy_p,  .name = "psy_kick",   .sch = 0, .bus = 1, .sc = 1, .tail = 1.2f, .gain = -1.8f, .rev2 = 0.05f);
  int BAYA = HL_TRACK(.fn = hl_i_modal,  .p = &hl_baya_p,  .name = "tabla_baya", .sch = 1, .bus = 1, .tail = 3.2f, .gain = +3.3f, .rev2 = 0.26f, .cv = 0.18f, .hp = 55,  .pan = -0.26f, .hum = 4.5f, .duck = 0.14f);
  int DAYA = HL_TRACK(.fn = hl_i_modal,  .p = &hl_daya_p,  .name = "tabla_daya", .sch = 1, .bus = 1, .tail = 2.0f, .gain = +3.0f, .rev2 = 0.28f, .dly = 0.28f, .cv = 0.18f, .hp = 220, .pan = 0.28f, .hum = 4.0f);
  int RIM  = HL_TRACK(.fn = hl_i_snare,  .p = &hl_rim_p,   .name = "dub_rim",    .sch = 1, .bus = 1, .tail = 1.4f, .gain = -1.2f, .rev2 = 0.30f, .dly = 0.58f, .cv = 0.26f, .pan = -0.14f, .hum = 3.0f);
  int SHK  = HL_TRACK(.fn = hl_i_hat,    .p = &hl_shk_p,   .name = "shaker",     .sch = 2, .bus = 1, .tail = 0.45f,.gain = -6.2f, .rev2 = 0.14f, .dly = 0.16f, .pan = 0.36f, .swing = 0.10f, .hum = 3.5f);
  int OHAT = HL_TRACK(.fn = hl_i_hat,    .p = &hl_ohat_p,  .name = "psy_hat",    .sch = 2, .bus = 1, .tail = 0.85f,.gain = -4.4f, .rev2 = 0.16f, .dly = 0.16f, .pan = -0.32f,.hum = 2.5f);

  int RIS  = HL_TRACK(.fn = hl_i_fx,     .p = &hl_ris_p,   .name = "riser",      .sch = -1, .tail = 1.0f,  .gain = -4.5f,  .cv = 0.38f, .dly = 0.28f, .gatel = 1.0f);
  int SWL  = HL_TRACK(.fn = hl_i_fx,     .p = &hl_swl_p,   .name = "rev_swell",  .sch = -1, .tail = 0.6f,  .gain = -8.2f,  .cv = 0.30f, .gatel = 1.0f);
  int IMP  = HL_TRACK(.fn = hl_i_fx,     .p = &hl_imp_p,   .name = "dub_impact", .sch = -1, .tail = 12.5f, .gain = -4.8f,  .cv = 0.44f, .dly = 0.28f);

  /* ================================================================
   * GLOBAL AUTOMATION ARCS ACROSS ALL 96 BARS (384 BEATS)
   * ================================================================ */
  hl_curve(CB,  HL_VOL, "0:-4.5 12:0.0 56:0.0 64:-16.0 68:-28.0 127:-28.0 128:-1.5 156:0.0 189:0.0 190.1:-32.0 255:-28.0 256:-1.5 288:-3.0 304:-28.0 359:-28.0 360:-1.0 378:-3.0");
  hl_curve(CB,  HL_CUT, "0:-0.75 16:0.0 48:0.25 128:-0.35 160:0.1 188:0.35 256:-0.3 360:0.1");
  hl_curve(CEL, HL_VOL, "32:-3.0 48:0.0 64:-2.0 96:-1.5 126:-2.0 128:-0.5 160:0.5 189.9:0.5 190.15:-32.0 224:0.5 255:0.0 256:-1.0 288:0.5 303:-2.0 336:1.0 360:-1.0");
  hl_curve(DID, HL_VOL, "8:-20.0 20:-2.5 48:0.0 64:0.6 96:-4.5 126:-24.0 160:-16.0 172:0.8 189.9:1.6 190.15:-32.0 192:-5.5 224:-4.2 255.6:-32.0 288:-14.0 300:0.5 303.2:-32.0 304:-5.5 336:-4.5 359.5:-32.0");
  hl_curve(DID, HL_MOD, "8:-0.4 32:0.2 64:0.45 96:0.6 160:-0.2 188:0.95 192:0.5 240:0.85 288:0.1 303:0.85 336:0.75");
  hl_curve(FLU, HL_VOL, "8:-2.0 32:-1.0 64:0.0 96:1.0 128:-1.5 160:-0.5 190.2:1.4 192:1.2 224:2.0 256:-1.0 288:0.2 304:1.4 336:2.2 360:-1.0");
  hl_curve(CHO, HL_MOD, "72:0.0 88:-1.6 112:-2.8 128:-0.4 156:-2.4 189.9:-3.5 192:-0.6 224:-2.4 252:-3.5 288:-1.2 303:-3.2 304:-0.4 336:-2.6 360:-1.2");
  hl_curve(CHO, HL_VOL, "72:-4.5 96:-1.0 124:-2.0 128:-3.0 160:0.2 189.9:1.2 190.15:-32.0 192:-1.5 224:0.8 255.8:-18.0 288:-2.5 303.0:0.5 303.2:-32.0 304:-1.2 336:1.2 360:-2.5");
  hl_curve(PBAS,HL_CUT, "96:-1.05 104:-0.35 120:0.05 126:-0.8 192:-0.55 196:0.05 216:0.28 224:0.42 252:0.48 304:-0.30 312:0.18 336:0.44 358:0.50");
  hl_curve(PBAS,HL_VOL, "96:-3.0 100:-0.8 124:-1.5 192:-1.8 195:0.0 255.8:0.0 304:-1.5 307:0.0 359.8:0.0");
  hl_curve(ACID,HL_CUT, "104:-1.1 124:-0.3 176:-0.9 189.9:0.9 196:-0.4 216:0.35 224:0.75 248:1.38 255.5:-0.5 288:-0.9 302.8:0.75 308:0.0 336:0.95 356:1.42");
  hl_curve(BUB, HL_MOD, "0:0.45 20:0.95 56:1.10 64:0.55 128:1.05 160:0.70 190.1:0.10 192:0.72 256:1.15 288:0.75 304:0.80 360:1.05 376:0.35");
  hl_curve(RIM, HL_FXS, "64:0.35 70.2:1.30 71.0:0.35 86.2:1.35 87.0:0.35 126.2:1.45 127.0:0.35 "
                        "192:0.45 222.5:1.35 224:0.45 254.5:1.45 256:0.45 266.2:1.35 267.0:0.45 "
                        "282.2:1.40 283.0:0.45 304:0.45 334.5:1.35 336:0.45 358.5:1.45 360:0.45");

  /* ================================================================
   * ACT I: I PHOTIC (Bars 0-16, 0.00-30.00 s) — UNDERWATER TEMPLE PSYCHILL
   * ================================================================ */
  hl_mel(CB, hl_bars(0), "D1+A1/16 | D1+A1/16 | D1+A1/16 | Eb1+Bb1/8 D1+A1/8", 0.84f, 0);
  hl_mel(BWL, hl_bars(0), "D3/14", 0.82f, 0);
  hl_mel(BWL, hl_bars(6), "A3/14", 0.64f, 0);
  hl_mel(BWL, hl_bars(12),"D3/12", 0.68f, 0);
  hl_note(BUB, hl_bars(0), 62.0, 60, 0.78f);

  /* Phrygian glass chimes shimmering through Snell's Window */
  hl_hit(GLS, hl_bars(0) + 1.0,  81, 0.62f);
  hl_hit(GLS, hl_bars(2) + 2.5,  78, 0.56f);
  hl_hit(GLS, hl_bars(4) + 3.0,  75, 0.60f);
  hl_hit(GLS, hl_bars(6) + 2.0,  74, 0.58f);
  hl_hit(GLS, hl_bars(9) + 1.5,  81, 0.60f);
  hl_hit(GLS, hl_bars(11) + 2.5, 82, 0.62f);
  hl_hit(GLS, hl_bars(14) + 2.0, 78, 0.64f);

  /* Continuous circular-breathing Didgeridoo entering Bar 2 through Act I */
  hl_note(DID, hl_bars(2), 55.6, 26, 0.86f);

  /* Signature Sitar Phrygian Dominant Temple Motif (Bars 0.5 - 16) */
  hl_mel(SIT, hl_bars(0) + 2.0,
      "D3/.5 A3/.5 D4/.5 Eb4/.5 | F#4/1.0 Eb4/.5 D4/.5 A3/1.0 D4/1.0 | "
      "Eb4/.5 F#4/.5 G4/.5 F#4/.5 Eb4/1.0 D4/1.0 | A3/.5 D4/.5 F#4/.5 A4/.5 G4/1.0 F#4/1.0 | "
      "D4/.5 Eb4/.5 F#4/.5 A4/.5 Bb4/1.0 A4/.5 G4/.5 | F#4/.5 Eb4/.5 D4/.5 A3/.5 D4/2.0 | "
      "Eb4/.5 G4/.5 Bb4/.5 A4/.5 G4/.5 F#4/.5 Eb4/.5 D4/.5 | F#4/.5 A4/.5 D5/.5 A4/.5 F#4/1.0 D4/1.0",
      0.76f, 0);
  for (int b = 8; b < 16; b++) {
    int c = (b - 8) % 4; double B = hl_bars(b);
    if (c == 0) hl_arp(SIT, B, 4.0, "D3 A3 D4 Eb4 F#4 A4", 0.5, "0 2 4 3 5 4 2 1", 0.70f, 1.1f);
    if (c == 1) hl_arp(SIT, B, 4.0, "D3 Eb3 G3 Bb3 D4 F#4", 0.5, "0 1 3 2 4 5 3 1", 0.70f, 1.1f);
    if (c == 2) hl_arp(SIT, B, 4.0, "G3 Bb3 D4 Eb4 F#4 G4", 0.5, "0 1 2 4 5 3 2 0", 0.72f, 1.1f);
    if (c == 3) hl_arp(SIT, B, 4.0, "Eb3 G3 Bb3 A3 F#3 D3", 0.5, "0 1 2 3 4 5 4 3", 0.74f, 1.1f);
  }

  /* HERO: Raja Ram Bansuri Flute Awakening Solo (Bars 2 - 8 & Bars 10 - 15) */
  hl_mel(FLU, hl_bars(2),
      "D5/1.25~ Eb5/.5~ F#5/1.75 r/.5 | G5/.75~ F#5/.75~ Eb5/.5 D5/2.0 | "
      "r/1.0 A4/.5~ D5/.75~ F#5/1.25 G5/.5 | A5/1.5~ Bb5/.5~ A5/1.0~ G5/1.0 | "
      "F#5/1.25~ Eb5/.5~ D5/1.5 r/.75 | D5/.5~ F#5/.5~ A5/1.25~ G5/.75~ F#5/1.0",
      0.86f, 0);
  hl_mel(FLU, hl_bars(10) + 1.0,
      "G5/1.0~ F#5/.75~ Eb5/.75~ D5/1.5 | r/.5 D5/.5~ F#5/.5~ A5/1.5~ Bb5/1.0 | "
      "A5/.75~ G5/.75~ F#5/.5~ Eb5/1.0 D5/1.0 | F#5/1.0~ Eb5/.5~ D5/1.5",
      0.84f, 0);

  /* Warm Cello, Meditative Tabla (Bar 8+), Shakers (Bar 10+), Soft Dub Kick & Sub (Bar 12+) */
  hl_mel(CEL, hl_bars(8), "F#3/4~ G3/4 | Bb3/4~ A3/4 | D3/4~ Eb3/4 | G3/4~ F#3/4", 0.70f, 0);
  for (int b = 8; b < 16; b++) {
    double B = hl_bars(b); int c = (b - 8) % 4;
    hl_tabla_bar(BAYA, DAYA, B, 0, 0.58f + 0.04f * (b - 8));
    if (b >= 10) {
      hl_drum(SHK, B, 1, "x.o.x.o.x.o.x.ox", 0, 0.52f + 0.05f * (b - 10));
      hl_oud_hijaz_bar(OUD, B, c, 0.66f + 0.02f * (b - 10), 0);
    }
    if (b >= 12) {
      hl_drum(KDUB, B, 1, "X...............", 0, 0.76f + 0.04f * (b - 12));
      if (c == 0) hl_mel(DSUB, B, "D2/2.5 A1/1.5", 0.74f, 0);
      if (c == 1) hl_mel(DSUB, B, "Eb2/2.5 D2/1.5", 0.74f, 0);
      if (c == 2) hl_mel(DSUB, B, "G2/2.0 F#2/2.0", 0.76f, 0);
      if (c == 3) hl_mel(DSUB, B, "Eb2/2.0 D2/1.5", 0.78f, 0);
    }
  }
  hl_mel(SQ1, hl_bars(13) + 1.5, "D4/1.0~ F#4/1.0~ A4/.75", 0.66f, 0);
  hl_mel(SQ2, hl_bars(15) + 1.5, "A5/.5~ F#5/.5~ Eb5/.5", 0.68f, 0);
  hl_note(SWL, hl_bars(15) + 3.0, 0.96, 50, 0.74f);
  hl_sync_pulse(9, hl_bars(14), 8.0, 0.55f, 1);

  /* ================================================================
   * ACT II: II PELAGIA (Bars 16-32, 30.00-60.00 s) — KELP PSY-DUB -> ROLLING LIFT
   * ================================================================ */
  hl_hit(IMP, hl_bars(16), 38, 0.88f);
  hl_sync_pulse(8, hl_bars(16), 4.0, 0.80f, 0);
  hl_note(DID, hl_bars(16), 63.0, 26, 0.88f);
  hl_note(BUB, hl_bars(16), 60.0, 60, 0.65f);

  hl_mel(CEL, hl_bars(16),
      "D3/4 | Eb3/2.5~ G3/1.5 | Bb3/2~ A3/2 | G3/2~ F#3/2 | "
      "D3/4 | Eb3/2~ Bb3/2 | A3/2~ G3/2 | F#3/4",
      0.74f, 0);
  hl_mel(CHO, hl_bars(18),
      "G4+Bb4+D5/4 | Eb4+G4+Bb4/4 | D4+F#4+A4/4 | Eb4+G4+Bb4/4 | G4+Bb4+D5/4 | A4+C5+Eb5/4",
      0.76f, 0);

  /* Bars 16-24: Irresistible Shpongle Half-Time Psy-Dub Groove */
  for (int b = 16; b < 24; b++) {
    int c = (b - 16) % 4; double B = hl_bars(b);
    hl_drum(KDUB, B, 1, (b == 19 || b == 23) ? "X.........x..x.." : "X..........x....", 0, 0.95f);
    hl_drum(RIM,  B, 1, (b % 2 == 1) ? "........X.....o." : "........X.......", 0, 0.88f);
    hl_tabla_bar(BAYA, DAYA, B, 1, 0.84f + 0.015f * (b - 16));
    hl_drum(SHK,  B, 1, "x.oXx.o.x.oXx.ox", 0, 0.82f);
    if (c == 0) hl_mel(DSUB, B, "D2/1.75 r/.25 D2/.75 A1/1.25", 0.94f, 0);
    if (c == 1) hl_mel(DSUB, B, "Eb2/1.75 r/.25 Eb2/1.0 D2/1.0", 0.92f, 0);
    if (c == 2) hl_mel(DSUB, B, "G2/1.5 F#2/1.0 Eb2/1.5", 0.92f, 0);
    if (c == 3) hl_mel(DSUB, B, "Eb2/1.5 D2/1.5 A1/1.0", 0.94f, 0);
    hl_oud_hijaz_bar(OUD, B, c, 0.78f, 0);
    if (c == 0) hl_arp(SIT, B, 4.0, "D3 A3 D4 Eb4 F#4 A4", 0.5, "0 2 4 3 5 4 2 1", 0.74f, 1.1f);
    if (c == 1) hl_arp(SIT, B, 4.0, "D3 Eb3 G3 Bb3 D4 F#4", 0.5, "0 1 3 2 4 5 3 1", 0.74f, 1.1f);
    if (c == 2) hl_arp(SIT, B, 4.0, "G3 Bb3 D4 Eb4 F#4 G4", 0.5, "0 1 2 4 5 3 2 0", 0.76f, 1.1f);
    if (c == 3) hl_arp(SIT, B, 4.0, "Eb3 G3 Bb3 A3 F#3 D3", 0.5, "0 1 2 3 4 5 4 3", 0.78f, 1.1f);
  }
  hl_mel(FLU, hl_bars(18),
      "G5/1.0~ Bb5/.75~ A5/.75~ G5/.5 F#5/1.0 | Eb5/.75~ F#5/.75~ Eb5/.5 D5/2.0 | "
      "D5/.5~ F#5/.5~ A5/1.5~ Bb5/.5~ A5/1.0 | G5/.75~ F#5/.75~ Eb5/.5 D5/1.5 r/.5",
      0.88f, 0);
  hl_mel(SQ1, hl_bars(17) + 1.5, "Eb4/1.0~ G4/1.0~ D4/.75", 0.80f, 0);
  hl_mel(SQ2, hl_bars(19) + 2.0, "A5/.5~ F#5/.5~ Eb5/.5", 0.76f, 0);
  hl_mel(SQ1, hl_bars(21) + 2.0, "F#4/.75~ A4/.75~ Bb4/1.0", 0.84f, 0);
  hl_mel(SQ2, hl_bars(23) + 1.5, "D6/.25 Bb5/.25 A5/.5~ F#5/.5", 0.78f, 0);

  /* Bars 24-32: Giant Manta Rays — First Filtered Rolling Psy-Groove Lift! */
  for (int b = 24; b < 32; b++) {
    int c = (b - 24) % 4; double B = hl_bars(b);
    int last = (b == 31);
    hl_drum(KPSY, B, 1, last ? "X...X...X......." : "X...X...X...X...", 0, 0.94f);
    if (!last) {
      if (c == 0) hl_psy_bass_bar(PBAS, B, 26, 26, 26, 26, 0.90f, 0);
      if (c == 1) hl_psy_bass_bar(PBAS, B, 26, 26, 27, 27, 0.90f, 0);
      if (c == 2) hl_psy_bass_bar(PBAS, B, 31, 31, 30, 27, 0.90f, 0);
      if (c == 3) hl_psy_bass_bar(PBAS, B, 26, 26, 33, 27, 0.92f, 1);
      hl_drum(OHAT, B, 1, "..x...x...x...x.", 0, 0.78f);
      hl_drum(SHK,  B, 1, "xoxXxoxXxoxXxoxX", 0, 0.80f);
      hl_drum(RIM,  B, 1, "....X.......X...", 0, 0.84f);
      hl_tabla_bar(BAYA, DAYA, B, 2, 0.86f);
      hl_oud_hijaz_bar(OUD, B, c, 0.70f, 1);
      if (b >= 26) hl_acid_hijaz_bar(ACID, B, c, 0.72f);
    } else {
      hl_psy_bass_bar(PBAS, B, 26, 26, 27, 26, 0.76f, 0);
      hl_drum(RIM, B, 1, "....X.....X.....", 0, 0.88f);
      hl_tabla_bar(BAYA, DAYA, B, 1, 0.80f);
    }
    if (c == 0) hl_mel(CHO, B, "D4+F#4+A4/4",  0.80f, 0);
    if (c == 1) hl_mel(CHO, B, "Eb4+G4+Bb4/4", 0.80f, 0);
    if (c == 2) hl_mel(CHO, B, "G4+Bb4+D5/4",  0.82f, 0);
    if (c == 3) hl_mel(CHO, B, "Eb4+F#4+A4/4", 0.80f, 0);
  }
  hl_mel(FLU, hl_bars(24),
      "D5/.75~ F#5/.75~ A5/1.5 Bb5/1.0 | A5/.75~ G5/.75~ F#5/.5~ Eb5/1.0 D5/1.0 | "
      "r/2.0 G5/.75~ Bb5/.75~ D6/.5 | C6/1.0~ Bb5/.5~ A5/1.0~ G5/.5~ F#5/1.0 | "
      "A5/1.25~ G5/.75~ F#5/1.0~ Eb5/1.0 | D5/2.0~ A4/2.0",
      0.90f, 0);
  hl_arp(SIT, hl_bars(24), 8.0, "D4 Eb4 F#4 G4 A4 Bb4", 0.25, "0 2 4 2 1 2 4 5", 0.70f, 1.0f);
  hl_mel(SIT, hl_bars(28),
      "G4/.5 Bb4/.5 D5/.5 Bb4/.5 G4/.5 F#4/.5 Eb4/.5 D4/.5 | "
      "F#4/.5 A4/.5 D5/.5 A4/.5 Eb4/.5 G4/.5 Bb4/.5 A4/.5 | "
      "F#4/.5 Eb4/.5 D4/.5 A3/.5 D4/2.0",
      0.78f, 0);
  hl_mel(SQ1, hl_bars(25) + 2.5, "F#4/.75~ A4/.75~ D5/.75", 0.82f, 0);
  hl_mel(SQ2, hl_bars(28) + 2.0, "Bb5/.25 A5/.25 F#5/.5~ Eb5/.5", 0.80f, 0);
  hl_mel(SQ1, hl_bars(30) + 2.0, "G4/.75~ F#4/.75~ Eb4/.75", 0.80f, 0);

  /* ================================================================
   * ACT III: III TWILIGHT (Bars 32-48, 60.00-90.00 s) — BIOLUMINESCENT BREAKDOWN -> BUILD 1
   * ================================================================ */
  hl_hit(IMP, hl_bars(32), 38, 0.92f);
  hl_sync_pulse(8, hl_bars(32), 4.0, 0.75f, 0);

  /* Bars 32-40: Deep Trippy Abyssal Bioluminescent Psychill Breakdown */
  hl_mel(CB,  hl_bars(32), "D1+A1/12 | Eb1+Bb1/8 | G1+D2/8 | A1+E2/4", 0.80f, 0);
  hl_mel(CEL, hl_bars(32), "A3/4~ G3/4 | F3/4~ Eb3/4 | G3/4~ Bb3/4 | A3/4~ F#3/4", 0.78f, 0);
  hl_mel(BWL, hl_bars(32), "D3/16", 0.86f, 0);
  hl_mel(BWL, hl_bars(37), "A3/14", 0.70f, 0);
  hl_note(BUB, hl_bars(32), 58.0, 60, 0.84f);
  hl_mel(CHO, hl_bars(32), "D4+F4+A4/8 | Eb4+G4+Bb4/8 | G4+Bb4+D5/8 | A4+C#5+E5/8", 0.76f, 0);

  /* Bioluminescent Aqua Glass & Jellyfish FM Alien Echoes */
  hl_hit(GLS, hl_bars(32) + 0.5, 86, 0.70f);
  hl_hit(GLS, hl_bars(33) + 2.5, 81, 0.62f);
  hl_hit(GLS, hl_bars(34) + 3.0, 77, 0.64f);
  hl_hit(GLS, hl_bars(35) + 2.0, 75, 0.60f);
  hl_hit(GLS, hl_bars(36) + 3.5, 82, 0.66f);
  hl_hit(GLS, hl_bars(38) + 1.5, 81, 0.68f);
  hl_hit(GLS, hl_bars(39) + 2.5, 78, 0.64f);

  hl_mel(SQ1, hl_bars(33) + 1.0, "D4/1.25~ F4/1.25~ A4/1.0", 0.78f, 0);
  hl_mel(SQ2, hl_bars(35) + 0.5, "Bb5/.5~ G5/.5~ Eb5/.75", 0.74f, 0);
  hl_mel(SQ1, hl_bars(37) + 1.0, "G4/1.0~ Bb4/1.0~ D5/.75", 0.80f, 0);
  hl_mel(SQ2, hl_bars(39) + 1.0, "A5/.5~ F#5/.5~ D5/.75", 0.76f, 0);

  /* Intimate Twilight Bansuri & Sitar Dialogue */
  hl_mel(SIT, hl_bars(33),
      "D3/.75 A3/.75 F4/1.0 E4/.75 D4/.75 | Eb3/.75 Bb3/.75 G4/1.0 F4/.75 Eb4/.75 | "
      "G3/.75 D4/.75 Bb4/1.0 A4/.75 G4/.75 | A3/.75 E4/.75 A4/1.0 G4/.75 F#4/.75",
      0.74f, 0);
  hl_mel(FLU, hl_bars(34),
      "A5/1.5~ G5/.75~ F5/1.75 | Eb5/1.0~ D5/1.0~ Bb4/2.0 | "
      "r/1.0 G5/1.0~ Bb5/1.0~ A5/1.0 | F#5/1.5~ Eb5/.75~ D5/1.75",
      0.84f, 0);

  /* Bars 40-48: GRAND VOLCANIC TENSION BUILD -> RAZOR-SHARP 2-BEAT VACUUM DROP-OUT! */
  hl_note(DID, hl_bars(40), 29.8, 26, 0.92f); /* Surges through Beat 190.0 then cuts dead! */
  hl_mel(CB,  hl_bars(40), "D1+A1/12 | Eb1+Bb1/8 | G1+D2/6 | A1+E2/4.0", 0.86f, 0);
  hl_mel(CEL, hl_bars(40), "D3/4 | Eb3/4 | G3/4 | A3/4 | D4/4 | Eb4/4 | G4/4 | A4/2.0", 0.80f, 0);
  hl_mel(CHO, hl_bars(40), "D4+F#4+A4/8 | Eb4+G4+Bb4/8 | G4+Bb4+D5/8 | A4+C5+Eb5/6.0", 0.84f, 0);
  hl_sync_pulse(9, hl_bars(40), 30.0, 1.0f, 1);

  for (int b = 40; b < 47; b++) {
    int c = (b - 40) % 4; double B = hl_bars(b);
    float ramp = (float)(b - 40) / 6.0f;
    hl_tabla_bar(BAYA, DAYA, B, b >= 44 ? 2 : 1, 0.72f + 0.24f * ramp);
    hl_drum(SHK, B, 1, "x.oXx.o.x.oXx.ox", 0, 0.64f + 0.24f * ramp);
    hl_oud_hijaz_bar(OUD, B, c, 0.70f + 0.14f * ramp, b >= 44 ? 1 : 0);
    hl_arp(SIT, B, 4.0, (c == 1) ? "Eb4 G4 Bb4 D5 F#5" : "D4 Eb4 F#4 A4 D5", 0.25, "0 1 2 3 4 3 2 1", 0.66f + 0.18f * ramp, 1.0f);
    if (b >= 42) hl_drum(KDUB, B, 1, b >= 45 ? "X...X...X...X..." : "X.......X.......", 0, 0.82f + 0.14f * ramp);
    if (b >= 42) hl_mel(DSUB, B, (c == 1) ? "Eb2/4" : (c == 2) ? "G2/4" : "D2/4", 0.82f + 0.12f * ramp, 0);
    if (b >= 44) hl_acid_hijaz_bar(ACID, B, c, 0.70f + 0.18f * ramp);
  }
  hl_mel(SQ1, hl_bars(43) + 1.0, "D4/.75~ F#4/.75~ A4/.75~ D5/.75", 0.82f, 0);
  hl_mel(SQ2, hl_bars(45) + 1.0, "A5/.5~ Bb5/.5~ D6/.5~ F#6/.5", 0.84f, 0);

  /* Bar 46-47: Riser + Accelerating Tribal Indian Tabla Roll stopping DEAD at Beat 190.0! */
  hl_note(RIS, hl_bars(45), 10.05, 50, 0.92f); /* Climbs Bar 45.0 -> Beat 190.05 */
  hl_mel(DSUB, hl_bars(47), "D2/2.0", 0.92f, 0);
  hl_hit(KDUB, hl_bars(47) + 0.00, 0, 0.94f);
  hl_hit(KDUB, hl_bars(47) + 1.00, 0, 0.96f);
  hl_hit(KDUB, hl_bars(47) + 1.75, 0, 0.98f);
  HL_DSTEP = 0.25;
  hl_drum(BAYA, hl_bars(47), 1, "x.x.x.xX", 38, 0.94f);
  HL_DSTEP = 0.125;
  hl_drum(DAYA, hl_bars(47), 1, "4566778899XX99XX", 62, 0.92f);
  hl_drum(DAYA, hl_bars(47) + 0.0625, 1, "..4.5.6.7.8.9.X.", 69, 0.78f);
  HL_DSTEP = 0.25;
  hl_mel(SQ1, hl_bars(47), "D4/.5~ F#4/.5~ A4/.5~ D5/.5", 0.88f, 0);

  /* >>> VACUUM DROP-OUT (Beats 190.0 - 192.0): LONE ECHOING BANSURI FLUTE + SUCTION! <<< */
  hl_mel(FLU, hl_bars(47) + 2.35, "A5/.55~ F#5/.45", 0.92f, 0);
  hl_note(SWL, hl_bars(47) + 3.22, 0.76, 50, 0.94f);

  /* ================================================================
   * ACT IV: IV MAGMA (Bars 48-64, 90.00-120.00 s) — FULL-ON SHPONGLE ROLLING PSY-GROOVE CLIMAX!
   * ================================================================ */
  hl_hit(IMP, hl_bars(48), 38, 0.98f);
  hl_sync_pulse(8, hl_bars(48), 6.0, 1.0f, 0);
  hl_note(DID, hl_bars(48), 63.4, 26, 0.84f);
  hl_note(BUB, hl_bars(48), 62.0, 60, 0.66f);

  for (int b = 48; b < 64; b++) {
    int c = (b - 48) % 4; double B = hl_bars(b); int peak = (b >= 56);
    hl_drum(KPSY, B, 1, (b == 51 || b == 55 || b == 59 || b == 63) ? "X...X...X...X.x." : "X...X...X...X...", 0, 1.0f);
    if (c == 0) hl_psy_bass_bar(PBAS, B, 26, 26, 26, 26, 0.96f, 1);
    if (c == 1) hl_psy_bass_bar(PBAS, B, 26, 26, 27, 27, 0.96f, peak ? 1 : 0);
    if (c == 2) hl_psy_bass_bar(PBAS, B, 31, 31, 30, 27, 0.95f, 0);
    if (c == 3) hl_psy_bass_bar(PBAS, B, 26, 26, 33, 27, 0.97f, 1);
    hl_tabla_bar(BAYA, DAYA, B, 2, peak ? 0.95f : 0.88f);
    hl_drum(OHAT, B, 1, "..x...x...x...x.", 0, peak ? 0.95f : 0.86f);
    hl_drum(SHK,  B, 1, "xoxXxoxXxoxXxoxX", 0, peak ? 0.92f : 0.84f);
    hl_drum(RIM,  B, 1, (b % 4 == 3) ? "....X.......X.oX" : "....X.......X...", 0, 0.90f);
    hl_oud_hijaz_bar(OUD, B, c, 0.72f, 1);
    if (b >= 49) hl_acid_hijaz_bar(ACID, B, c, peak ? 0.88f : 0.82f);
    if (c == 0) hl_mel(CHO, B, "D4+F#4+A4/4",  peak ? 0.94f : 0.80f, 0);
    if (c == 1) hl_mel(CHO, B, "Eb4+G4+Bb4/4", peak ? 0.94f : 0.80f, 0);
    if (c == 2) hl_mel(CHO, B, "G4+Bb4+D5/4",  peak ? 0.96f : 0.82f, 0);
    if (c == 3) hl_mel(CHO, B, "Eb4+F#4+A4/4", peak ? 0.96f : 0.82f, 0);
    if (peak) {
      if (c == 0) hl_mel(CEL, B, "D3/2~ F#3/2", 0.76f, 0);
      if (c == 1) hl_mel(CEL, B, "Eb3/2~ G3/2", 0.76f, 0);
      if (c == 2) hl_mel(CEL, B, "Bb3/2~ A3/2", 0.78f, 0);
      if (c == 3) hl_mel(CEL, B, "G3/2~ F#3/2", 0.78f, 0);
    }
  }
  /* Ecstatic Magma Bansuri & Sitar Call-and-Response (Bars 48-64) */
  hl_mel(FLU, hl_bars(48),
      "D5/.75~ F#5/.75~ A5/1.5 Bb5/1.0 | A5/.75~ G5/.75~ F#5/.5~ Eb5/1.0 D5/1.0",
      0.94f, 0);
  hl_arp(SIT, hl_bars(48), 4.0, "D4 Eb4 F#4 G4 A4 Bb4", 0.25, "0 2 4 2 1 2 4 5", 0.72f, 1.0f);
  hl_arp(SIT, hl_bars(49), 4.0, "Eb4 F#4 G4 A4 Bb4 D5", 0.25, "0 2 4 3 5 4 2 0", 0.74f, 1.0f);
  hl_mel(SIT, hl_bars(50),
      "G4/.25 A4/.25 Bb4/.25 A4/.25 G4/.25 F#4/.25 Eb4/.25 D4/.25 F#4/.5 A4/.5 D5/.5 A4/.5 | "
      "Bb4/.25 A4/.25 G4/.25 F#4/.25 Eb4/.25 F#4/.25 A4/.25 G4/.25 F#4/.5 Eb4/.5 D4/1.0",
      0.86f, 0);
  hl_mel(FLU, hl_bars(50) + 2.0, "G5/.75~ Bb5/.75~ D6/.5 | C6/1.0~ Bb5/.5~ A5/1.0~ G5/.5~ F#5/1.0", 0.94f, 0);
  hl_mel(FLU, hl_bars(52),
      "F#5/.75~ A5/.75~ D6/1.25~ C6/.5~ Bb5/.75 | A5/.75~ G5/.75~ F#5/.75~ Eb5/.75~ D5/1.0 | "
      "G5/.75~ Bb5/.75~ A5/.75~ G5/.75~ F#5/1.0 | Eb5/.75~ F#5/.75~ A5/1.5~ F#5/1.0",
      0.95f, 0);
  hl_arp(SIT, hl_bars(52), 8.0, "D4 F#4 A4 Bb4 D5 Eb5", 0.25, "0 1 2 4 3 2 1 0", 0.76f, 1.0f);
  hl_arp(SIT, hl_bars(54), 8.0, "G4 Bb4 D5 F#5 Eb5 A4", 0.25, "0 1 2 3 4 2 5 0", 0.78f, 1.0f);

  /* Bars 56-64: PEAK MAGMA SHPONGLE EUPHORIA */
  hl_mel(FLU, hl_bars(56),
      "D6/1.0~ Eb6/.5~ D6/1.0~ C6/.5~ Bb5/1.0 | A5/1.25~ Bb5/.5~ A5/.75~ G5/.5~ F#5/1.0 | "
      "G5/.75~ A5/.75~ Bb5/1.0~ A5/.5~ G5/.5~ F#5/.5 | Eb5/.75~ F#5/.75~ A5/1.0~ F#5/.75~ D5/.75 | "
      "D6/1.25~ C6/.5~ Bb5/.75~ A5/.75~ G5/.75 | F#5/.75~ A5/.75~ D6/1.5~ Eb6/1.0 | "
      "D6/.75~ Bb5/.75~ A5/.75~ G5/.75~ F#5/1.0 | Eb5/.75~ F#5/.75~ A5/1.25~ D5/1.25",
      0.98f, 0);
  for (int rep = 0; rep < 2; rep++) {
    hl_mel(SIT, hl_bars(56 + rep * 4),
        "D4/.5 A4/.5 D5/.5 F#4/.5 A4/.5 D5/.5 Eb5/.5 D5/.5 | "
        "Eb4/.5 Bb4/.5 G4/.5 Bb4/.5 D5/.5 Bb4/.5 A4/.5 G4/.5 | "
        "G4/.5 D5/.5 Bb4/.5 D5/.5 F#5/.5 D5/.5 Eb5/.5 Bb4/.5 | "
        "A4/.5 F#4/.5 Eb4/.5 F#4/.5 A4/.5 D5/.5 F#5/.5 D5/.5",
        0.84f, 0);
  }
  /* Swirling FM liquid squelches & Goa zaps across Magma */
  hl_mel(SQ1, hl_bars(48) + 3.0, "F#4/.5~ A4/.5~ D5/.5", 0.84f, 0);
  hl_mel(SQ2, hl_bars(49) + 2.5, "Bb5/.25 A5/.25 F#5/.5~ Eb5/.5", 0.82f, 0);
  hl_mel(SQ1, hl_bars(50) + 3.0, "G4/.5~ Bb4/.5~ Eb5/.5", 0.86f, 0);
  hl_mel(SQ2, hl_bars(51) + 2.0, "D6/.25 C6/.25 Bb5/.25 A5/.25 F#5/.5", 0.86f, 0);
  hl_mel(SQ1, hl_bars(53) + 2.5, "D4/.5~ Eb4/.5~ F#4/.5~ A4/.5", 0.86f, 0);
  hl_mel(SQ2, hl_bars(55) + 2.0, "A5/.25 Bb5/.25 D6/.5~ A5/.5", 0.88f, 0);
  hl_mel(SQ1, hl_bars(56) + 3.0, "D4/.5~ Eb4/.5~ F#4/.5~ A4/.5", 0.88f, 0);
  hl_mel(SQ2, hl_bars(57) + 2.5, "A5/.25 Bb5/.25 D6/.5~ A5/.5", 0.86f, 0);
  hl_mel(SQ1, hl_bars(59) + 3.0, "G4/.5~ F#4/.5~ Eb4/.5~ D4/.5", 0.88f, 0);
  hl_mel(SQ2, hl_bars(61) + 2.5, "F#5/.25 A5/.25 D6/.25 Eb6/.25 D6/.5", 0.90f, 0);
  hl_mel(SQ1, hl_bars(63) + 2.0, "D5/.5~ Bb4/.5~ A4/.5~ F#4/.5", 0.86f, 0);
  hl_hit(GLS, hl_bars(48), 86, 0.70f);
  hl_hit(GLS, hl_bars(56), 90, 0.74f);

  /* ================================================================
   * ACT V: V HALOCLINE (Bars 64-76, 120.00-142.50 s) — LIQUID MIRROR PSY-DUB -> PIVOT LIFT
   * ================================================================ */
  hl_hit(IMP, hl_bars(64), 38, 0.94f);
  hl_sync_pulse(8, hl_bars(64), 4.0, 0.85f, 0);
  hl_mel(BWL, hl_bars(64), "D3/16", 0.86f, 0);
  hl_mel(BWL, hl_bars(70), "A3/14", 0.72f, 0);
  hl_mel(CB,  hl_bars(64), "D1+A1/16 | C1+G1/8 | Bb0+F1/8", 0.78f, 0);
  hl_mel(CEL, hl_bars(64), "A3/4~ F#3/4 | G3/4~ Eb3/4 | F3/4~ D3/4 | E3/4~ A3/4", 0.74f, 0);
  hl_note(BUB, hl_bars(64), 46.0, 60, 0.82f);

  /* Bars 64-72: Crystalline Liquid-Mirror Half-Time Psy-Dub & Flute/Sitar Mirror Canon */
  for (int b = 64; b < 72; b++) {
    int c = (b - 64) % 4; double B = hl_bars(b);
    hl_drum(KDUB, B, 1, (b % 2 == 0) ? "X..............." : "X.........x.....", 0, 0.86f);
    if (b >= 66) hl_drum(RIM, B, 1, "........X.......", 0, 0.82f);
    hl_tabla_bar(BAYA, DAYA, B, 0, 0.68f + 0.03f * (b - 64));
    if (b >= 66) hl_drum(SHK, B, 1, "x.o.x.o.x.o.x.ox", 0, 0.64f);
    if (c == 0) hl_mel(DSUB, B, "D2/3.5 A1/.5", 0.88f, 0);
    if (c == 1) hl_mel(DSUB, B, "Eb2/3.0 D2/1.0", 0.86f, 0);
    if (c == 2) hl_mel(DSUB, B, "C2/3.0 G1/1.0", 0.86f, 0);
    if (c == 3) hl_mel(DSUB, B, "Bb1/2.5 A1/1.5", 0.88f, 0);
  }
  hl_hit(GLS, hl_bars(64) + 0.5, 86, 0.68f);
  hl_hit(GLS, hl_bars(65) + 2.5, 81, 0.62f);
  hl_hit(GLS, hl_bars(67) + 1.5, 84, 0.64f);
  hl_hit(GLS, hl_bars(69) + 2.0, 81, 0.66f);
  hl_hit(GLS, hl_bars(71) + 1.0, 79, 0.64f);
  /* Mirror Canon: Bansuri ascends while Sitar mirrors in inversion */
  hl_mel(FLU, hl_bars(65),
      "D5/1.0~ F#5/1.0~ A5/1.5~ G5/.5 | F#5/1.0~ Eb5/1.0~ D5/2.0 | "
      "C5/1.0~ E5/1.0~ G5/1.5~ A5/.5 | Bb5/1.5~ A5/.5~ G5/1.0~ F#5/1.0",
      0.86f, 0);
  hl_mel(SIT, hl_bars(65) + 2.0,
      "A4/.5 F#4/.5 D4/1.0 Eb4/.5 F#4/.5 G4/1.0 | A4/.5 Bb4/.5 A4/.5 G4/.5 F#4/1.0 D4/1.0 | "
      "G4/.5 E4/.5 C4/1.0 D4/.5 E4/.5 G4/1.0 | F4/.5 D4/.5 Bb3/1.0 A3/1.0 D4/1.0",
      0.78f, 0);
  hl_mel(SQ1, hl_bars(66) + 2.0, "D4/1.0~ A4/1.0~ F#4/.75", 0.74f, 0);
  hl_mel(SQ2, hl_bars(70) + 1.5, "C6/.5~ A5/.5~ G5/.75", 0.76f, 0);

  /* Bars 72-76: Luminous Harmonic Pivot & Sub-Halocline Lift into Cryosphere */
  hl_note(DID, hl_bars(72), 14.8, 26, 0.90f);
  hl_mel(CHO, hl_bars(72), "Bb4+D5+F5/4 | C5+E5+G5/4 | D4+F#4+A4/4 | A4+C#5+E5/3.0", 0.84f, 0);
  hl_mel(CEL, hl_bars(72), "Bb3/4 | C4/4 | D4/4 | E4/3.0", 0.80f, 0);
  hl_note(RIS, hl_bars(72), 15.1, 50, 0.88f);
  hl_sync_pulse(9, hl_bars(72), 15.0, 0.92f, 1);
  for (int b = 72; b < 76; b++) {
    double B = hl_bars(b); int last = (b == 75);
    float ramp = (float)(b - 72) / 3.0f;
    hl_drum(KDUB, B, 1, last ? "X...X...X......." : "X...X...X...X...", 0, 0.86f + 0.10f * ramp);
    if (!last) {
      hl_tabla_bar(BAYA, DAYA, B, 2, 0.80f + 0.14f * ramp);
      hl_drum(SHK, B, 1, "xoxXxoxXxoxXxoxX", 0, 0.76f + 0.14f * ramp);
      hl_arp(SIT, B, 4.0, (b == 72) ? "Bb3 D4 F4 A4 D5" : (b == 73) ? "C4 E4 G4 B4 D5" : "D4 F#4 A4 C5 E5", 0.25, "0 1 2 3 4 3 2 1", 0.74f + 0.10f * ramp, 1.0f);
      hl_acid_hijaz_bar(ACID, B, b - 72, 0.74f + 0.12f * ramp);
    } else {
      hl_tabla_bar(BAYA, DAYA, B, 2, 0.92f);
      HL_DSTEP = 0.125;
      hl_drum(DAYA, B + 2.0, 1, "678899XX", 69, 0.88f);
      HL_DSTEP = 0.25;
      hl_hit(GLS, B + 3.15, 93, 0.78f); /* Crystalline Arctic sparkle right before drop! */
      hl_note(SWL, B + 3.25, 0.72, 50, 0.90f);
    }
  }

  /* ================================================================
   * ACT VI: VI CRYOSPHERE (Bars 76-90, 142.50-168.75 s) — EUPHORIC CRYSTALLINE SHPONGLE ASCENT!
   * ================================================================ */
  hl_hit(IMP, hl_bars(76), 38, 0.98f);
  hl_sync_pulse(8, hl_bars(76), 6.0, 1.0f, 0);
  hl_note(DID, hl_bars(76), 55.2, 26, 0.82f);
  hl_note(BUB, hl_bars(76), 54.0, 60, 0.72f);

  for (int b = 76; b < 90; b++) {
    int c = (b - 76) % 4; double B = hl_bars(b); int summit = (b >= 84);
    int last = (b == 89);
    hl_drum(KPSY, B, 1, (b == 79 || b == 83 || b == 87 || last) ? "X...X...X...X.x." : "X...X...X...X...", 0, 1.0f);
    /* Radiant Arctic Progression: D1 -> Bb1 -> F1/G1 -> C2/A1 (luminous Shpongle euphoria!) */
    if (c == 0) hl_psy_bass_bar(PBAS, B, 26, 26, 26, 26, 0.96f, 1);
    if (c == 1) hl_psy_bass_bar(PBAS, B, 34, 34, 34, 33, 0.96f, summit ? 1 : 0);
    if (c == 2) hl_psy_bass_bar(PBAS, B, 29, 29, 31, 31, 0.96f, 0);
    if (c == 3) hl_psy_bass_bar(PBAS, B, 36, 36, 33, 33, 0.97f, 1);
    hl_tabla_bar(BAYA, DAYA, B, 2, summit ? 0.96f : 0.90f);
    hl_drum(OHAT, B, 1, "..x...x...x...x.", 0, summit ? 0.96f : 0.88f);
    hl_drum(SHK,  B, 1, "xoxXxoxXxoxXxoxX", 0, summit ? 0.92f : 0.86f);
    hl_drum(RIM,  B, 1, (b % 4 == 3 || last) ? "....X.......X.oX" : "....X.......X...", 0, 0.92f);

    /* Sparkling Oud & Acid adapted to luminous Arctic progression */
    if (c == 0) hl_mel(OUD, B, "D3+F#3+A3/.75 r/.25 D3+A3/.5 E3/.5 D3+F#3+A3/.75 r/.25 A3/.5 F#3/.5", 0.74f, 0);
    if (c == 1) hl_mel(OUD, B, "Bb3+D4+F4/.75 r/.25 Bb3+F4/.5 D4/.5 Bb3+D4+F4/.75 r/.25 A3/.5 F4/.5", 0.74f, 0);
    if (c == 2) hl_mel(OUD, B, "F3+A3+C4/.75 r/.25 G3+B3+D4/.5 D4/.5 G3+B3+D4/.75 r/.25 A3/.5 G3/.5", 0.74f, 0);
    if (c == 3) hl_mel(OUD, B, "C3+G3+D4/.75 r/.25 E3/.5 G3/.5 A3+C#4+E4/.75 r/.25 A3/.5 E4/.5", 0.76f, 0);

    if (c == 0) hl_mel(ACID, B, "D3/.25 D3/.25 F#3>/.25~ A3/.25 D4/.25 r/.25 E4/.25 D4/.25 A3>/.25~ F#3/.25 D3/.25 A3/.25 D4>/.25~ E4/.25 F#4/.25 A4/.25", 0.84f, 0);
    if (c == 1) hl_mel(ACID, B, "Bb3/.25 Bb3/.25 D4>/.25~ F4/.25 A4/.25 r/.25 F4/.25 D4/.25 C4>/.25~ Bb3/.25 D4/.25 F4/.25 A4>/.25~ G4/.25 F4/.25 D4/.25", 0.84f, 0);
    if (c == 2) hl_mel(ACID, B, "F3/.25 A3/.25 C4>/.25~ E4/.25 G4/.25 r/.25 D4/.25 B3/.25 G3>/.25~ B3/.25 D4/.25 G4/.25 A4>/.25~ G4/.25 E4/.25 D4/.25", 0.86f, 0);
    if (c == 3) hl_mel(ACID, B, "C4/.25 G3/.25 E4>/.25~ G4/.25 D4/.25 r/.25 C4/.25 A3/.25 A3>/.25 C#4/.25 E4/.25 G4/.25 A4>/.25~ G4/.25 E4/.25 C#4/.25", 0.88f, 0);

    if (c == 0) hl_mel(CHO, B, "D4+F#4+A4+E5/4", summit ? 0.96f : 0.82f, 0);
    if (c == 1) hl_mel(CHO, B, "Bb4+D5+F5+A5/4", summit ? 0.96f : 0.82f, 0);
    if (c == 2) hl_mel(CHO, B, "F4+A4+C5+G5/4",  summit ? 0.96f : 0.84f, 0);
    if (c == 3) hl_mel(CHO, B, "C4+E4+G4+D5/4",  summit ? 0.96f : 0.84f, 0);

    if (summit) {
      if (c == 0) hl_mel(CEL, B, "D3/2~ F#3/2", 0.80f, 0);
      if (c == 1) hl_mel(CEL, B, "Bb3/2~ A3/2", 0.80f, 0);
      if (c == 2) hl_mel(CEL, B, "G3/2~ B3/2",  0.82f, 0);
      if (c == 3) hl_mel(CEL, B, "C4/2~ A3/2",  0.82f, 0);
    }
    if (b % 2 == 0) hl_hit(GLS, B, (c == 0) ? 86 : (c == 2) ? 91 : 93, 0.72f);
  }
  /* Crystalline Sitar Arps + Grand Summit Bansuri Anthem (Bars 76-90) */
  for (int b = 76; b < 84; b++) {
    int c = (b - 76) % 4; double B = hl_bars(b);
    if (c == 0) hl_arp(SIT, B, 4.0, "D4 F#4 A4 D5 E5 F#5", 0.25, "0 1 2 4 3 5 4 2", 0.76f, 1.0f);
    if (c == 1) hl_arp(SIT, B, 4.0, "Bb3 D4 F4 A4 D5 F5",  0.25, "0 2 3 4 5 4 3 1", 0.76f, 1.0f);
    if (c == 2) hl_arp(SIT, B, 4.0, "F4 A4 C5 D5 G5 A5",   0.25, "0 1 2 4 5 4 3 2", 0.78f, 1.0f);
    if (c == 3) hl_arp(SIT, B, 4.0, "C4 E4 G4 A4 C#5 E5",  0.25, "0 1 2 3 4 5 4 2", 0.80f, 1.0f);
  }
  hl_mel(FLU, hl_bars(76),
      "D5/.75~ F#5/.75~ A5/1.5~ E6/1.0 | D6/.75~ C6/.75~ Bb5/.75~ A5/.75~ F5/1.0 | "
      "G5/.75~ A5/.75~ C6/1.25~ B5/.75~ G5/.5 | E5/.75~ G5/.75~ A5/1.5~ C#6/1.0 | "
      "D6/1.0~ E6/.5~ F#6/1.5~ E6/1.0 | D6/.75~ Bb5/.75~ A5/.75~ G5/.75~ F5/1.0 | "
      "A5/.75~ C6/.75~ D6/1.25~ B5/.75~ G5/.5 | A5/1.25~ G5/.75~ E5/1.0~ A5/1.0",
      0.94f, 0);

  /* Bars 84-90: ULTIMATE TRANSCENDENT SUMMIT BREAKING TOWARD THE SURFACE! */
  hl_mel(FLU, hl_bars(84),
      "D6/1.0~ E6/.5~ F#6/1.0~ E6/.5~ D6/1.0 | Bb5/1.0~ D6/.5~ F6/1.0~ E6/.5~ D6/1.0 | "
      "C6/1.0~ D6/.5~ G6/1.0~ F#6/.5~ D6/1.0 | E6/1.25~ D6/.5~ C#6/.75~ A5/1.5 | "
      "D6/1.0~ F#6/.75~ A6/.75~ G6/.75~ F#6/.75 | E6/1.0~ D6/.75~ A5/.75~ F#5/1.5",
      1.0f, 0);
  for (int b = 84; b < 90; b++) {
    int c = (b - 84) % 4; double B = hl_bars(b);
    hl_arp(SIT, B, 4.0, (c == 0) ? "D4 A4 D5 F#5 A5" : (c == 1) ? "Bb3 F4 Bb4 D5 F5" : (c == 2) ? "G4 B4 D5 G5 A5" : "A4 C#5 E5 G5 A5", 0.25, "0 2 4 3 1 2 4 3", 0.84f, 1.0f);
  }
  hl_mel(SQ1, hl_bars(77) + 3.0, "D4/.5~ F#4/.5~ A4/.5~ E5/.5", 0.84f, 0);
  hl_mel(SQ2, hl_bars(79) + 2.5, "G5/.25 A5/.25 C6/.5~ E6/.5", 0.86f, 0);
  hl_mel(SQ1, hl_bars(82) + 3.0, "G4/.5~ B4/.5~ D5/.5~ G5/.5", 0.86f, 0);
  hl_mel(SQ2, hl_bars(85) + 2.5, "Bb5/.25 D6/.25 F6/.5~ D6/.5", 0.88f, 0);
  hl_mel(SQ1, hl_bars(88) + 2.0, "D5/.5~ F#5/.5~ A5/.5~ D6/.5", 0.88f, 0);
  hl_note(RIS, hl_bars(87), 11.8, 50, 0.86f);
  hl_note(SWL, hl_bars(89) + 3.1, 0.88, 50, 0.90f);
  hl_sync_pulse(9, hl_bars(87), 12.0, 0.95f, 1);

  /* ================================================================
   * ACT VII: VII EMERGENCE (Bars 90-96, 168.75-180.00 s) — ARCTIC FJORD SUNSET RESOLUTION
   * ================================================================ */
  hl_hit(IMP,  hl_bars(90), 38, 0.94f);
  hl_sync_pulse(8, hl_bars(90), 6.0, 0.90f, 0);
  hl_note(DSUB, hl_bars(90), 8.0, 38, 0.84f);
  hl_mel(BWL,  hl_bars(90), "D3/14", 0.86f, 0);
  hl_mel(CB,   hl_bars(90), "D1+A1/18", 0.78f, 0);
  hl_mel(CEL,  hl_bars(90), "F#3/8.0~ E3/4.0~ D3/6.0", 0.72f, 0);
  hl_mel(CHO,  hl_bars(90), "D4+F#4+A4+E5/14", 0.72f, 0);
  hl_note(BUB, hl_bars(90), 16.0, 60, 0.74f);

  /* Peaceful golden-hour Sitar descent & sparkling Arctic fjord glass chimes */
  hl_mel(SIT, hl_bars(90) + 1.0, "A4/1.0 F#4/1.0 E4/1.0 D4/1.5 A3/1.5 F#3/1.5 D3/3.0", 0.74f, 0);
  hl_hit(GLS, hl_bars(90) + 0.5, 86, 0.68f); /* D6 */
  hl_hit(GLS, hl_bars(91) + 2.0, 90, 0.60f); /* F#6 */
  hl_hit(GLS, hl_bars(92) + 2.5, 88, 0.52f); /* E6 */
  hl_hit(GLS, hl_bars(93) + 2.0, 81, 0.46f); /* A5 */
  hl_hit(GLS, hl_bars(94) + 1.5, 74, 0.36f); /* D5 */

  /* Final Raja Ram Bansuri Flute Sunset Farewell drifting into Cathedral Dub Echo! */
  hl_mel(FLU, hl_bars(90) + 1.5,
      "A5/1.5~ G5/.5~ F#5/1.5~ E5/.75 | D5/3.0~ A4/2.5",
      0.84f, 0);

  /* Master Dynamic Volume Arc across all 96 Bars (384 Beats):
   * Spacious temple intro -> lush Psy-Dub -> emotional Twilight breath -> razor-sharp Beat 190 drop-out
   * -> massive Magma climax -> liquid mirror Halocline breath -> transcendent Cryosphere summit -> peaceful fade! */
  hl_curve(HL_MVOL, 0,
      "0:-4.5 24:-3.2 56:-2.0 64:-1.4 96:-0.6 124:-1.2 128:-4.0 156:-3.2 184:-0.4 189.95:0.0 "
      "190.25:-7.0 191.55:-4.8 191.95:0.0 256:0.0 258:-3.5 284:-2.5 302.5:-0.4 303.2:-4.5 303.95:0.0 "
      "359.8:0.0 362:-1.8 372:-4.2 384:-7.0");

  /* ================================================================
   * 4. MASTER, CATHEDRAL IR, DUB DELAY & STUDIO LOUDNESS
   * ================================================================ */
  hl_ir_make_cathedral(4.2f, 3800.f, 0x540791E5u);
  HL_M.irg = -2.6f; HL_M.irpre = 0.022f; HL_M.ihp = 185.f; HL_M.ilp = 8400.f;

  HL_M.rt = 3.1f; HL_M.size = 1.15f; HL_M.damp = 4600.f; HL_M.pre = 0.024f;
  HL_M.rhp = 210.f; HL_M.rlp = 9000.f; HL_M.rduck = 0.36f; HL_M.er = 0.32f;
  HL_M.rt2 = 0.95f; HL_M.size2 = 0.52f; HL_M.damp2 = 6200.f; HL_M.pre2 = 0.007f;

  /* Signature Dotted-8th Tape Dub Delay feeding into Cathedral IR & Hall! */
  HL_M.dtime = 0.75f; HL_M.dfb = 0.50f; HL_M.dlp = 3500.f; HL_M.dhp = 320.f;
  HL_M.ddrive = 1.45f; HL_M.dduck = 0.34f; HL_M.dwid = 0.96f; HL_M.d2r = 0.28f;

  HL_M.drel = 0.36f; HL_M.dshape = 1.8f; HL_M.dbus_drive = 1.32f;

  HL_M.side_hp = 145.f; HL_M.hp = 26.f;
  HL_M.ls_f = 165.f;  HL_M.ls_db = 1.2f;
  HL_M.pk_f = 750.f;  HL_M.pk_db = -1.8f; HL_M.pk_q = 0.80f;
  HL_M.pk2_f = 2800.f; HL_M.pk2_db = 0.6f; HL_M.pk2_q = 0.70f;
  HL_M.hs_f = 8000.f; HL_M.hs_db = -2.2f;

  HL_M.cthr = -13.5f; HL_M.cratio = 2.0f; HL_M.catt = 0.022f; HL_M.crel = 0.20f;
  HL_M.clip = 0.62f; HL_M.ceil = -1.20f;
  HL_M.t0 = 90.0f; HL_M.t1 = 120.0f; /* Measure climax loudness on Act IV MAGMA */
  HL_M.lufs = -9.8f;
  HL_M.fade = 3.8f;
  HL_M.ship_gain = -1.580f;
}

static void audio_render(void) { synth_render_all(halocline_score); }

#endif /* HALOCLINE_SCORE_H */
