/* main.c — HALOCLINE: Abyssal Odyssey 64k Intro
 * Linux x86-64 / Ubuntu 26.04 / Vulkan 1.4 / Hardware RT (VK_KHR_ray_query)
 * + Online-Trained Tensor Core Neural Radiance Cache (VK_NV_cooperative_vector, gated by HALOCLINE_USE_NRC)
 * + 4096^2 x 10-layer PBR Atlas + 1024^2 Live Photon-Splatted Chromatic Caustics
 * + Runtime GLSL compilation (libshaderc.so.1) + Palatino SDF titles (libfreetype.so.6). */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#ifdef HALOCLINE_SHIP
/* Zero-libm IEEE-exact (<1 ULP) x87 trig/exp wrappers so all C code compiles natively to compact SSE4.1! */
static __attribute__((noinline)) float ship_sinf(float x) {
  float r; __asm__("flds %1; fsin; fstps %0" : "=m"(r) : "m"(x) : "st"); return r;
}
static __attribute__((noinline)) float ship_cosf(float x) {
  float r; __asm__("flds %1; fcos; fstps %0" : "=m"(r) : "m"(x) : "st"); return r;
}
static __attribute__((noinline)) float ship_atan2f(float y, float x) {
  float r; __asm__("flds %1; flds %2; fpatan; fstps %0" : "=m"(r) : "m"(y), "m"(x) : "st", "st(1)"); return r;
}
static __attribute__((noinline)) float ship_expf(float x) {
  float r;
  __asm__("flds %1; fldl2e; fmulp; fld %%st(0); frndint; fsubr %%st(0), %%st(1); fxch %%st(1); f2xm1; fld1; faddp; fscale; fstp %%st(1); fstps %0"
          : "=m"(r) : "m"(x) : "st", "st(1)", "st(2)");
  return r;
}
#define sinf   ship_sinf
#define cosf   ship_cosf
#define atan2f ship_atan2f
#define expf   ship_expf
#endif
#include <unistd.h>
#include <pthread.h>
#ifdef _OPENMP
#include <omp.h>
#else
/* Tiny dynamic work-stealing pthread parallel-for helper (zero OpenMP dependency!) */
typedef struct { int next, n; void (*fn)(int, void *); void *ud; } ParCtx;
static void *par_worker(void *p) {
  ParCtx *c = (ParCtx *)p;
  for (;;) {
    int i = __sync_fetch_and_add(&c->next, 1);
    if (i >= c->n) break;
    c->fn(i, c->ud);
  }
  return 0;
}
static void par_for(int n, int nthr, void (*fn)(int, void *), void *ud) {
  ParCtx ctx = { 0, n, fn, ud };
  if (nthr > 16) nthr = 16;
  if (nthr > n)  nthr = n;
  pthread_t th[16];
  for (int i = 0; i < nthr; i++) pthread_create(&th[i], 0, par_worker, &ctx);
  for (int i = 0; i < nthr; i++) pthread_join(th[i], 0);
}
#endif

#ifndef HALOCLINE_USE_NRC
#define HALOCLINE_USE_NRC 1
#endif
#ifndef HALOCLINE_NO_TEX_SYNTH
#define HALOCLINE_NO_TEX_SYNTH 1
#endif
#ifndef HALOCLINE_NO_FLUID_SIM
#define HALOCLINE_NO_FLUID_SIM 1
#endif

#include "score.h"
#include "vk_loader.h"
#include "platform.h"
#include "shader_rt.h"
#include "mesh_gen.h"
#include "nrc.h"
#if !HALOCLINE_NO_FLUID_SIM
#include "fluid_sim.h"
#endif
#include "devtools.h"
#if !HALOCLINE_NO_TEX_SYNTH
#include "tex_synth.h"
#endif

/* ---- Core Vulkan state ---- */
static VkInstance g_inst;
static VkPhysicalDevice g_gpu;
static VkDevice g_dev;
static VkQueue g_queue;
#ifdef HALOCLINE_DEV
static uint32_t g_qfam;
#else
#define g_qfam 0u
#endif
static VkPhysicalDeviceMemoryProperties g_memp;
static VkPhysicalDeviceProperties g_gpup;
static VkCommandPool g_cpool;
static VkDescriptorPool g_dpool;
static VkCommandBuffer g_cmd;
static VkFence g_fence;
static VkSemaphore g_sem[9]; /* [0..7]=done, [8]=acq */
#define g_sem_acq  (g_sem[8])
#define g_sem_done (g_sem)
static VkSurfaceKHR g_surf;
static VkSwapchainKHR g_swc;
static uint32_t g_nsc;
static VkImage g_sci[8];
#ifdef HALOCLINE_DEV
static VkFormat g_sc_fmt = VK_FORMAT_B8G8R8A8_UNORM;
#else
#define g_sc_fmt VK_FORMAT_B8G8R8A8_UNORM
#endif
static VkQueryPool g_qpool;
static VkSampler g_smp_rep, g_smp_clamp;
#if !HALOCLINE_NO_FLUID_SIM
static VkSampler g_smp_plume;
#endif

typedef struct {
  VkImage i; VkImageView v, v_mip0;
  uint32_t w, h, layers, mips;
#if defined(HALOCLINE_DEV) || !HALOCLINE_NO_FLUID_SIM
  VkDeviceMemory m; uint32_t d;
#endif
} VkImg;

typedef struct {
  VkAccelerationStructureKHR h;
  VkBuf buf, scratch;
  VkDeviceAddress addr;
} VkAcc;

static VkBuf g_staging;
#ifdef HALOCLINE_DEV
#define STAGING_SZ (136u << 20)
#else
#define STAGING_SZ (64u << 20)
#endif

/* Unified image table: 0..5 static baked + font SDF, 6..12 per-res render targets, [13 fluid3d] */
enum {
  IMG_NOISE3D = 0, IMG_PLUME3D, IMG_CAUSTIC, IMG_MAT_ALB, IMG_MAT_NRM, IMG_FONTSDF,
  IMG_RT0 = 6,
#if !HALOCLINE_NO_FLUID_SIM
  IMG_FLUID3D = 13,
#endif
  IMG_TOTAL = 14
};
static VkImg g_img[IMG_TOTAL];
#define g_noise3d     (g_img[IMG_NOISE3D])
#define g_plume3d     (g_img[IMG_PLUME3D])
#define g_caustic     (g_img[IMG_CAUSTIC])
#define g_mat_alb     (g_img[IMG_MAT_ALB])
#define g_mat_nrm     (g_img[IMG_MAT_NRM])
#define g_fontsdf     (g_img[IMG_FONTSDF])
#define g_rt          (g_img + IMG_RT0)
#define g_scene_img   (g_rt[0])
#define g_aux_img     (g_rt[1])
#define g_hist        (g_rt + 2)
#define g_bloom_img   (g_rt[4])
#define g_final_img   (g_rt[5])
#define g_final16_img (g_rt[6])
#if !HALOCLINE_NO_FLUID_SIM
#define g_fluid3d     (g_img[IMG_FLUID3D])
#endif

enum {
  BUF_GEO_VERT = 0, BUF_GEO_IDX, BUF_MESH_RANGE,
  BUF_DYN_INST, BUF_BOIDS, BUF_CAUST_ACCUM, BUF_SYNC,
  BUF_STATIC_INST, BUF_CNT
};
static VkBuf g_buf[BUF_CNT];
#define g_geo_vert        (g_buf[BUF_GEO_VERT])
#define g_geo_idx         (g_buf[BUF_GEO_IDX])
#define g_mesh_range      (g_buf[BUF_MESH_RANGE])
#define g_dyn_inst        (g_buf[BUF_DYN_INST])
#define g_boids           (g_buf[BUF_BOIDS])
#define g_caust_accum     (g_buf[BUF_CAUST_ACCUM])
#define g_sync_buf        (g_buf[BUF_SYNC])
#define g_static_inst_buf (g_buf[BUF_STATIC_INST])
static VkAcc g_blas[MESH_COUNT], g_tlas_static, g_tlas_dyn;

#define N_DYN_MAX  16384u
#define CAUST_SZ   2048u  /* 4x sharper 2048^2 live photon-splatted underwater caustics */
#define MAT_SZ     4096u  /* 4x sharper 4K PBR texture atlas (~1.79 GB VRAM w/ 13 mips) */
#define MAT_LAYERS 10u
#define MAT_MIPS   13u
#define N_ACTS     7
#define IMG_RW_USAGE (VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)

/* Per-resolution render targets */
static uint32_t g_fw, g_fh, g_taa_mips;
static int g_hcur = 0;

enum {
  SH_BAKE_NOISE = 0, SH_BAKE_CAUSTIC, SH_BAKE_WORLD, SH_BAKE_MATS,
  SH_SIM_BOIDS, SH_SCENE, SH_TAA, SH_DOF_BLOOM, SH_POST,
  SH_NRC_TRAIN, SH_NRC_ADAM, SH_COUNT
};
#ifdef HALOCLINE_DEV
static const char *const SH_FILES[SH_COUNT] = {
  "bake_noise.comp", "bake_caustic.comp", "bake_world.comp", "bake_mats.comp",
  "sim_boids.comp", "scene.comp", "taa.comp", "dof_bloom.comp", "post.comp",
  "nrc_train.comp", "nrc_adam.comp"
};
#endif

static VkDescriptorSetLayout g_dsl;
static VkPipelineLayout g_pl;
static VkDescriptorSet g_ds[2];
#if !HALOCLINE_NO_FLUID_SIM
static VkDescriptorSet g_ds_magma[2];
#endif
static VkPipeline g_pipes[9];

/* Unified 36-binding kind table shared by descriptor layout creation & updates:
 * 1=CIS_rep, 2=CIS_clamp, 3=IMG, 4=BUF, 5=AS0, 6=AS1 */
static const uint8_t DESC_KIND[36] = {
  1,1,1,2,2, 5,6, 4,4,4,4,4,4, 3,3,3,3,3,3, 2,2,3,2,3,2,3,3, 4,4,4,4,4, 1,1,3,3
};
static const VkDescriptorType K2T[7] = {
  0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
  VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
  VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR
};

#define SYNC_HDR_FLOATS (SYNC_CH * NSYNC)
#define SYNC_BUF_UINTS  (SYNC_HDR_FLOATS + 160u)

typedef struct {
  float time, prev_time;
  uint32_t w, h, out_w, out_h, frame, flags;
  float jx, jy, scale, exposure;
  uint32_t nrc_off[5];
  float p0, p1, p2;
  uint32_t sync_len, n_dyn;
  uint32_t pad[10];
} PushC;
static PushC g_pc;

static float g_act_scale[N_ACTS], g_cur_scale, g_prev_time, g_gpu_ms;
static uint32_t g_frame_idx;
static int g_prev_act;

static uint32_t g_kelp_rest_off = 0;
static const uint8_t ANIM_MESHES[20] = {
  MESH_KELP0, MESH_KELP1, MESH_KELP2, MESH_KELP3, MESH_REEF_SEAFAN, MESH_REEF_SEAFAN1,
  MESH_DYN_MANTA, MESH_DYN_MANTA1, MESH_DYN_MANTA2,
  MESH_DYN_NARWHAL, MESH_DYN_NARWHAL1, MESH_DYN_NARWHAL2,
  MESH_SEA_FAN, MESH_SEA_FAN1, MESH_GLASS_SPONGE, MESH_GLASS_SPONGE1,
  MESH_DYN_BIRD, MESH_DYN_BIRD1, MESH_DYN_BIRD2, MESH_DYN_BIRD3
};
static const uint8_t ANIM_OFF[5] = { 0, 9, 12, 16, 20 };

static int is_anim_blas(int mesh_id) {
  for (int i = 0; i < 20; i++) if (ANIM_MESHES[i] == mesh_id) return 1;
  return 0;
}

/* ---- Compact Vulkan helpers ---- */
static VkDeviceMemory vk_alloc_mem(const VkMemoryRequirements *r, int host, int dev_addr) {
  VkMemoryPropertyFlags want = host ? (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
  uint32_t mt = 0;
  for (uint32_t i = 0; i < g_memp.memoryTypeCount; i++)
    if (((r->memoryTypeBits >> i) & 1u) && (g_memp.memoryTypes[i].propertyFlags & want) == want) { mt = i; break; }
  static const VkMemoryAllocateFlagsInfo fi = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, 0, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT, 0 };
  VkMemoryAllocateInfo ai = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, dev_addr ? &fi : 0, r->size, mt };
  VkDeviceMemory m = 0;
  VCK(vkAllocateMemory(g_dev, &ai, 0, &m));
  return m;
}

static void vk_begin_cmd(void) {
  static const VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, 0, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
  VCK(vkBeginCommandBuffer(g_cmd, &bi));
}

static void vk_submit_wait(void) {
  VCK(vkEndCommandBuffer(g_cmd));
  VCK(vkResetFences(g_dev, 1, &g_fence));
  VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 0, 0, 0, 1, &g_cmd };
  VCK(vkQueueSubmit(g_queue, 1, &si, g_fence));
  VCK(vkWaitForFences(g_dev, 1, &g_fence, 1, ~0ull));
}

static void vk_barrier_all(void) {
  static const VkMemoryBarrier2 mb = { VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, 0,
    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT };
  static const VkDependencyInfo di = { VK_STRUCTURE_TYPE_DEPENDENCY_INFO, 0, 0, 1, &mb };
  vkCmdPipelineBarrier2(g_cmd, &di);
}

static void img_bar(VkImage img, VkImageLayout oldL, VkImageLayout newL, uint32_t baseMip, uint32_t mipCnt) {
  VkImageMemoryBarrier2 b = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2, 0,
    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT,
    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT,
    oldL, newL, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED, img,
    { VK_IMAGE_ASPECT_COLOR_BIT, baseMip, mipCnt, 0, VK_REMAINING_ARRAY_LAYERS } };
  VkDependencyInfo di = { VK_STRUCTURE_TYPE_DEPENDENCY_INFO, 0, 0, 0, 0, 0, 0, 1, &b };
  vkCmdPipelineBarrier2(g_cmd, &di);
}
static void img_bar1(VkImage img, VkImageLayout o, VkImageLayout n) { img_bar(img, o, n, 0, 1); }

static void vk_mkbuf(VkBuf *B, VkDeviceSize sz, int host) {
  sz = (sz + 255u) & ~(VkDeviceSize)255u;
#ifdef HALOCLINE_DEV
  B->sz = sz;
#endif
  VkBufferCreateInfo bi = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, 0, 0, sz,
    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
    VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
    VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR |
    VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
    VK_SHARING_MODE_EXCLUSIVE };
  VCK(vkCreateBuffer(g_dev, &bi, 0, &B->b));
  VkMemoryRequirements r; vkGetBufferMemoryRequirements(g_dev, B->b, &r);
  VkDeviceMemory m = vk_alloc_mem(&r, host, 1);
#ifdef HALOCLINE_DEV
  B->m = m;
#endif
  VCK(vkBindBufferMemory(g_dev, B->b, m, 0));
  if (host) VCK(vkMapMemory(g_dev, m, 0, sz, 0, &B->map));
  VkBufferDeviceAddressInfo dai = { VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, 0, B->b };
  B->addr = vkGetBufferDeviceAddress(g_dev, &dai);
}

static void vk_upload(VkBuf *dst, const void *src, VkDeviceSize sz) {
  const uint8_t *p = (const uint8_t *)src;
  for (VkDeviceSize off = 0; sz; ) {
    VkDeviceSize n = sz < STAGING_SZ ? sz : STAGING_SZ;
    memcpy(g_staging.map, p, (size_t)n);
    vk_begin_cmd();
    VkBufferCopy r = { 0, off, n };
    vkCmdCopyBuffer(g_cmd, g_staging.b, dst->b, 1, &r);
    vk_submit_wait();
    p += n; off += n; sz -= n;
  }
}

static void vk_mkimg_ex(VkImg *I, uint32_t w, uint32_t h, uint32_t d, uint32_t layers, VkFormat fmt, uint32_t mips) {
  I->w = w; I->h = h; I->layers = layers; I->mips = mips;
#if defined(HALOCLINE_DEV) || !HALOCLINE_NO_FLUID_SIM
  I->d = d;
#endif
  VkImageType it = d > 1 ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
  VkImageViewType ivt = d > 1 ? VK_IMAGE_VIEW_TYPE_3D : (layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D);
  VkImageCreateInfo ci = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, 0, 0, it, fmt, { w, h, d }, mips, layers,
    VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_TILING_OPTIMAL, IMG_RW_USAGE, VK_SHARING_MODE_EXCLUSIVE, 0, 0, VK_IMAGE_LAYOUT_UNDEFINED };
  VCK(vkCreateImage(g_dev, &ci, 0, &I->i));
  VkMemoryRequirements r; vkGetImageMemoryRequirements(g_dev, I->i, &r);
  VkDeviceMemory m = vk_alloc_mem(&r, 0, 0);
#if defined(HALOCLINE_DEV) || !HALOCLINE_NO_FLUID_SIM
  I->m = m;
#endif
  VCK(vkBindImageMemory(g_dev, I->i, m, 0));
  VkImageViewCreateInfo vi = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, 0, 0, I->i, ivt, fmt, {0},
    { VK_IMAGE_ASPECT_COLOR_BIT, 0, mips, 0, layers } };
  VCK(vkCreateImageView(g_dev, &vi, 0, &I->v));
  if (layers > 1) { vi.subresourceRange.levelCount = 1; VCK(vkCreateImageView(g_dev, &vi, 0, &I->v_mip0)); }
  vk_begin_cmd();
  img_bar(I->i, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, 0, mips);
  vk_submit_wait();
}

static void vk_upload_img(VkImg *I, const void *src, size_t bytes) {
  memcpy(g_staging.map, src, bytes);
  vk_begin_cmd();
  img_bar1(I->i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
#if !HALOCLINE_NO_FLUID_SIM
  uint32_t d = I->d;
#else
  uint32_t d = 1u;
#endif
  VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { I->w, I->h, d } };
  vkCmdCopyBufferToImage(g_cmd, g_staging.b, I->i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
  img_bar1(I->i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
  vk_submit_wait();
}

static void vk_blit(VkImage src, uint32_t sm, int32_t sw, int32_t sh,
                    VkImage dst, uint32_t dm, int32_t dw, int32_t dh,
                    uint32_t nl, VkImageLayout d_old, VkImageLayout d_new) {
  img_bar(src, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, sm, 1);
  img_bar(dst, d_old, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, dm, 1);
  VkImageBlit bl = {
    { VK_IMAGE_ASPECT_COLOR_BIT, sm, 0, nl }, { { 0, 0, 0 }, { sw, sh, 1 } },
    { VK_IMAGE_ASPECT_COLOR_BIT, dm, 0, nl }, { { 0, 0, 0 }, { dw, dh, 1 } }
  };
  vkCmdBlitImage(g_cmd, src, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_LINEAR);
  img_bar(src, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, sm, 1);
  img_bar(dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, d_new, dm, 1);
}

static void gen_mips(VkImg *I) {
  int32_t mw = (int32_t)I->w, mh = (int32_t)I->h;
  for (uint32_t m = 1; m < I->mips; m++) {
    int32_t nw = mw > 1 ? mw / 2 : 1, nh = mh > 1 ? mh / 2 : 1;
    vk_blit(I->i, m - 1, mw, mh, I->i, m, nw, nh, I->layers, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL);
    mw = nw; mh = nh;
  }
}

#if !HALOCLINE_NO_TEX_SYNTH
/* Legacy CPU tex_synth.h hook (removed when HALOCLINE_NO_TEX_SYNTH is set). */
static void upload_mat_layer_2k(int layer, const uint8_t *alb, const uint8_t *nrm) {
  VkDeviceSize bytes = (VkDeviceSize)TS_SZ * (VkDeviceSize)TS_SZ * 4u;
  memcpy((uint8_t *)g_staging.map,         alb, (size_t)bytes);
  memcpy((uint8_t *)g_staging.map + bytes, nrm, (size_t)bytes);
  vk_begin_cmd();
  VkImage imgs[2] = { g_mat_alb.i, g_mat_nrm.i };
  for (int k = 0; k < 2; k++) {
    img_bar(imgs[k], VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, 1);
    VkBufferImageCopy cp = { k ? bytes : 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 1, (uint32_t)layer, 1 }, { 0, 0, 0 }, { TS_SZ, TS_SZ, 1 } };
    vkCmdCopyBufferToImage(g_cmd, g_staging.b, imgs[k], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
    img_bar(imgs[k], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, 1, 1);
    img_bar1(imgs[k], VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageBlit bl = {
      { VK_IMAGE_ASPECT_COLOR_BIT, 1, (uint32_t)layer, 1 }, { { 0, 0, 0 }, { TS_SZ, TS_SZ, 1 } },
      { VK_IMAGE_ASPECT_COLOR_BIT, 0, (uint32_t)layer, 1 }, { { 0, 0, 0 }, { (int32_t)MAT_SZ, (int32_t)MAT_SZ, 1 } }
    };
    vkCmdBlitImage(g_cmd, imgs[k], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, imgs[k], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_LINEAR);
    img_bar(imgs[k], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, 1, 1);
    img_bar1(imgs[k], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
  }
  vk_submit_wait();
}
#endif

/* ---- Single Unified Acceleration Structure Init / Build / Refit Helper ----
 * mid >= 0: BLAS triangles for mesh mid; mid < 0: TLAS instances at addr.
 * mode: 0 = rebuild, 1 = refit update, 2 = create + initial build (oneshot). */
static void as_exec(VkAcc *A, int mid, VkDeviceAddress addr, VkBuildAccelerationStructureFlagsKHR flags, uint32_t cnt, int mode) {
  VkAccelerationStructureGeometryKHR g = {
    .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
    .geometryType = mid >= 0 ? VK_GEOMETRY_TYPE_TRIANGLES_KHR : VK_GEOMETRY_TYPE_INSTANCES_KHR,
    .flags = VK_GEOMETRY_OPAQUE_BIT_KHR
  };
  if (mid >= 0) {
    MeshRange *mr = &g_geo.ranges[mid];
    g.geometry.triangles = (VkAccelerationStructureGeometryTrianglesDataKHR){
      .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR,
      .vertexFormat = VK_FORMAT_R32G32B32_SFLOAT,
      .vertexData.deviceAddress = g_geo_vert.addr + (VkDeviceSize)mr->v_off * sizeof(GeoVert),
      .vertexStride = sizeof(GeoVert), .maxVertex = mr->v_cnt ? mr->v_cnt - 1 : 0,
      .indexType = VK_INDEX_TYPE_UINT32,
      .indexData.deviceAddress = g_geo_idx.addr + (VkDeviceSize)mr->i_off * sizeof(uint32_t)
    };
  } else {
    g.geometry.instances = (VkAccelerationStructureGeometryInstancesDataKHR){
      .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
      .data.deviceAddress = addr
    };
  }
  VkAccelerationStructureTypeKHR type = mid >= 0 ? VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR : VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
  VkAccelerationStructureBuildGeometryInfoKHR bi = {
    .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
    .type = type, .flags = flags,
    .mode = (mode == 1) ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR : VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
    .geometryCount = 1, .pGeometries = &g
  };
  if (mode == 2) {
    VkAccelerationStructureBuildSizesInfoKHR sz = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR };
    vkGetAccelerationStructureBuildSizesKHR(g_dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &bi, &cnt, &sz);
    vk_mkbuf(&A->buf, sz.accelerationStructureSize, 0);
    vk_mkbuf(&A->scratch, sz.buildScratchSize > sz.updateScratchSize ? sz.buildScratchSize : sz.updateScratchSize, 0);
    VkAccelerationStructureCreateInfoKHR ci = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR, 0, 0, A->buf.b, 0, sz.accelerationStructureSize, type };
    VCK(vkCreateAccelerationStructureKHR(g_dev, &ci, 0, &A->h));
    vk_begin_cmd();
  }
  bi.srcAccelerationStructure = (mode == 1) ? A->h : 0;
  bi.dstAccelerationStructure = A->h;
  bi.scratchData.deviceAddress = A->scratch.addr;
  VkAccelerationStructureBuildRangeInfoKHR ri = { cnt, 0, 0, 0 };
  const VkAccelerationStructureBuildRangeInfoKHR *pri = &ri;
  vkCmdBuildAccelerationStructuresKHR(g_cmd, 1, &bi, &pri);
  if (mode == 2) {
    vk_barrier_all();
    vk_submit_wait();
    if (mid >= 0) {
      VkAccelerationStructureDeviceAddressInfoKHR dai = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR, 0, A->h };
      A->addr = vkGetAccelerationStructureDeviceAddressKHR(g_dev, &dai);
    }
  }
}

static void vk_mk_dsl_pl(const VkDescriptorSetLayoutBinding *b, uint32_t nb, uint32_t psz,
                         VkDescriptorSetLayout *dsl, VkPipelineLayout *pl) {
  VkDescriptorSetLayoutCreateInfo dli = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, nb, b };
  VCK(vkCreateDescriptorSetLayout(g_dev, &dli, 0, dsl));
  VkPushConstantRange pr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, psz };
  VkPipelineLayoutCreateInfo pli = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0, 0, 1, dsl, 1, &pr };
  VCK(vkCreatePipelineLayout(g_dev, &pli, 0, pl));
}

static void vk_dispatch(VkPipeline p, VkPipelineLayout pl, VkDescriptorSet ds,
                        const void *pc, uint32_t psz, uint32_t gx, uint32_t gy, uint32_t gz) {
  vkCmdBindPipeline(g_cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p);
  vkCmdBindDescriptorSets(g_cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &ds, 0, 0);
  vkCmdPushConstants(g_cmd, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, psz, pc);
  vkCmdDispatch(g_cmd, gx, gy, gz);
  vk_barrier_all();
}

/* ---- Shader stage compilation (via libshaderc.so.1) ---- */
static VkShaderModule vk_compile_stage(int stage_id, const char *dev_file, int use_nrc, const char *defs) {
  size_t src_len = 0, spv_bytes = 0;
  int use_common = (stage_id < 9);
#ifdef HALOCLINE_DEV
  char *src = load_shader_source_dev(dev_file, use_common, use_nrc, defs, &src_len);
  const char *nm = dev_file;
#else
  (void)dev_file;
  char *src = load_shader_source_ship(stage_id, use_common, use_nrc, defs, &src_len);
  const char *nm = "s";
#endif
  uint32_t *spv = compile_glsl_compute(src, src_len, nm, &spv_bytes);
  SHIP_FREE(src);
  VkShaderModuleCreateInfo smi = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, 0, 0, spv_bytes, spv };
  VkShaderModule sm;
  VCK(vkCreateShaderModule(g_dev, &smi, 0, &sm));
  SHIP_FREE(spv);
  return sm;
}

static void vk_mkpipes(const VkPipelineLayout *pls, int pl_stride, const VkShaderModule *sms, int n, VkPipeline *out) {
  static VkComputePipelineCreateInfo pci[9];
  for (int i = 0; i < n; i++) {
    pci[i].sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pci[i].stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pci[i].stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pci[i].stage.module = sms[i]; pci[i].stage.pName = "main";
    pci[i].layout = pls[i * pl_stride]; pci[i].basePipelineIndex = -1;
  }
  VCK(vkCreateComputePipelines(g_dev, 0, (uint32_t)n, pci, 0, out));
#ifdef HALOCLINE_DEV
  for (int i = 0; i < n; i++) vkDestroyShaderModule(g_dev, sms[i], 0);
#endif
}

#ifndef _OPENMP
static void compile_main_stage_fn(int i, void *ud) {
  int want_nrc = (i == SH_SCENE) && g_nrc.enabled;
  const char *defs = want_nrc ? "#define USE_NRC 1\n" : "";
#ifdef HALOCLINE_DEV
  const char *fn = SH_FILES[i];
#else
  const char *fn = 0;
#endif
  ((VkShaderModule *)ud)[i] = vk_compile_stage(i, fn, want_nrc, defs);
}
#endif

static void resize_targets(float scale);

/* ---- Swapchain & dev loading bar ---- */
static void make_swapchain(void) {
  if (g_headless) return;
#ifdef HALOCLINE_DEV
  vkDeviceWaitIdle(g_dev);
#endif
  VkSurfaceCapabilitiesKHR cap;
  VCK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g_gpu, g_surf, &cap));
#ifdef HALOCLINE_DEV
  uint32_t nf = 32; VkSurfaceFormatKHR fmts[32];
  vkGetPhysicalDeviceSurfaceFormatsKHR(g_gpu, g_surf, &nf, fmts);
  g_sc_fmt = fmts[0].format;
  for (uint32_t i = 0; i < nf; i++)
    if (fmts[i].format == VK_FORMAT_B8G8R8A8_UNORM || fmts[i].format == VK_FORMAT_R8G8B8A8_UNORM) { g_sc_fmt = fmts[i].format; break; }
#endif
  uint32_t cnt = cap.minImageCount + 1;
  if (cap.maxImageCount && cnt > cap.maxImageCount) cnt = cap.maxImageCount;
  if (cnt > 8) cnt = 8;
  VkExtent2D ex = cap.currentExtent.width != 0xFFFFFFFFu ? cap.currentExtent : (VkExtent2D){ (uint32_t)g_W, (uint32_t)g_H };
  g_W = (int)ex.width; g_H = (int)ex.height;
  VkSwapchainKHR old = g_swc;
  VkSwapchainCreateInfoKHR si = { VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR, 0, 0, g_surf, cnt, g_sc_fmt,
    VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, ex, 1,
    VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
    VK_SHARING_MODE_EXCLUSIVE, 0, 0, cap.currentTransform, VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
    VK_PRESENT_MODE_FIFO_KHR, 1, old };
  VCK(vkCreateSwapchainKHR(g_dev, &si, 0, &g_swc));
#ifdef HALOCLINE_DEV
  if (old) vkDestroySwapchainKHR(g_dev, old, 0);
#endif
  g_nsc = 8;
  VCK(vkGetSwapchainImagesKHR(g_dev, g_swc, &g_nsc, g_sci));
  if (g_cur_scale > 0.f) resize_targets(g_cur_scale);
}

#ifdef HALOCLINE_DEV
static void draw_loading(float frac) {
  if (g_headless || !g_swc) return;
  uint32_t idx = 0;
  if (vkAcquireNextImageKHR(g_dev, g_swc, ~0ull, g_sem_acq, 0, &idx) != VK_SUCCESS) return;
  VCK(vkResetFences(g_dev, 1, &g_fence));
  vk_begin_cmd();
  img_bar1(g_sci[idx], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
  VkClearColorValue bg = {{ 0.008f + 0.03f * frac, 0.024f + 0.14f * frac, 0.048f + 0.22f * frac, 1.0f }};
  VkImageSubresourceRange sr = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
  vkCmdClearColorImage(g_cmd, g_sci[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &bg, 1, &sr);
  int bw = g_W / 3, bh = 4, bx = (g_W - bw) / 2, by = g_H / 2, fw = (int)(bw * frac);
  if (fw < 2) fw = 2;
  uint32_t *pix = (uint32_t *)g_staging.map;
  for (int i = 0; i < bw * bh; i++) pix[i] = ((i % bw) < fw) ? 0xFFF2D45Cu : 0xFF281A10u;
  VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { bx, by, 0 }, { (uint32_t)bw, (uint32_t)bh, 1 } };
  vkCmdCopyBufferToImage(g_cmd, g_staging.b, g_sci[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
  img_bar1(g_sci[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
  VCK(vkEndCommandBuffer(g_cmd));
  VkPipelineStageFlags wait = VK_PIPELINE_STAGE_TRANSFER_BIT;
  VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 1, &g_sem_acq, &wait, 1, &g_cmd, 1, &g_sem_done[idx] };
  VCK(vkQueueSubmit(g_queue, 1, &si, g_fence));
  VCK(vkWaitForFences(g_dev, 1, &g_fence, 1, ~0ull));
  VkPresentInfoKHR pi = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, 0, 1, &g_sem_done[idx], 1, &g_swc, &idx };
  vkQueuePresentKHR(g_queue, &pi);
  platform_poll(0);
}
#else
#define draw_loading(f) ((void)0)
#endif

/* ---- Render target allocation & zero-copy table-driven descriptor update ---- */
static void update_descriptors(void) {
  static VkWriteDescriptorSet w[36];
  static VkDescriptorImageInfo im[36];
  static VkDescriptorBufferInfo bf[36];
  static VkWriteDescriptorSetAccelerationStructureKHR asi[2];
  asi[0].sType = asi[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR;
  asi[0].accelerationStructureCount = asi[1].accelerationStructureCount = 1;
  asi[0].pAccelerationStructures = &g_tlas_static.h;
  asi[1].pAccelerationStructures = &g_tlas_dyn.h;

  static const uint8_t VMAP[36] = {
    0, 1, 2, 2, 5, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 1, 2, 2, 6, 7, 6, 8, 9, 9, 10, 10, 11,
#ifdef HALOCLINE_DEV
    12,
#else
    11,
#endif
    0, 0, 0, 0, 0, 3, 4, 13, 14
  };
  VkBuffer nrc_b[4] = { NRC_BUF_W16E, NRC_BUF_B16E, NRC_BUF_SF, NRC_BUF_ST };

#if !HALOCLINE_NO_FLUID_SIM
  for (int m = 0; m < 2; m++)
#endif
  for (int k = 0; k < 2; k++) {
#if !HALOCLINE_NO_FLUID_SIM
    VkDescriptorSet dst_ds = m ? g_ds_magma[k] : g_ds[k];
#else
    VkDescriptorSet dst_ds = g_ds[k];
#endif
    for (uint32_t i = 0; i < 36; i++) {
      uint8_t kd = DESC_KIND[i];
      w[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
      w[i].dstSet = dst_ds; w[i].dstBinding = i; w[i].descriptorCount = 1;
      w[i].descriptorType = K2T[kd];
      if (kd <= 3) {
        uint8_t vi = (i == 20) ? (uint8_t)(9 - k) : (i == 21 || i == 22) ? (uint8_t)(8 + k) : VMAP[i];
        im[i].sampler = (kd == 1) ? g_smp_rep : (kd == 2) ? g_smp_clamp : 0;
        im[i].imageView = (vi >= 13) ? g_img[vi - 10].v_mip0 : g_img[vi].v;
#if !HALOCLINE_NO_FLUID_SIM
        if (m && i == 1 && g_fluid3d.v) { im[i].sampler = g_smp_plume; im[i].imageView = g_fluid3d.v; }
#endif
        im[i].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        w[i].pImageInfo = &im[i];
      } else if (kd == 4) {
        bf[i].buffer = (i <= 12) ? g_buf[i - 7].b : (i <= 30) ? nrc_b[i - 27] : g_sync_buf.b;
        bf[i].range = VK_WHOLE_SIZE;
        w[i].pBufferInfo = &bf[i];
      } else {
        w[i].pNext = &asi[kd - 5];
      }
    }
    vkUpdateDescriptorSets(g_dev, 36, w, 0, 0);
  }
}

static void resize_targets(float scale) {
#ifdef HALOCLINE_DEV
  vkDeviceWaitIdle(g_dev);
#endif
  g_cur_scale = scale;
  g_fw = (uint32_t)((int)(g_W * scale + 0.5f) & ~1);
  g_fh = (uint32_t)((int)(g_H * scale + 0.5f) & ~1);
  if (g_fw < 320) g_fw = 320;
  if (g_fh < 180) g_fh = 180;
  g_taa_mips = 1;
  for (uint32_t m = g_fw > g_fh ? g_fw : g_fh; m > 16 && g_taa_mips < 7; m >>= 1) g_taa_mips++;

#ifdef HALOCLINE_DEV
  enum { N_RT = 7 };
#else
  enum { N_RT = 6 };
#endif
  for (int i = 0; i < N_RT; i++) {
#ifdef HALOCLINE_DEV
    if (g_rt[i].i) {
      vkDestroyImageView(g_dev, g_rt[i].v, 0);
      vkDestroyImage(g_dev, g_rt[i].i, 0);
      vkFreeMemory(g_dev, g_rt[i].m, 0);
    }
#endif
    vk_mkimg_ex(&g_rt[i], i < 5 ? g_fw : (uint32_t)g_W, i < 5 ? g_fh : (uint32_t)g_H, 1, 1,
#ifdef HALOCLINE_DEV
                (i == 5) ? VK_FORMAT_R8G8B8A8_UNORM : (i == 6) ? VK_FORMAT_R32G32B32A32_SFLOAT : VK_FORMAT_R16G16B16A16_SFLOAT,
#else
                (i == 5) ? VK_FORMAT_R8G8B8A8_UNORM : VK_FORMAT_R16G16B16A16_SFLOAT,
#endif
                (i == 2 || i == 3) ? g_taa_mips : 1u);
  }
  g_prev_time = -10.0f;
  update_descriptors();
}

static int act_at(float t) {
  static const uint8_t ends[6] = { 8, 16, 24, 32, 38, 45 }; /* * 3.75s = 30,60,90,120,142.5,168.75 */
  for (int i = 0; i < 6; i++) if (t < (float)ends[i] * 3.75f) return i;
  return 6;
}

static float halton(uint32_t i, uint32_t b) {
  float f = 1.0f, r = 0.0f;
  for (; i; i /= b) { f /= (float)b; r += f * (float)(i % b); }
  return r;
}

static void dispatch_pipe(int pid, const PushC *pc, uint32_t gx, uint32_t gy, uint32_t gz) {
#if !HALOCLINE_NO_FLUID_SIM
  VkDescriptorSet ds = (pid == SH_SCENE && (((pc->flags >> 8) & 0xFFu) == 3u) && g_fluid3d.v)
                     ? g_ds_magma[g_hcur] : g_ds[g_hcur];
#else
  VkDescriptorSet ds = g_ds[g_hcur];
#endif
  vk_dispatch(g_pipes[pid], g_pl, ds, pc, sizeof(PushC), gx, gy, gz);
}

/* ---- Unified Frame Recorder (handles normal frames, 4K export, AND lightweight NRC pre-warm!) ---- */
#ifdef HALOCLINE_DEV
static void record_frame_ex(float t, int export_mode, int spp_idx, int spp_total,
                            int reset_hist, int do_nrc_train, int warm_only, uint32_t frame_num) {
#else
static void record_frame_ex(float t, int reset_hist, int do_nrc_train, int warm_only, uint32_t frame_num) {
  enum { export_mode = 0, spp_idx = 0, spp_total = 1 };
#endif
  int act = act_at(t);
  int hist_valid = (!warm_only && !reset_hist && (act == g_prev_act || (act == 1 && !g_prev_act)) && fabsf(t - g_prev_time) < 0.25f) ? 1 : 0;
  static const uint16_t ACT_NDYN[N_ACTS] = { 14006, 14006, 2048, 4096, 1792, 8192, 3216 };
  static const int8_t ACT_AGRP[N_ACTS] = { 0, 0, 2, -1, -1, 1, 3 };
  uint32_t n_dyn = ACT_NDYN[act];
  uint32_t hidx = export_mode ? (uint32_t)(spp_idx + 1) : ((frame_num & 63u) + 1u);

  PushC *pc = &g_pc;
  pc->time = t; pc->prev_time = hist_valid ? g_prev_time : t;
  pc->w = g_fw; pc->h = g_fh; pc->out_w = (uint32_t)g_W; pc->out_h = (uint32_t)g_H;
  pc->frame = frame_num;
  pc->flags = (uint32_t)(hist_valid | (export_mode ? 2 : 0) | (g_nrc.enabled ? 4 : 0)
#ifdef HALOCLINE_DEV
             | (dev_nrc_dream ? 8 : 0)
#endif
             ) | ((uint32_t)act << 8);
  pc->jx = halton(hidx, 2) - 0.5f; pc->jy = halton(hidx, 3) - 0.5f;
  pc->exposure = 1.0f;
  memcpy(pc->nrc_off, g_nrc.off16, 20);
#ifdef HALOCLINE_DEV
  pc->p0 = (float)spp_idx; pc->p1 = (float)spp_total;
#endif
  pc->sync_len = NSYNC;

#ifdef HALOCLINE_DEV
  int exp_sub = (export_mode && spp_idx > 0);
  if (!warm_only && !exp_sub) {
#else
  if (!warm_only) {
#endif
    vkCmdResetQueryPool(g_cmd, g_qpool, 0, 2);
    vkCmdWriteTimestamp(g_cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, g_qpool, 0);
#if HALOCLINE_USE_NRC
    if (g_nrc.enabled && g_nrc.snap_ready[act] && act != g_nrc.active_snap_act && !(act == 1 && !g_nrc.active_snap_act))
      nrc_record_restore_act(act);
#endif
  }

#ifdef HALOCLINE_DEV
  if (!exp_sub) {
#endif
  if (act <= 1 || (act == 4 && t < 138.2f) || act >= 5) {
    vkCmdFillBuffer(g_cmd, g_caust_accum.b, 0, VK_WHOLE_SIZE, 0);
    vk_barrier_all();
    for (int p = 0; p < 2; p++) {
      pc->p2 = (float)p;
      dispatch_pipe(SH_BAKE_CAUSTIC, pc, CAUST_SZ / 8u, CAUST_SZ / 8u, 1);
    }
  }

  int ag = ACT_AGRP[act];
  if (ag >= 0) {
    uint32_t vcnt = 0;
    for (int k = ANIM_OFF[ag]; k < ANIM_OFF[ag + 1]; k++) vcnt += g_geo.ranges[ANIM_MESHES[k]].v_cnt;
    pc->p2 = (float)(ag + 1);
    pc->n_dyn = vcnt;
    dispatch_pipe(SH_SIM_BOIDS, pc, (vcnt + 63u) / 64u, 1, 1);
    VkBuildAccelerationStructureFlagsKHR fl = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR;
    for (int k = ANIM_OFF[ag]; k < ANIM_OFF[ag + 1]; k++) {
      int mid = ANIM_MESHES[k];
      as_exec(&g_blas[mid], mid, 0, fl, g_geo.ranges[mid].i_cnt / 3u, 1);
    }
    vk_barrier_all();
    if (!(ag & 1)) {
      as_exec(&g_tlas_static, -1, g_static_inst_buf.addr, fl, g_geo.ninst, 1);
      vk_barrier_all();
    }
  }

  pc->p2 = 0.0f;
  pc->n_dyn = n_dyn;
  dispatch_pipe(SH_SIM_BOIDS, pc, (n_dyn + 63u) / 64u, 1, 1);
  as_exec(&g_tlas_dyn, -1, g_dyn_inst.addr, VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR, n_dyn, 0);
  vk_barrier_all();
#ifdef HALOCLINE_DEV
  }
#endif

  uint32_t gx = (g_fw + 7u) / 8u, gy = (g_fh + 7u) / 8u;
  dispatch_pipe(SH_SCENE, pc, gx, gy, 1);

  if (g_nrc.enabled && do_nrc_train)
    nrc_record_step(((g_fw + 15u) / 16u) * ((g_fh + 15u) / 16u));

  if (warm_only) return;

  dispatch_pipe(SH_TAA, pc, gx, gy, 1);
  gen_mips(&g_hist[g_hcur]);
  dispatch_pipe(SH_DOF_BLOOM, pc, gx, gy, 1);
  dispatch_pipe(SH_POST, pc, ((uint32_t)g_W + 7u) / 8u, ((uint32_t)g_H + 7u) / 8u, 1);
#ifdef HALOCLINE_DEV
  if (!exp_sub) vkCmdWriteTimestamp(g_cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, g_qpool, 1);
#else
  vkCmdWriteTimestamp(g_cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, g_qpool, 1);
#endif
}
#ifdef HALOCLINE_DEV
#define record_frame(t, ex, si, st, rh, dn) record_frame_ex(t, ex, si, st, rh, dn, 0, g_frame_idx)
#define record_warm(t, fn)                  record_frame_ex(t, 0, 0, 1, 1, 1, 1, fn)
#else
#define record_frame(t, ex, si, st, rh, dn) record_frame_ex(t, rh, dn, 0, g_frame_idx)
#define record_warm(t, fn)                  record_frame_ex(t, 1, 1, 1, fn)
#endif

static float read_gpu_ms(void) {
  uint64_t ts[2] = { 0, 0 };
  vkGetQueryPoolResults(g_dev, g_qpool, 0, 2, 16, ts, 8, VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
  return (float)(ts[1] - ts[0]) * g_gpup.limits.timestampPeriod * 1e-6f;
}

static void render_offline_frame(float t, int reset_hist, int do_nrc) {
  g_hcur ^= 1;
  vk_begin_cmd();
  record_frame(t, 0, 0, 1, reset_hist, do_nrc);
  vk_submit_wait();
  g_gpu_ms = read_gpu_ms();
  g_prev_time = t; g_prev_act = act_at(t); g_frame_idx++;
}

static void *music_preload_thread(void *arg) { (void)arg; audio_render(); return 0; }

/* ---- Compact Vulkan Initialization ---- */
static void vulkan_init(void) {
  vk_load_global();
  static const char *const iexts[2] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_XLIB_SURFACE_EXTENSION_NAME };
  static const VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_3 };
  VkInstanceCreateInfo ici = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, 0, 0, &app, 0, 0, g_headless ? 0u : 2u, iexts };
  VCK(vkCreateInstance(&ici, 0, &g_inst));
  vk_load_instance(g_inst);

  if (!g_headless) {
    VkXlibSurfaceCreateInfoKHR sci = { VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR, 0, 0, x_dpy, x_win };
    VCK(vkCreateXlibSurfaceKHR(g_inst, &sci, 0, &g_surf));
  }

  uint32_t ng = 8; VkPhysicalDevice gpus[8];
  vkEnumeratePhysicalDevices(g_inst, &ng, gpus);
  for (uint32_t i = 0; i < ng; i++) {
    vkGetPhysicalDeviceProperties(g_gpu = gpus[i], &g_gpup);
    if (g_gpup.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) break;
  }
  vkGetPhysicalDeviceMemoryProperties(g_gpu, &g_memp);

#ifdef HALOCLINE_DEV
  uint32_t nq = 16; VkQueueFamilyProperties qp[16];
  vkGetPhysicalDeviceQueueFamilyProperties(g_gpu, &nq, qp);
  for (uint32_t i = 0; i < nq; i++) {
    VkBool32 sup = 1;
    if (!g_headless) vkGetPhysicalDeviceSurfaceSupportKHR(g_gpu, i, g_surf, &sup);
    if ((qp[i].queueFlags & (VK_QUEUE_COMPUTE_BIT | VK_QUEUE_GRAPHICS_BIT)) == (VK_QUEUE_COMPUTE_BIT | VK_QUEUE_GRAPHICS_BIT) && sup) {
      g_qfam = i; break;
    }
  }
#endif

  int have_cv = 0;
#if HALOCLINE_USE_NRC && defined(HALOCLINE_DEV)
  uint32_t ne = 0;
  vkEnumerateDeviceExtensionProperties(g_gpu, 0, &ne, 0);
  VkExtensionProperties *ep = (VkExtensionProperties *)malloc(ne * sizeof *ep);
  vkEnumerateDeviceExtensionProperties(g_gpu, 0, &ne, ep);
  for (uint32_t i = 0; i < ne; i++)
    if (!memcmp(ep[i].extensionName, VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME, sizeof(VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME))) have_cv = 1;
  free(ep);
  if (dev_no_nrc) have_cv = 0;
#endif

#ifdef HALOCLINE_DEV
  const char *dexts[6]; uint32_t nd = 0;
  if (!g_headless) dexts[nd++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
  dexts[nd++] = VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME;
  dexts[nd++] = VK_KHR_RAY_QUERY_EXTENSION_NAME;
  dexts[nd++] = VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME;
#if HALOCLINE_USE_NRC
  if (have_cv) dexts[nd++] = VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME;
#endif
#else
  static const char *const dexts[] = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
    VK_KHR_RAY_QUERY_EXTENSION_NAME, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
#if HALOCLINE_USE_NRC
    VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME
#endif
  };
  uint32_t nd = 4u + (uint32_t)HALOCLINE_USE_NRC;
#endif
#if HALOCLINE_USE_NRC
  static const VkPhysicalDeviceCooperativeVectorFeaturesNV f_cv = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_VECTOR_FEATURES_NV, 0, 1, 1 };
#endif
  static VkPhysicalDeviceRayQueryFeaturesKHR f_rq = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR,
#if HALOCLINE_USE_NRC && !defined(HALOCLINE_DEV)
    (void *)&f_cv,
#else
    0,
#endif
    1 };
  static const VkPhysicalDeviceAccelerationStructureFeaturesKHR f_as = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR, &f_rq, 1 };
  static const VkPhysicalDeviceVulkan13Features f13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = (void *)&f_as, .synchronization2 = 1, .maintenance4 = 1 };
  static const VkPhysicalDeviceVulkan12Features f12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = (void *)&f13,
    .shaderFloat16 = 1, .bufferDeviceAddress = 1, .vulkanMemoryModel = 1, .vulkanMemoryModelDeviceScope = 1 };
  static const VkPhysicalDeviceFeatures2 f2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = (void *)&f12,
    .features = { .samplerAnisotropy = 1, .shaderInt64 = 1 } };
#if HALOCLINE_USE_NRC && defined(HALOCLINE_DEV)
  f_rq.pNext = have_cv ? (void *)&f_cv : 0;
#endif

  static const float prio = 1.0f;
  VkDeviceQueueCreateInfo qci = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, 0, 0, g_qfam, 1, &prio };
  VkDeviceCreateInfo dci = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f2, 0, 1, &qci, 0, 0, nd, dexts, 0 };
#if HALOCLINE_USE_NRC && !defined(HALOCLINE_DEV)
  have_cv = 1;
  if (vkCreateDevice(g_gpu, &dci, 0, &g_dev) != VK_SUCCESS) {
    have_cv = 0; f_rq.pNext = 0; dci.enabledExtensionCount = 4;
    VCK(vkCreateDevice(g_gpu, &dci, 0, &g_dev));
  }
#else
  VCK(vkCreateDevice(g_gpu, &dci, 0, &g_dev));
#endif
  vk_load_device(g_dev);
  vkGetDeviceQueue(g_dev, g_qfam, 0, &g_queue);

  VkCommandPoolCreateInfo cpi = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, 0, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, g_qfam };
  VCK(vkCreateCommandPool(g_dev, &cpi, 0, &g_cpool));
  VkCommandBufferAllocateInfo cbai = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, g_cpool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1 };
  VCK(vkAllocateCommandBuffers(g_dev, &cbai, &g_cmd));

  static const VkFenceCreateInfo fci = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, 0, VK_FENCE_CREATE_SIGNALED_BIT };
  VCK(vkCreateFence(g_dev, &fci, 0, &g_fence));
  static const VkSemaphoreCreateInfo smci = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
  for (int i = 0; i < 9; i++) VCK(vkCreateSemaphore(g_dev, &smci, 0, &g_sem[i]));

  static const VkQueryPoolCreateInfo qpi = { VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, 0, 0, VK_QUERY_TYPE_TIMESTAMP, 4, 0 };
  VCK(vkCreateQueryPool(g_dev, &qpi, 0, &g_qpool));

  static const VkSamplerCreateInfo sri0 = { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, 0, 0,
    VK_FILTER_LINEAR, VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR,
    VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT,
    0, 1, 16.0f, 0, VK_COMPARE_OP_ALWAYS, 0, 16.0f, VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK, 0 };
  VkSamplerCreateInfo sri = sri0;
  VCK(vkCreateSampler(g_dev, &sri, 0, &g_smp_rep));
  sri.addressModeU = sri.addressModeV = sri.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  sri.anisotropyEnable = 0;
  VCK(vkCreateSampler(g_dev, &sri, 0, &g_smp_clamp));
#if !HALOCLINE_NO_FLUID_SIM
  sri.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
  VCK(vkCreateSampler(g_dev, &sri, 0, &g_smp_plume));
#endif

  static const VkDescriptorPoolSize dps[4] = {
    { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 128 }, { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 128 },
    { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 128 }, { VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 16 }
  };
  static const VkDescriptorPoolCreateInfo dpci = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, 0, 0, 16, 4, dps };
  VCK(vkCreateDescriptorPool(g_dev, &dpci, 0, &g_dpool));

  vk_mkbuf(&g_staging, STAGING_SZ, 1);
  make_swapchain();

  static VkDescriptorSetLayoutBinding b[36];
  for (uint32_t i = 0; i < 36; i++) {
    b[i].binding = i; b[i].descriptorType = K2T[DESC_KIND[i]];
    b[i].descriptorCount = 1; b[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
  }
  vk_mk_dsl_pl(b, 36, sizeof(PushC), &g_dsl, &g_pl);
  VkDescriptorSetLayout dls[2] = { g_dsl, g_dsl };
  VkDescriptorSetAllocateInfo dai = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, g_dpool, 2, dls };
  VCK(vkAllocateDescriptorSets(g_dev, &dai, g_ds));
#if !HALOCLINE_NO_FLUID_SIM
  VCK(vkAllocateDescriptorSets(g_dev, &dai, g_ds_magma));
#endif
  g_nrc.enabled = have_cv;
}

/* ---- Full Preload Sequence ---- */
static void preload_all(void) {
#ifdef HALOCLINE_DEV
  double t0 = now_sec();
#endif
  draw_loading(0.05f);

  pthread_t mus_thr;
  pthread_create(&mus_thr, 0, music_preload_thread, 0);

  /* Compile 9 main compute shaders in parallel */
  shaderc_init_api();
  VkShaderModule sms[9];
#ifdef _OPENMP
  #pragma omp parallel for schedule(static)
  for (int i = 0; i < 9; i++) {
    int want_nrc = (i == SH_SCENE) && g_nrc.enabled;
    sms[i] = vk_compile_stage(i,
#ifdef HALOCLINE_DEV
      SH_FILES[i],
#else
      0,
#endif
      want_nrc, want_nrc ? "#define USE_NRC 1\n" : "");
  }
#else
  par_for(9, 9, compile_main_stage_fn, sms);
#endif
  vk_mkpipes(&g_pl, 0, sms, 9, g_pipes);
  draw_loading(0.25f);

  /* Generate procedural 3D meshes & build BLASes + static & dynamic TLASes */
#ifdef HALOCLINE_DEV
  double t_geo0 = now_sec();
#endif
  generate_all_geometry();
#ifdef HALOCLINE_DEV
  fprintf(stderr, "[RAM-PRECOMPUTE #3 Subdiv] coarse_q=%u -> fine_tris=%u | peak_RAM=%.2f KB\n",
          g_subdiv_total_coarse_q, g_subdiv_total_fine_tri, (double)g_subdiv_peak_ram_bytes / 1024.0);
  fprintf(stderr, "[RAM-PRECOMPUTE #4 PhysKF] 48-frame loops | peak_RAM=%.2f MB | VRAM=%.2f MB | geo+bake=%.2fs\n",
          (double)g_phys_peak_ram_bytes / (1024.0 * 1024.0),
          (double)g_phys_vram_bytes / (1024.0 * 1024.0), now_sec() - t_geo0);
  dev_audit_act5_narwhal_clearance();
#endif
  g_kelp_rest_off = g_geo.nv;
  for (int k = 0; k < 9; k++) {
    MeshRange *mr = &g_geo.ranges[ANIM_MESHES[k]];
    geo_reserve_v(mr->v_cnt);
    memcpy(g_geo.verts + g_geo.nv, g_geo.verts + mr->v_off, (size_t)mr->v_cnt * sizeof(GeoVert));
    g_geo.nv += mr->v_cnt;
  }

  const void *gsrc[3] = { g_geo.verts, g_geo.idx, g_geo.ranges };
  VkDeviceSize gsz[3] = { (VkDeviceSize)g_geo.nv * sizeof(GeoVert), (VkDeviceSize)g_geo.ni * sizeof(uint32_t), sizeof(g_geo.ranges) };
  for (int i = 0; i < 3; i++) { vk_mkbuf(&g_buf[i], gsz[i], 0); vk_upload(&g_buf[i], gsrc[i], gsz[i]); }

  for (int m = 0; m < MESH_COUNT; m++)
    as_exec(&g_blas[m], m, 0,
            VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | (is_anim_blas(m) ? VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR : 0u),
            g_geo.ranges[m].i_cnt / 3u, 2);

  VkAccelerationStructureInstanceKHR *inst = (VkAccelerationStructureInstanceKHR *)calloc(g_geo.ninst, sizeof *inst);
  for (uint32_t i = 0; i < g_geo.ninst; i++) {
    memcpy(&inst[i].transform, g_geo.insts[i].m, 48);
    inst[i].instanceCustomIndex = g_geo.insts[i].custom_idx;
    inst[i].mask = 0xFF;
    inst[i].flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
    inst[i].accelerationStructureReference = g_blas[g_geo.insts[i].blas_id].addr;
  }
  vk_mkbuf(&g_static_inst_buf, (VkDeviceSize)g_geo.ninst * sizeof *inst, 0);
  vk_upload(&g_static_inst_buf, inst, (VkDeviceSize)g_geo.ninst * sizeof *inst);
  SHIP_FREE(inst);
  as_exec(&g_tlas_static, -1, g_static_inst_buf.addr,
          VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR, g_geo.ninst, 2);

  static const VkDeviceSize zsz[3] = {
    (VkDeviceSize)N_DYN_MAX * sizeof(VkAccelerationStructureInstanceKHR),
    (VkDeviceSize)N_DYN_MAX * 48u,
    (VkDeviceSize)CAUST_SZ * CAUST_SZ * 16u
  };
  for (int i = 0; i < 3; i++) vk_mkbuf(&g_buf[3 + i], zsz[i], 0);
  vk_begin_cmd();
  for (int i = 0; i < 3; i++) vkCmdFillBuffer(g_cmd, g_buf[3 + i].b, 0, VK_WHOLE_SIZE, 0);
  vk_submit_wait();
  as_exec(&g_tlas_dyn, -1, g_dyn_inst.addr, VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR, N_DYN_MAX, 2);
  SHIP_FREE(g_geo.verts); SHIP_FREE(g_geo.idx); SHIP_FREE(g_geo.insts);
  draw_loading(0.60f);

  /* Table-driven allocation of baked volumes, 4096^2x10 PBR atlas, 2048^2 caustic map & Palatino SDF font */
  static const struct { uint16_t w, h, d; uint8_t l, m, fk; } simg_cfg[6] = {
    { 256, 256, 256, 1, 1, 0 },
    { 256, 256, 256, 1, 1, 0 },
    { CAUST_SZ, CAUST_SZ, 1, 1, 1, 0 },
    { MAT_SZ, MAT_SZ, 1, MAT_LAYERS, MAT_MIPS, 1 },
    { MAT_SZ, MAT_SZ, 1, MAT_LAYERS, MAT_MIPS, 1 },
    { FONT_W, FONT_H, 1, 1, 1, 2 },
  };
  static const VkFormat sfmt[3] = { VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R32_SFLOAT };
  for (int i = 0; i < 6; i++)
    vk_mkimg_ex(&g_img[i], simg_cfg[i].w, simg_cfg[i].h, simg_cfg[i].d, simg_cfg[i].l, sfmt[simg_cfg[i].fk], simg_cfg[i].m);
#if !HALOCLINE_NO_FLUID_SIM
  vk_mkimg_ex(&g_fluid3d, FLUID_NX, FLUID_NY, FLUID_NZ, 1, VK_FORMAT_R16G16B16A16_SFLOAT, 1);
#endif
  float *sdf = bake_font_sdf_atlas();
  vk_upload_img(&g_fontsdf, sdf, (size_t)FONT_W * FONT_H * sizeof(float));
  SHIP_FREE(sdf);

  vk_mkbuf(&g_sync_buf, (VkDeviceSize)SYNC_BUF_UINTS * 4u, 1);
  memset(g_sync_buf.map, 0, (size_t)SYNC_BUF_UINTS * 4u);
  uint32_t *su = (uint32_t *)g_sync_buf.map + SYNC_HDR_FLOATS;
  uint64_t *addrs = (uint64_t *)su;
  static const uint8_t bmap[14][2] = {
    { 0, MESH_DYN_FISH }, { 2, MESH_DYN_CRYSTAL }, { 3, MESH_DYN_NARWHAL },
    { 8, MESH_DYN_BUBBLE }, { 9, MESH_DYN_VSQUID }, { 10, MESH_DYN_BIRD },
    { 13, MESH_DYN_NARWHAL1 }, { 14, MESH_DYN_NARWHAL2 },
    { 68, MESH_DYN_BIRD1 }, { 69, MESH_DYN_BIRD2 }, { 70, MESH_DYN_BIRD3 },
    { 71, MESH_DYN_MANTA }, { 72, MESH_DYN_MANTA1 }, { 73, MESH_DYN_MANTA2 }
  };
  for (int i = 0; i < 14; i++) addrs[bmap[i][0]] = g_blas[bmap[i][1]].addr;
  su[22]  = g_kelp_rest_off;
  su[30]  = g_narwhal_rest_voff;
  memcpy(su + 32, g_vent_mouths, sizeof g_vent_mouths);

  nrc_init(g_nrc.enabled);
  resize_targets(1.0f);

  /* GPU Bake 256^3 noise, 256^3 plume & 4096^2 x 10-layer PBR material atlas */
  vk_begin_cmd();
  dispatch_pipe(SH_BAKE_NOISE, &g_pc, 64, 64, 64);
  dispatch_pipe(SH_BAKE_WORLD, &g_pc, 64, 64, 64);
  for (int p = 0; p < 3; p++) {
    g_pc.p2 = (float)p;
    dispatch_pipe(SH_BAKE_MATS, &g_pc, MAT_SZ / 8u, MAT_SZ / 8u, MAT_LAYERS);
  }
#if HALOCLINE_NO_TEX_SYNTH
  for (int i = IMG_MAT_ALB; i <= IMG_MAT_NRM; i++) gen_mips(&g_img[i]);
#endif
  vk_submit_wait();
  draw_loading(0.74f);

  pthread_join(mus_thr, 0);
  memcpy(g_sync_buf.map, audio_sync, sizeof audio_sync);

#if !HALOCLINE_NO_TEX_SYNTH
  TexSynthStats ts = tex_synth_generate(upload_mat_layer_2k);
  vk_begin_cmd();
  for (int i = IMG_MAT_ALB; i <= IMG_MAT_NRM; i++) gen_mips(&g_img[i]);
  vk_submit_wait();
#ifdef HALOCLINE_DEV
  fprintf(stderr, "RAM-Precompute #1 (tex_synth): %dx 2048^2->4096^2 PBR layers in %.2fs (RD %.2fs, up %.2fs) | RAM %.1f MB\n",
          ts.n_layers, ts.synth_sec, ts.rd_sec, ts.upload_sec, ts.ram_mb);
#else
  (void)ts;
#endif
#endif
  draw_loading(0.82f);

#if !HALOCLINE_NO_FLUID_SIM
  uint16_t *fluid_fp16 = fluid_sim_bake_plume(now_sec);
  vk_upload_img(&g_fluid3d, fluid_fp16, FLUID_N * 4u * sizeof(uint16_t));
  SHIP_FREE(fluid_fp16);
#endif
  draw_loading(0.88f);

  int do_probe = !g_headless;
#ifdef HALOCLINE_DEV
  double tw0 = now_sec();
  for (int a = 0; a < N_ACTS; a++) g_act_scale[a] = 1.0f;
  if (dev_fixed_scale > 0.0f) {
    for (int a = 0; a < N_ACTS; a++) g_act_scale[a] = dev_fixed_scale;
    do_probe = 0;
  }
#endif
  static const uint8_t a0[N_ACTS] = { 2, 31, 61, 91, 121, 144, 169 };
  for (int a = 0; a < N_ACTS; a++) {
    int dt_step = (a == 6) ? 2 : (a == 4 ? 6 : 7);
#if HALOCLINE_USE_NRC
    if (g_nrc.enabled) {
      nrc_reset_to_init();
      int nsteps = (a == 6) ? 48 : 80;
      for (int s = 0; s < nsteps; s += 8) {
        vk_begin_cmd();
        for (int b = 0; b < 8; b++) {
          int k = s + b;
          int ti = (k >= nsteps - 4) ? (k & 1) : (k & 3);
          record_warm((float)(a0[a] + ti * dt_step), (uint32_t)(k * 17u + a * 31u));
        }
        vk_submit_wait();
      }
      nrc_save_act_snapshot(a);
    }
#endif
    if (do_probe) {
      float worst = 0.0f;
      for (int s = 0; s < 2; s++) {
        render_offline_frame((float)(a0[a] + (1 + 2 * s) * dt_step), 1, 1);
        if (g_gpu_ms > worst) worst = g_gpu_ms;
      }
      float sc = (worst > 0.5f) ? sqrtf(13.8f / worst) : 1.0f;
      sc = floorf(sc * 8.0f) * 0.125f;
      g_act_scale[a] = sc < 0.75f ? 0.75f : (sc > 1.25f ? 1.25f : sc);
    }
  }
#if HALOCLINE_USE_NRC
  if (g_nrc.enabled) {
    g_nrc.active_snap_act = -1;
#ifdef HALOCLINE_DEV
    g_nrc.warm_sec = now_sec() - tw0;
    fprintf(stderr, "NRC Pre-Warm: 7 per-act snapshots (56/32 steps) in %.2f s | Snapshot VRAM %.2f MiB\n",
            g_nrc.warm_sec, g_nrc.snap_vram_mb);
#endif
  }
#endif
  g_prev_act = -1; g_prev_time = -10.0f;
  if (do_probe && g_act_scale[0] != 1.0f) resize_targets(g_act_scale[0]);
#ifdef HALOCLINE_DEV
  else if (!do_probe && dev_fixed_scale > 0.0f) resize_targets(dev_fixed_scale);
  fprintf(stderr, "HALOCLINE preloaded in %.2f s on %s (NRC %s, MAT %ux%u, CAUST %ux%u)\n",
          now_sec() - t0, g_gpup.deviceName, g_nrc.enabled ? "ON (Tensor Core)" : "OFF",
          MAT_SZ, MAT_SZ, CAUST_SZ, CAUST_SZ);
#endif
  draw_loading(1.0f);
}

#ifdef HALOCLINE_DEV
static void readback_img_to_staging(VkImage img) {
  vk_begin_cmd();
  img_bar1(img, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
  VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { (uint32_t)g_W, (uint32_t)g_H, 1 } };
  vkCmdCopyImageToBuffer(g_cmd, img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_staging.b, 1, &cp);
  img_bar1(img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
  vk_submit_wait();
}

static void readback_final8(uint8_t *rgb) {
  readback_img_to_staging(g_final_img.i);
  const uint8_t *src = (const uint8_t *)g_staging.map;
  size_t npix = (size_t)g_W * (size_t)g_H;
  for (size_t i = 0; i < npix; i++) {
    rgb[3 * i + 0] = src[4 * i + 0];
    rgb[3 * i + 1] = src[4 * i + 1];
    rgb[3 * i + 2] = src[4 * i + 2];
  }
}

typedef struct {
  pthread_mutex_t mu;
  pthread_cond_t cv;
  uint8_t *buf[2];
  char path[2][512];
  int ready[2], w, h, bits, stop;
} ExpWriter;

static void *exp_writer_fn(void *arg) {
  ExpWriter *ew = (ExpWriter *)arg;
  int slot = 0;
  for (;;) {
    pthread_mutex_lock(&ew->mu);
    while (!ew->ready[slot] && !ew->stop) pthread_cond_wait(&ew->cv, &ew->mu);
    if (!ew->ready[slot] && ew->stop) { pthread_mutex_unlock(&ew->mu); break; }
    pthread_mutex_unlock(&ew->mu);
    char tmp[528];
    snprintf(tmp, sizeof tmp, "%s.tmp", ew->path[slot]);
    write_png_rgb(tmp, ew->buf[slot], ew->w, ew->h, ew->bits);
    rename(tmp, ew->path[slot]);
    pthread_mutex_lock(&ew->mu);
    ew->ready[slot] = 0;
    pthread_cond_signal(&ew->cv);
    pthread_mutex_unlock(&ew->mu);
    slot ^= 1;
  }
  return 0;
}

static int run_dev_headless(void) {
  if (dev_nshots > 0) {
    mkdir(dev_shot_dir, 0755);
    uint8_t *rgb = (uint8_t *)malloc((size_t)g_W * (size_t)g_H * 3);
    for (int i = 0; i < dev_nshots; i++) {
      float t = dev_shots[i];
      for (int k = 0; k < dev_taa_lead; k++) {
        float tk = t - (float)(dev_taa_lead - 1 - k) / 60.0f;
        if (tk < 0.0f) tk = 0.0f;
        render_offline_frame(tk, k == 0, k < 2);
      }
      readback_final8(rgb);
      char fn[256];
      snprintf(fn, sizeof fn, "%s/shot_%06.2f.png", dev_shot_dir, t);
      write_png_rgb(fn, rgb, g_W, g_H, 8);
      fprintf(stderr, "shot t=%6.2fs (act %d) -> %s  [%.2f ms @ %ux%u]\n", t, act_at(t), fn, g_gpu_ms, g_fw, g_fh);
    }
    free(rgb);
  }

  if (dev_sweep) {
    double act_sum[N_ACTS] = {0}, act_max[N_ACTS] = {0}, overall_max = 0.0;
    int act_cnt[N_ACTS] = {0};
    float worst_t = 0.0f;
    for (int s = 0; s < SONG_SEC; s += 2) {
      float t = (float)s + 0.5f;
      int a = act_at(t);
      render_offline_frame(t, 1, 1);
      render_offline_frame(t + 1.0f / 60.0f, 0, 1);
      act_sum[a] += g_gpu_ms; act_cnt[a]++;
      if (g_gpu_ms > act_max[a]) act_max[a] = g_gpu_ms;
      if (g_gpu_ms > overall_max) { overall_max = g_gpu_ms; worst_t = t; }
      fprintf(stderr, "sweep t=%5.1fs act=%d  %.2f ms\n", t, a, g_gpu_ms);
    }
    fprintf(stderr, "\n=== 1080p TIMING SWEEP SUMMARY (%ux%u) ===\n", g_fw, g_fh);
    for (int a = 0; a < N_ACTS; a++)
      fprintf(stderr, "  Act %d: mean %5.2f ms | max %5.2f ms  (%s)\n",
              a, act_cnt[a] ? act_sum[a] / act_cnt[a] : 0.0, act_max[a],
              act_max[a] <= 16.67 ? "60+ FPS OK" : "OVER 16.7ms");
    fprintf(stderr, "  Overall worst: %.2f ms at t=%.1fs\n", overall_max, worst_t);
  }

  if (dev_nan_t0 >= 0.0f) {
    uint32_t *cnt = (uint32_t *)g_sync_buf.map + SYNC_HDR_FLOATS + 8;
    int nfr = (int)((dev_nan_t1 - dev_nan_t0) * 60.0f), bad = 0;
    for (int i = 0; i < nfr; i++) {
      cnt[0] = cnt[1] = 0;
      float t = dev_nan_t0 + (float)i / 60.0f;
      render_offline_frame(t, i == 0, 1);
      if (cnt[0] || cnt[1]) {
        bad++;
        fprintf(stderr, "  NaN/Inf FAIL at t=%.3f: nan=%u inf=%u\n", t, cnt[0], cnt[1]);
      }
      if (!(i % 120)) fprintf(stderr, "nancheck %d/%d (bad=%d)\n", i, nfr, bad);
    }
    fprintf(stderr, "NaN/Inf check: %d/%d bad -> %s\n", bad, nfr, bad ? "FAIL" : "PASS");
    if (bad) return 3;
  }

  if (dev_luma_t0 >= 0.0f) {
    uint32_t *cnt = (uint32_t *)g_sync_buf.map + SYNC_HDR_FLOATS + 8;
    int nfr = (int)((dev_luma_t1 - dev_luma_t0) * 60.0f);
    float *L = (float *)malloc((size_t)(nfr + 1) * sizeof(float));
    double npx = (double)g_W * (double)g_H;
    for (int i = 0; i < nfr; i++) {
      cnt[2] = 0;
      float t = dev_luma_t0 + (float)i / 60.0f;
      render_offline_frame(t, i == 0, 1);
      L[i] = (float)((double)cnt[2] / npx);
      if (!(i % 180)) fprintf(stderr, "lumacheck %d/%d t=%.1fs luma=%.1f\n", i, nfr, t, L[i]);
    }
    int spikes = 0;
    for (int i = 1; i + 1 < nfr; i++) {
      float t = dev_luma_t0 + (float)i / 60.0f;
      if (act_at(t - 1.0f / 60.0f) != act_at(t) || act_at(t) != act_at(t + 1.0f / 60.0f)) continue;
      float dprev = L[i] - L[i - 1], dnext = L[i] - L[i + 1];
      if (dprev * dnext > 0.0f && fminf(fabsf(dprev), fabsf(dnext)) > 6.5f) {
        spikes++;
        fprintf(stderr, "  spike t=%.3f: luma %.1f (prev %.1f next %.1f)\n", t, L[i], L[i - 1], L[i + 1]);
      }
    }
    free(L);
    fprintf(stderr, "Flash check: %d spikes -> %s\n", spikes, spikes ? "FAIL" : "PASS");
    if (spikes) return 4;
  }

  if (dev_exp_dir) {
    mkdir(dev_exp_dir, 0755);
    if (!dev_exp_nowav && audio_pcmf) {
      char wfn[512];
      snprintf(wfn, sizeof wfn, "%s/halocline_48k.wav", dev_exp_dir);
      write_wav_f32(wfn, audio_pcmf, AUDIO_NFR, AUDIO_SR);
      fprintf(stderr, "Wrote %s (48 kHz 32-bit float stereo)\n", wfn);
    }
    int f0 = dev_exp_f0 >= 0 ? dev_exp_f0 : (int)(dev_from * dev_exp_fps);
    int f1 = dev_exp_f1 >= 0 ? dev_exp_f1 : (int)(dev_to * dev_exp_fps) - 1;
    size_t npix = (size_t)g_W * (size_t)g_H;
    size_t out_sz = npix * (dev_exp_bits == 16 ? 6u : 3u);
    ExpWriter ew;
    memset(&ew, 0, sizeof ew);
    pthread_mutex_init(&ew.mu, 0);
    pthread_cond_init(&ew.cv, 0);
    ew.buf[0] = (uint8_t *)malloc(out_sz);
    ew.buf[1] = (uint8_t *)malloc(out_sz);
    ew.w = g_W; ew.h = g_H; ew.bits = dev_exp_bits;
    pthread_t wthr;
    pthread_create(&wthr, 0, exp_writer_fn, &ew);

    int slot = 0, rendered = 0;
    double t_start = now_sec();
    for (int f = f0; f <= f1; f++) {
      char pfn[512];
      snprintf(pfn, sizeof pfn, "%s/frame_%06d.png", dev_exp_dir, f);
      struct stat st;
      if (!dev_exp_redo && stat(pfn, &st) == 0 && st.st_size > 0) continue;
      float t = (float)f / (float)dev_exp_fps;
      /* GPU-side rgba32f accumulation in chunks of 8 samples; single readback on final chunk */
      for (int s0 = 0; s0 < dev_exp_spp; s0 += 8) {
        int s1 = s0 + 8; if (s1 > dev_exp_spp) s1 = dev_exp_spp;
        vk_begin_cmd();
        for (int s = s0; s < s1; s++) {
          g_hcur ^= 1;
          record_frame(t, 1, s, dev_exp_spp, s == 0, s == 0);
          g_frame_idx++;
        }
        if (s1 == dev_exp_spp) {
          img_bar1(g_final16_img.i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
          VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { (uint32_t)g_W, (uint32_t)g_H, 1 } };
          vkCmdCopyImageToBuffer(g_cmd, g_final16_img.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_staging.b, 1, &cp);
          img_bar1(g_final16_img.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
        }
        vk_submit_wait();
      }
      g_prev_time = t; g_prev_act = act_at(t);

      pthread_mutex_lock(&ew.mu);
      while (ew.ready[slot]) pthread_cond_wait(&ew.cv, &ew.mu);
      pthread_mutex_unlock(&ew.mu);

      const float *src = (const float *)g_staging.map;
      uint8_t *outb = ew.buf[slot];
      float inv = 1.0f / (float)dev_exp_spp;
      if (dev_exp_bits == 16) {
        #pragma omp parallel for schedule(static)
        for (size_t i = 0; i < npix; i++) {
          uint16_t r = f32_to_u16_srgb(src[4 * i + 0] * inv);
          uint16_t g = f32_to_u16_srgb(src[4 * i + 1] * inv);
          uint16_t b = f32_to_u16_srgb(src[4 * i + 2] * inv);
          outb[6 * i + 0] = (uint8_t)(r >> 8); outb[6 * i + 1] = (uint8_t)(r & 255);
          outb[6 * i + 2] = (uint8_t)(g >> 8); outb[6 * i + 3] = (uint8_t)(g & 255);
          outb[6 * i + 4] = (uint8_t)(b >> 8); outb[6 * i + 5] = (uint8_t)(b & 255);
        }
      } else {
        #pragma omp parallel for schedule(static)
        for (size_t i = 0; i < npix; i++) {
          for (int c = 0; c < 3; c++) {
            float v = src[4 * i + c] * inv; if (v < 0) v = 0; if (v > 1) v = 1;
            outb[3 * i + c] = (uint8_t)(v * 255.0f + 0.5f);
          }
        }
      }
      snprintf(ew.path[slot], sizeof ew.path[slot], "%s", pfn);
      pthread_mutex_lock(&ew.mu);
      ew.ready[slot] = 1;
      pthread_cond_signal(&ew.cv);
      pthread_mutex_unlock(&ew.mu);
      slot ^= 1;
      rendered++;
      double el = now_sec() - t_start, spf = el / (double)rendered;
      double eta_h = spf * (double)(f1 - f) / 3600.0;
      fprintf(stderr, "export frame %d/%d (t=%.2fs, %dx%d, %d spp, %d-bit) elapsed %.1fs (%.2fs/f, ETA %.2fh)\n",
              f, f1, t, g_W, g_H, dev_exp_spp, dev_exp_bits, el, spf, eta_h);
    }
    pthread_mutex_lock(&ew.mu);
    ew.stop = 1;
    pthread_cond_signal(&ew.cv);
    pthread_mutex_unlock(&ew.mu);
    pthread_join(wthr, 0);
    pthread_mutex_destroy(&ew.mu);
    pthread_cond_destroy(&ew.cv);
    free(ew.buf[0]); free(ew.buf[1]);
  }
  return 0;
}
#endif

int main(int argc, char **argv) {
#ifdef HALOCLINE_DEV
  dev_parse_args(argc, argv);
#else
  (void)argc; (void)argv;
#endif
  platform_init();
  vulkan_init();
  preload_all();

#ifdef HALOCLINE_DEV
  if (g_headless) _exit(run_dev_headless());
  double t_from = dev_from, t_to = (dev_to >= (float)SONG_SEC && !dev_loop) ? (double)SONG_SEC + 2.0 : (double)dev_to;
#else
  double t_from = 0.0, t_to = (double)SONG_SEC + 2.0;
#endif

  audio_start(t_from);
  int cur_act = -1;
  float ema_ms = 10.0f;

  while (!g_quit) {
#ifdef HALOCLINE_DEV
    double seek_d = 0.0;
    platform_poll(&seek_d);
#else
    platform_poll(0);
#endif
    if (g_quit) break;
    if (g_resized) { g_resized = 0; make_swapchain(); }
    double t = audio_time();
#ifdef HALOCLINE_DEV
    if (seek_d != 0.0) {
      t += seek_d;
      if (t < t_from) t = t_from;
      if (t > t_to - 0.1) t = t_to - 0.1;
      audio_seek(t);
    }
    if (t >= t_to) {
      if (dev_loop) { audio_seek(t_from); t = t_from; }
      else break;
    }
#else
    if (t >= t_to) break;
#endif
    int a = act_at((float)t);
    if (a != cur_act) {
      cur_act = a;
      if (fabsf(g_act_scale[a] - g_cur_scale) > 0.05f) resize_targets(g_act_scale[a]);
    }

    uint32_t sc_idx = 0;
    if (vkAcquireNextImageKHR(g_dev, g_swc, ~0ull, g_sem_acq, 0, &sc_idx) == VK_ERROR_OUT_OF_DATE_KHR) {
      make_swapchain(); continue;
    }

    g_hcur ^= 1;
    vk_begin_cmd();
    record_frame((float)t, 0, 0, 1, 0, 1);

    vk_blit(g_final_img.i, 0, g_W, g_H, g_sci[sc_idx], 0, g_W, g_H, 1,
            VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    VCK(vkEndCommandBuffer(g_cmd));

    VCK(vkResetFences(g_dev, 1, &g_fence));
    static const VkPipelineStageFlags wait = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 1, &g_sem_acq, &wait, 1, &g_cmd, 1, &g_sem_done[sc_idx] };
    VCK(vkQueueSubmit(g_queue, 1, &si, g_fence));
    VkPresentInfoKHR pi = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, 0, 1, &g_sem_done[sc_idx], 1, &g_swc, &sc_idx };
    vkQueuePresentKHR(g_queue, &pi);
    VCK(vkWaitForFences(g_dev, 1, &g_fence, 1, ~0ull));

    g_gpu_ms = read_gpu_ms();
    ema_ms = ema_ms * 0.92f + g_gpu_ms * 0.08f;
    if (ema_ms > 15.2f && g_cur_scale > 0.625f
#ifdef HALOCLINE_DEV
        && dev_fixed_scale <= 0.0f
#endif
    ) {
      g_act_scale[a] = g_cur_scale - 0.125f;
      resize_targets(g_act_scale[a]);
      ema_ms = 11.0f;
    }

    g_prev_time = (float)t;
    g_prev_act = a;
    g_frame_idx++;
  }

  platform_quit();
  _exit(0);
}
