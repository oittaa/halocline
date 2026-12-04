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
#include <unistd.h>
#include <pthread.h>
#ifdef _OPENMP
#include <omp.h>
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
static uint32_t g_qfam;
static VkPhysicalDeviceMemoryProperties g_memp;
static VkPhysicalDeviceProperties g_gpup;
static VkCommandPool g_cpool;
static VkDescriptorPool g_dpool;
static VkCommandBuffer g_cmds[2]; /* [0]=main frame, [1]=reusable oneshot */
#define g_cmd    (g_cmds[0])
#define g_cmd_ot (g_cmds[1])
static VkFence g_fence, g_fence_ot;
static VkSemaphore g_sem_acq, g_sem_done[8];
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
  VkImage i; VkImageView v, v_mip0; VkDeviceMemory m;
  uint32_t w, h, d, layers, mips; VkFormat fmt;
} VkImg;

typedef struct {
  VkAccelerationStructureKHR h;
  VkBuf buf, scratch;
  VkDeviceAddress addr;
} VkAcc;

static VkBuf g_staging;
#define STAGING_SZ (64u << 20)

/* Static baked assets (indexed array for table-driven preload allocation!) */
enum {
  IMG_NOISE3D = 0, IMG_PLUME3D, IMG_CAUSTIC, IMG_MAT_ALB, IMG_MAT_NRM,
#if !HALOCLINE_NO_FLUID_SIM
  IMG_FLUID3D,
#endif
  IMG_STATIC_CNT
};
static VkImg g_simg[IMG_STATIC_CNT], g_fontsdf;
#define g_noise3d  (g_simg[IMG_NOISE3D])
#define g_plume3d  (g_simg[IMG_PLUME3D])
#define g_caustic  (g_simg[IMG_CAUSTIC])
#define g_mat_alb  (g_simg[IMG_MAT_ALB])
#define g_mat_nrm  (g_simg[IMG_MAT_NRM])
#if !HALOCLINE_NO_FLUID_SIM
#define g_fluid3d  (g_simg[IMG_FLUID3D])
#endif

static VkBuf g_geo_vert, g_geo_idx, g_mesh_range, g_dyn_inst, g_boids, g_caust_accum, g_sync_buf;
static VkBuf g_static_inst_buf;
static VkAcc g_blas[MESH_COUNT], g_tlas_static, g_tlas_dyn;

#define N_DYN_MAX  16384u
#define CAUST_SZ   1024u  /* 4x sharper live photon-splatted underwater caustics */
#define MAT_SZ     4096u  /* 4x sharper 4K PBR texture atlas (~1.79 GB VRAM w/ 13 mips) */
#define MAT_LAYERS 10u
#define MAT_MIPS   13u
#define N_ACTS     7

/* Per-resolution render targets */
static uint32_t g_fw, g_fh, g_taa_mips;
static VkImg g_rt[7]; /* 0:scene 1:aux 2:hist0 3:hist1 4:bloom 5:final 6:final16 */
#define g_scene_img   (g_rt[0])
#define g_aux_img     (g_rt[1])
#define g_hist        (g_rt + 2)
#define g_bloom_img   (g_rt[4])
#define g_final_img   (g_rt[5])
#define g_final16_img (g_rt[6])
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

static float g_act_scale[N_ACTS], g_cur_scale, g_prev_time;
static uint32_t g_frame_idx;
static int g_prev_act;
static double g_gpu_ms;

static uint32_t g_kelp_rest_off = 0, g_kelp_anim_v_total = 0;
static const uint8_t ANIM_MESHES[17] = {
  MESH_KELP0, MESH_KELP1, MESH_KELP2, MESH_KELP3, MESH_REEF_SEAFAN, MESH_REEF_SEAFAN1,
  MESH_DYN_NARWHAL, MESH_DYN_NARWHAL1, MESH_DYN_NARWHAL2,
  MESH_SEA_FAN, MESH_SEA_FAN1, MESH_GLASS_SPONGE, MESH_GLASS_SPONGE1,
  MESH_DYN_BIRD, MESH_DYN_BIRD1, MESH_DYN_BIRD2, MESH_DYN_BIRD3
};

static int is_anim_blas(int mesh_id) {
  for (int i = 0; i < 17; i++) if (ANIM_MESHES[i] == mesh_id) return 1;
  return 0;
}

/* ---- Compact Vulkan helpers ---- */
static uint32_t find_mem(uint32_t bits, VkMemoryPropertyFlags want) {
  for (uint32_t i = 0; i < g_memp.memoryTypeCount; i++)
    if (((bits >> i) & 1u) && (g_memp.memoryTypes[i].propertyFlags & want) == want) return i;
  _exit(1);
}

static void vk_begin_cmd(VkCommandBuffer c) {
  static const VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, 0, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
  VCK(vkBeginCommandBuffer(c, &bi));
}

static void vk_submit_wait(VkCommandBuffer c, VkFence f) {
  VCK(vkEndCommandBuffer(c));
  VCK(vkResetFences(g_dev, 1, &f));
  VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 0, 0, 0, 1, &c };
  VCK(vkQueueSubmit(g_queue, 1, &si, f));
  VCK(vkWaitForFences(g_dev, 1, &f, 1, ~0ull));
}

static VkCommandBuffer vk_oneshot_begin(void) { vk_begin_cmd(g_cmd_ot); return g_cmd_ot; }
static void vk_oneshot_end(VkCommandBuffer c) { vk_submit_wait(c, g_fence_ot); }

static void vk_barrier_all(VkCommandBuffer c) {
  static const VkMemoryBarrier2 mb = { VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, 0,
    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT };
  static const VkDependencyInfo di = { VK_STRUCTURE_TYPE_DEPENDENCY_INFO, 0, 0, 1, &mb };
  vkCmdPipelineBarrier2(c, &di);
}

static void img_bar(VkCommandBuffer c, VkImage img, VkImageLayout oldL, VkImageLayout newL, uint32_t baseMip, uint32_t mipCnt) {
  VkImageMemoryBarrier2 b = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2, 0,
    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT,
    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT,
    oldL, newL, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED, img,
    { VK_IMAGE_ASPECT_COLOR_BIT, baseMip, mipCnt, 0, VK_REMAINING_ARRAY_LAYERS } };
  VkDependencyInfo di = { VK_STRUCTURE_TYPE_DEPENDENCY_INFO, 0, 0, 0, 0, 0, 0, 1, &b };
  vkCmdPipelineBarrier2(c, &di);
}
static void img_bar1(VkCommandBuffer c, VkImage img, VkImageLayout o, VkImageLayout n) { img_bar(c, img, o, n, 0, 1); }

static VkBuf vk_mkbuf(VkDeviceSize sz, int host) {
  VkBuf B = {0};
  B.sz = sz = (sz + 255u) & ~(VkDeviceSize)255u;
  VkBufferCreateInfo bi = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, 0, 0, sz,
    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
    VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
    VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR |
    VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
    VK_SHARING_MODE_EXCLUSIVE };
  VCK(vkCreateBuffer(g_dev, &bi, 0, &B.b));
  VkMemoryRequirements r; vkGetBufferMemoryRequirements(g_dev, B.b, &r);
  static const VkMemoryAllocateFlagsInfo fi = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, 0, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT, 0 };
  VkMemoryAllocateInfo ai = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, &fi, r.size,
    find_mem(r.memoryTypeBits, host ? (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) };
  VCK(vkAllocateMemory(g_dev, &ai, 0, &B.m));
  VCK(vkBindBufferMemory(g_dev, B.b, B.m, 0));
  if (host) VCK(vkMapMemory(g_dev, B.m, 0, sz, 0, &B.map));
  VkBufferDeviceAddressInfo dai = { VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, 0, B.b };
  B.addr = vkGetBufferDeviceAddress(g_dev, &dai);
  return B;
}

static void vk_upload(VkBuf *dst, const void *src, VkDeviceSize sz) {
  const uint8_t *p = (const uint8_t *)src;
  for (VkDeviceSize off = 0; sz; ) {
    VkDeviceSize n = sz < STAGING_SZ ? sz : STAGING_SZ;
    memcpy(g_staging.map, p, (size_t)n);
    VkCommandBuffer c = vk_oneshot_begin();
    VkBufferCopy r = { 0, off, n };
    vkCmdCopyBuffer(c, g_staging.b, dst->b, 1, &r);
    vk_oneshot_end(c);
    p += n; off += n; sz -= n;
  }
}

static void vk_zero(VkBuf *dst) {
  VkCommandBuffer c = vk_oneshot_begin();
  vkCmdFillBuffer(c, dst->b, 0, VK_WHOLE_SIZE, 0);
  vk_oneshot_end(c);
}

static VkImg vk_mkimg_ex(uint32_t w, uint32_t h, uint32_t d, uint32_t layers, VkFormat fmt, uint32_t mips, VkImageUsageFlags usage) {
  VkImg I = { .w = w, .h = h, .d = d, .layers = layers, .mips = mips, .fmt = fmt };
  VkImageType it = d > 1 ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
  VkImageViewType ivt = d > 1 ? VK_IMAGE_VIEW_TYPE_3D : (layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D);
  VkImageCreateInfo ci = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, 0, 0, it, fmt, { w, h, d }, mips, layers,
    VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_TILING_OPTIMAL, usage, VK_SHARING_MODE_EXCLUSIVE, 0, 0, VK_IMAGE_LAYOUT_UNDEFINED };
  VCK(vkCreateImage(g_dev, &ci, 0, &I.i));
  VkMemoryRequirements r; vkGetImageMemoryRequirements(g_dev, I.i, &r);
  VkMemoryAllocateInfo ai = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, r.size, find_mem(r.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) };
  VCK(vkAllocateMemory(g_dev, &ai, 0, &I.m));
  VCK(vkBindImageMemory(g_dev, I.i, I.m, 0));
  VkImageViewCreateInfo vi = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, 0, 0, I.i, ivt, fmt, {0},
    { VK_IMAGE_ASPECT_COLOR_BIT, 0, mips, 0, layers } };
  VCK(vkCreateImageView(g_dev, &vi, 0, &I.v));
  if (layers > 1) { vi.subresourceRange.levelCount = 1; VCK(vkCreateImageView(g_dev, &vi, 0, &I.v_mip0)); }
  VkCommandBuffer c = vk_oneshot_begin();
  img_bar(c, I.i, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, 0, mips);
  vk_oneshot_end(c);
  return I;
}
#define vk_mkimg(w,h,d,fmt,mips,u) vk_mkimg_ex(w,h,d,1,fmt,mips,u)

static void vk_upload_img(VkImg *I, const void *src, size_t bytes) {
  memcpy(g_staging.map, src, bytes);
  VkCommandBuffer c = vk_oneshot_begin();
  img_bar1(c, I->i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
  VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { I->w, I->h, I->d } };
  vkCmdCopyBufferToImage(c, g_staging.b, I->i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
  img_bar1(c, I->i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
  vk_oneshot_end(c);
}

static void gen_mips(VkCommandBuffer c, VkImg *I) {
  uint32_t nl = I->layers ? I->layers : 1u;
  int32_t mw = (int32_t)I->w, mh = (int32_t)I->h;
  for (uint32_t m = 1; m < I->mips; m++) {
    int32_t nw = mw > 1 ? mw / 2 : 1, nh = mh > 1 ? mh / 2 : 1;
    img_bar(c, I->i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, m - 1, 1);
    img_bar(c, I->i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, m, 1);
    VkImageBlit bl = {
      { VK_IMAGE_ASPECT_COLOR_BIT, m - 1, 0, nl }, { { 0, 0, 0 }, { mw, mh, 1 } },
      { VK_IMAGE_ASPECT_COLOR_BIT, m,     0, nl }, { { 0, 0, 0 }, { nw, nh, 1 } }
    };
    vkCmdBlitImage(c, I->i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, I->i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_LINEAR);
    img_bar(c, I->i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, m - 1, 1);
    img_bar(c, I->i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, m, 1);
    mw = nw; mh = nh;
  }
}

#if !HALOCLINE_NO_TEX_SYNTH
/* Legacy CPU tex_synth.h hook (removed when HALOCLINE_NO_TEX_SYNTH is set in Phase 2).
 * Uploads 2048^2 CPU layers safely into our 4096^2 PBR atlas via mip1 -> mip0 linear blit. */
static void upload_mat_layer_2k(int layer, const uint8_t *alb, const uint8_t *nrm) {
  VkDeviceSize bytes = (VkDeviceSize)TS_SZ * (VkDeviceSize)TS_SZ * 4u;
  memcpy((uint8_t *)g_staging.map,         alb, (size_t)bytes);
  memcpy((uint8_t *)g_staging.map + bytes, nrm, (size_t)bytes);
  VkCommandBuffer c = vk_oneshot_begin();
  VkImage imgs[2] = { g_mat_alb.i, g_mat_nrm.i };
  for (int k = 0; k < 2; k++) {
    img_bar(c, imgs[k], VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, 1);
    VkBufferImageCopy cp = { k ? bytes : 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 1, (uint32_t)layer, 1 }, { 0, 0, 0 }, { TS_SZ, TS_SZ, 1 } };
    vkCmdCopyBufferToImage(c, g_staging.b, imgs[k], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
    img_bar(c, imgs[k], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, 1, 1);
    img_bar1(c, imgs[k], VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageBlit bl = {
      { VK_IMAGE_ASPECT_COLOR_BIT, 1, (uint32_t)layer, 1 }, { { 0, 0, 0 }, { TS_SZ, TS_SZ, 1 } },
      { VK_IMAGE_ASPECT_COLOR_BIT, 0, (uint32_t)layer, 1 }, { { 0, 0, 0 }, { (int32_t)MAT_SZ, (int32_t)MAT_SZ, 1 } }
    };
    vkCmdBlitImage(c, imgs[k], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, imgs[k], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_LINEAR);
    img_bar(c, imgs[k], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, 1, 1);
    img_bar1(c, imgs[k], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
  }
  vk_oneshot_end(c);
}
#endif

/* ---- Compact Unified Acceleration Structure Helpers ---- */
static VkAccelerationStructureGeometryKHR as_geom_tri(int mesh_id) {
  MeshRange *mr = &g_geo.ranges[mesh_id];
  VkAccelerationStructureGeometryKHR g = {
    .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
    .geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR, .flags = VK_GEOMETRY_OPAQUE_BIT_KHR,
    .geometry.triangles = {
      .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR,
      .vertexFormat = VK_FORMAT_R32G32B32_SFLOAT,
      .vertexData.deviceAddress = g_geo_vert.addr + (VkDeviceSize)mr->v_off * sizeof(GeoVert),
      .vertexStride = sizeof(GeoVert), .maxVertex = mr->v_cnt ? mr->v_cnt - 1 : 0,
      .indexType = VK_INDEX_TYPE_UINT32,
      .indexData.deviceAddress = g_geo_idx.addr + (VkDeviceSize)mr->i_off * sizeof(uint32_t)
    }
  };
  return g;
}

static VkAccelerationStructureGeometryKHR as_geom_inst(VkDeviceAddress addr) {
  VkAccelerationStructureGeometryKHR g = {
    .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
    .geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR, .flags = VK_GEOMETRY_OPAQUE_BIT_KHR,
    .geometry.instances = {
      .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
      .data.deviceAddress = addr
    }
  };
  return g;
}

static void as_cmd(VkCommandBuffer c, VkAcc *A, const VkAccelerationStructureGeometryKHR *g,
                   VkAccelerationStructureTypeKHR type, VkBuildAccelerationStructureFlagsKHR flags,
                   uint32_t cnt, int update) {
  VkAccelerationStructureBuildGeometryInfoKHR bi = {
    .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
    .type = type, .flags = flags,
    .mode = update ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR : VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
    .srcAccelerationStructure = update ? A->h : 0, .dstAccelerationStructure = A->h,
    .geometryCount = 1, .pGeometries = g, .scratchData.deviceAddress = A->scratch.addr
  };
  VkAccelerationStructureBuildRangeInfoKHR ri = { cnt, 0, 0, 0 };
  const VkAccelerationStructureBuildRangeInfoKHR *pri = &ri;
  vkCmdBuildAccelerationStructuresKHR(c, 1, &bi, &pri);
}

static void as_init(VkAcc *A, const VkAccelerationStructureGeometryKHR *g,
                    VkAccelerationStructureTypeKHR type, VkBuildAccelerationStructureFlagsKHR flags, uint32_t cnt) {
  VkAccelerationStructureBuildGeometryInfoKHR bi = {
    .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
    .type = type, .flags = flags, .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
    .geometryCount = 1, .pGeometries = g
  };
  VkAccelerationStructureBuildSizesInfoKHR sz = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR };
  vkGetAccelerationStructureBuildSizesKHR(g_dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &bi, &cnt, &sz);
  A->buf = vk_mkbuf(sz.accelerationStructureSize, 0);
  A->scratch = vk_mkbuf(sz.buildScratchSize > sz.updateScratchSize ? sz.buildScratchSize : sz.updateScratchSize, 0);
  VkAccelerationStructureCreateInfoKHR ci = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR, 0, 0, A->buf.b, 0, sz.accelerationStructureSize, type };
  VCK(vkCreateAccelerationStructureKHR(g_dev, &ci, 0, &A->h));
  VkCommandBuffer c = vk_oneshot_begin();
  as_cmd(c, A, g, type, flags, cnt, 0);
  vk_barrier_all(c);
  vk_oneshot_end(c);
  if (type == VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR) {
    VkAccelerationStructureDeviceAddressInfoKHR dai = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR, 0, A->h };
    A->addr = vkGetAccelerationStructureDeviceAddressKHR(g_dev, &dai);
  }
}

/* ---- Shader stage compilation (via libshaderc.so.1) ---- */
static VkShaderModule vk_compile_stage(int stage_id, const char *dev_file, int use_common, int use_nrc, const char *defs) {
  size_t src_len = 0, spv_bytes = 0;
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

typedef struct { VkShaderModule sms[9]; int use_nrc; } ShCompileJob;
static void compile_main_stage_fn(int i, void *ud) {
  ShCompileJob *j = (ShCompileJob *)ud;
  int want_nrc = (i == SH_SCENE) && j->use_nrc;
  const char *defs = want_nrc ? "#define USE_NRC 1\n" : "";
#ifdef HALOCLINE_DEV
  const char *fn = SH_FILES[i];
#else
  const char *fn = 0;
#endif
  j->sms[i] = vk_compile_stage(i, fn, 1, want_nrc, defs);
}

/* ---- Swapchain & dev loading bar ---- */
static void make_swapchain(void) {
  if (g_headless) return;
  vkDeviceWaitIdle(g_dev);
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
}

#ifdef HALOCLINE_DEV
static void draw_loading(float frac) {
  if (g_headless || !g_swc) return;
  uint32_t idx = 0;
  if (vkAcquireNextImageKHR(g_dev, g_swc, ~0ull, g_sem_acq, 0, &idx) != VK_SUCCESS) return;
  VkCommandBuffer c = g_cmd;
  VCK(vkResetFences(g_dev, 1, &g_fence));
  vk_begin_cmd(c);
  img_bar1(c, g_sci[idx], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
  VkClearColorValue bg = {{ 0.008f + 0.03f * frac, 0.024f + 0.14f * frac, 0.048f + 0.22f * frac, 1.0f }};
  VkImageSubresourceRange sr = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
  vkCmdClearColorImage(c, g_sci[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &bg, 1, &sr);
  int bw = g_W / 3, bh = 4, bx = (g_W - bw) / 2, by = g_H / 2, fw = (int)(bw * frac);
  if (fw < 2) fw = 2;
  uint32_t *pix = (uint32_t *)g_staging.map;
  for (int i = 0; i < bw * bh; i++) pix[i] = ((i % bw) < fw) ? 0xFFF2D45Cu : 0xFF281A10u;
  VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { bx, by, 0 }, { (uint32_t)bw, (uint32_t)bh, 1 } };
  vkCmdCopyBufferToImage(c, g_staging.b, g_sci[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
  img_bar1(c, g_sci[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
  VCK(vkEndCommandBuffer(c));
  VkPipelineStageFlags wait = VK_PIPELINE_STAGE_TRANSFER_BIT;
  VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 1, &g_sem_acq, &wait, 1, &c, 1, &g_sem_done[idx] };
  VCK(vkQueueSubmit(g_queue, 1, &si, g_fence));
  VCK(vkWaitForFences(g_dev, 1, &g_fence, 1, ~0ull));
  VkPresentInfoKHR pi = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, 0, 1, &g_sem_done[idx], 1, &g_swc, &idx };
  vkQueuePresentKHR(g_queue, &pi);
  platform_poll(0);
}
#else
#define draw_loading(f) ((void)0)
#endif

/* ---- Render target allocation & descriptor update ---- */
static void update_descriptors(void) {
  static VkWriteDescriptorSet w[36];
  static VkDescriptorImageInfo im[36];
  static VkDescriptorBufferInfo bf[36];
  static VkWriteDescriptorSetAccelerationStructureKHR asi[2];
  asi[0].sType = asi[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR;
  asi[0].accelerationStructureCount = asi[1].accelerationStructureCount = 1;
  asi[0].pAccelerationStructures = &g_tlas_static.h;
  asi[1].pAccelerationStructures = &g_tlas_dyn.h;

#if !HALOCLINE_NO_FLUID_SIM
  for (int m = 0; m < 2; m++)
#endif
  for (int k = 0; k < 2; k++) {
#if !HALOCLINE_NO_FLUID_SIM
    VkDescriptorSet dst_ds = m ? g_ds_magma[k] : g_ds[k];
    VkImageView v_plume = (m && g_fluid3d.v) ? g_fluid3d.v : g_plume3d.v;
#else
    VkDescriptorSet dst_ds = g_ds[k];
    VkImageView v_plume = g_plume3d.v;
#endif
    static VkImageView views[36];
    static VkBuffer bufs[36];
    views[0]  = views[13] = g_noise3d.v;
    views[1]  = v_plume;         views[14] = g_plume3d.v;
    views[2]  = views[3]  = views[15] = views[16] = g_caustic.v;
    views[4]  = g_fontsdf.v;
    views[17] = views[19] = g_scene_img.v;
    views[18] = g_aux_img.v;
    views[20] = g_hist[1 - k].v; views[21] = views[22] = g_hist[k].v;
    views[23] = views[24] = g_bloom_img.v;
    views[25] = g_final_img.v;
#ifdef HALOCLINE_DEV
    views[26] = g_final16_img.v;
#else
    views[26] = g_final_img.v;
#endif
    views[32] = g_mat_alb.v;     views[33] = g_mat_nrm.v;     views[34] = g_mat_alb.v_mip0;views[35] = g_mat_nrm.v_mip0;

    bufs[7]  = g_geo_vert.b;  bufs[8]  = g_geo_idx.b;    bufs[9]  = g_mesh_range.b; bufs[10] = g_dyn_inst.b;
    bufs[11] = g_boids.b;     bufs[12] = g_caust_accum.b;
    bufs[27] = NRC_BUF_W16E;  bufs[28] = NRC_BUF_B16E;   bufs[29] = NRC_BUF_SF;     bufs[30] = NRC_BUF_ST;
    bufs[31] = g_sync_buf.b;

    for (uint32_t i = 0; i < 36; i++) {
      w[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
      w[i].dstSet = dst_ds; w[i].dstBinding = i; w[i].descriptorCount = 1;
      uint8_t kd = DESC_KIND[i];
#if !HALOCLINE_NO_FLUID_SIM
      if (m && i == 1 && g_fluid3d.v) kd = 7;
#endif
      if (kd <= 3 || kd == 7) {
        im[i].sampler = (kd == 1) ? g_smp_rep : (kd == 2) ? g_smp_clamp :
#if !HALOCLINE_NO_FLUID_SIM
                        (kd == 7) ? g_smp_plume :
#endif
                        0;
        im[i].imageView = views[i];
        im[i].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        w[i].descriptorType = (kd == 3) ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        w[i].pImageInfo = &im[i];
      } else if (kd == 4) {
        bf[i].buffer = bufs[i]; bf[i].range = VK_WHOLE_SIZE;
        w[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        w[i].pBufferInfo = &bf[i];
      } else {
        w[i].pNext = &asi[kd - 5];
        w[i].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
      }
    }
    vkUpdateDescriptorSets(g_dev, 36, w, 0, 0);
  }
}

static void resize_targets(float scale) {
  vkDeviceWaitIdle(g_dev);
  g_cur_scale = scale;
  g_fw = (uint32_t)((int)(g_W * scale + 0.5f) & ~1);
  g_fh = (uint32_t)((int)(g_H * scale + 0.5f) & ~1);
  if (g_fw < 320) g_fw = 320;
  if (g_fh < 180) g_fh = 180;
  g_taa_mips = 1;
  for (uint32_t m = g_fw > g_fh ? g_fw : g_fh; m > 16 && g_taa_mips < 7; m >>= 1) g_taa_mips++;

  VkImageUsageFlags u_rw = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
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
    g_rt[i] = vk_mkimg(i < 5 ? g_fw : (uint32_t)g_W, i < 5 ? g_fh : (uint32_t)g_H, 1,
                       (i == 5) ? VK_FORMAT_R8G8B8A8_UNORM : VK_FORMAT_R16G16B16A16_SFLOAT,
                       (i == 2 || i == 3) ? g_taa_mips : 1u, u_rw);
  }
  g_prev_time = -10.0f;
  update_descriptors();
}

static int act_at(float t) {
  static const float ends[6] = { 30.f, 60.f, 90.f, 120.f, 142.5f, 168.75f };
  for (int i = 0; i < 6; i++) if (t < ends[i]) return i;
  return 6;
}

static float halton(uint32_t i, uint32_t b) {
  float f = 1.0f, r = 0.0f;
  for (; i; i /= b) { f /= (float)b; r += f * (float)(i % b); }
  return r;
}

static void dispatch_pipe(VkCommandBuffer c, int pid, const PushC *pc, uint32_t gx, uint32_t gy, uint32_t gz) {
#if !HALOCLINE_NO_FLUID_SIM
  VkDescriptorSet ds = (pid == SH_SCENE && (((pc->flags >> 8) & 0xFFu) == 3u) && g_fluid3d.v)
                     ? g_ds_magma[g_hcur] : g_ds[g_hcur];
#else
  VkDescriptorSet ds = g_ds[g_hcur];
#endif
  vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, g_pipes[pid]);
  vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, g_pl, 0, 1, &ds, 0, 0);
  vkCmdPushConstants(c, g_pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(PushC), pc);
  vkCmdDispatch(c, gx, gy, gz);
  vk_barrier_all(c);
}

static void refit_anim_group(VkCommandBuffer c, const PushC *base_pc, float p2_val, uint32_t vcnt,
                             int m_off, int m_cnt, int refit_static) {
  if (!vcnt) return;
  PushC pc = *base_pc;
  pc.p2 = p2_val;
  if (p2_val == 1.0f) pc.n_dyn = vcnt;
  dispatch_pipe(c, SH_SIM_BOIDS, &pc, (vcnt + 63u) / 64u, 1, 1);
  VkBuildAccelerationStructureFlagsKHR fl = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR;
  for (int k = 0; k < m_cnt; k++) {
    int mid = ANIM_MESHES[m_off + k];
    VkAccelerationStructureGeometryKHR g = as_geom_tri(mid);
    as_cmd(c, &g_blas[mid], &g, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, fl, g_geo.ranges[mid].i_cnt / 3u, 1);
  }
  vk_barrier_all(c);
  if (refit_static) {
    VkAccelerationStructureGeometryKHR gt = as_geom_inst(g_static_inst_buf.addr);
    as_cmd(c, &g_tlas_static, &gt, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, fl, g_geo.ninst, 1);
    vk_barrier_all(c);
  }
}

/* ---- Unified Frame Recorder (handles normal frames, 4K export, AND lightweight NRC pre-warm!) ---- */
#ifdef HALOCLINE_DEV
static void record_frame_ex(VkCommandBuffer c, float t, int export_mode, int spp_idx, int spp_total,
                            int reset_hist, int do_nrc_train, int warm_only, uint32_t frame_num) {
#else
static void record_frame_ex(VkCommandBuffer c, float t, int reset_hist, int do_nrc_train, int warm_only, uint32_t frame_num) {
  enum { export_mode = 0, spp_idx = 0, spp_total = 1 };
#endif
  int act = act_at(t);
  int hist_valid = (!warm_only && !reset_hist && act == g_prev_act && fabsf(t - g_prev_time) < 0.25f) ? 1 : 0;
  static const uint16_t ACT_NDYN[N_ACTS] = { 10006, 10006, 1024, 4096, 1280, 6000, 1814 };
  uint32_t n_dyn = ACT_NDYN[act];
  uint32_t hidx = export_mode ? (uint32_t)(spp_idx + 1) : ((frame_num & 63u) + 1u);

  static PushC pc;
  pc.time = t; pc.prev_time = hist_valid ? g_prev_time : t;
  pc.w = g_fw; pc.h = g_fh; pc.out_w = (uint32_t)g_W; pc.out_h = (uint32_t)g_H;
  pc.frame = frame_num;
  pc.flags = (uint32_t)(hist_valid | (export_mode ? 2 : 0) | (g_nrc.enabled ? 4 : 0)
#ifdef HALOCLINE_DEV
             | (dev_nrc_dream ? 8 : 0)
#endif
             ) | ((uint32_t)act << 8);
  pc.jx = halton(hidx, 2) - 0.5f; pc.jy = halton(hidx, 3) - 0.5f;
  pc.scale = g_cur_scale; pc.exposure = 1.0f;
  memcpy(pc.nrc_off, g_nrc.off16, 20);
#ifdef HALOCLINE_DEV
  pc.p0 = (float)spp_idx; pc.p1 = (float)spp_total;
#endif
  pc.p2 = 0.0f;
  pc.sync_len = NSYNC; pc.n_dyn = n_dyn;

  if (!warm_only) {
    vkCmdResetQueryPool(c, g_qpool, 0, 2);
    vkCmdWriteTimestamp(c, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, g_qpool, 0);
#if HALOCLINE_USE_NRC
    if (g_nrc.enabled && g_nrc.snap_ready[act] && act != g_nrc.active_snap_act)
      nrc_record_restore_act(c, act);
#endif
  }

  if (act <= 1 || (act == 4 && t < 138.2f) || act >= 5) {
    vkCmdFillBuffer(c, g_caust_accum.b, 0, (VkDeviceSize)CAUST_SZ * CAUST_SZ * 16u, 0);
    vk_barrier_all(c);
    for (int p = 0; p < 2; p++) {
      pc.p2 = (float)p;
      dispatch_pipe(c, SH_BAKE_CAUSTIC, &pc, CAUST_SZ / 8u, CAUST_SZ / 8u, 1);
    }
  }

  if (act == 5) refit_anim_group(c, &pc, 2.0f, g_geo.ranges[MESH_DYN_NARWHAL].v_cnt * 3u, 6, 3, 0);
  if (act == 6) refit_anim_group(c, &pc, 4.0f, g_geo.ranges[MESH_DYN_BIRD].v_cnt * 4u, 13, 4, 0);

  pc.p2 = 0.0f;
  dispatch_pipe(c, SH_SIM_BOIDS, &pc, (n_dyn + 63u) / 64u, 1, 1);
  VkAccelerationStructureGeometryKHR gt = as_geom_inst(g_dyn_inst.addr);
  as_cmd(c, &g_tlas_dyn, &gt, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
         VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR, n_dyn, 0);
  vk_barrier_all(c);

  if (act <= 1) refit_anim_group(c, &pc, 1.0f, g_kelp_anim_v_total, 0, 6, 1);
  if (act == 2) refit_anim_group(c, &pc, 3.0f, g_act2_phys_v_total, 9, 4, 1);

  uint32_t gx = (g_fw + 7u) / 8u, gy = (g_fh + 7u) / 8u;
  dispatch_pipe(c, SH_SCENE, &pc, gx, gy, 1);

  if (g_nrc.enabled && do_nrc_train)
    nrc_record_step(c, ((g_fw + 15u) / 16u) * ((g_fh + 15u) / 16u));

  if (warm_only) return;

  dispatch_pipe(c, SH_TAA, &pc, gx, gy, 1);
  gen_mips(c, &g_hist[g_hcur]);
  dispatch_pipe(c, SH_DOF_BLOOM, &pc, gx, gy, 1);
  dispatch_pipe(c, SH_POST, &pc, ((uint32_t)g_W + 7u) / 8u, ((uint32_t)g_H + 7u) / 8u, 1);
  vkCmdWriteTimestamp(c, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, g_qpool, 1);
}
#ifdef HALOCLINE_DEV
#define record_frame(c, t, ex, si, st, rh, dn) record_frame_ex(c, t, ex, si, st, rh, dn, 0, g_frame_idx)
#define record_warm(c, t, fn)                  record_frame_ex(c, t, 0, 0, 1, 1, 1, 1, fn)
#else
#define record_frame(c, t, ex, si, st, rh, dn) record_frame_ex(c, t, rh, dn, 0, g_frame_idx)
#define record_warm(c, t, fn)                  record_frame_ex(c, t, 1, 1, 1, fn)
#endif

static double read_gpu_ms(void) {
  uint64_t ts[2] = { 0, 0 };
  vkGetQueryPoolResults(g_dev, g_qpool, 0, 2, 16, ts, 8, VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
  return (double)(ts[1] - ts[0]) * (double)g_gpup.limits.timestampPeriod * 1e-6;
}

static void render_offline_frame(float t, int reset_hist, int do_nrc) {
  g_hcur ^= 1;
  vk_begin_cmd(g_cmd);
  record_frame(g_cmd, t, 0, 0, 1, reset_hist, do_nrc);
  vk_submit_wait(g_cmd, g_fence);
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
  g_gpu = gpus[0];
  for (uint32_t i = 0; i < ng; i++) {
    vkGetPhysicalDeviceProperties(gpus[i], &g_gpup);
    if (g_gpup.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) { g_gpu = gpus[i]; break; }
  }
  vkGetPhysicalDeviceProperties(g_gpu, &g_gpup);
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
#if HALOCLINE_USE_NRC
  uint32_t ne = 0;
  vkEnumerateDeviceExtensionProperties(g_gpu, 0, &ne, 0);
  VkExtensionProperties *ep = (VkExtensionProperties *)malloc(ne * sizeof *ep);
  vkEnumerateDeviceExtensionProperties(g_gpu, 0, &ne, ep);
  for (uint32_t i = 0; i < ne; i++)
    if (!memcmp(ep[i].extensionName, VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME, sizeof(VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME))) have_cv = 1;
  SHIP_FREE(ep);
#ifdef HALOCLINE_DEV
  if (dev_no_nrc) have_cv = 0;
#endif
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
  uint32_t nd = 4u + (uint32_t)have_cv;
#endif
#if HALOCLINE_USE_NRC
  static const VkPhysicalDeviceCooperativeVectorFeaturesNV f_cv = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_VECTOR_FEATURES_NV, 0, 1, 1 };
#endif
  static VkPhysicalDeviceRayQueryFeaturesKHR f_rq = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR, 0, 1 };
  static const VkPhysicalDeviceAccelerationStructureFeaturesKHR f_as = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR, &f_rq, 1 };
  static const VkPhysicalDeviceVulkan13Features f13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = (void *)&f_as, .synchronization2 = 1, .maintenance4 = 1 };
  static const VkPhysicalDeviceVulkan12Features f12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = (void *)&f13,
    .shaderFloat16 = 1, .bufferDeviceAddress = 1, .vulkanMemoryModel = 1, .vulkanMemoryModelDeviceScope = 1 };
  static const VkPhysicalDeviceFeatures2 f2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = (void *)&f12,
    .features = { .samplerAnisotropy = 1, .shaderInt64 = 1 } };
#if HALOCLINE_USE_NRC
  f_rq.pNext = have_cv ? (void *)&f_cv : 0;
#endif

  static const float prio = 1.0f;
  VkDeviceQueueCreateInfo qci = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, 0, 0, g_qfam, 1, &prio };
  VkDeviceCreateInfo dci = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f2, 0, 1, &qci, 0, 0, nd, dexts, 0 };
  VCK(vkCreateDevice(g_gpu, &dci, 0, &g_dev));
  vk_load_device(g_dev);
  vkGetDeviceQueue(g_dev, g_qfam, 0, &g_queue);

  VkCommandPoolCreateInfo cpi = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, 0, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, g_qfam };
  VCK(vkCreateCommandPool(g_dev, &cpi, 0, &g_cpool));
  VkCommandBufferAllocateInfo cbai = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, g_cpool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 2 };
  VCK(vkAllocateCommandBuffers(g_dev, &cbai, g_cmds));

  static const VkFenceCreateInfo fci = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, 0, VK_FENCE_CREATE_SIGNALED_BIT };
  VCK(vkCreateFence(g_dev, &fci, 0, &g_fence));
  VCK(vkCreateFence(g_dev, &fci, 0, &g_fence_ot));
  static const VkSemaphoreCreateInfo smci = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
  VCK(vkCreateSemaphore(g_dev, &smci, 0, &g_sem_acq));
  for (int i = 0; i < 8; i++) VCK(vkCreateSemaphore(g_dev, &smci, 0, &g_sem_done[i]));

  static const VkQueryPoolCreateInfo qpi = { VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, 0, 0, VK_QUERY_TYPE_TIMESTAMP, 4, 0 };
  VCK(vkCreateQueryPool(g_dev, &qpi, 0, &g_qpool));

  static const VkSamplerCreateInfo sri0 = { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, 0, 0,
    VK_FILTER_LINEAR, VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR,
    VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT,
    0, 1, 16.0f, 0, VK_COMPARE_OP_ALWAYS, 0, 16.0f, VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK, 0 };
  VkSamplerCreateInfo sri = sri0;
  VCK(vkCreateSampler(g_dev, &sri, 0, &g_smp_rep));
  sri.addressModeU = sri.addressModeV = sri.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  sri.anisotropyEnable = 0; sri.maxAnisotropy = 1.0f;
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

  g_staging = vk_mkbuf(STAGING_SZ, 1);
  make_swapchain();

  static const VkDescriptorType K2T[7] = {
    0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
    VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR
  };
  static VkDescriptorSetLayoutBinding b[36];
  for (uint32_t i = 0; i < 36; i++) {
    b[i].binding = i; b[i].descriptorType = K2T[DESC_KIND[i]];
    b[i].descriptorCount = 1; b[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
  }
  VkDescriptorSetLayoutCreateInfo dli = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, 36, b };
  VCK(vkCreateDescriptorSetLayout(g_dev, &dli, 0, &g_dsl));
  static const VkPushConstantRange pr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(PushC) };
  VkPipelineLayoutCreateInfo pli = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0, 0, 1, &g_dsl, 1, &pr };
  VCK(vkCreatePipelineLayout(g_dev, &pli, 0, &g_pl));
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

  /* Compile 9 main compute shaders in parallel via pthread par_for (zero OpenMP!) */
  int use_nrc = g_nrc.enabled;
  shaderc_init_api();
  ShCompileJob shj = { .use_nrc = use_nrc };
  par_for(9, 9, compile_main_stage_fn, &shj);
  vk_mkpipes(&g_pl, 0, shj.sms, 9, g_pipes);
  draw_loading(0.25f);

  /* Palatino SDF title atlas */
  float *sdf = bake_font_sdf_atlas();
  g_fontsdf = vk_mkimg(FONT_W, FONT_H, 1, VK_FORMAT_R32_SFLOAT, 1, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
  vk_upload_img(&g_fontsdf, sdf, (size_t)FONT_W * FONT_H * sizeof(float));
  SHIP_FREE(sdf);
  draw_loading(0.40f);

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
  uint32_t kelp_vsum = 0;
  for (int k = 0; k < 6; k++) kelp_vsum += g_geo.ranges[ANIM_MESHES[k]].v_cnt;
  geo_reserve_v(kelp_vsum);
  for (int k = 0; k < 6; k++) {
    MeshRange *mr = &g_geo.ranges[ANIM_MESHES[k]];
    memcpy(g_geo.verts + g_geo.nv, g_geo.verts + mr->v_off, (size_t)mr->v_cnt * sizeof(GeoVert));
    g_geo.nv += mr->v_cnt;
  }
  g_kelp_anim_v_total = kelp_vsum;

  struct { VkBuf *b; const void *src; VkDeviceSize sz; } gbufs[3] = {
    { &g_geo_vert,   g_geo.verts,  (VkDeviceSize)g_geo.nv * sizeof(GeoVert) },
    { &g_geo_idx,    g_geo.idx,    (VkDeviceSize)g_geo.ni * sizeof(uint32_t) },
    { &g_mesh_range, g_geo.ranges, sizeof(g_geo.ranges) }
  };
  for (int i = 0; i < 3; i++) { *gbufs[i].b = vk_mkbuf(gbufs[i].sz, 0); vk_upload(gbufs[i].b, gbufs[i].src, gbufs[i].sz); }

  for (int m = 0; m < MESH_COUNT; m++) {
    VkAccelerationStructureGeometryKHR g = as_geom_tri(m);
    as_init(&g_blas[m], &g, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
            VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | (is_anim_blas(m) ? VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR : 0u),
            g_geo.ranges[m].i_cnt / 3u);
  }

  VkAccelerationStructureInstanceKHR *inst = (VkAccelerationStructureInstanceKHR *)calloc(g_geo.ninst, sizeof *inst);
  for (uint32_t i = 0; i < g_geo.ninst; i++) {
    memcpy(&inst[i].transform, g_geo.insts[i].m, 48);
    inst[i].instanceCustomIndex = g_geo.insts[i].custom_idx;
    inst[i].mask = 0xFF;
    inst[i].flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
    inst[i].accelerationStructureReference = g_blas[g_geo.insts[i].blas_id].addr;
  }
  g_static_inst_buf = vk_mkbuf((VkDeviceSize)g_geo.ninst * sizeof *inst, 0);
  vk_upload(&g_static_inst_buf, inst, (VkDeviceSize)g_geo.ninst * sizeof *inst);
  SHIP_FREE(inst);
  VkAccelerationStructureGeometryKHR gts = as_geom_inst(g_static_inst_buf.addr);
  as_init(&g_tlas_static, &gts, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
          VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR, g_geo.ninst);

  struct { VkBuf *b; VkDeviceSize sz; } zbufs[3] = {
    { &g_dyn_inst,    (VkDeviceSize)N_DYN_MAX * sizeof(VkAccelerationStructureInstanceKHR) },
    { &g_boids,       (VkDeviceSize)N_DYN_MAX * 48u },
    { &g_caust_accum, (VkDeviceSize)CAUST_SZ * CAUST_SZ * 16u }
  };
  for (int i = 0; i < 3; i++) *zbufs[i].b = vk_mkbuf(zbufs[i].sz, 0);
  VkCommandBuffer c0 = vk_oneshot_begin();
  for (int i = 0; i < 3; i++) vkCmdFillBuffer(c0, zbufs[i].b->b, 0, VK_WHOLE_SIZE, 0);
  vk_oneshot_end(c0);
  VkAccelerationStructureGeometryKHR gtd = as_geom_inst(g_dyn_inst.addr);
  as_init(&g_tlas_dyn, &gtd, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
          VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR, N_DYN_MAX);
  SHIP_FREE(g_geo.verts); SHIP_FREE(g_geo.idx); SHIP_FREE(g_geo.insts);
  draw_loading(0.60f);

  /* Table-driven allocation of all baked volumes, 4096^2x10 PBR atlas (13 mips), 1024^2 caustic map */
  static const struct { uint16_t w, h, d; uint8_t l, m, rgba8; } simg_cfg[IMG_STATIC_CNT] = {
    { 256, 256, 256, 1, 1, 0 },
    { 256, 256, 256, 1, 1, 0 },
    { CAUST_SZ, CAUST_SZ, 1, 1, 1, 0 },
    { MAT_SZ, MAT_SZ, 1, MAT_LAYERS, MAT_MIPS, 1 },
    { MAT_SZ, MAT_SZ, 1, MAT_LAYERS, MAT_MIPS, 1 },
#if !HALOCLINE_NO_FLUID_SIM
    { FLUID_NX, FLUID_NY, FLUID_NZ, 1, 1, 0 },
#endif
  };
  VkImageUsageFlags u_rw = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  for (int i = 0; i < IMG_STATIC_CNT; i++)
    g_simg[i] = vk_mkimg_ex(simg_cfg[i].w, simg_cfg[i].h, simg_cfg[i].d, simg_cfg[i].l,
                            simg_cfg[i].rgba8 ? VK_FORMAT_R8G8B8A8_UNORM : VK_FORMAT_R16G16B16A16_SFLOAT,
                            simg_cfg[i].m, u_rw);

  g_sync_buf = vk_mkbuf((VkDeviceSize)SYNC_BUF_UINTS * 4u, 1);
  memset(g_sync_buf.map, 0, (size_t)SYNC_BUF_UINTS * 4u);
  uint32_t *su = (uint32_t *)g_sync_buf.map + SYNC_HDR_FLOATS;
  uint64_t *addrs = (uint64_t *)su;
  static const uint8_t bmap[12][2] = {
    { 0, MESH_DYN_FISH }, { 1, MESH_DYN_MANTA }, { 2, MESH_DYN_CRYSTAL }, { 3, MESH_DYN_NARWHAL },
    { 8, MESH_DYN_BUBBLE }, { 9, MESH_DYN_VSQUID }, { 10, MESH_DYN_BIRD },
    { 13, MESH_DYN_NARWHAL1 }, { 14, MESH_DYN_NARWHAL2 },
    { 68, MESH_DYN_BIRD1 }, { 69, MESH_DYN_BIRD2 }, { 70, MESH_DYN_BIRD3 }
  };
  for (int i = 0; i < 12; i++) addrs[bmap[i][0]] = g_blas[bmap[i][1]].addr;
  su[22]  = g_kelp_rest_off;
  su[23]  = (uint32_t)MESH_KELP3 | ((uint32_t)MESH_REEF_SEAFAN << 16);
  su[24]  = (uint32_t)MESH_REEF_SEAFAN1;
  su[25]  = g_kelp_anim_v_total;
  su[30]  = g_narwhal_rest_voff;
  su[31]  = (uint32_t)MESH_DYN_NARWHAL1 | ((uint32_t)MESH_DYN_NARWHAL2 << 16);
  memcpy(su + 32, g_vent_mouths, sizeof g_vent_mouths);
  su[132] = (uint32_t)MESH_SEA_FAN1 | ((uint32_t)MESH_GLASS_SPONGE1 << 16);
  su[133] = (uint32_t)MESH_DYN_BIRD1 | ((uint32_t)MESH_DYN_BIRD2 << 16);
  su[134] = (uint32_t)MESH_DYN_BIRD3;
  su[135] = g_act2_phys_v_total;

  nrc_init(g_dev, g_dpool, use_nrc);
  resize_targets(1.0f);

  /* GPU Bake 256^3 noise, 256^3 plume & 4096^2 x 10-layer PBR material atlas */
  static PushC bpc;
  VkCommandBuffer cb = vk_oneshot_begin();
  dispatch_pipe(cb, SH_BAKE_NOISE, &bpc, 64, 64, 64);
  dispatch_pipe(cb, SH_BAKE_WORLD, &bpc, 64, 64, 64);
  for (int p = 0; p < 3; p++) {
    bpc.p2 = (float)p;
    dispatch_pipe(cb, SH_BAKE_MATS, &bpc, MAT_SZ / 8u, MAT_SZ / 8u, MAT_LAYERS);
  }
#if HALOCLINE_NO_TEX_SYNTH
  gen_mips(cb, &g_mat_alb);
  gen_mips(cb, &g_mat_nrm);
#endif
  vk_oneshot_end(cb);
  draw_loading(0.74f);

  pthread_join(mus_thr, 0);
  memcpy(g_sync_buf.map, audio_sync, sizeof audio_sync);

#if !HALOCLINE_NO_TEX_SYNTH
  TexSynthStats ts = tex_synth_generate(upload_mat_layer_2k);
  cb = vk_oneshot_begin();
  gen_mips(cb, &g_mat_alb);
  gen_mips(cb, &g_mat_nrm);
  vk_oneshot_end(cb);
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

#if HALOCLINE_USE_NRC
  if (g_nrc.enabled) {
#ifdef HALOCLINE_DEV
    double tw0 = now_sec();
#endif
    static const uint8_t a0[N_ACTS] = { 2, 31, 61, 91, 121, 144, 169 };
    for (int a = 0; a < N_ACTS; a++) {
      nrc_reset_to_init();
      int nsteps = (a == 6) ? 16 : 28;
      int dt_step = (a == 6) ? 1 : (a == 4 ? 6 : 7);
      for (int s = 0; s < nsteps; s += 4) {
        vk_begin_cmd(g_cmd);
        for (int b = 0; b < 4 && s + b < nsteps; b++) {
          int k = s + b;
          int ti = (k >= nsteps - 4) ? (k & 1) : (k & 3);
          record_warm(g_cmd, (float)(a0[a] + ti * dt_step), (uint32_t)(k * 17u + a * 31u));
        }
        vk_submit_wait(g_cmd, g_fence);
      }
      nrc_save_act_snapshot(a);
    }
    g_nrc.active_snap_act = -1;
    g_prev_act = -1; g_prev_time = -10.0f;
#ifdef HALOCLINE_DEV
    g_nrc.warm_sec = now_sec() - tw0;
    fprintf(stderr, "NRC Pre-Warm: 7 per-act snapshots (28/16 steps) in %.2f s | Snapshot VRAM %.2f MiB\n",
            g_nrc.warm_sec, g_nrc.snap_vram_mb);
#endif
  }
#endif
  draw_loading(0.95f);

  int do_probe = !g_headless;
#ifdef HALOCLINE_DEV
  for (int a = 0; a < N_ACTS; a++) g_act_scale[a] = 1.0f;
  if (dev_fixed_scale > 0.0f) {
    for (int a = 0; a < N_ACTS; a++) g_act_scale[a] = dev_fixed_scale;
    do_probe = 0;
  }
#endif
  if (do_probe) {
    static const uint8_t probe_s[N_ACTS][2] = {
      { 12, 24 }, { 36, 50 }, { 68, 82 }, { 96, 112 }, { 126, 138 }, { 148, 162 }, { 171, 176 }
    };
    for (int a = 0; a < N_ACTS; a++) {
      double worst = 0.0;
      for (int s = 0; s < 2; s++) {
        render_offline_frame((float)probe_s[a][s], 1, 0);
        if (g_gpu_ms > worst) worst = g_gpu_ms;
      }
      float sc = (worst > 0.5) ? sqrtf(12.8f / (float)worst) : 1.25f;
      sc = floorf(sc * 8.0f) * 0.125f;
      g_act_scale[a] = sc < 0.75f ? 0.75f : (sc > 1.75f ? 1.75f : sc);
    }
    resize_targets(g_act_scale[0]);
  }
#ifdef HALOCLINE_DEV
  else if (dev_fixed_scale > 0.0f) resize_targets(dev_fixed_scale);
  fprintf(stderr, "HALOCLINE preloaded in %.2f s on %s (NRC %s, MAT %ux%u, CAUST %ux%u)\n",
          now_sec() - t0, g_gpup.deviceName, g_nrc.enabled ? "ON (Tensor Core)" : "OFF",
          MAT_SZ, MAT_SZ, CAUST_SZ, CAUST_SZ);
#endif
  draw_loading(1.0f);
}

#ifdef HALOCLINE_DEV
static void readback_img_to_staging(VkImage img) {
  VkCommandBuffer c = vk_oneshot_begin();
  img_bar1(c, img, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
  VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { (uint32_t)g_W, (uint32_t)g_H, 1 } };
  vkCmdCopyImageToBuffer(c, img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_staging.b, 1, &cp);
  img_bar1(c, img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
  vk_oneshot_end(c);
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

static void readback_final16_accum(float *acc_rgb) {
  readback_img_to_staging(g_final16_img.i);
  const uint16_t *src = (const uint16_t *)g_staging.map;
  size_t npix = (size_t)g_W * (size_t)g_H;
  #pragma omp parallel for
  for (size_t i = 0; i < npix; i++) {
    acc_rgb[3 * i + 0] += fp16_to_f32(src[4 * i + 0]);
    acc_rgb[3 * i + 1] += fp16_to_f32(src[4 * i + 1]);
    acc_rgb[3 * i + 2] += fp16_to_f32(src[4 * i + 2]);
  }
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
    float *acc = (float *)malloc(npix * 3 * sizeof(float));
    uint8_t *outb = (uint8_t *)malloc(npix * (dev_exp_bits == 16 ? 6u : 3u));
    double t_start = now_sec();
    for (int f = f0; f <= f1; f++) {
      char pfn[512];
      snprintf(pfn, sizeof pfn, "%s/frame_%06d.png", dev_exp_dir, f);
      struct stat st;
      if (!dev_exp_redo && stat(pfn, &st) == 0 && st.st_size > 0) continue;
      float t = (float)f / (float)dev_exp_fps;
      memset(acc, 0, npix * 3 * sizeof(float));
      for (int s = 0; s < dev_exp_spp; s++) {
        g_hcur ^= 1;
        vk_begin_cmd(g_cmd);
        record_frame(g_cmd, t, 1, s, dev_exp_spp, s == 0, s == 0);
        vk_submit_wait(g_cmd, g_fence);
        readback_final16_accum(acc);
        g_frame_idx++;
      }
      g_prev_time = t; g_prev_act = act_at(t);
      float inv = 1.0f / (float)dev_exp_spp;
      if (dev_exp_bits == 16) {
        #pragma omp parallel for
        for (size_t i = 0; i < npix * 3; i++) {
          uint16_t u = f32_to_u16_srgb(acc[i] * inv);
          outb[2 * i] = (uint8_t)(u >> 8); outb[2 * i + 1] = (uint8_t)(u & 255);
        }
      } else {
        #pragma omp parallel for
        for (size_t i = 0; i < npix * 3; i++) {
          float v = acc[i] * inv; if (v < 0) v = 0; if (v > 1) v = 1;
          outb[i] = (uint8_t)(v * 255.0f + 0.5f);
        }
      }
      write_png_rgb(pfn, outb, g_W, g_H, dev_exp_bits);
      fprintf(stderr, "export frame %d/%d (t=%.2fs, %dx%d, %d spp, %d-bit) elapsed %.1fs\n",
              f, f1, t, g_W, g_H, dev_exp_spp, dev_exp_bits, now_sec() - t_start);
    }
    free(acc); free(outb);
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
  double t_from = dev_from, t_to = dev_to;
#else
  double t_from = 0.0, t_to = (double)SONG_SEC;
#endif

  audio_start(t_from);
  int cur_act = -1;
  double ema_ms = 10.0;

  while (!g_quit) {
#ifdef HALOCLINE_DEV
    double seek_d = 0.0;
    platform_poll(&seek_d);
#else
    platform_poll(0);
#endif
    if (g_quit) break;
    if (g_resized) { g_resized = 0; make_swapchain(); resize_targets(g_cur_scale); }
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
      make_swapchain(); resize_targets(g_cur_scale); continue;
    }

    g_hcur ^= 1;
    vk_begin_cmd(g_cmd);
    record_frame(g_cmd, (float)t, 0, 0, 1, 0, 1);

    img_bar1(g_cmd, g_final_img.i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    img_bar1(g_cmd, g_sci[sc_idx], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageBlit bl = {
      { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { { 0, 0, 0 }, { g_W, g_H, 1 } },
      { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { { 0, 0, 0 }, { g_W, g_H, 1 } }
    };
    vkCmdBlitImage(g_cmd, g_final_img.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_sci[sc_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_NEAREST);
    img_bar1(g_cmd, g_final_img.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
    img_bar1(g_cmd, g_sci[sc_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    VCK(vkEndCommandBuffer(g_cmd));

    VCK(vkResetFences(g_dev, 1, &g_fence));
    static const VkPipelineStageFlags wait = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 1, &g_sem_acq, &wait, 1, &g_cmd, 1, &g_sem_done[sc_idx] };
    VCK(vkQueueSubmit(g_queue, 1, &si, g_fence));
    VkPresentInfoKHR pi = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, 0, 1, &g_sem_done[sc_idx], 1, &g_swc, &sc_idx };
    vkQueuePresentKHR(g_queue, &pi);
    VCK(vkWaitForFences(g_dev, 1, &g_fence, 1, ~0ull));

    g_gpu_ms = read_gpu_ms();
    ema_ms = ema_ms * 0.92 + g_gpu_ms * 0.08;
    if (ema_ms > 15.2 && g_cur_scale > 0.625f
#ifdef HALOCLINE_DEV
        && dev_fixed_scale <= 0.0f
#endif
    ) {
      g_act_scale[a] = g_cur_scale - 0.125f;
      resize_targets(g_act_scale[a]);
      ema_ms = 11.0;
    }

    g_prev_time = (float)t;
    g_prev_act = a;
    g_frame_idx++;
  }

  platform_quit();
  _exit(0);
}
