/* shader_rt.h — Runtime GLSL->SPIR-V compiler via dlopen("libshaderc.so.1")
 * and system Palatino (P052-Roman.otf) SDF font atlas rasterizer via dlopen("libfreetype.so.6").
 * Zero SPIR-V bytes and zero font bitmap bytes stored in the 64k binary! */
#pragma once
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#ifndef HALOCLINE_USE_NRC
#define HALOCLINE_USE_NRC 1
#endif

typedef void *sc_compiler_t;
typedef void *sc_options_t;
typedef void *sc_result_t;

static struct {
  sc_compiler_t (*compiler_init)(void);
  sc_options_t  (*opts_init)(void);
  void          (*opts_env)(sc_options_t, int, uint32_t);
  void          (*opts_opt)(sc_options_t, int);
  sc_result_t   (*compile)(sc_compiler_t, const char *, size_t, int, const char *, const char *, sc_options_t);
  int           (*res_status)(sc_result_t);
  size_t        (*res_len)(sc_result_t);
  const char   *(*res_bytes)(sc_result_t);
#ifdef HALOCLINE_DEV
  const char   *(*res_err)(sc_result_t);
  void          (*res_rel)(sc_result_t);
  void          (*opts_rel)(sc_options_t);
  void          (*compiler_rel)(sc_compiler_t);
#endif
} sc_fn;

static void shaderc_init_api(void) {
  static const char names[] =
    "shaderc_compiler_initialize\0"
    "shaderc_compile_options_initialize\0"
    "shaderc_compile_options_set_target_env\0"
    "shaderc_compile_options_set_optimization_level\0"
    "shaderc_compile_into_spv\0"
    "shaderc_result_get_compilation_status\0"
    "shaderc_result_get_length\0"
    "shaderc_result_get_bytes\0"
#ifdef HALOCLINE_DEV
    "shaderc_result_get_error_message\0"
    "shaderc_result_release\0"
    "shaderc_compile_options_release\0"
    "shaderc_compiler_release\0"
#endif
    ;
  dl_load_tbl("libshaderc.so.1", names, (void **)&sc_fn);
}

static uint32_t *compile_glsl_compute(const char *src, size_t len, const char *name, size_t *out_bytes) {
  sc_compiler_t c = sc_fn.compiler_init();
  sc_options_t  o = sc_fn.opts_init();
  sc_fn.opts_env(o, 0, (1u << 22) | (3u << 12));
  sc_fn.opts_opt(o, 2);
  sc_result_t r = sc_fn.compile(c, src, len, 2, name, "main", o);
  if (sc_fn.res_status(r) != 0) {
#ifdef HALOCLINE_DEV
    fprintf(stderr, "Shader compile error (%s):\n%s\n", name, sc_fn.res_err(r));
#endif
    _exit(1);
  }
  size_t n = sc_fn.res_len(r);
  uint32_t *spv = (uint32_t *)malloc(n);
  memcpy(spv, sc_fn.res_bytes(r), n);
  *out_bytes = n;
#ifdef HALOCLINE_DEV
  sc_fn.res_rel(r);
  sc_fn.opts_rel(o);
  sc_fn.compiler_rel(c);
#endif
  return spv;
}

static const char SHADER_BASE_HDR[]
#ifndef HALOCLINE_DEV
  __attribute__((section(".rodata.z_shaders"), aligned(1)))
#endif
  =
  "#version 460\n"
  "#extension GL_EXT_ray_query : require\n"
  "#extension GL_EXT_shader_explicit_arithmetic_types_float16 : require\n"
  "#extension GL_KHR_memory_scope_semantics : require\n";

static const char SHADER_NRC_EXT[]
#ifndef HALOCLINE_DEV
  __attribute__((section(".rodata.z_shaders"), aligned(1)))
#endif
  = "#extension GL_NV_cooperative_vector : require\n";

#ifdef HALOCLINE_DEV
static char *dev_replace_once(char *s, const char *old_s, const char *new_s, size_t *len) {
  char *p = strstr(s, old_s);
  if (!p) return s;
  size_t ol = strlen(old_s), nl = strlen(new_s), n = *len;
  char *out = (char *)malloc(n - ol + nl + 1);
  size_t pre = (size_t)(p - s);
  memcpy(out, s, pre);
  memcpy(out + pre, new_s, nl);
  memcpy(out + pre + nl, p + ol, n - pre - ol + 1);
  free(s);
  *len = n - ol + nl;
  return out;
}

static char *read_text_file(const char *path, size_t *out_len) {
  FILE *f = fopen(path, "rb");
  if (!f) { fprintf(stderr, "Cannot open shader file: %s\n", path); _exit(1); }
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  char *b = (char *)malloc((size_t)n + 1);
  if (fread(b, 1, (size_t)n, f) != (size_t)n) _exit(1);
  b[n] = 0;
  fclose(f);
  size_t sz = (size_t)n;
  b = dev_replace_once(b, "#define CAUST_SZ 512u", "#define CAUST_SZ 1024u", &sz);
  b = dev_replace_once(b, "#define MAT_SZ 2048",   "#define MAT_SZ 4096",    &sz);
  if (out_len) *out_len = sz;
  return b;
}

static char *load_shader_source_dev(const char *filename, int use_common, int use_nrc, const char *extra_defs, size_t *out_len) {
  size_t l_com = 0, l_nrc = 0, l_fn = 0;
  char *s_com = use_common ? read_text_file("src/shaders/common.glsl", &l_com) : 0;
  char *s_nrc = use_nrc ? read_text_file("src/shaders/nrc.glsl", &l_nrc) : 0;
  char path[256];
  snprintf(path, sizeof path, "src/shaders/%s", filename);
  char *s_fn = read_text_file(path, &l_fn);

  const char *nrc_ext = use_nrc ? SHADER_NRC_EXT : "";
  const char *defs = extra_defs ? extra_defs : "";

  size_t tot = sizeof(SHADER_BASE_HDR) + strlen(nrc_ext) + strlen(defs) + l_com + l_nrc + l_fn + 48;
  char *buf = (char *)malloc(tot);
  size_t pos = (size_t)sprintf(buf, "%s%s#define HALOCLINE_DEV 1\n%s\n", SHADER_BASE_HDR, nrc_ext, defs);
  if (s_com) { memcpy(buf + pos, s_com, l_com); pos += l_com; buf[pos++] = '\n'; free(s_com); }
  if (s_nrc) { memcpy(buf + pos, s_nrc, l_nrc); pos += l_nrc; buf[pos++] = '\n'; free(s_nrc); }
  memcpy(buf + pos, s_fn, l_fn); pos += l_fn; buf[pos] = 0;
  free(s_fn);
  *out_len = pos;
  return buf;
}
#else
#include "shaders_packed.h"
static const char *shader_blob_at(int idx) {
  const char *p = SHADER_BLOB;
  while (idx--) { while (*p++) {} }
  return p;
}

static char *load_shader_source_ship(int idx, int use_common, int use_nrc, const char *extra_defs, size_t *out_len) {
#if HALOCLINE_USE_NRC && PACKED_HAS_NRC
  const char *nrc_ext = use_nrc ? SHADER_NRC_EXT : "";
  const char *s_nrc   = use_nrc ? shader_blob_at(2) : "";
#else
  (void)use_nrc;
  const char *nrc_ext = "";
  const char *s_nrc   = "";
#endif
  const char *ps[7] = {
    SHADER_BASE_HDR, nrc_ext, extra_defs ? extra_defs : "",
    shader_blob_at(0), use_common ? shader_blob_at(1) : "", s_nrc, shader_blob_at(3 + idx)
  };
  char *buf = (char *)malloc(262144), *q = buf;
  for (int i = 0; i < 7; i++) {
    for (const char *p = ps[i]; *p; ) *q++ = *p++;
    if (i == 2 || i == 4 || i == 5) *q++ = '\n';
  }
  *q = 0;
  *out_len = (size_t)(q - buf);
  return buf;
}
#endif

/* ---- Runtime FreeType Palatino (P052-Roman.otf) -> Exact Euclidean SDF Atlas ---- */
#define FONT_W 2048
#define FONT_H 256
#define FONT_BANDS 2
#define FONT_BAND_H 128

static const char FONT_LINES[] =
  "H A L O C L I N E\0"
#if HALOCLINE_USE_NRC
  "64K  VULKAN  RT  /  NEURAL  RADIANCE  CACHE\0";
#else
  "64K  VULKAN  RT  /  PROCEDURAL  GI\0";
#endif

static void edt_1d(const float *f, float *d, int n) {
  static int v[FONT_W];
  static float z[FONT_W + 1];
  int k = 0;
  v[0] = 0; z[0] = -1e20f; z[1] = 1e20f;
  for (int q = 1; q < n; q++) {
    float s;
    for (;;) {
      int vk = v[k];
      s = ((f[q] + (float)(q * q)) - (f[vk] + (float)(vk * vk))) / (float)(2 * (q - vk));
      if (s > z[k]) break;
      k--;
    }
    v[++k] = q; z[k] = s; z[k + 1] = 1e20f;
  }
  k = 0;
  for (int q = 0; q < n; q++) {
    while (z[k + 1] < (float)q) k++;
    float dx = (float)(q - v[k]);
    d[q] = dx * dx + f[v[k]];
  }
}

static void edt_2d_band(const unsigned char *mask, float *out_dist, float *tmp, int inside) {
  static float f[FONT_W], d[FONT_W];
  for (int x = 0; x < FONT_W; x++) {
    for (int y = 0; y < FONT_BAND_H; y++)
      f[y] = ((mask[y * FONT_W + x] >= 128) == inside) ? 0.0f : 1e12f;
    edt_1d(f, d, FONT_BAND_H);
    for (int y = 0; y < FONT_BAND_H; y++) tmp[y * FONT_W + x] = d[y];
  }
  for (int y = 0; y < FONT_BAND_H; y++) {
    edt_1d(tmp + y * FONT_W, d, FONT_W);
    for (int x = 0; x < FONT_W; x++) out_dist[y * FONT_W + x] = sqrtf(d[x]);
  }
}

static float *bake_font_sdf_atlas(void) {
  struct {
    FT_Error (*init)(FT_Library *);
    FT_Error (*face)(FT_Library, const char *, FT_Long, FT_Face *);
    FT_Error (*px)(FT_Face, FT_UInt, FT_UInt);
    FT_Error (*load)(FT_Face, FT_ULong, FT_Int32);
#ifdef HALOCLINE_DEV
    FT_Error (*done)(FT_Library);
#endif
  } ft;
  static const char ftnames[] =
    "FT_Init_FreeType\0FT_New_Face\0FT_Set_Pixel_Sizes\0FT_Load_Char\0"
#ifdef HALOCLINE_DEV
    "FT_Done_FreeType\0"
#endif
    ;
  dl_load_tbl("libfreetype.so.6", ftnames, (void **)&ft);

  FT_Library lib = 0; FT_Face face = 0;
  ft.init(&lib);
#ifdef HALOCLINE_DEV
  static const char *const paths[] = {
    "/usr/share/fonts/opentype/urw-base35/P052-Roman.otf",
    "/usr/share/fonts/opentype/urw-base35/C059-Roman.otf",
    "/usr/share/fonts/truetype/freefont/FreeSerif.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSerif-Regular.ttf"
  };
  for (int i = 0; i < 4 && !face; i++) ft.face(lib, paths[i], 0, &face);
  if (!face) { fprintf(stderr, "No serif font found\n"); _exit(1); }
#else
  ft.face(lib, "/usr/share/fonts/opentype/urw-base35/P052-Roman.otf", 0, &face);
#endif

  unsigned char *mask = (unsigned char *)calloc(1, (size_t)FONT_W * FONT_H);
  float *sdf = (float *)calloc(1, (size_t)FONT_W * FONT_H * sizeof(float));

  const char *s = FONT_LINES;
  for (int b = 0; b < FONT_BANDS; b++) {
    int px = b ? 38 : 104;
    ft.px(face, 0, (FT_UInt)px);
    int pen_x = 0, base_y = b * FONT_BAND_H + (FONT_BAND_H + px * 2 / 3) / 2;
    for (int pass = 0; pass < 2; pass++) {
      int cx = (FONT_W - pen_x) / 2;
      for (const char *q = s; *q; q++) {
        if (ft.load(face, (unsigned char)*q, FT_LOAD_RENDER) != 0) continue;
        FT_GlyphSlot g = face->glyph;
        if (pass) {
          FT_Bitmap *bm = &g->bitmap;
          int gx = cx + g->bitmap_left, gy = base_y - g->bitmap_top;
          for (unsigned row = 0; row < bm->rows; row++) {
            int yy = gy + (int)row;
            if (yy < b * FONT_BAND_H + 4 || yy >= (b + 1) * FONT_BAND_H - 4) continue;
            for (unsigned col = 0; col < bm->width; col++) {
              int xx = gx + (int)col;
              if (xx < 4 || xx >= FONT_W - 4) continue;
              unsigned char val = bm->buffer[row * (unsigned)bm->pitch + col];
              if (val > mask[yy * FONT_W + xx]) mask[yy * FONT_W + xx] = val;
            }
          }
          cx += (int)(g->advance.x >> 6);
        } else pen_x += (int)(g->advance.x >> 6);
      }
    }
    while (*s++) {}
  }
#ifdef HALOCLINE_DEV
  ft.done(lib);
#endif

  size_t bsz = (size_t)FONT_W * FONT_BAND_H;
  float *work = (float *)malloc(bsz * 3 * sizeof(float));
  for (int b = 0; b < FONT_BANDS; b++) {
    edt_2d_band(mask + (size_t)b * bsz, work,       work + bsz * 2, 1);
    edt_2d_band(mask + (size_t)b * bsz, work + bsz, work + bsz * 2, 0);
    float *dst = sdf + (size_t)b * bsz;
    for (size_t i = 0; i < bsz; i++) {
      float sd = (work[bsz + i] - work[i]) * 0.05f;
      dst[i] = sd < -1.0f ? -1.0f : (sd > 1.0f ? 1.0f : sd);
    }
  }
  SHIP_FREE(work); SHIP_FREE(mask);
  return sdf;
}
