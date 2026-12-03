/* render.h - audition renderer front end */
#ifndef SHIP
static void wav_write(const char *fn, const float *L, const float *R, int n, int bits) {
  FILE *f = fopen(fn, "wb"); if (!f) { perror(fn); return; }
  int bps = bits / 8, fmt = bits == 32 ? 3 : 1; uint32_t data = (uint32_t)n * 2 * bps, u32; uint16_t u16;
  fwrite("RIFF", 1, 4, f); u32 = 36 + data; fwrite(&u32, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
  u32 = 16; fwrite(&u32, 4, 1, f); u16 = fmt; fwrite(&u16, 2, 1, f); u16 = 2; fwrite(&u16, 2, 1, f);
  u32 = SR; fwrite(&u32, 4, 1, f); u32 = SR * 2 * bps; fwrite(&u32, 4, 1, f); u16 = 2 * bps; fwrite(&u16, 2, 1, f); u16 = bits; fwrite(&u16, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
  if (bits == 32) { float *b = (float *)malloc((size_t)n * 8); for (int i = 0; i < n; i++) { b[2 * i] = L[i]; b[2 * i + 1] = R[i]; } fwrite(b, 8, n, f); free(b); }
  else {
    int16_t *b = (int16_t *)malloc((size_t)n * 4); uint32_t rs = 12345;
    for (int i = 0; i < n; i++) for (int c = 0; c < 2; c++) {
      float x = (c ? R : L)[i] * 32767.f + rnd01(&rs) - rnd01(&rs);
      b[2 * i + c] = (int16_t)lrintf(clampf(x, -32768.f, 32767.f));
    }
    fwrite(b, 4, n, f); free(b);
  }
  fclose(f);
}
int main(int argc, char **argv) {
  int th = 8, stems = 0; const char *out = "out_song";
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "-t") && i + 1 < argc) th = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
    else if (!strcmp(argv[i], "-stems")) stems = 1;
  }
  omp_set_num_threads(th);
  render();
  char fn[512];
  snprintf(fn, sizeof fn, "%s.wav", out); wav_write(fn, OUTL, OUTR, NS, 16);
  int a = (int)(M.t0 * SR), b = M.t1 > 0 ? (int)(M.t1 * SR) : NS; if (b > NS) b = NS;
  printf("song %.2f s, %d tracks, %d events, threads %d\n", NS / (double)SR, NTR, NEV, th);
  printf("time: events %.2f s  tracks %.2f s  sends %.2f s  master %.2f s  flute-cal %.2f s  TOTAL %.2f s\n", TM[0], TM[1], TM[2], TM[3], TM[5], TM[4]);
  printf("master gain %+.2f dB; LUFS-I whole %.2f, window [%.1f,%.1f] %.2f (target %.1f); true peak %.2f dBTP\n",
         MGAIN, lufs(OUTL, OUTR, 0, NS), M.t0, b / (double)SR, lufs(OUTL, OUTR, a, b), M.lufs, 20 * log10f(max_tp(OUTL, OUTR, NS)));
  printf("returns rms dB (pre master gain): dry %.1f  hall %.1f  room %.1f  delay %.1f  conv %.1f\n", FXDB[0], FXDB[1], FXDB[2], FXDB[3], FXDB[4]);
  printf("%-14s %8s %8s %8s  %s\n", "track", "peak dB", "rms dB", "win rms", "tail warn");
  for (int k = 0; k < NTR; k++) {
    float pk = 0; double s = 0, sw = 0;
    for (int i = 0; i < NS; i++) { float l = TR[k].L[i], r = TR[k].R[i]; pk = fmaxf(pk, fmaxf(fabsf(l), fabsf(r))); s += l * l + r * r; if (i >= a && i < b) sw += l * l + r * r; }
    printf("%-14s %8.1f %8.1f %8.1f  %d\n", TR[k].name ? TR[k].name : "?", 20 * log10f(pk + 1e-9f), 10 * log10(s / (2.0 * NS) + 1e-12), 10 * log10(sw / (2.0 * (b - a)) + 1e-12), TAILWARN[k]);
    if (stems) { snprintf(fn, sizeof fn, "%s_stem_%02d_%s.wav", out, k, TR[k].name ? TR[k].name : "t"); wav_write(fn, TR[k].L, TR[k].R, NS, 16); }
  }
  return 0;
}
#else
int main(void) { render(); return OUTL[0] != OUTL[0]; }
#endif
