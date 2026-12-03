/* synth_test.c - Dev build harness for HALOCLINE soundtrack verification.
 * Build: gcc -O3 -march=native -ffast-math -fopenmp -o build/synth_test tools/synth_test.c -lm
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "../src/score.h"

static void write_wav_f32(const char *path, const float *interleaved, int nfr) {
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); exit(1); }
  uint32_t data = (uint32_t)nfr * 2u * 4u, u32;
  uint16_t u16;
  fwrite("RIFF", 1, 4, f); u32 = 36u + data; fwrite(&u32, 4, 1, f);
  fwrite("WAVEfmt ", 1, 8, f);
  u32 = 16; fwrite(&u32, 4, 1, f);
  u16 = 3;  fwrite(&u16, 2, 1, f); /* IEEE float */
  u16 = 2;  fwrite(&u16, 2, 1, f); /* stereo */
  u32 = AUDIO_SR; fwrite(&u32, 4, 1, f);
  u32 = AUDIO_SR * 8u; fwrite(&u32, 4, 1, f);
  u16 = 8;  fwrite(&u16, 2, 1, f);
  u16 = 32; fwrite(&u16, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
  fwrite(interleaved, 8, (size_t)nfr, f);
  fclose(f);
}

static void write_wav_s16(const char *path, const short *interleaved, int nfr) {
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); exit(1); }
  uint32_t data = (uint32_t)nfr * 2u * 2u, u32;
  uint16_t u16;
  fwrite("RIFF", 1, 4, f); u32 = 36u + data; fwrite(&u32, 4, 1, f);
  fwrite("WAVEfmt ", 1, 8, f);
  u32 = 16; fwrite(&u32, 4, 1, f);
  u16 = 1;  fwrite(&u16, 2, 1, f); /* PCM S16LE */
  u16 = 2;  fwrite(&u16, 2, 1, f);
  u32 = AUDIO_SR; fwrite(&u32, 4, 1, f);
  u32 = AUDIO_SR * 4u; fwrite(&u32, 4, 1, f);
  u16 = 4;  fwrite(&u16, 2, 1, f);
  u16 = 16; fwrite(&u16, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
  fwrite(interleaved, 4, (size_t)nfr, f);
  fclose(f);
}

int main(void) {
  audio_render();

  if (!audio_pcmf || !audio_pcm16) {
    fprintf(stderr, "ERROR: audio buffers not populated!\n");
    return 1;
  }

  /* Verify NaN / Inf, sample peak, RMS, true peak, silence end */
  float *L = (float *)malloc((size_t)AUDIO_NFR * 4);
  float *R = (float *)malloc((size_t)AUDIO_NFR * 4);
  int nan_cnt = 0, clip_cnt = 0;
  float spk = 0.f, end_pk = 0.f;
  double sum2 = 0.0, dcl = 0.0, dcr = 0.0;
  for (int i = 0; i < AUDIO_NFR; i++) {
    float l = audio_pcmf[2 * i], r = audio_pcmf[2 * i + 1];
    if (!isfinite(l) || !isfinite(r)) nan_cnt++;
    L[i] = l; R[i] = r;
    float a = fmaxf(fabsf(l), fabsf(r));
    if (a > spk) spk = a;
    if (a >= 0.999f) clip_cnt++;
    if (i >= AUDIO_NFR - AUDIO_SR / 2) end_pk = fmaxf(end_pk, a);
    sum2 += (double)l * l + (double)r * r;
    dcl += l; dcr += r;
  }

  int sync_nan = 0;
  for (int c = 0; c < SYNC_CH; c++)
    for (int k = 0; k < NSYNC; k++)
      if (!isfinite(audio_sync[c][k])) sync_nan++;

  float *tp = (float *)malloc((size_t)AUDIO_NFR * 4);
  truepeak(L, R, tp, AUDIO_NFR);
  float tpk = 0.f;
  int tp_over = 0;
  float tp_lim = dbl(-0.8f);
  for (int i = 0; i < AUDIO_NFR; i++) {
    if (tp[i] > tpk) tpk = tp[i];
    if (tp[i] > tp_lim) tp_over++;
  }
  free(tp);

  float tpk_db = 20.f * log10f(tpk + 1e-12f);
  float spk_db = 20.f * log10f(spk + 1e-12f);
  float rms_db = (float)(10.0 * log10(sum2 / (2.0 * AUDIO_NFR) + 1e-12));

  write_wav_f32("build/halocline_soundtrack.wav", audio_pcmf, AUDIO_NFR);
  write_wav_s16("build/halocline_soundtrack_16.wav", audio_pcm16, AUDIO_NFR);
  {
    FILE *sf = fopen("build/halocline_sync.bin", "wb");
    if (sf) { fwrite(audio_sync, sizeof(float), SYNC_CH * NSYNC, sf); fclose(sf); }
  }

  printf("=== HALOCLINE SOUNDTRACK RENDER REPORT ===\n");
  printf("Duration   : %.2f s (%d bars @ %.1f BPM, %d tracks)\n",
         (double)AUDIO_NFR / AUDIO_SR, SONG_BARS, SONG_BPM, NTR);
  printf("Render time: events %.2fs | tracks %.2fs | sends %.2fs | master %.2fs | TOTAL %.2fs\n",
         HL_TM[0], HL_TM[1], HL_TM[2], HL_TM[3], HL_TM[4]);
  printf("Master gain: %+.2f dB (set M.ship_gain = %.3ff)\n", HL_MGAIN, HL_MGAIN);
  printf("Whole track: LUFS-I %.2f | RMS %.2f dB | Sample Peak %.2f dBFS | True Peak %.2f dBTP\n",
         hl_lufs(L, R, 0, AUDIO_NFR), rms_db, spk_db, tpk_db);
  printf("Integrity  : NaN/Inf=%d (sync=%d) | >=0.999=%d | > -0.8dBTP=%d | DC=(%.2e,%.2e) | tail(179.5-180s)=%.2e\n",
         nan_cnt, sync_nan, clip_cnt, tp_over, dcl / AUDIO_NFR, dcr / AUDIO_NFR, end_pk);
  printf("Returns RMS: dry %.1f dB | hall %.1f dB | delay %.1f dB\n",
         HL_FXDB[0], HL_FXDB[1], HL_FXDB[2]);

  static const struct { const char *name; float b0, b1; } SECS[] = {
    {"Act I   PHOTIC     (0-16)",   0, 16},
    {"  I.a  Ambient     (0-8)",    0,  8},
    {"  I.b  IntroBeat   (8-16)",   8, 16},
    {"Act II  PELAGIA    (16-32)", 16, 32},
    {"Act III TWILIGHT   (32-48)", 32, 48},
    {"  III.a Breakdown  (32-40)", 32, 40},
    {"  III.b Build 1    (40-48)", 40, 48},
    {"Act IV  MAGMA      (48-64)", 48, 64},
    {"  IV.a  Drop 1     (48-56)", 48, 56},
    {"  IV.b  Drop 1 Pk  (56-64)", 56, 64},
    {"Act V   HALOCLINE  (64-76)", 64, 76},
    {"  V.a   BrineMirr  (64-72)", 64, 72},
    {"  V.b   Build 2    (72-76)", 72, 76},
    {"Act VI  CRYOSPHERE (76-90)", 76, 90},
    {"Act VII EMERGENCE  (90-96)", 90, 96}
  };
  printf("\nPer-Section LUFS-I & RMS:\n");
  for (size_t i = 0; i < sizeof SECS / sizeof SECS[0]; i++) {
    int a = (int)(SECS[i].b0 * 4.f * SPB * AUDIO_SR);
    int b = (int)(SECS[i].b1 * 4.f * SPB * AUDIO_SR);
    if (b > AUDIO_NFR) b = AUDIO_NFR;
    double e = 0.0;
    for (int k = a; k < b; k++) e += (double)L[k] * L[k] + (double)R[k] * R[k];
    float srms = (float)(10.0 * log10(e / (2.0 * (b - a)) + 1e-12));
    printf("  %-26s [%5.1f-%5.1fs]  LUFS %6.2f | RMS %6.2f dB\n",
           SECS[i].name, SECS[i].b0 * 1.875f, SECS[i].b1 * 1.875f, hl_lufs(L, R, a, b), srms);
  }

  printf("\nPer-Track Levels:\n");
  printf("  %-10s %8s %8s  %s\n", "track", "peak dB", "rms dB", "tail_warn");
  for (int t = 0; t < NTR; t++) {
    printf("  %-10s %8.1f %8.1f  %d\n", HL_TRNAMES[t], HL_TRPK[t], HL_TRRMS[t], HL_TAILWARN[t]);
  }

  free(L); free(R);
  free(audio_pcmf); free(audio_pcm16);

  if (nan_cnt || sync_nan || clip_cnt || tp_over) {
    fprintf(stderr, "FAIL: audio verification failed!\n");
    return 1;
  }
  printf("\nPASS: Zero NaNs/Infs, zero clipped samples, true peak <= -0.8 dBTP!\n");
  return 0;
}
