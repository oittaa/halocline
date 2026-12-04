/* nrc.h — Compact Online-Trained Tensor Core Neural Radiance Cache (VK_NV_cooperative_vector).
 * Cleanly gated behind HALOCLINE_USE_NRC (default 1) so Phase 2 can either keep Tensor Core GI
 * or flip -DHALOCLINE_USE_NRC=0 for ~4.0 KB extra LZMA headroom with zero engine changes. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef HALOCLINE_USE_NRC
#define HALOCLINE_USE_NRC 1
#endif

typedef struct {
  VkBuffer b; VkDeviceMemory m; VkDeviceSize sz; void *map; VkDeviceAddress addr;
} VkBuf;

static VkBuf vk_mkbuf(VkDeviceSize sz, int host);
static void vk_upload(VkBuf *dst, const void *src, VkDeviceSize sz);
static void vk_zero(VkBuf *dst);
static VkCommandBuffer vk_oneshot_begin(void);
static void vk_oneshot_end(VkCommandBuffer c);
static void vk_barrier_all(VkCommandBuffer c);
static VkShaderModule vk_compile_stage(int stage_id, const char *dev_file, int use_common, int use_nrc, const char *defs);
static void vk_mkpipes(const VkPipelineLayout *pls, int pl_stride, const VkShaderModule *sms, int n, VkPipeline *out);

enum { NRC_NL = 5, NRC_MAXS = 1 << 17, NRC_SNAP_ACTS = 7 };

#if HALOCLINE_USE_NRC

enum {
  NB_W32, NB_E32, NB_INIT, NB_M32, NB_V32, NB_G32, NB_W16, NB_W16E,
  NB_BW, NB_BE, NB_BM, NB_BV, NB_BG, NB_B16, NB_B16E, NB_SF, NB_ST,
  NB_SW32, NB_SE32, NB_SBW, NB_SBE, NB_SB16, NB_SB16E,
  NB_CNT
};
static const uint8_t nrc_rows[NRC_NL] = { 64, 64, 64, 64, 16 };

typedef struct {
  int enabled;
  VkBuf b[NB_CNT];
  uint32_t off16[NRC_NL], off32[NRC_NL], sz16[NRC_NL], sz32[NRC_NL], n32;
  uint32_t snap_st[3];
  size_t tot16, tot32;
  VkPipeline p[2];
  VkPipelineLayout pl[2];
  VkDescriptorSetLayout dsl[2];
  VkDescriptorSet ds[2];
  int snap_ready[NRC_SNAP_ACTS], active_snap_act, step;
  float p1, p2;
#ifdef HALOCLINE_DEV
  double warm_sec, snap_vram_mb;
#endif
} NrcState;

static NrcState g_nrc;
#define NRC_BUF_W16E (g_nrc.b[NB_W16E].b)
#define NRC_BUF_B16E (g_nrc.b[NB_B16E].b)
#define NRC_BUF_SF   (g_nrc.b[NB_SF].b)
#define NRC_BUF_ST   (g_nrc.b[NB_ST].b)

static size_t nrc_conv_host(VkDevice dev, int l, VkComponentTypeKHR dt, const void *src, void *dst, size_t sz) {
  static VkConvertCooperativeVectorMatrixInfoNV ci;
  ci.sType = VK_STRUCTURE_TYPE_CONVERT_COOPERATIVE_VECTOR_MATRIX_INFO_NV;
  ci.srcSize = src ? 4u * 64u * nrc_rows[l] : 0;
  ci.srcData.hostAddress = src;
  ci.pDstSize = &sz;
  ci.dstData.hostAddress = dst;
  ci.srcComponentType = VK_COMPONENT_TYPE_FLOAT32_KHR;
  ci.dstComponentType = dt;
  ci.numRows = nrc_rows[l];
  ci.numColumns = 64u;
  ci.srcLayout = VK_COOPERATIVE_VECTOR_MATRIX_LAYOUT_ROW_MAJOR_NV;
  ci.srcStride = 256u;
  ci.dstLayout = VK_COOPERATIVE_VECTOR_MATRIX_LAYOUT_TRAINING_OPTIMAL_NV;
  VCK(vkConvertCooperativeVectorMatrixNV(dev, &ci));
  return sz;
}

static void nrc_conv_16(VkCommandBuffer c, int init_from_w32) {
  NrcState *N = &g_nrc;
  static VkConvertCooperativeVectorMatrixInfoNV ci[2 * NRC_NL];
  size_t sz[2 * NRC_NL];
  for (int k = 0; k < 2 * NRC_NL; k++) {
    int l = k % NRC_NL;
    sz[k] = N->sz16[l];
    ci[k].sType = VK_STRUCTURE_TYPE_CONVERT_COOPERATIVE_VECTOR_MATRIX_INFO_NV;
    ci[k].srcSize = N->sz32[l];
    ci[k].srcData.deviceAddress = N->b[(init_from_w32 || k < NRC_NL) ? NB_W32 : NB_E32].addr + N->off32[l];
    ci[k].pDstSize = &sz[k];
    ci[k].dstData.deviceAddress = N->b[k < NRC_NL ? NB_W16 : NB_W16E].addr + N->off16[l];
    ci[k].srcComponentType = VK_COMPONENT_TYPE_FLOAT32_KHR;
    ci[k].dstComponentType = VK_COMPONENT_TYPE_FLOAT16_KHR;
    ci[k].numRows = nrc_rows[l];
    ci[k].numColumns = 64u;
    ci[k].srcLayout = ci[k].dstLayout = VK_COOPERATIVE_VECTOR_MATRIX_LAYOUT_TRAINING_OPTIMAL_NV;
  }
  vkCmdConvertCooperativeVectorMatrixNV(c, 2 * NRC_NL, ci);
}

static void nrc_upd_ds(VkDevice dev, VkDescriptorSet ds, const uint8_t *ids, uint32_t n) {
  static VkDescriptorBufferInfo bi[12];
  static VkWriteDescriptorSet w[12];
  for (uint32_t i = 0; i < n; i++) {
    bi[i].buffer = g_nrc.b[ids[i]].b; bi[i].range = VK_WHOLE_SIZE;
    w[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w[i].dstSet = ds; w[i].dstBinding = i; w[i].descriptorCount = 1;
    w[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    w[i].pBufferInfo = &bi[i];
  }
  vkUpdateDescriptorSets(dev, n, w, 0, 0);
}

static void nrc_init(VkDevice dev, VkDescriptorPool dpool, int enable_nrc) {
  NrcState *N = &g_nrc;
  N->enabled = enable_nrc && (vkConvertCooperativeVectorMatrixNV != 0);
  if (!N->enabled) {
    static const uint8_t dum[4] = { NB_W16E, NB_B16E, NB_SF, NB_ST };
    for (int i = 0; i < 4; i++) { N->b[dum[i]] = vk_mkbuf(4096, 0); vk_zero(&N->b[dum[i]]); }
    return;
  }

  uint32_t o16 = 0, o32 = 0;
  for (int l = 0; l < NRC_NL; l++) {
    N->sz16[l] = (uint32_t)nrc_conv_host(dev, l, VK_COMPONENT_TYPE_FLOAT16_KHR, 0, 0, 0);
    N->sz32[l] = (uint32_t)nrc_conv_host(dev, l, VK_COMPONENT_TYPE_FLOAT32_KHR, 0, 0, 0);
    N->off16[l] = o16; N->off32[l] = o32;
    o16 = (o16 + N->sz16[l] + 63u) & ~63u;
    o32 = (o32 + N->sz32[l] + 63u) & ~63u;
  }
  N->tot16 = o16; N->tot32 = o32; N->n32 = o32 / 4;
  N->active_snap_act = -1;
  N->snap_st[0] = (o32 + 255u) & ~255u;
  N->snap_st[1] = 1280u;
  N->snap_st[2] = 1024u;

  unsigned char *w = (unsigned char *)calloc(1, N->tot32);
  static float rm[64 * 64];
  uint32_t rng = 0x2468ACE1u;
  for (int l = 0; l < NRC_NL; l++) {
    int n = (int)nrc_rows[l] * 64;
    float a = (l == 4 ? 0.036742346f : 0.30618622f); /* sqrtf(6/64) * (0.12 or 1.0) */
    for (int i = 0; i < n; i++) {
      rng = rng * 1664525u + 1013904223u;
      rm[i] = a * ((float)(rng >> 8) * (2.0f / 16777216.0f) - 1.0f);
    }
    nrc_conv_host(dev, l, VK_COMPONENT_TYPE_FLOAT32_KHR, rm, w + N->off32[l], N->sz32[l]);
  }

  /* Compact table-driven allocation of all 23 NRC buffers (W16/W16E reconverted on restore!) */
  VkDeviceSize szs[9] = {
    N->tot32, N->tot16, 1280, 1024, (VkDeviceSize)NRC_MAXS * 128, (VkDeviceSize)NRC_MAXS * 16,
    (VkDeviceSize)N->snap_st[0] * 7u, 1280u * 7u, 1024u * 7u
  };
  static const uint8_t bk[NB_CNT] = { 0,0,0,0,0,0, 1,1, 2,2,2,2,2, 3,3, 4,5, 6,6, 7,7, 8,8 };
  for (int i = 0; i < NB_CNT; i++) N->b[i] = vk_mkbuf(szs[bk[i]], 0);
  vk_upload(&N->b[NB_INIT], w, N->tot32);
  SHIP_FREE(w);
  vk_zero(&N->b[NB_SF]);
  vk_zero(&N->b[NB_ST]);
#ifdef HALOCLINE_DEV
  VkDeviceSize smem = N->b[NB_INIT].sz;
  for (int i = NB_SW32; i < NB_CNT; i++) smem += N->b[i].sz;
  N->snap_vram_mb = (double)smem / (1024.0 * 1024.0);
#endif

  static VkDescriptorSetLayoutBinding bd[12];
  for (uint32_t i = 0; i < 12; i++) {
    bd[i].binding = i; bd[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    bd[i].descriptorCount = 1; bd[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
  }
  static const uint8_t cnts[2] = { 6, 12 }, pusz[2] = { 48, 36 };
  VkShaderModule sms[2];
  for (int k = 0; k < 2; k++) {
    VkDescriptorSetLayoutCreateInfo dli = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, cnts[k], bd };
    VCK(vkCreateDescriptorSetLayout(dev, &dli, 0, &N->dsl[k]));
    VkPushConstantRange pr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, pusz[k] };
    VkPipelineLayoutCreateInfo pli = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0, 0, 1, &N->dsl[k], 1, &pr };
    VCK(vkCreatePipelineLayout(dev, &pli, 0, &N->pl[k]));
    sms[k] = vk_compile_stage(9 + k, k ? "nrc_adam.comp" : "nrc_train.comp", 0, 0,
                              k ? 0 : "#extension GL_NV_cooperative_vector : require\n");
  }
  vk_mkpipes(N->pl, 1, sms, 2, N->p);
  VkDescriptorSetAllocateInfo dai = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, dpool, 2, N->dsl };
  VCK(vkAllocateDescriptorSets(dev, &dai, N->ds));

  static const uint8_t bt[6]  = { NB_W16, NB_B16, NB_G32, NB_BG, NB_SF, NB_ST };
  static const uint8_t ba[12] = { NB_W32, NB_M32, NB_V32, NB_G32, NB_BW, NB_BM, NB_BV, NB_BG, NB_B16, NB_E32, NB_BE, NB_B16E };
  nrc_upd_ds(dev, N->ds[0], bt, 6);
  nrc_upd_ds(dev, N->ds[1], ba, 12);
}

static void nrc_dispatch(VkCommandBuffer c, int k, const void *pc, uint32_t psz, uint32_t gx) {
  vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, g_nrc.p[k]);
  vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, g_nrc.pl[k], 0, 1, &g_nrc.ds[k], 0, 0);
  vkCmdPushConstants(c, g_nrc.pl[k], VK_SHADER_STAGE_COMPUTE_BIT, 0, psz, pc);
  vkCmdDispatch(c, gx, 1, 1);
  vk_barrier_all(c);
}

static void nrc_record_step(VkCommandBuffer c, uint32_t nslots) {
  NrcState *N = &g_nrc;
  if (!N->enabled || !nslots) return;
  if (nslots > NRC_MAXS) nslots = NRC_MAXS;

  struct { uint32_t off16[5], n, off32[5]; float scale; } tp;
  memcpy(tp.off16, N->off16, 20);
  memcpy(tp.off32, N->off32, 20);
  tp.n = nslots; tp.scale = 32.0f / 8192.0f;
  nrc_dispatch(c, 0, &tp, sizeof tp, (nslots + 63u) / 64u);

  N->step++;
  N->p1 *= 0.9f; N->p2 *= 0.99f;
  struct { uint32_t nw; float lr, b1, b2, eps, c1, c2, inv_scale, ema; } ap = {
    N->n32, 6e-4f, 0.9f, 0.99f, 1e-8f,
    1.0f / (1.0f - N->p1),
    1.0f / (1.0f - N->p2),
    1.0f / 32.0f, fmaxf(0.06f, 1.0f / (float)N->step)
  };
  nrc_dispatch(c, 1, &ap, sizeof ap, (N->n32 + 255u) / 256u);
  nrc_conv_16(c, 0);
  vk_barrier_all(c);
}

static void nrc_copy_snap(VkCommandBuffer c, int act, int restore) {
  NrcState *N = &g_nrc;
  static const uint8_t live[6] = { NB_W32, NB_E32, NB_BW, NB_BE, NB_B16, NB_B16E };
  const VkDeviceSize lens[3] = { N->tot32, 1280, 1024 };
  for (int i = 0; i < 6; i++) {
    int g = i >> 1;
    VkDeviceSize off = (VkDeviceSize)act * N->snap_st[g];
    VkBufferCopy r = { restore ? off : 0, restore ? 0 : off, lens[g] };
    vkCmdCopyBuffer(c, N->b[restore ? (NB_SW32 + i) : live[i]].b, N->b[restore ? live[i] : (NB_SW32 + i)].b, 1, &r);
  }
}

static void nrc_reset_to_init(void) {
  NrcState *N = &g_nrc;
  if (!N->enabled) return;
  static const uint8_t zids[10] = { NB_M32, NB_V32, NB_G32, NB_BW, NB_BE, NB_BM, NB_BV, NB_BG, NB_B16, NB_B16E };
  VkCommandBuffer c = vk_oneshot_begin();
  VkBufferCopy r32 = { 0, 0, N->tot32 };
  for (int i = 0; i < 2; i++) vkCmdCopyBuffer(c, N->b[NB_INIT].b, N->b[i].b, 1, &r32);
  for (int i = 0; i < 10; i++) vkCmdFillBuffer(c, N->b[zids[i]].b, 0, VK_WHOLE_SIZE, 0);
  vk_barrier_all(c);
  nrc_conv_16(c, 1);
  vk_barrier_all(c);
  vk_oneshot_end(c);
  N->step = 0; N->p1 = 1.0f; N->p2 = 1.0f; N->active_snap_act = -1;
}

static void nrc_save_act_snapshot(int act) {
  NrcState *N = &g_nrc;
  if (!N->enabled || (unsigned)act >= NRC_SNAP_ACTS) return;
  VkCommandBuffer c = vk_oneshot_begin();
  nrc_copy_snap(c, act, 0);
  vk_barrier_all(c);
  vk_oneshot_end(c);
  N->snap_ready[act] = 1; N->active_snap_act = act;
}

static void nrc_record_restore_act(VkCommandBuffer c, int act) {
  NrcState *N = &g_nrc;
  if (!N->enabled || (unsigned)act >= NRC_SNAP_ACTS || !N->snap_ready[act]) return;
  static const uint8_t zids[6] = { NB_M32, NB_V32, NB_G32, NB_BM, NB_BV, NB_BG };
  nrc_copy_snap(c, act, 1);
  for (int i = 0; i < 6; i++) vkCmdFillBuffer(c, N->b[zids[i]].b, 0, VK_WHOLE_SIZE, 0);
  vk_barrier_all(c);
  nrc_conv_16(c, 0);
  vk_barrier_all(c);
  N->step = 16; N->p1 = 0.18530202f; N->p2 = 0.85145777f; N->active_snap_act = act;
}

#else

typedef struct { int enabled; VkBuf b[4]; uint32_t off16[NRC_NL]; } NrcState;
static NrcState g_nrc;
#define NRC_BUF_W16E (g_nrc.b[0].b)
#define NRC_BUF_B16E (g_nrc.b[1].b)
#define NRC_BUF_SF   (g_nrc.b[2].b)
#define NRC_BUF_ST   (g_nrc.b[3].b)

static void nrc_init(VkDevice dev, VkDescriptorPool dpool, int enable_nrc) {
  (void)dev; (void)dpool; (void)enable_nrc;
  for (int i = 0; i < 4; i++) { g_nrc.b[i] = vk_mkbuf(4096, 0); vk_zero(&g_nrc.b[i]); }
}
static inline void nrc_record_step(VkCommandBuffer c, uint32_t nslots) { (void)c; (void)nslots; }
static inline void nrc_reset_to_init(void) {}
static inline void nrc_save_act_snapshot(int act) { (void)act; }
static inline void nrc_record_restore_act(VkCommandBuffer c, int act) { (void)c; (void)act; }

#endif
