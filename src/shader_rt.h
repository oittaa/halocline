/* shader_rt.h — Runtime GLSL->SPIR-V compiler via dlopen("libshaderc.so.1")
 * and system Palatino (P052-Roman.otf) SDF font atlas rasterizer via dlopen("libfreetype.so.6").
 *
 * In dev build: loads src/shaders/<name>.comp directly from disk (with common.glsl prepended).
 * In 64k release build: compiles embedded minified GLSL strings from src/shaders_packed.h in parallel!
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

/* ---- Minimal libshaderc.so.1 ABI (verified on Ubuntu 26.04) ---- */
typedef void *sc_compiler_t;
typedef void *sc_options_t;
typedef void *sc_result_t;

static struct {
  sc_compiler_t (*compiler_init)(void);
  void          (*compiler_rel)(sc_compiler_t);
  sc_options_t  (*opts_init)(void);
  void          (*opts_rel)(sc_options_t);
  void          (*opts_env)(sc_options_t, int, uint32_t);
  void          (*opts_opt)(sc_options_t, int);
  sc_result_t   (*compile)(sc_compiler_t, const char *, size_t, int, const char *, const char *, sc_options_t);
  int           (*res_status)(sc_result_t);
  size_t        (*res_len)(sc_result_t);
  const char   *(*res_bytes)(sc_result_t);
  const char   *(*res_err)(sc_result_t);
  void          (*res_rel)(sc_result_t);
} sc_fn;

static void shaderc_init_api(void) {
  if (sc_fn.compiler_init) return;
  void *so = dlopen("libshaderc.so.1", RTLD_LAZY);
#ifdef HALOCLINE_DEV
  if (!so) { fprintf(stderr, "Cannot load libshaderc.so.1\n"); _exit(1); }
#else
  if (!so) _exit(1);
#endif
  static const char names[] =
    "shaderc_compiler_initialize\0"
    "shaderc_compiler_release\0"
    "shaderc_compile_options_initialize\0"
    "shaderc_compile_options_release\0"
    "shaderc_compile_options_set_target_env\0"
    "shaderc_compile_options_set_optimization_level\0"
    "shaderc_compile_into_spv\0"
    "shaderc_result_get_compilation_status\0"
    "shaderc_result_get_length\0"
    "shaderc_result_get_bytes\0"
    "shaderc_result_get_error_message\0"
    "shaderc_result_release\0";
  void **dst = (void **)&sc_fn;
  const char *p = names;
  while (*p) { *dst++ = dlsym(so, p); while (*p++) {} }
}

static uint32_t *compile_glsl_compute(const char *src, size_t len, const char *name, size_t *out_bytes) {
  shaderc_init_api();
  sc_compiler_t c = sc_fn.compiler_init();
  sc_options_t  o = sc_fn.opts_init();
  sc_fn.opts_env(o, 0, (1u << 22) | (3u << 12)); /* Vulkan 1.3 */
  sc_fn.opts_opt(o, 2);                          /* performance optimization */
  sc_result_t r = sc_fn.compile(c, src, len, 2 /* compute */, name, "main", o);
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
  sc_fn.res_rel(r);
  sc_fn.opts_rel(o);
  sc_fn.compiler_rel(c);
  return spv;
}

#ifdef HALOCLINE_DEV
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
  if (out_len) *out_len = (size_t)n;
  return b;
}

/* Assemble full GLSL source for a compute shader: header + optional common.glsl + optional nrc.glsl + stage file */
static char *load_shader_source_dev(const char *filename, int use_common, int use_nrc, const char *extra_defs, size_t *out_len) {
  size_t l_com = 0, l_nrc = 0, l_fn = 0;
  char *s_com = use_common ? read_text_file("src/shaders/common.glsl", &l_com) : 0;
  char *s_nrc = use_nrc ? read_text_file("src/shaders/nrc.glsl", &l_nrc) : 0;
  char path[256];
  snprintf(path, sizeof path, "src/shaders/%s", filename);
  char *s_fn = read_text_file(path, &l_fn);

  const char *hdr =
    "#version 460\n"
    "#extension GL_EXT_ray_query : require\n"
    "#extension GL_EXT_shader_explicit_arithmetic_types_float16 : require\n"
    "#extension GL_KHR_memory_scope_semantics : require\n";
  const char *nrc_ext = use_nrc ? "#extension GL_NV_cooperative_vector : require\n" : "";
  const char *defs = extra_defs ? extra_defs : "";

  size_t tot = strlen(hdr) + strlen(nrc_ext) + strlen(defs) + l_com + l_nrc + l_fn + 16;
  char *buf = (char *)malloc(tot);
  size_t pos = 0;
  pos += (size_t)sprintf(buf + pos, "%s%s%s\n", hdr, nrc_ext, defs);
  if (s_com) { memcpy(buf + pos, s_com, l_com); pos += l_com; buf[pos++] = '\n'; free(s_com); }
  if (s_nrc) { memcpy(buf + pos, s_nrc, l_nrc); pos += l_nrc; buf[pos++] = '\n'; free(s_nrc); }
  memcpy(buf + pos, s_fn, l_fn); pos += l_fn; buf[pos] = 0;
  free(s_fn);
  *out_len = pos;
  return buf;
}
#else
#include "shaders_packed.h"
static char *load_shader_source_ship(int idx, int use_common, int use_nrc, const char *extra_defs, size_t *out_len) {
  const char *hdr =
    "#version 460\n"
    "#extension GL_EXT_ray_query : require\n"
    "#extension GL_EXT_shader_explicit_arithmetic_types_float16 : require\n"
    "#extension GL_KHR_memory_scope_semantics : require\n";
  const char *nrc_ext = use_nrc ? "#extension GL_NV_cooperative_vector : require\n" : "";
  const char *defs = extra_defs ? extra_defs : "";
  const char *s_com = use_common ? SHADER_COMMON : "";
  const char *s_nrc = use_nrc ? SHADER_NRC : "";
  const char *s_fn  = SHADER_SRCS[idx];
  size_t tot = strlen(hdr) + strlen(nrc_ext) + strlen(defs) + strlen(s_com) + strlen(s_nrc) + strlen(s_fn) + 16;
  char *buf = (char *)malloc(tot);
  int n = sprintf(buf, "%s%s%s\n%s\n%s\n%s", hdr, nrc_ext, defs, s_com, s_nrc, s_fn);
  *out_len = (size_t)n;
  return buf;
}
#endif

/* ---- Runtime FreeType Palatino (P052-Roman.otf) -> Exact Euclidean SDF Atlas ---- */
/* Atlas: 2048 x 1024, 8 horizontal bands of 128 px height:
 *   Band 0: "H A L O C L I N E"       (hero main title / end card)
 *   Band 1: "I   P H O T I C"
 *   Band 2: "II   P E L A G I A"
 *   Band 3: "III   T W I L I G H T"
 *   Band 4: "IV   M A G M A"
 *   Band 5: "V   H A L O C L I N E"
 *   Band 6: "VI   C R Y O S P H E R E"
 *   Band 7: "64K   VULKAN RT  /  NEURAL GI"  (subtle end-card subtitle)
 * Stored as signed distance in [-1, 1] (normalized by 24 px spread), packed to fp16/float! */
#define FONT_W 2048
#define FONT_H 1024
#define FONT_BANDS 8
#define FONT_BAND_H 128

static const char *FONT_LINES[FONT_BANDS] = {
  "H A L O C L I N E",
  "I   P H O T I C",
  "II   P E L A G I A",
  "III   T W I L I G H T",
  "IV   M A G M A",
  "V   H A L O C L I N E",
  "VI   C R Y O S P H E R E",
  "64K  VULKAN  RT  /  NEURAL  RADIANCE  CACHE"
};

/* Felzenszwalb & Huttenlocher O(N) exact 1D squared Euclidean distance transform */
static void edt_1d(const float *f, float *d, int n, int *v, float *z) {
  int k = 0;
  v[0] = 0; z[0] = -1e20f; z[1] = 1e20f;
  for (int q = 1; q < n; q++) {
    float s = ((f[q] + (float)(q * q)) - (f[v[k]] + (float)(v[k] * v[k]))) / (float)(2 * q - 2 * v[k]);
    while (s <= z[k]) {
      k--;
      s = ((f[q] + (float)(q * q)) - (f[v[k]] + (float)(v[k] * v[k]))) / (float)(2 * q - 2 * v[k]);
    }
    k++; v[k] = q; z[k] = s; z[k + 1] = 1e20f;
  }
  k = 0;
  for (int q = 0; q < n; q++) {
    while (z[k + 1] < (float)q) k++;
    float dx = (float)(q - v[k]);
    d[q] = dx * dx + f[v[k]];
  }
}

static void edt_2d_band(const unsigned char *mask, float *out_dist, int w, int h, int inside) {
  float *tmp = (float *)malloc((size_t)w * h * sizeof(float));
#ifndef HALOCLINE_SHIP
  #pragma omp parallel
#endif
  {
    int m = w > h ? w : h;
    float *f = (float *)calloc((size_t)m, sizeof(float));
    float *d = (float *)malloc((size_t)m * sizeof(float));
    int *v   = (int *)malloc((size_t)m * sizeof(int));
    float *z = (float *)malloc((size_t)(m + 1) * sizeof(float));
#ifndef HALOCLINE_SHIP
    #pragma omp for
#endif
    for (int x = 0; x < w; x++) {
      for (int y = 0; y < h; y++) {
        int on = mask[y * w + x] >= 128;
        f[y] = (on == inside) ? 0.0f : 1e12f;
      }
      edt_1d(f, d, h, v, z);
      for (int y = 0; y < h; y++) tmp[y * w + x] = d[y];
    }
#ifndef HALOCLINE_SHIP
    #pragma omp for
#endif
    for (int y = 0; y < h; y++) {
      edt_1d(tmp + y * w, d, w, v, z);
      for (int x = 0; x < w; x++) out_dist[y * w + x] = sqrtf(d[x]);
    }
    free(f); free(d); free(v); free(z);
  }
  free(tmp);
}

static float *bake_font_sdf_atlas(void) {
  void *so = dlopen("libfreetype.so.6", RTLD_LAZY);
#ifdef HALOCLINE_DEV
  if (!so) { fprintf(stderr, "Cannot load libfreetype.so.6\n"); _exit(1); }
#else
  if (!so) _exit(1);
#endif
  FT_Error (*p_init)(FT_Library *) = dlsym(so, "FT_Init_FreeType");
  FT_Error (*p_done)(FT_Library) = dlsym(so, "FT_Done_FreeType");
  FT_Error (*p_face)(FT_Library, const char *, FT_Long, FT_Face *) = dlsym(so, "FT_New_Face");
  FT_Error (*p_px)(FT_Face, FT_UInt, FT_UInt) = dlsym(so, "FT_Set_Pixel_Sizes");
  FT_Error (*p_load)(FT_Face, FT_ULong, FT_Int32) = dlsym(so, "FT_Load_Char");

  FT_Library lib = 0; FT_Face face = 0;
  p_init(&lib);
#ifdef HALOCLINE_DEV
  const char *paths[] = {
    "/usr/share/fonts/opentype/urw-base35/P052-Roman.otf",
    "/usr/share/fonts/opentype/urw-base35/C059-Roman.otf",
    "/usr/share/fonts/truetype/freefont/FreeSerif.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSerif-Regular.ttf"
  };
  for (int i = 0; i < 4 && !face; i++) p_face(lib, paths[i], 0, &face);
  if (!face) { fprintf(stderr, "No serif font found\n"); _exit(1); }
#else
  p_face(lib, "/usr/share/fonts/opentype/urw-base35/P052-Roman.otf", 0, &face);
  if (!face) _exit(1);
#endif

  unsigned char *mask = (unsigned char *)calloc(1, (size_t)FONT_W * FONT_H);
  float *sdf = (float *)calloc(1, (size_t)FONT_W * FONT_H * sizeof(float));

  for (int b = 0; b < FONT_BANDS; b++) {
    int px = (b == 0) ? 94 : (b == 7 ? 38 : 66);
    p_px(face, 0, (FT_UInt)px);
    const char *s = FONT_LINES[b];
    int pen_x = 0;
    for (const char *q = s; *q; q++) {
      if (p_load(face, (unsigned char)*q, FT_LOAD_RENDER) == 0)
        pen_x += (int)(face->glyph->advance.x >> 6);
    }
    int x0 = (FONT_W - pen_x) / 2;
    int base_y = b * FONT_BAND_H + (FONT_BAND_H + px * 2 / 3) / 2;
    int cx = x0;
    for (const char *q = s; *q; q++) {
      if (p_load(face, (unsigned char)*q, FT_LOAD_RENDER) != 0) continue;
      FT_GlyphSlot g = face->glyph;
      FT_Bitmap *bm = &g->bitmap;
      int gx = cx + g->bitmap_left;
      int gy = base_y - g->bitmap_top;
      for (unsigned row = 0; row < bm->rows; row++) {
        int yy = gy + (int)row;
        if (yy < b * FONT_BAND_H + 4 || yy >= (b + 1) * FONT_BAND_H - 4) continue;
        for (unsigned col = 0; col < bm->width; col++) {
          int xx = gx + (int)col;
          if (xx < 4 || xx >= FONT_W - 4) continue;
          unsigned char v = bm->buffer[row * (unsigned)bm->pitch + col];
          if (v > mask[yy * FONT_W + xx]) mask[yy * FONT_W + xx] = v;
        }
      }
      cx += (int)(g->advance.x >> 6);
    }
  }
  p_done(lib);

  float *d_out = (float *)malloc((size_t)FONT_W * FONT_BAND_H * sizeof(float));
  float *d_in  = (float *)malloc((size_t)FONT_W * FONT_BAND_H * sizeof(float));
  for (int b = 0; b < FONT_BANDS; b++) {
    const unsigned char *bm = mask + (size_t)b * FONT_BAND_H * FONT_W;
    edt_2d_band(bm, d_out, FONT_W, FONT_BAND_H, 1); /* distance to foreground */
    edt_2d_band(bm, d_in,  FONT_W, FONT_BAND_H, 0); /* distance to background */
    float *dst = sdf + (size_t)b * FONT_BAND_H * FONT_W;
    for (int i = 0; i < FONT_W * FONT_BAND_H; i++) {
      /* positive inside glyph, negative outside, normalized by 20px spread */
      float sd = (d_in[i] - d_out[i]) / 20.0f;
      if (sd < -1.0f) sd = -1.0f;
      if (sd >  1.0f) sd =  1.0f;
      dst[i] = sd;
    }
  }
  free(d_out); free(d_in); free(mask);
  return sdf;
}
