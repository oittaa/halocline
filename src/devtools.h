/* devtools.h — Developer tooling compiled ONLY when HALOCLINE_DEV is defined (0 bytes in 64k release).
 * Supports:
 *   -w, --size WxH, -s <scale>          windowed, resolution, fixed render scale
 *   --from <s>, --to <s>, --act <0-6>   time/act range
 *   --loop                              loop playback range
 *   --shot <t>                          repeatable headless PNG still render
 *   --sweep                             per-second 1080p GPU timing sweep (0..180s)
 *   --nancheck <t0> <t1>                GPU NaN/Inf verification every frame at 60fps
 *   --lumacheck <t0> <t1>               GPU flash/strobe detector every frame at 60fps
 *   --rtcheck <T>                       real-time playback pacing simulation
 *   --no-nrc / --nrc-dream              disable NRC or visualize raw NRC indirect radiance
 *   --export <dir> [--fps 60 --spp 32 --bits 16 --first N --last N --redo --nowav]
 *     offline 4K60 16-bit PNG + 48kHz WAV YouTube master export (resumable!) */
#pragma once
#ifdef HALOCLINE_DEV
#include <sys/stat.h>
#include <errno.h>

/* ---- Fast PNG writer (8-bit and 16-bit RGB, stored deflate blocks, slice-by-4 CRC32 + block Adler32) ---- */
static uint32_t png_crc_tab[4][256];
static uint32_t png_crc(uint32_t c, const uint8_t *p, size_t n) {
  if (!png_crc_tab[0][1]) {
    for (uint32_t i = 0; i < 256; i++) {
      uint32_t k = i;
      for (int j = 0; j < 8; j++) k = (k & 1) ? (0xEDB88320u ^ (k >> 1)) : (k >> 1);
      png_crc_tab[0][i] = k;
    }
    for (uint32_t i = 0; i < 256; i++) {
      uint32_t k = png_crc_tab[0][i];
      for (int t = 1; t < 4; t++) { k = (k >> 8) ^ png_crc_tab[0][k & 255u]; png_crc_tab[t][i] = k; }
    }
  }
  c = ~c;
  while (n >= 4) {
    c ^= (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    c = png_crc_tab[3][c & 255u] ^ png_crc_tab[2][(c >> 8) & 255u]
      ^ png_crc_tab[1][(c >> 16) & 255u] ^ png_crc_tab[0][c >> 24];
    p += 4; n -= 4;
  }
  while (n--) c = png_crc_tab[0][(c ^ *p++) & 255u] ^ (c >> 8);
  return ~c;
}
static void png_be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void png_chunk(FILE *f, const char *tag, const uint8_t *d, uint32_t n) {
  uint8_t h[8]; png_be32(h, n); memcpy(h + 4, tag, 4);
  fwrite(h, 1, 8, f);
  if (n) fwrite(d, 1, n, f);
  uint32_t c = png_crc(png_crc(0, (const uint8_t *)tag, 4), d, n);
  png_be32(h, c); fwrite(h, 1, 4, f);
}

static void write_png_rgb(const char *fn, const uint8_t *rowdata, int w, int h, int bits) {
  /* rowdata: w * h * 3 * (bits/8) bytes, already big-endian for 16-bit */
  size_t bpp = (bits == 16) ? 6 : 3;
  size_t raw_row = (size_t)w * bpp;
  size_t rl = raw_row + 1;
  size_t n = rl * (size_t)h;
  size_t nb = (n + 65534) / 65535;
  uint8_t *raw = (uint8_t *)malloc(n);
  uint8_t *z = (uint8_t *)malloc(n + nb * 5 + 6);
  #pragma omp parallel for schedule(static)
  for (int r = 0; r < h; r++) {
    uint8_t *dst = raw + (size_t)r * rl;
    dst[0] = 0;
    memcpy(dst + 1, rowdata + (size_t)r * raw_row, raw_row);
  }
  uint32_t a = 1, b = 0;
  for (size_t i = 0; i < n; ) {
    size_t chunk = n - i; if (chunk > 5552) chunk = 5552;
    const uint8_t *p = raw + i;
    for (size_t j = 0; j < chunk; j++) { a += p[j]; b += a; }
    a %= 65521u; b %= 65521u;
    i += chunk;
  }
  uint8_t *q = z;
  *q++ = 0x78; *q++ = 0x01;
  for (size_t i = 0; i < n; ) {
    size_t k = (n - i < 65535) ? (n - i) : 65535;
    *q++ = (i + k == n) ? 1 : 0;
    q[0] = (uint8_t)(k & 255); q[1] = (uint8_t)(k >> 8);
    q[2] = (uint8_t)((~k) & 255); q[3] = (uint8_t)((~k) >> 8);
    q += 4;
    memcpy(q, raw + i, k);
    q += k; i += k;
  }
  png_be32(q, (b << 16) | a); q += 4;
  free(raw);
  FILE *f = fopen(fn, "wb");
  if (!f) { free(z); return; }
  fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
  uint8_t ih[13];
  png_be32(ih, (uint32_t)w); png_be32(ih + 4, (uint32_t)h);
  ih[8] = (uint8_t)bits; ih[9] = 2; ih[10] = ih[11] = ih[12] = 0;
  png_chunk(f, "IHDR", ih, 13);
  png_chunk(f, "IDAT", z, (uint32_t)(q - z));
  png_chunk(f, "IEND", 0, 0);
  fclose(f);
  free(z);
}

static void write_wav_f32(const char *fn, const float *pcm, int nfr, int sr) {
  FILE *f = fopen(fn, "wb"); if (!f) return;
  uint32_t data_sz = (uint32_t)nfr * 8u;
  uint32_t riff_sz = 36u + data_sz;
  fwrite("RIFF", 1, 4, f); fwrite(&riff_sz, 4, 1, f);
  fwrite("WAVEfmt ", 1, 8, f);
  uint32_t fmt_sz = 16; uint16_t fmt = 3 /* IEEE float */, ch = 2;
  uint32_t sru = (uint32_t)sr, br = sru * 8u; uint16_t ba = 8, bps = 32;
  fwrite(&fmt_sz, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
  fwrite(&sru, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bps, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&data_sz, 4, 1, f);
  fwrite(pcm, 8, (size_t)nfr, f);
  fclose(f);
}

/* ---- Act time boundaries (96 bars @ 128 BPM = 180.0 s) ---- */
static const float ACT_T[8] = {
  0.0f,     /* Act 0: I PHOTIC      (bars 0-16)  */
  30.0f,    /* Act 1: II PELAGIA    (bars 16-32) */
  60.0f,    /* Act 2: III TWILIGHT  (bars 32-48) */
  90.0f,    /* Act 3: IV MAGMA      (bars 48-64) */
  120.0f,   /* Act 4: V HALOCLINE   (bars 64-76) */
  142.5f,   /* Act 5: VI CRYOSPHERE (bars 76-90) */
  168.75f,  /* Act 6: VII EMERGENCE (bars 90-96) */
  180.0f
};

/* ---- Dev CLI options ---- */
static const char *dev_exp_dir = 0;
static const char *dev_shot_dir = "shots";
static int dev_exp_fps = 60, dev_exp_bits = 16, dev_exp_spp = 32, dev_exp_f0 = -1, dev_exp_f1 = -1;
static int dev_exp_redo = 0, dev_exp_nowav = 0;
static float dev_from = 0.0f, dev_to = (float)SONG_SEC;
static float dev_fixed_scale = 0.0f;
static int dev_loop = 0, dev_sweep = 0, dev_size_set = 0, dev_no_nrc = 0, dev_nrc_dream = 0;
static float dev_shots[64]; static int dev_nshots = 0, dev_taa_lead = 10;
static float dev_nan_t0 = -1.0f, dev_nan_t1 = 0.0f;
static float dev_luma_t0 = -1.0f, dev_luma_t1 = 0.0f;
static float dev_rt_T = -1.0f;

static void dev_parse_args(int argc, char **argv) {
  for (int i = 1; i < argc; i++) {
    const char *a = argv[i], *b = (i + 1 < argc) ? argv[i + 1] : "0";
    if (!strcmp(a, "-w")) g_windowed = 1;
    else if (!strcmp(a, "-s")) { dev_fixed_scale = (float)atof(b); i++; }
    else if (!strcmp(a, "--size")) {
      dev_size_set = 1;
      g_W = atoi(b);
      const char *x = strchr(b, 'x');
      g_H = x ? atoi(x + 1) : (g_W * 9 / 16);
      i++;
    }
    else if (!strcmp(a, "--from")) { dev_from = (float)atof(b); i++; }
    else if (!strcmp(a, "--to")) { dev_to = (float)atof(b); i++; }
    else if (!strcmp(a, "--act")) {
      int k = atoi(b); if (k < 0) k = 0; if (k > 6) k = 6;
      dev_from = ACT_T[k]; dev_to = ACT_T[k + 1]; i++;
    }
    else if (!strcmp(a, "--loop")) dev_loop = 1;
    else if (!strcmp(a, "--shot") && dev_nshots < 64) { dev_shots[dev_nshots++] = (float)atof(b); i++; }
    else if (!strcmp(a, "--shotdir")) { dev_shot_dir = b; i++; }
    else if (!strcmp(a, "--taa")) { dev_taa_lead = atoi(b); i++; }
    else if (!strcmp(a, "--sweep")) dev_sweep = 1;
    else if (!strcmp(a, "--nancheck") && i + 2 < argc) { dev_nan_t0 = (float)atof(b); dev_nan_t1 = (float)atof(argv[i + 2]); i += 2; }
    else if (!strcmp(a, "--lumacheck") && i + 2 < argc) { dev_luma_t0 = (float)atof(b); dev_luma_t1 = (float)atof(argv[i + 2]); i += 2; }
    else if (!strcmp(a, "--rtcheck")) { dev_rt_T = (float)atof(b); i++; }
    else if (!strcmp(a, "--no-nrc")) dev_no_nrc = 1;
    else if (!strcmp(a, "--nrc-dream")) dev_nrc_dream = 1;
    else if (!strcmp(a, "--export")) { dev_exp_dir = b; i++; }
    else if (!strcmp(a, "--fps")) { dev_exp_fps = atoi(b); i++; }
    else if (!strcmp(a, "--spp")) { dev_exp_spp = atoi(b); if (dev_exp_spp < 1) dev_exp_spp = 1; i++; }
    else if (!strcmp(a, "--bits")) { dev_exp_bits = (atoi(b) == 8) ? 8 : 16; i++; }
    else if (!strcmp(a, "--first")) { dev_exp_f0 = atoi(b); i++; }
    else if (!strcmp(a, "--last")) { dev_exp_f1 = atoi(b); i++; }
    else if (!strcmp(a, "--redo")) dev_exp_redo = 1;
    else if (!strcmp(a, "--nowav")) dev_exp_nowav = 1;
  }
  if (dev_from < 0) dev_from = 0;
  if (dev_to > SONG_SEC) dev_to = SONG_SEC;
  if (dev_exp_dir) {
    if (!dev_size_set) { g_W = 3840; g_H = 2160; }
    g_headless = 1;
    return;
  }
  if (dev_nshots > 0 || dev_sweep || dev_nan_t0 >= 0 || dev_luma_t0 >= 0 || dev_rt_T >= 0) {
    g_headless = 1;
    if (!dev_size_set) { g_W = 1920; g_H = 1080; }
  }
}

static inline uint16_t f32_to_u16_srgb(float v) {
  if (!(v > 0.0f)) return 0;
  if (v >= 1.0f) return 65535;
  return (uint16_t)(v * 65535.0f + 0.5f);
}

static float fp16_to_f32(uint16_t h) {
  uint32_t s = ((uint32_t)h & 0x8000u) << 16;
  uint32_t e = (h >> 10) & 0x1Fu;
  uint32_t m = h & 0x3FFu;
  uint32_t f;
  if (e == 0) {
    if (m == 0) f = s;
    else { e = 127 - 14; while (!(m & 0x400u)) { m <<= 1; e--; } m &= 0x3FFu; f = s | (e << 23) | (m << 13); }
  } else if (e == 31) {
    f = s | 0x7F800000u | (m << 13);
  } else {
    f = s | ((e + 112u) << 23) | (m << 13);
  }
  float out; memcpy(&out, &f, 4); return out;
}
#endif
