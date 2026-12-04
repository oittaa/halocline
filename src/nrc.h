/* nrc.h — Online-Trained Tensor Core Neural Radiance Cache (VK_NV_cooperative_vector).
 * Learns real-time multi-bounce underwater & hydrothermal indirect radiance L(x, w)
 * directly on the RTX 4080 SUPER Tensor Cores — zero pre-trained weights in the 64k binary!
 *
 * Architecture: 64 -> 64 -> 64 -> 64 -> 64 -> 16 (ReLU), fp16 training-optimal layout
 * for forward/backprop + fp32 Adam master weights + EMA weights for temporally stable GI. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// === [OWNER: fluid-magma-specialist] ===
enum { NRC_NL = 5, NRC_MAXS = 1 << 17, NRC_SNAP_ACTS = 7 };
// === [/OWNER: fluid-magma-specialist] ===
static const int nrc_rows[NRC_NL] = { 64, 64, 64, 64, 16 };
static const int nrc_cols[NRC_NL] = { 64, 64, 64, 64, 64 };

typedef struct {
  VkBuffer b; VkDeviceMemory m; VkDeviceSize sz; void *map; VkDeviceAddress addr;
} VkBuf;

typedef struct {
  int enabled;
  VkBuf w16, w32, m32, v32, g32, b16, bw, bm, bv, bg, sf, st;
  VkBuf e32, w16e, be, b16e;
  // === [OWNER: fluid-magma-specialist] ===
  VkBuf init_w32;
  VkBuf snap_w32, snap_e32, snap_w16, snap_w16e;
  VkBuf snap_bw, snap_be, snap_b16, snap_b16e;
  uint32_t snap_stride32, snap_stride16, snap_stride_bf, snap_stride_b16;
  int snap_ready[NRC_SNAP_ACTS];
  int active_snap_act;
  double warm_sec;
  double snap_vram_mb;
  // === [/OWNER: fluid-magma-specialist] ===
  uint32_t off16[NRC_NL], off32[NRC_NL], sz16[NRC_NL], sz32[NRC_NL], n32;
  size_t tot16, tot32;
  VkPipeline p_train, p_adam;
  VkPipelineLayout pl_train, pl_adam;
  VkDescriptorSetLayout dsl_train, dsl_adam;
  VkDescriptorSet ds_train, ds_adam;
  int step;
} NrcState;

static NrcState g_nrc;

/* Forward declarations implemented in main.c */
static VkBuf vk_mkbuf(VkDeviceSize sz, int host);
static void vk_upload(VkBuf *dst, const void *src, VkDeviceSize sz);
static void vk_zero(VkBuf *dst);
static VkCommandBuffer vk_oneshot_begin(void);
static void vk_oneshot_end(VkCommandBuffer c);
static void vk_barrier_all(VkCommandBuffer c);
static void vk_barrier_compute(VkCommandBuffer c);
static VkShaderModule vk_compile_stage(int stage_id, const char *dev_file, int use_common, int use_nrc, const char *defs);

static void nrc_conv_16(VkCommandBuffer c, int init_from_w32) {
  NrcState *N = &g_nrc;
  VkConvertCooperativeVectorMatrixInfoNV ci[2 * NRC_NL];
  size_t sz[2 * NRC_NL];
  for (int k = 0; k < 2 * NRC_NL; k++) {
    int l = k % NRC_NL;
    VkBuf *src = (init_from_w32 || k < NRC_NL) ? &N->w32 : &N->e32;
    VkBuf *dst = k < NRC_NL ? &N->w16 : &N->w16e;
    sz[k] = N->sz16[l];
    memset(&ci[k], 0, sizeof ci[k]);
    ci[k].sType = VK_STRUCTURE_TYPE_CONVERT_COOPERATIVE_VECTOR_MATRIX_INFO_NV;
    ci[k].srcSize = N->sz32[l]; ci[k].srcData.deviceAddress = src->addr + N->off32[l];
    ci[k].pDstSize = &sz[k];    ci[k].dstData.deviceAddress = dst->addr + N->off16[l];
    ci[k].srcComponentType = VK_COMPONENT_TYPE_FLOAT32_KHR;
    ci[k].dstComponentType = VK_COMPONENT_TYPE_FLOAT16_KHR;
    ci[k].numRows = (uint32_t)nrc_rows[l]; ci[k].numColumns = (uint32_t)nrc_cols[l];
    ci[k].srcLayout = ci[k].dstLayout = VK_COOPERATIVE_VECTOR_MATRIX_LAYOUT_TRAINING_OPTIMAL_NV;
  }
  vkCmdConvertCooperativeVectorMatrixNV(c, 2 * NRC_NL, ci);
}

static size_t nrc_query_opt_size(VkDevice dev, int l, VkComponentTypeKHR t) {
  size_t sz = 0;
  VkConvertCooperativeVectorMatrixInfoNV ci = { VK_STRUCTURE_TYPE_CONVERT_COOPERATIVE_VECTOR_MATRIX_INFO_NV };
  ci.srcComponentType = VK_COMPONENT_TYPE_FLOAT32_KHR;
  ci.dstComponentType = t;
  ci.numRows = (uint32_t)nrc_rows[l];
  ci.numColumns = (uint32_t)nrc_cols[l];
  ci.srcLayout = VK_COOPERATIVE_VECTOR_MATRIX_LAYOUT_ROW_MAJOR_NV;
  ci.srcStride = 4 * (size_t)nrc_cols[l];
  ci.dstLayout = VK_COOPERATIVE_VECTOR_MATRIX_LAYOUT_TRAINING_OPTIMAL_NV;
  ci.pDstSize = &sz;
  VCK(vkConvertCooperativeVectorMatrixNV(dev, &ci));
  return sz;
}

static void nrc_init(VkDevice dev, VkDescriptorPool dpool, int enable_nrc) {
  NrcState *N = &g_nrc;
  memset(N, 0, sizeof *N);
  N->enabled = enable_nrc && (vkConvertCooperativeVectorMatrixNV != 0);

  if (!N->enabled) {
    /* Allocate tiny dummy buffers so unified descriptor bindings 23..26 remain valid */
    N->w16e = vk_mkbuf(4096, 0); vk_zero(&N->w16e);
    N->b16e = vk_mkbuf(1024, 0); vk_zero(&N->b16e);
    N->sf   = vk_mkbuf(4096, 0); vk_zero(&N->sf);
    N->st   = vk_mkbuf(4096, 0); vk_zero(&N->st);
    return;
  }

  uint32_t o16 = 0, o32 = 0;
  for (int l = 0; l < NRC_NL; l++) {
    N->sz16[l] = (uint32_t)nrc_query_opt_size(dev, l, VK_COMPONENT_TYPE_FLOAT16_KHR);
    N->sz32[l] = (uint32_t)nrc_query_opt_size(dev, l, VK_COMPONENT_TYPE_FLOAT32_KHR);
    N->off16[l] = o16; N->off32[l] = o32;
    o16 = (o16 + N->sz16[l] + 63u) & ~63u;
    o32 = (o32 + N->sz32[l] + 63u) & ~63u;
  }
  N->tot16 = o16; N->tot32 = o32; N->n32 = o32 / 4;

  /* He-uniform random initialization on host -> fp32 training-optimal layout */
  unsigned char *w = (unsigned char *)calloc(1, N->tot32);
  uint32_t rng = 0x2468ACE1u;
  for (int l = 0; l < NRC_NL; l++) {
    int R = nrc_rows[l], C = nrc_cols[l];
    float *rm = (float *)malloc(4 * (size_t)R * C);
    float a = sqrtf(6.0f / (float)C) * (l == NRC_NL - 1 ? 0.12f : 1.0f);
    for (int i = 0; i < R * C; i++) {
      rng = rng * 1664525u + 1013904223u;
      rm[i] = a * ((float)(rng >> 8) * (2.0f / 16777216.0f) - 1.0f);
    }
    size_t sz = N->sz32[l];
    VkConvertCooperativeVectorMatrixInfoNV ci = { VK_STRUCTURE_TYPE_CONVERT_COOPERATIVE_VECTOR_MATRIX_INFO_NV };
    ci.srcSize = 4 * (size_t)R * C; ci.srcData.hostAddress = rm;
    ci.pDstSize = &sz; ci.dstData.hostAddress = w + N->off32[l];
    ci.srcComponentType = VK_COMPONENT_TYPE_FLOAT32_KHR;
    ci.dstComponentType = VK_COMPONENT_TYPE_FLOAT32_KHR;
    ci.numRows = (uint32_t)R; ci.numColumns = (uint32_t)C;
    ci.srcLayout = VK_COOPERATIVE_VECTOR_MATRIX_LAYOUT_ROW_MAJOR_NV;
    ci.srcStride = 4 * (size_t)C;
    ci.dstLayout = VK_COOPERATIVE_VECTOR_MATRIX_LAYOUT_TRAINING_OPTIMAL_NV;
    VCK(vkConvertCooperativeVectorMatrixNV(dev, &ci));
    free(rm);
  }

  N->w32  = vk_mkbuf(N->tot32, 0); vk_upload(&N->w32, w, N->tot32);
  N->e32  = vk_mkbuf(N->tot32, 0); vk_upload(&N->e32, w, N->tot32);
  // === [OWNER: fluid-magma-specialist] ===
  /* Retain clean He-uniform fp32 initialization + allocate 7 per-act converged weight snapshot banks (~1.5 MiB VRAM!) */
  N->init_w32 = vk_mkbuf(N->tot32, 0); vk_upload(&N->init_w32, w, N->tot32);
  N->active_snap_act = -1;
  N->snap_stride32   = (uint32_t)((N->tot32 + 255u) & ~255u);
  N->snap_stride16   = (uint32_t)((N->tot16 + 255u) & ~255u);
  N->snap_stride_bf  = 320u * 4u;
  N->snap_stride_b16 = 1024u;
  N->snap_w32  = vk_mkbuf((VkDeviceSize)N->snap_stride32   * NRC_SNAP_ACTS, 0); vk_zero(&N->snap_w32);
  N->snap_e32  = vk_mkbuf((VkDeviceSize)N->snap_stride32   * NRC_SNAP_ACTS, 0); vk_zero(&N->snap_e32);
  N->snap_w16  = vk_mkbuf((VkDeviceSize)N->snap_stride16   * NRC_SNAP_ACTS, 0); vk_zero(&N->snap_w16);
  N->snap_w16e = vk_mkbuf((VkDeviceSize)N->snap_stride16   * NRC_SNAP_ACTS, 0); vk_zero(&N->snap_w16e);
  N->snap_bw   = vk_mkbuf((VkDeviceSize)N->snap_stride_bf  * NRC_SNAP_ACTS, 0); vk_zero(&N->snap_bw);
  N->snap_be   = vk_mkbuf((VkDeviceSize)N->snap_stride_bf  * NRC_SNAP_ACTS, 0); vk_zero(&N->snap_be);
  N->snap_b16  = vk_mkbuf((VkDeviceSize)N->snap_stride_b16 * NRC_SNAP_ACTS, 0); vk_zero(&N->snap_b16);
  N->snap_b16e = vk_mkbuf((VkDeviceSize)N->snap_stride_b16 * NRC_SNAP_ACTS, 0); vk_zero(&N->snap_b16e);
  N->snap_vram_mb = (double)(N->init_w32.sz + N->snap_w32.sz + N->snap_e32.sz + N->snap_w16.sz + N->snap_w16e.sz
                           + N->snap_bw.sz + N->snap_be.sz + N->snap_b16.sz + N->snap_b16e.sz) / (1024.0 * 1024.0);
  // === [/OWNER: fluid-magma-specialist] ===
  free(w);

  N->m32  = vk_mkbuf(N->tot32, 0); vk_zero(&N->m32);
  N->v32  = vk_mkbuf(N->tot32, 0); vk_zero(&N->v32);
  N->g32  = vk_mkbuf(N->tot32, 0); vk_zero(&N->g32);
  N->w16  = vk_mkbuf(N->tot16, 0); vk_zero(&N->w16);
  N->w16e = vk_mkbuf(N->tot16, 0); vk_zero(&N->w16e);

  N->b16  = vk_mkbuf(1024, 0); vk_zero(&N->b16);
  N->b16e = vk_mkbuf(1024, 0); vk_zero(&N->b16e);
  N->bw   = vk_mkbuf(320 * 4, 0); vk_zero(&N->bw);
  N->bm   = vk_mkbuf(320 * 4, 0); vk_zero(&N->bm);
  N->bv   = vk_mkbuf(320 * 4, 0); vk_zero(&N->bv);
  N->bg   = vk_mkbuf(320 * 4, 0); vk_zero(&N->bg);
  N->be   = vk_mkbuf(320 * 4, 0); vk_zero(&N->be);

  N->sf   = vk_mkbuf((size_t)NRC_MAXS * 128, 0); vk_zero(&N->sf);
  N->st   = vk_mkbuf((size_t)NRC_MAXS * 16, 0);  vk_zero(&N->st);

  /* Initial fp32 -> fp16 training-optimal weight conversion on device */
  {
    VkCommandBuffer c = vk_oneshot_begin();
    vk_barrier_all(c);
    nrc_conv_16(c, 1);
    vk_barrier_all(c);
    vk_oneshot_end(c);
  }

  /* Create nrc_train (6 storage buffers, 48B push) and nrc_adam (12 storage buffers, 36B push) */
  {
    VkDescriptorSetLayoutBinding b6[6], b12[12];
    for (int i = 0; i < 6; i++)  b6[i]  = (VkDescriptorSetLayoutBinding){ (uint32_t)i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, 0 };
    for (int i = 0; i < 12; i++) b12[i] = (VkDescriptorSetLayoutBinding){ (uint32_t)i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, 0 };

    VkDescriptorSetLayoutCreateInfo dli6  = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, 6, b6 };
    VkDescriptorSetLayoutCreateInfo dli12 = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, 12, b12 };
    VCK(vkCreateDescriptorSetLayout(dev, &dli6, 0, &N->dsl_train));
    VCK(vkCreateDescriptorSetLayout(dev, &dli12, 0, &N->dsl_adam));

    VkPushConstantRange pr6  = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 48 };
    VkPushConstantRange pr12 = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 36 };
    VkPipelineLayoutCreateInfo pli6  = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0, 0, 1, &N->dsl_train, 1, &pr6 };
    VkPipelineLayoutCreateInfo pli12 = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0, 0, 1, &N->dsl_adam, 1, &pr12 };
    VCK(vkCreatePipelineLayout(dev, &pli6, 0, &N->pl_train));
    VCK(vkCreatePipelineLayout(dev, &pli12, 0, &N->pl_adam));

    VkShaderModule sm_t = vk_compile_stage(9  /* SH_NRC_TRAIN */, "nrc_train.comp", 0, 0, "#extension GL_NV_cooperative_vector : require\n");
    VkShaderModule sm_a = vk_compile_stage(10 /* SH_NRC_ADAM */,  "nrc_adam.comp",  0, 0, 0);

    VkComputePipelineCreateInfo ci[2] = {
      { VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, 0, 0,
        { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, 0, 0, VK_SHADER_STAGE_COMPUTE_BIT, sm_t, "main", 0 }, N->pl_train, 0, -1 },
      { VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, 0, 0,
        { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, 0, 0, VK_SHADER_STAGE_COMPUTE_BIT, sm_a, "main", 0 }, N->pl_adam, 0, -1 }
    };
    VkPipeline ps[2];
    VCK(vkCreateComputePipelines(dev, 0, 2, ci, 0, ps));
    N->p_train = ps[0]; N->p_adam = ps[1];
    vkDestroyShaderModule(dev, sm_t, 0);
    vkDestroyShaderModule(dev, sm_a, 0);

    VkDescriptorSetLayout dls[2] = { N->dsl_train, N->dsl_adam };
    VkDescriptorSet ds[2];
    VkDescriptorSetAllocateInfo dai = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, dpool, 2, dls };
    VCK(vkAllocateDescriptorSets(dev, &dai, ds));
    N->ds_train = ds[0]; N->ds_adam = ds[1];

    VkBuf *bt[6]  = { &N->w16, &N->b16, &N->g32, &N->bg, &N->sf, &N->st };
    VkBuf *ba[12] = { &N->w32, &N->m32, &N->v32, &N->g32, &N->bw, &N->bm, &N->bv, &N->bg, &N->b16, &N->e32, &N->be, &N->b16e };
    VkDescriptorBufferInfo bi[12]; VkWriteDescriptorSet wds[12];
    for (int i = 0; i < 6; i++) {
      bi[i] = (VkDescriptorBufferInfo){ bt[i]->b, 0, VK_WHOLE_SIZE };
      wds[i] = (VkWriteDescriptorSet){ VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, N->ds_train, (uint32_t)i, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 0, &bi[i], 0 };
    }
    vkUpdateDescriptorSets(dev, 6, wds, 0, 0);
    for (int i = 0; i < 12; i++) {
      bi[i] = (VkDescriptorBufferInfo){ ba[i]->b, 0, VK_WHOLE_SIZE };
      wds[i] = (VkWriteDescriptorSet){ VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, N->ds_adam, (uint32_t)i, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 0, &bi[i], 0 };
    }
    vkUpdateDescriptorSets(dev, 12, wds, 0, 0);
  }
}

static void nrc_record_step(VkCommandBuffer c, uint32_t nslots) {
  NrcState *N = &g_nrc;
  if (!N->enabled || nslots == 0) return;
  if (nslots > NRC_MAXS) nslots = NRC_MAXS;

  struct { uint32_t off16[5]; uint32_t n; uint32_t off32[5]; float scale; } tp;
  memcpy(tp.off16, N->off16, sizeof tp.off16);
  memcpy(tp.off32, N->off32, sizeof tp.off32);
  tp.n = nslots;
  tp.scale = 32.0f / 8192.0f;

  vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, N->p_train);
  vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, N->pl_train, 0, 1, &N->ds_train, 0, 0);
  vkCmdPushConstants(c, N->pl_train, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof tp, &tp);
  vkCmdDispatch(c, (nslots + 63u) / 64u, 1, 1);
  vk_barrier_compute(c);

  N->step++;
  const float b1 = 0.9f, b2 = 0.99f;
  struct { uint32_t nw; float lr, b1, b2, eps, c1, c2, inv_scale, ema; } ap = {
    N->n32, 6e-4f, b1, b2, 1e-8f,
    1.0f / (1.0f - powf(b1, (float)N->step)),
    1.0f / (1.0f - powf(b2, (float)N->step)),
    1.0f / 32.0f,
    fmaxf(0.06f, 1.0f / (float)N->step)
  };
  vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, N->p_adam);
  vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, N->pl_adam, 0, 1, &N->ds_adam, 0, 0);
  vkCmdPushConstants(c, N->pl_adam, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof ap, &ap);
  vkCmdDispatch(c, (N->n32 + 255u) / 256u, 1, 1);
  vk_barrier_all(c);

  nrc_conv_16(c, 0);
  vk_barrier_all(c);
}

// === [OWNER: fluid-magma-specialist] ===
/* Reset live NRC weights & Adam optimizer cleanly back to He-uniform init (used between per-act pre-warm bursts) */
static void nrc_reset_to_init(void) {
  NrcState *N = &g_nrc;
  if (!N->enabled) return;
  VkCommandBuffer c = vk_oneshot_begin();
  VkBufferCopy r32 = { 0, 0, N->tot32 };
  vkCmdCopyBuffer(c, N->init_w32.b, N->w32.b, 1, &r32);
  vkCmdCopyBuffer(c, N->init_w32.b, N->e32.b, 1, &r32);
  vkCmdFillBuffer(c, N->m32.b,  0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->v32.b,  0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->g32.b,  0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->bw.b,   0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->be.b,   0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->bm.b,   0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->bv.b,   0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->bg.b,   0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->b16.b,  0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->b16e.b, 0, VK_WHOLE_SIZE, 0);
  vk_barrier_all(c);
  nrc_conv_16(c, 1);
  vk_barrier_all(c);
  vk_oneshot_end(c);
  N->step = 0;
  N->active_snap_act = -1;
}

/* Save current converged NRC weights (fp32 master + EMA + fp16 Tensor Core layouts) into act slot [0..6] */
static void nrc_save_act_snapshot(int act) {
  NrcState *N = &g_nrc;
  if (!N->enabled || act < 0 || act >= NRC_SNAP_ACTS) return;
  VkCommandBuffer c = vk_oneshot_begin();
  VkDeviceSize o32  = (VkDeviceSize)act * N->snap_stride32;
  VkDeviceSize o16  = (VkDeviceSize)act * N->snap_stride16;
  VkDeviceSize obf  = (VkDeviceSize)act * N->snap_stride_bf;
  VkDeviceSize ob16 = (VkDeviceSize)act * N->snap_stride_b16;
  VkBufferCopy r32  = { 0, o32,  N->tot32 };
  VkBufferCopy r16  = { 0, o16,  N->tot16 };
  VkBufferCopy rbf  = { 0, obf,  N->snap_stride_bf };
  VkBufferCopy rb16 = { 0, ob16, N->snap_stride_b16 };
  vkCmdCopyBuffer(c, N->w32.b,  N->snap_w32.b,  1, &r32);
  vkCmdCopyBuffer(c, N->e32.b,  N->snap_e32.b,  1, &r32);
  vkCmdCopyBuffer(c, N->w16.b,  N->snap_w16.b,  1, &r16);
  vkCmdCopyBuffer(c, N->w16e.b, N->snap_w16e.b, 1, &r16);
  vkCmdCopyBuffer(c, N->bw.b,   N->snap_bw.b,   1, &rbf);
  vkCmdCopyBuffer(c, N->be.b,   N->snap_be.b,   1, &rbf);
  vkCmdCopyBuffer(c, N->b16.b,  N->snap_b16.b,  1, &rb16);
  vkCmdCopyBuffer(c, N->b16e.b, N->snap_b16e.b, 1, &rb16);
  vk_barrier_all(c);
  vk_oneshot_end(c);
  N->snap_ready[act] = 1;
  N->active_snap_act = act;
}

/* Instant (~0.005 ms) GPU-side per-act snapshot restore on act cuts or --shot jumps -> 100% converged GI on frame 0! */
static void nrc_record_restore_act(VkCommandBuffer c, int act) {
  NrcState *N = &g_nrc;
  if (!N->enabled || act < 0 || act >= NRC_SNAP_ACTS || !N->snap_ready[act]) return;
  VkDeviceSize o32  = (VkDeviceSize)act * N->snap_stride32;
  VkDeviceSize o16  = (VkDeviceSize)act * N->snap_stride16;
  VkDeviceSize obf  = (VkDeviceSize)act * N->snap_stride_bf;
  VkDeviceSize ob16 = (VkDeviceSize)act * N->snap_stride_b16;
  VkBufferCopy r32  = { o32,  0, N->tot32 };
  VkBufferCopy r16  = { o16,  0, N->tot16 };
  VkBufferCopy rbf  = { obf,  0, N->snap_stride_bf };
  VkBufferCopy rb16 = { ob16, 0, N->snap_stride_b16 };
  vkCmdCopyBuffer(c, N->snap_w32.b,  N->w32.b,  1, &r32);
  vkCmdCopyBuffer(c, N->snap_e32.b,  N->e32.b,  1, &r32);
  vkCmdCopyBuffer(c, N->snap_w16.b,  N->w16.b,  1, &r16);
  vkCmdCopyBuffer(c, N->snap_w16e.b, N->w16e.b, 1, &r16);
  vkCmdCopyBuffer(c, N->snap_bw.b,   N->bw.b,   1, &rbf);
  vkCmdCopyBuffer(c, N->snap_be.b,   N->be.b,   1, &rbf);
  vkCmdCopyBuffer(c, N->snap_b16.b,  N->b16.b,  1, &rb16);
  vkCmdCopyBuffer(c, N->snap_b16e.b, N->b16e.b, 1, &rb16);
  /* Clear Adam moments & grads cleanly so previous act's momentum never perturbs the new act */
  vkCmdFillBuffer(c, N->m32.b, 0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->v32.b, 0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->g32.b, 0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->bm.b,  0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->bv.b,  0, VK_WHOLE_SIZE, 0);
  vkCmdFillBuffer(c, N->bg.b,  0, VK_WHOLE_SIZE, 0);
  vk_barrier_all(c);
  N->step = 16; /* smooth steady-state EMA right from frame 0 of the new act! */
  N->active_snap_act = act;
}
// === [/OWNER: fluid-magma-specialist] ===
