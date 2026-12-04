/* main.c — HALOCLINE: Abyssal Odyssey 64k Intro
 * Linux x86-64 / Ubuntu 26.04 / Vulkan 1.4 / Hardware RT (VK_KHR_ray_query)
 * + Online-Trained Tensor Core Neural Radiance Cache (VK_NV_cooperative_vector)
 * + Runtime GLSL compilation (libshaderc.so.1) + Palatino SDF titles (libfreetype.so.6)
 * + Studio-grade 128 BPM Cinematic Melodic Techno softsynth (OpenMP). */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <pthread.h>
#include <omp.h>

#include "score.h"
#include "vk_loader.h"
#include "platform.h"
#include "shader_rt.h"
#include "mesh_gen.h"
#include "nrc.h"
// === [OWNER: fluid-magma-specialist] ===
#include "fluid_sim.h"
// === [/OWNER: fluid-magma-specialist] ===
#include "devtools.h"
/* === [OWNER: atlas-reef-specialist] === */
#include "tex_synth.h"
/* === [/OWNER: atlas-reef-specialist] === */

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
static VkCommandBuffer g_cmd;
static VkFence g_fence, g_fence_ot;
static VkSemaphore g_sem_acq, g_sem_done[8];
static VkSurfaceKHR g_surf;
static VkSwapchainKHR g_swc;
static uint32_t g_nsc;
static VkImage g_sci[8];
static VkFormat g_sc_fmt = VK_FORMAT_B8G8R8A8_UNORM;
static VkQueryPool g_qpool;
static VkSampler g_smp_rep, g_smp_clamp;
// === [OWNER: fluid-magma-specialist] ===
static VkSampler g_smp_plume; /* CLAMP_TO_EDGE in X/Z, REPEAT in Y for 1-tap seamless vertical Navier-Stokes advection */
// === [/OWNER: fluid-magma-specialist] ===

/* ---- Images & buffers ---- */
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

/* Static baked assets */
static VkImg g_noise3d, g_plume3d, g_caustic, g_worldmap, g_fontsdf, g_mat_alb, g_mat_nrm;
// === [OWNER: fluid-magma-specialist] ===
static VkImg g_fluid3d;
// === [/OWNER: fluid-magma-specialist] ===
static VkBuf g_geo_vert, g_geo_idx, g_mesh_range, g_dyn_inst, g_boids, g_caust_accum, g_sync_buf;
static VkBuf g_static_inst_buf;
static VkAcc g_blas[MESH_COUNT], g_tlas_static, g_tlas_dyn;

#define N_DYN_MAX 16384u
#define CAUST_SZ  512u
#define MAT_SZ    2048u
/* === [OWNER: atlas-reef-specialist] === */
#define MAT_LAYERS 10u /* 0-7 + Layer 8 (Wet Cenote Travertine) + Layer 9 (Grey-Scott RD Brain Coral) */
/* === [/OWNER: atlas-reef-specialist] === */
#define MAT_MIPS  11u
#define N_ACTS    7

/* Per-resolution render targets */
static uint32_t g_fw = 1920, g_fh = 1080, g_taa_mips = 1;
static VkImg g_scene_img, g_aux_img, g_hist[2], g_bloom_img, g_final_img, g_final16_img;
static int g_hcur = 0;

/* Unified pipeline & descriptor sets (ping-pong [0]/[1] for TAA history) */
enum {
  SH_BAKE_NOISE = 0,
  SH_BAKE_CAUSTIC,
  SH_BAKE_WORLD,
  SH_BAKE_MATS,
  SH_SIM_BOIDS,
  SH_SCENE,
  SH_TAA,
  SH_DOF_BLOOM,
  SH_POST,
  SH_NRC_TRAIN,
  SH_NRC_ADAM,
  SH_COUNT
};
static const char *SH_FILES[SH_COUNT] = {
  "bake_noise.comp", "bake_caustic.comp", "bake_world.comp", "bake_mats.comp",
  "sim_boids.comp", "scene.comp", "taa.comp", "dof_bloom.comp", "post.comp",
  "nrc_train.comp", "nrc_adam.comp"
};

static VkDescriptorSetLayout g_dsl;
static VkPipelineLayout g_pl;
static VkDescriptorSet g_ds[2];
// === [OWNER: fluid-magma-specialist] ===
static VkDescriptorSet g_ds_magma[2]; /* identical to g_ds except binding 1 = real 3D Navier-Stokes g_fluid3d (Act 3 ONLY!) */
// === [/OWNER: fluid-magma-specialist] ===
static VkPipeline g_pipes[9];

/* Sync buffer layout:
 * [0 .. 12*18000-1]: float sync[SYNC_CH][NSYNC] (216000 floats = 864000 bytes)
 * [216000 .. 216005]: uint32 lo/hi of 3 dynamic BLAS addresses (fish, manta, crystal)
 * [216008 .. 216015]: uint32 dev counters (nan_cnt, inf_cnt, luma_sum_lo, luma_sum_hi, ...)
 * [216032 .. 216127]: float g_vent_mouths[24][4] (exact world-space chimney orifice xyz + radius) */
#define SYNC_HDR_FLOATS (SYNC_CH * NSYNC)
#define SYNC_BUF_UINTS  (SYNC_HDR_FLOATS + 160u)

/* Push constants (128 bytes exact, matches common.glsl) */
typedef struct {
  float time, prev_time;
  uint32_t w, h, out_w, out_h, frame, flags;
  float jx, jy, scale, exposure;
  uint32_t nrc_off[5];
  float p0, p1, p2;
  uint32_t sync_len, n_dyn;
  uint32_t pad[10];
} PushC;

/* Per-act supersampling scale chosen by probe_acts() */
static float g_act_scale[N_ACTS] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
static float g_cur_scale = 1.0f;
static uint32_t g_frame_idx = 0;
static float g_prev_time = -10.0f;
static int g_prev_act = -1;
static double g_gpu_ms = 0.0;

/* ---- Vulkan helpers ---- */
static uint32_t find_mem(uint32_t bits, VkMemoryPropertyFlags want) {
  for (uint32_t i = 0; i < g_memp.memoryTypeCount; i++)
    if (((bits >> i) & 1u) && (g_memp.memoryTypes[i].propertyFlags & want) == want) return i;
  _exit(1);
}

static VkBuf vk_mkbuf(VkDeviceSize sz, int host) {
  VkBuf B; memset(&B, 0, sizeof B);
  B.sz = sz = (sz + 255u) & ~(VkDeviceSize)255u;
  VkBufferCreateInfo bi = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, 0, 0, sz,
    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
    VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
    VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR |
    VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
    VK_SHARING_MODE_EXCLUSIVE };
  VCK(vkCreateBuffer(g_dev, &bi, 0, &B.b));
  VkMemoryRequirements r; vkGetBufferMemoryRequirements(g_dev, B.b, &r);
  VkMemoryAllocateFlagsInfo fi = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, 0, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT, 0 };
  VkMemoryAllocateInfo ai = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, &fi, r.size,
    find_mem(r.memoryTypeBits, host ? (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) };
  VCK(vkAllocateMemory(g_dev, &ai, 0, &B.m));
  VCK(vkBindBufferMemory(g_dev, B.b, B.m, 0));
  if (host) VCK(vkMapMemory(g_dev, B.m, 0, sz, 0, &B.map));
  VkBufferDeviceAddressInfo dai = { VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, 0, B.b };
  B.addr = vkGetBufferDeviceAddress(g_dev, &dai);
  return B;
}

static VkCommandBuffer vk_oneshot_begin(void) {
  VkCommandBufferAllocateInfo ai = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, g_cpool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1 };
  VkCommandBuffer c; VCK(vkAllocateCommandBuffers(g_dev, &ai, &c));
  VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, 0, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
  VCK(vkBeginCommandBuffer(c, &bi));
  return c;
}

static void vk_oneshot_end(VkCommandBuffer c) {
  VCK(vkEndCommandBuffer(c));
  VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 0, 0, 0, 1, &c };
  VCK(vkResetFences(g_dev, 1, &g_fence_ot));
  VCK(vkQueueSubmit(g_queue, 1, &si, g_fence_ot));
  VCK(vkWaitForFences(g_dev, 1, &g_fence_ot, 1, ~0ull));
  vkFreeCommandBuffers(g_dev, g_cpool, 1, &c);
}

static void vk_barrier_all(VkCommandBuffer c) {
  VkMemoryBarrier2 mb = { VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, 0,
    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT };
  VkDependencyInfo di = { VK_STRUCTURE_TYPE_DEPENDENCY_INFO, 0, 0, 1, &mb };
  vkCmdPipelineBarrier2(c, &di);
}

static void vk_barrier_compute(VkCommandBuffer c) {
  VkMemoryBarrier2 mb = { VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, 0,
    VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
    VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT | VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
    VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
    VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_READ_BIT | VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR };
  VkDependencyInfo di = { VK_STRUCTURE_TYPE_DEPENDENCY_INFO, 0, 0, 1, &mb };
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

static void vk_upload(VkBuf *dst, const void *src, VkDeviceSize sz) {
  const uint8_t *p = (const uint8_t *)src;
  VkDeviceSize off = 0;
  while (sz) {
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
  VkImg I; memset(&I, 0, sizeof I);
  I.w = w; I.h = h; I.d = d; I.layers = layers; I.mips = mips; I.fmt = fmt;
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
#define vk_mkimg(w,h,d,fmt,mips,u)     vk_mkimg_ex(w,h,d,1,fmt,mips,u)
#define vk_mkimg_arr(w,h,l,fmt,mips,u) vk_mkimg_ex(w,h,1,l,fmt,mips,u)

static void vk_freeimg(VkImg *I) {
  if (!I->i) return;
  if (I->v_mip0) vkDestroyImageView(g_dev, I->v_mip0, 0);
  vkDestroyImageView(g_dev, I->v, 0);
  vkDestroyImage(g_dev, I->i, 0);
  vkFreeMemory(g_dev, I->m, 0);
  memset(I, 0, sizeof *I);
}

static void gen_mips(VkCommandBuffer c, VkImg *I) {
  if (I->mips <= 1) return;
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

/* === [OWNER: atlas-reef-specialist] === */
/* Upload a CPU-synthesized 2048x2048 PBR layer (16 MB alb + 16 MB nrm = 32 MB <= 64 MB staging) into VRAM */
static void upload_mat_layer_2k(int layer, const uint8_t *alb, const uint8_t *nrm) {
  VkDeviceSize bytes = (VkDeviceSize)MAT_SZ * (VkDeviceSize)MAT_SZ * 4u;
  memcpy((uint8_t *)g_staging.map,         alb, (size_t)bytes);
  memcpy((uint8_t *)g_staging.map + bytes, nrm, (size_t)bytes);
  VkCommandBuffer c = vk_oneshot_begin();
  img_bar(c, g_mat_alb.i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, 1);
  img_bar(c, g_mat_nrm.i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, 1);
  VkBufferImageCopy ca = { 0,     0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, (uint32_t)layer, 1 }, { 0, 0, 0 }, { MAT_SZ, MAT_SZ, 1 } };
  VkBufferImageCopy cn = { bytes, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, (uint32_t)layer, 1 }, { 0, 0, 0 }, { MAT_SZ, MAT_SZ, 1 } };
  vkCmdCopyBufferToImage(c, g_staging.b, g_mat_alb.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &ca);
  vkCmdCopyBufferToImage(c, g_staging.b, g_mat_nrm.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cn);
  img_bar(c, g_mat_alb.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, 0, 1);
  img_bar(c, g_mat_nrm.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, 0, 1);
  vk_oneshot_end(c);
}
/* === [/OWNER: atlas-reef-specialist] === */

/* === [OWNER: kelp-specialist + narwhal-specialist] === */
static uint32_t g_kelp_rest_off = 0;
static uint32_t g_kelp_anim_v_total = 0;
static const int g_kelp_anim_meshes[6] = {
  MESH_KELP0, MESH_KELP1, MESH_KELP2, MESH_KELP3, MESH_REEF_SEAFAN, MESH_REEF_SEAFAN1
};
static int is_anim_blas(int mesh_id) {
  return mesh_id == MESH_KELP0 || mesh_id == MESH_KELP1 || mesh_id == MESH_KELP2 ||
         mesh_id == MESH_KELP3 || mesh_id == MESH_REEF_SEAFAN || mesh_id == MESH_REEF_SEAFAN1 ||
         mesh_id == MESH_DYN_NARWHAL || mesh_id == MESH_DYN_NARWHAL1 || mesh_id == MESH_DYN_NARWHAL2 ||
         /* === [OWNER: fauna-physics-specialist] === */
         mesh_id == MESH_SEA_FAN || mesh_id == MESH_SEA_FAN1 ||
         mesh_id == MESH_GLASS_SPONGE || mesh_id == MESH_GLASS_SPONGE1 ||
         mesh_id == MESH_DYN_BIRD || mesh_id == MESH_DYN_BIRD1 ||
         mesh_id == MESH_DYN_BIRD2 || mesh_id == MESH_DYN_BIRD3;
         /* === [/OWNER: fauna-physics-specialist] === */
}
/* === [/OWNER: kelp-specialist + narwhal-specialist] === */

/* ---- Acceleration structure helper ---- */
static void build_blas(int mesh_id) {
  MeshRange *mr = &g_geo.ranges[mesh_id];
  VkAccelerationStructureGeometryKHR g; memset(&g, 0, sizeof g);
  g.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
  g.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;
  g.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
  g.geometry.triangles.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
  g.geometry.triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
  g.geometry.triangles.vertexData.deviceAddress = g_geo_vert.addr + (VkDeviceSize)mr->v_off * sizeof(GeoVert);
  g.geometry.triangles.vertexStride = sizeof(GeoVert);
  g.geometry.triangles.maxVertex = mr->v_cnt > 0 ? mr->v_cnt - 1 : 0;
  g.geometry.triangles.indexType = VK_INDEX_TYPE_UINT32;
  g.geometry.triangles.indexData.deviceAddress = g_geo_idx.addr + (VkDeviceSize)mr->i_off * sizeof(uint32_t);

  uint32_t ntri = mr->i_cnt / 3u;
  VkAccelerationStructureBuildGeometryInfoKHR bi; memset(&bi, 0, sizeof bi);
  bi.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
  bi.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
  /* === [OWNER: kelp-specialist + narwhal-specialist] === */
  bi.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR
           | (is_anim_blas(mesh_id) ? VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR : 0u);
  /* === [/OWNER: kelp-specialist + narwhal-specialist] === */
  bi.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
  bi.geometryCount = 1; bi.pGeometries = &g;

  VkAccelerationStructureBuildSizesInfoKHR sz = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR };
  vkGetAccelerationStructureBuildSizesKHR(g_dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &bi, &ntri, &sz);

  VkAcc *A = &g_blas[mesh_id];
  A->buf = vk_mkbuf(sz.accelerationStructureSize, 0);
  /* === [OWNER: kelp-specialist + narwhal-specialist] === */
  VkDeviceSize scratch_sz = sz.buildScratchSize > sz.updateScratchSize ? sz.buildScratchSize : sz.updateScratchSize;
  A->scratch = vk_mkbuf(scratch_sz, 0);
  /* === [/OWNER: kelp-specialist + narwhal-specialist] === */
  VkAccelerationStructureCreateInfoKHR ci = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR, 0, 0, A->buf.b, 0, sz.accelerationStructureSize, bi.type };
  VCK(vkCreateAccelerationStructureKHR(g_dev, &ci, 0, &A->h));
  bi.dstAccelerationStructure = A->h;
  bi.scratchData.deviceAddress = A->scratch.addr;

  VkAccelerationStructureBuildRangeInfoKHR ri = { ntri, 0, 0, 0 };
  const VkAccelerationStructureBuildRangeInfoKHR *pri = &ri;
  VkCommandBuffer c = vk_oneshot_begin();
  vkCmdBuildAccelerationStructuresKHR(c, 1, &bi, &pri);
  vk_barrier_compute(c);
  vk_oneshot_end(c);

  VkAccelerationStructureDeviceAddressInfoKHR dai = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR, 0, A->h };
  A->addr = vkGetAccelerationStructureDeviceAddressKHR(g_dev, &dai);
}

/* === [OWNER: kelp-specialist + narwhal-specialist] === */
/* Fast in-place hardware BLAS refit (VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR) for GPU-deformed meshes */
static void record_refit_blas(VkCommandBuffer c, int mesh_id) {
  MeshRange *mr = &g_geo.ranges[mesh_id];
  VkAccelerationStructureGeometryKHR g; memset(&g, 0, sizeof g);
  g.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
  g.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;
  g.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
  g.geometry.triangles.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
  g.geometry.triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
  g.geometry.triangles.vertexData.deviceAddress = g_geo_vert.addr + (VkDeviceSize)mr->v_off * sizeof(GeoVert);
  g.geometry.triangles.vertexStride = sizeof(GeoVert);
  g.geometry.triangles.maxVertex = mr->v_cnt > 0 ? mr->v_cnt - 1 : 0;
  g.geometry.triangles.indexType = VK_INDEX_TYPE_UINT32;
  g.geometry.triangles.indexData.deviceAddress = g_geo_idx.addr + (VkDeviceSize)mr->i_off * sizeof(uint32_t);

  uint32_t ntri = mr->i_cnt / 3u;
  VkAcc *A = &g_blas[mesh_id];
  VkAccelerationStructureBuildGeometryInfoKHR bi; memset(&bi, 0, sizeof bi);
  bi.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
  bi.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
  bi.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR;
  bi.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR;
  bi.srcAccelerationStructure = A->h;
  bi.dstAccelerationStructure = A->h;
  bi.scratchData.deviceAddress = A->scratch.addr;
  bi.geometryCount = 1; bi.pGeometries = &g;

  VkAccelerationStructureBuildRangeInfoKHR ri = { ntri, 0, 0, 0 };
  const VkAccelerationStructureBuildRangeInfoKHR *pri = &ri;
  vkCmdBuildAccelerationStructuresKHR(c, 1, &bi, &pri);
}
/* === [/OWNER: kelp-specialist + narwhal-specialist] === */

static void init_tlas(VkAcc *A, VkDeviceAddress inst_addr, uint32_t max_inst, int dynamic) {
  VkAccelerationStructureGeometryKHR g; memset(&g, 0, sizeof g);
  g.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
  g.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;
  g.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
  g.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
  g.geometry.instances.data.deviceAddress = inst_addr;

  VkAccelerationStructureBuildGeometryInfoKHR bi; memset(&bi, 0, sizeof bi);
  bi.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
  bi.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
  /* === [OWNER: kelp-specialist] === */
  bi.flags = dynamic
           ? VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR
           : (VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR);
  /* === [/OWNER: kelp-specialist] === */
  bi.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
  bi.geometryCount = 1; bi.pGeometries = &g;

  VkAccelerationStructureBuildSizesInfoKHR sz = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR };
  vkGetAccelerationStructureBuildSizesKHR(g_dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &bi, &max_inst, &sz);

  A->buf = vk_mkbuf(sz.accelerationStructureSize, 0);
  /* === [OWNER: kelp-specialist] === */
  VkDeviceSize scratch_sz = sz.buildScratchSize > sz.updateScratchSize ? sz.buildScratchSize : sz.updateScratchSize;
  A->scratch = vk_mkbuf(scratch_sz, 0);
  /* === [/OWNER: kelp-specialist] === */
  VkAccelerationStructureCreateInfoKHR ci = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR, 0, 0, A->buf.b, 0, sz.accelerationStructureSize, bi.type };
  VCK(vkCreateAccelerationStructureKHR(g_dev, &ci, 0, &A->h));
  bi.dstAccelerationStructure = A->h;
  bi.scratchData.deviceAddress = A->scratch.addr;

  VkAccelerationStructureBuildRangeInfoKHR ri = { max_inst, 0, 0, 0 };
  const VkAccelerationStructureBuildRangeInfoKHR *pri = &ri;
  VkCommandBuffer c = vk_oneshot_begin();
  vkCmdBuildAccelerationStructuresKHR(c, 1, &bi, &pri);
  vk_barrier_compute(c);
  vk_oneshot_end(c);
}

static void record_rebuild_tlas_dyn(VkCommandBuffer c, uint32_t count) {
  if (count > N_DYN_MAX) count = N_DYN_MAX;
  VkAccelerationStructureGeometryKHR g; memset(&g, 0, sizeof g);
  g.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
  g.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;
  g.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
  g.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
  g.geometry.instances.data.deviceAddress = g_dyn_inst.addr;

  VkAccelerationStructureBuildGeometryInfoKHR bi; memset(&bi, 0, sizeof bi);
  bi.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
  bi.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
  bi.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR;
  bi.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
  bi.dstAccelerationStructure = g_tlas_dyn.h;
  bi.scratchData.deviceAddress = g_tlas_dyn.scratch.addr;
  bi.geometryCount = 1; bi.pGeometries = &g;

  VkAccelerationStructureBuildRangeInfoKHR ri = { count, 0, 0, 0 };
  const VkAccelerationStructureBuildRangeInfoKHR *pri = &ri;
  vkCmdBuildAccelerationStructuresKHR(c, 1, &bi, &pri);
  vk_barrier_compute(c);
}

/* === [OWNER: kelp-specialist] === */
static void record_refit_tlas_static(VkCommandBuffer c) {
  VkAccelerationStructureGeometryKHR g; memset(&g, 0, sizeof g);
  g.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
  g.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;
  g.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
  g.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
  g.geometry.instances.data.deviceAddress = g_static_inst_buf.addr;

  VkAccelerationStructureBuildGeometryInfoKHR bi; memset(&bi, 0, sizeof bi);
  bi.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
  bi.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
  bi.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR;
  bi.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR;
  bi.srcAccelerationStructure = g_tlas_static.h;
  bi.dstAccelerationStructure = g_tlas_static.h;
  bi.scratchData.deviceAddress = g_tlas_static.scratch.addr;
  bi.geometryCount = 1; bi.pGeometries = &g;

  VkAccelerationStructureBuildRangeInfoKHR ri = { g_geo.ninst, 0, 0, 0 };
  const VkAccelerationStructureBuildRangeInfoKHR *pri = &ri;
  vkCmdBuildAccelerationStructuresKHR(c, 1, &bi, &pri);
  vk_barrier_compute(c);
}
/* === [/OWNER: kelp-specialist] === */

/* ---- Shader stage compilation (via libshaderc.so.1) ---- */
static VkShaderModule vk_compile_stage(int stage_id, const char *dev_file, int use_common, int use_nrc, const char *defs) {
  size_t src_len = 0;
#ifdef HALOCLINE_DEV
  char *src = load_shader_source_dev(dev_file, use_common, use_nrc, defs, &src_len);
  const char *nm = dev_file;
#else
  (void)dev_file;
  char *src = load_shader_source_ship(stage_id, use_common, use_nrc, defs, &src_len);
  const char *nm = "s.comp";
#endif
  size_t spv_bytes = 0;
  uint32_t *spv = compile_glsl_compute(src, src_len, nm, &spv_bytes);
  free(src);
  VkShaderModuleCreateInfo smi = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, 0, 0, spv_bytes, spv };
  VkShaderModule sm;
  VCK(vkCreateShaderModule(g_dev, &smi, 0, &sm));
  free(spv);
  return sm;
}

/* ---- Swapchain & loading bar ---- */
static void make_swapchain(void) {
  if (g_headless) return;
  vkDeviceWaitIdle(g_dev);
  VkSurfaceCapabilitiesKHR cap;
  VCK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g_gpu, g_surf, &cap));
  uint32_t nf = 0;
  vkGetPhysicalDeviceSurfaceFormatsKHR(g_gpu, g_surf, &nf, 0);
  VkSurfaceFormatKHR fmts[32]; if (nf > 32) nf = 32;
  vkGetPhysicalDeviceSurfaceFormatsKHR(g_gpu, g_surf, &nf, fmts);
  g_sc_fmt = fmts[0].format;
  for (uint32_t i = 0; i < nf; i++)
    if (fmts[i].format == VK_FORMAT_B8G8R8A8_UNORM || fmts[i].format == VK_FORMAT_R8G8B8A8_UNORM) { g_sc_fmt = fmts[i].format; break; }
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
  if (old) vkDestroySwapchainKHR(g_dev, old, 0);
  g_nsc = 8;
  VCK(vkGetSwapchainImagesKHR(g_dev, g_swc, &g_nsc, g_sci));
}

/* Sleek fullscreen abyssal loading bar during preload (drawn straight to swapchain via clears + blits) */
static void draw_loading(float frac) {
  if (g_headless || !g_swc) return;
  if (frac < 0.0f) frac = 0.0f;
  if (frac > 1.0f) frac = 1.0f;
  uint32_t idx = 0;
  if (vkAcquireNextImageKHR(g_dev, g_swc, ~0ull, g_sem_acq, 0, &idx) != VK_SUCCESS) return;
  VkCommandBuffer c = g_cmd;
  VCK(vkResetFences(g_dev, 1, &g_fence));
  VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, 0, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
  VCK(vkBeginCommandBuffer(c, &bi));
  img_bar(c, g_sci[idx], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, 1);
  VkClearColorValue bg = {{ 0.008f + 0.03f * frac, 0.024f + 0.14f * frac, 0.048f + 0.22f * frac, 1.0f }};
  VkImageSubresourceRange sr = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
  vkCmdClearColorImage(c, g_sci[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &bg, 1, &sr);
#ifdef HALOCLINE_DEV
  int bw = g_W / 3, bh = 4;
  int bx = (g_W - bw) / 2, by = g_H / 2;
  int fw = (int)(bw * frac);
  if (fw < 2) fw = 2;
  uint32_t *pix = (uint32_t *)g_staging.map;
  for (int i = 0; i < bw * bh; i++) {
    int x = i % bw;
    pix[i] = (x < fw) ? 0xFFF2D45Cu : 0xFF281A10u;
  }
  VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { bx, by, 0 }, { (uint32_t)bw, (uint32_t)bh, 1 } };
  vkCmdCopyBufferToImage(c, g_staging.b, g_sci[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
#endif
  img_bar(c, g_sci[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, 0, 1);
  VCK(vkEndCommandBuffer(c));
  VkPipelineStageFlags wait = VK_PIPELINE_STAGE_TRANSFER_BIT;
  VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 1, &g_sem_acq, &wait, 1, &c, 1, &g_sem_done[idx] };
  VCK(vkQueueSubmit(g_queue, 1, &si, g_fence));
  VCK(vkWaitForFences(g_dev, 1, &g_fence, 1, ~0ull));
  VkPresentInfoKHR pi = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, 0, 1, &g_sem_done[idx], 1, &g_swc, &idx };
  vkQueuePresentKHR(g_queue, &pi);
  platform_poll(0);
}

/* ---- Render target allocation & descriptor update ---- */
static void update_descriptors(void) {
  // === [OWNER: fluid-magma-specialist] ===
  for (int m = 0; m < 2; m++)
  for (int k = 0; k < 2; k++) {
    VkDescriptorSet dst_ds = (m == 0) ? g_ds[k] : g_ds_magma[k];
    VkWriteDescriptorSetAccelerationStructureKHR asi[2] = {
      { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, 0, 1, &g_tlas_static.h },
      { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, 0, 1, &g_tlas_dyn.h }
    };
    VkWriteDescriptorSet w[36];
    VkDescriptorImageInfo im[36];
    VkDescriptorBufferInfo bf[36];
    memset(w, 0, sizeof w);
    memset(im, 0, sizeof im);
    memset(bf, 0, sizeof bf);

    const VkImageView views[36] = {
      [0]  = g_noise3d.v,     [1]  = (m == 1 && g_fluid3d.v) ? g_fluid3d.v : g_plume3d.v,
      [2]  = g_caustic.v,     [3]  = g_worldmap.v,
      [4]  = g_fontsdf.v,     [13] = g_noise3d.v,     [14] = g_plume3d.v,     [15] = g_caustic.v,
      [16] = g_worldmap.v,    [17] = g_scene_img.v,   [18] = g_aux_img.v,     [19] = g_scene_img.v,
      [20] = g_hist[1 - k].v, [21] = g_hist[k].v,     [22] = g_hist[k].v,     [23] = g_bloom_img.v,
      [24] = g_bloom_img.v,   [25] = g_final_img.v,   [26] = g_final16_img.v,
      [32] = g_mat_alb.v,     [33] = g_mat_nrm.v,     [34] = g_mat_alb.v_mip0,[35] = g_mat_nrm.v_mip0
    };
    const VkBuffer bufs[36] = {
      [7]  = g_geo_vert.b,    [8]  = g_geo_idx.b,     [9]  = g_mesh_range.b,  [10] = g_dyn_inst.b,
      [11] = g_boids.b,       [12] = g_caust_accum.b,
      [27] = g_nrc.w16e.b,    [28] = g_nrc.b16e.b,    [29] = g_nrc.sf.b,      [30] = g_nrc.st.b,
      [31] = g_sync_buf.b
    };
    static const uint8_t kind[36] = {
      /* 1=CIS_rep, 2=CIS_clamp, 3=IMG, 4=BUF, 5=AS0, 6=AS1 */
      1,1,1,2,2, 5,6, 4,4,4,4,4,4, 3,3,3,3,3,3, 2,2,3,2,3,2,3,3, 4,4,4,4,4, 1,1,3,3
    };
    for (uint32_t i = 0; i < 36; i++) {
      w[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
      w[i].dstSet = dst_ds;
      w[i].dstBinding = i;
      w[i].descriptorCount = 1;
      uint8_t kd = kind[i];
      if (m == 1 && i == 1 && g_fluid3d.v) kd = 7; /* CLAMP-XZ + REPEAT-Y linear sampler for 1-tap 3D Navier-Stokes plume! */
      if (kd <= 3 || kd == 7) {
        im[i].sampler = (kd == 1) ? g_smp_rep : ((kd == 2) ? g_smp_clamp : ((kd == 7) ? g_smp_plume : 0));
        im[i].imageView = views[i];
        im[i].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        w[i].descriptorType = (kd == 3) ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        w[i].pImageInfo = &im[i];
      } else if (kd == 4) {
        bf[i].buffer = bufs[i];
        bf[i].range = VK_WHOLE_SIZE;
        w[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        w[i].pBufferInfo = &bf[i];
      } else {
        w[i].pNext = &asi[kd - 5];
        w[i].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
      }
    }
    vkUpdateDescriptorSets(g_dev, 36, w, 0, 0);
  }
  // === [/OWNER: fluid-magma-specialist] ===
}

static void resize_targets(float scale) {
  vkDeviceWaitIdle(g_dev);
  g_cur_scale = scale;
  g_fw = (uint32_t)((int)(g_W * scale + 0.5f) & ~1);
  g_fh = (uint32_t)((int)(g_H * scale + 0.5f) & ~1);
  if (g_fw < 320) g_fw = 320;
  if (g_fh < 180) g_fh = 180;
  g_taa_mips = 1;
  uint32_t m = g_fw > g_fh ? g_fw : g_fh;
  while (m > 16) { m >>= 1; g_taa_mips++; }
  if (g_taa_mips > 7) g_taa_mips = 7;

  vk_freeimg(&g_scene_img); vk_freeimg(&g_aux_img);
  vk_freeimg(&g_hist[0]);   vk_freeimg(&g_hist[1]);
  vk_freeimg(&g_bloom_img); vk_freeimg(&g_final_img); vk_freeimg(&g_final16_img);

  VkImageUsageFlags u_rw = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  g_scene_img   = vk_mkimg(g_fw, g_fh, 1, VK_FORMAT_R16G16B16A16_SFLOAT, 1, u_rw);
  g_aux_img     = vk_mkimg(g_fw, g_fh, 1, VK_FORMAT_R16G16B16A16_SFLOAT, 1, u_rw);
  g_hist[0]     = vk_mkimg(g_fw, g_fh, 1, VK_FORMAT_R16G16B16A16_SFLOAT, g_taa_mips, u_rw);
  g_hist[1]     = vk_mkimg(g_fw, g_fh, 1, VK_FORMAT_R16G16B16A16_SFLOAT, g_taa_mips, u_rw);
  g_bloom_img   = vk_mkimg(g_fw, g_fh, 1, VK_FORMAT_R16G16B16A16_SFLOAT, 1, u_rw);
  g_final_img   = vk_mkimg((uint32_t)g_W, (uint32_t)g_H, 1, VK_FORMAT_R8G8B8A8_UNORM, 1, u_rw);
  g_final16_img = vk_mkimg((uint32_t)g_W, (uint32_t)g_H, 1, VK_FORMAT_R16G16B16A16_SFLOAT, 1, u_rw);

  g_prev_time = -10.0f; /* reset TAA history after resize */
  update_descriptors();
}

/* ---- Act lookup from song time ---- */
static int act_at(float t) {
  if (t < 30.0f) return 0;
  if (t < 60.0f) return 1;
  if (t < 90.0f) return 2;
  if (t < 120.0f) return 3;
  if (t < 142.5f) return 4;
  if (t < 168.75f) return 5;
  return 6;
}

static float halton(uint32_t i, uint32_t b) {
  float f = 1.0f, r = 0.0f;
  while (i > 0) { f /= (float)b; r += f * (float)(i % b); i /= b; }
  return r;
}

static void dispatch_pipe(VkCommandBuffer c, int pid, const PushC *pc, uint32_t gx, uint32_t gy, uint32_t gz) {
  // === [OWNER: fluid-magma-specialist] ===
  VkDescriptorSet ds = (pid == SH_SCENE && (((pc->flags >> 8) & 0xFFu) == 3u) && g_fluid3d.v)
                     ? g_ds_magma[g_hcur] : g_ds[g_hcur];
  vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, g_pipes[pid]);
  vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, g_pl, 0, 1, &ds, 0, 0);
  // === [/OWNER: fluid-magma-specialist] ===
  vkCmdPushConstants(c, g_pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(PushC), pc);
  vkCmdDispatch(c, gx, gy, gz);
  vk_barrier_compute(c);
}

/* ---- Record one full rendered frame (returns active dynamic count) ---- */
static void record_frame(VkCommandBuffer c, float t, int export_mode, int spp_idx, int spp_total, int reset_hist, int do_nrc_train) {
  int act = act_at(t);
  int hist_valid = (!reset_hist && act == g_prev_act && fabsf(t - g_prev_time) < 0.25f) ? 1 : 0;

  uint32_t n_dyn = 0;
  if (act == 0 || act == 1) n_dyn = 10006u; /* 10,000 silver baitball fish + 6 pelagic manta rays */
  /* === [OWNER: magma-cryo-designer] === */
  else if (act == 3)        n_dyn = 4096u;  /* 2400 vent embers + 800 ballistic magma spatter + 896 rising vent micro-bubbles */
  /* === [/OWNER: magma-cryo-designer] === */
  else if (act == 5)        n_dyn = 6000u;  /* 3 narwhals + 1140 micro-bubbles + 4857 diamond-dust crystals */
  /* === [OWNER: aurora-optics-designer] === */
  else if (act == 6)        n_dyn = 1814u;  /* 16 articulated Arctic seabirds + 1,798 wind-blown air snow crystals! */
  /* === [END OWNER: aurora-optics-designer] === */
  /* === [OWNER: atlas-reef-specialist] === */
  else if (act == 4)        n_dyn = 1280u;  /* Act 4: 512 sub-brine bubbles + 448 cenote bubbles + 160 copepods + 160 waterfall fizz */
  /* === [/OWNER: atlas-reef-specialist] === */
  else                      n_dyn = 1024u;  /* Act 2 (3 vampire squids + krill) */

  uint32_t hidx = export_mode ? (uint32_t)(spp_idx + 1) : ((g_frame_idx & 63u) + 1u);
  PushC pc; memset(&pc, 0, sizeof pc);
  pc.time      = t;
  pc.prev_time = hist_valid ? g_prev_time : t;
  pc.w         = g_fw;
  pc.h         = g_fh;
  pc.out_w     = (uint32_t)g_W;
  pc.out_h     = (uint32_t)g_H;
  pc.frame     = g_frame_idx;
  pc.flags     = (uint32_t)(hist_valid ? 1 : 0)
               | (uint32_t)(export_mode ? 2 : 0)
               | (uint32_t)(g_nrc.enabled ? 4 : 0)
#ifdef HALOCLINE_DEV
               | (uint32_t)(dev_nrc_dream ? 8 : 0)
#endif
               | ((uint32_t)act << 8);
  pc.jx        = halton(hidx, 2) - 0.5f;
  pc.jy        = halton(hidx, 3) - 0.5f;
  pc.scale     = g_cur_scale;
  pc.exposure  = 1.0f;
  for (int l = 0; l < 5; l++) pc.nrc_off[l] = g_nrc.off16[l];
  pc.p0        = (float)spp_idx;
  pc.p1        = (float)spp_total;
  pc.p2        = 0.0f;
  pc.sync_len  = NSYNC;
  pc.n_dyn     = n_dyn;

  vkCmdResetQueryPool(c, g_qpool, 0, 2);
  vkCmdWriteTimestamp(c, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, g_qpool, 0);

  // === [OWNER: fluid-magma-specialist] ===
  /* Instant (~0.005 ms) GPU-side per-act NRC weight restore on act cuts & --shot jumps -> 100% converged GI on frame 0! */
  if (g_nrc.enabled && g_nrc.snap_ready[act] && act != g_nrc.active_snap_act) {
    nrc_record_restore_act(c, act);
  }
  // === [/OWNER: fluid-magma-specialist] ===

  /* === [OWNER: atlas-reef-specialist] === */
  /* 1. Live GPU photon-splatted refractive water caustics (Acts 0, 1, Act 4 above brine t<138.2s, Acts 5, 6 — 0.2 ms!) */
  if (act == 0 || act == 1 || (act == 4 && t < 138.2f) || act == 5 || act == 6) {
  /* === [/OWNER: atlas-reef-specialist] === */
    vkCmdFillBuffer(c, g_caust_accum.b, 0, (VkDeviceSize)CAUST_SZ * CAUST_SZ * 16u, 0);
    vk_barrier_compute(c);
    pc.p2 = 0.0f; /* pass 0: photon splat (512x512 refractive wave grid -> RGB spectral photons) */
    dispatch_pipe(c, SH_BAKE_CAUSTIC, &pc, CAUST_SZ / 8u, CAUST_SZ / 8u, 1);
    pc.p2 = 1.0f; /* pass 1: resolve into smooth RGBA16F tileable caustic map */
    dispatch_pipe(c, SH_BAKE_CAUSTIC, &pc, CAUST_SZ / 8u, CAUST_SZ / 8u, 1);
  }

  /* === [OWNER: narwhal-specialist] === */
  /* 2a. Act 5 Articulated Cetacean GPU Vertex Skinning + Hardware BLAS Refit (< 0.06 ms!) */
  if (act == 5) {
    uint32_t n_skin = g_geo.ranges[MESH_DYN_NARWHAL].v_cnt * 3u;
    PushC pc_nar = pc;
    pc_nar.p2 = 2.0f; /* exclusive narwhal vertex-skinning pass inside SH_SIM_BOIDS */
    dispatch_pipe(c, SH_SIM_BOIDS, &pc_nar, (n_skin + 63u) / 64u, 1, 1);
    record_refit_blas(c, MESH_DYN_NARWHAL);
    record_refit_blas(c, MESH_DYN_NARWHAL1);
    record_refit_blas(c, MESH_DYN_NARWHAL2);
    vk_barrier_compute(c);
  }
  /* === [/OWNER: narwhal-specialist] === */

  /* === [OWNER: fauna-physics-specialist] === */
  /* 2a-bird. Act 6 Articulated Catmull-Clark Arctic Seabird 48-Frame Physics Playback + 4-BLAS Refit (< 0.04 ms!) */
  if (act == 6) {
    uint32_t n_bird_v = g_geo.ranges[MESH_DYN_BIRD].v_cnt * 4u;
    PushC pc_bird = pc;
    pc_bird.p2 = 4.0f; /* exclusive 48-frame seabird cubic keyframe pass inside SH_SIM_BOIDS */
    dispatch_pipe(c, SH_SIM_BOIDS, &pc_bird, (n_bird_v + 63u) / 64u, 1, 1);
    record_refit_blas(c, MESH_DYN_BIRD);
    record_refit_blas(c, MESH_DYN_BIRD1);
    record_refit_blas(c, MESH_DYN_BIRD2);
    record_refit_blas(c, MESH_DYN_BIRD3);
    vk_barrier_compute(c);
  }
  /* === [/OWNER: fauna-physics-specialist] === */

  /* 2. Dynamic GPU organism/particle simulation + TLAS instance generation + rebuild */
  /* === [OWNER: kelp-specialist + narwhal-specialist] === */
  pc.p2 = 0.0f; /* explicit reset after SH_BAKE_CAUSTIC (which leaves pc.p2 == 1.0f!) */
  /* === [/OWNER: kelp-specialist + narwhal-specialist] === */
  dispatch_pipe(c, SH_SIM_BOIDS, &pc, (n_dyn + 63u) / 64u, 1, 1);
  record_rebuild_tlas_dyn(c, n_dyn);

  /* === [OWNER: kelp-specialist] === */
  /* 2b. Acts 0-1 Living Swaying Kelp & Gorgonian Sea-Fan GPU vertex deformation + BLAS/TLAS refit (< 0.15 ms!) */
  if ((act == 0 || act == 1) && g_kelp_anim_v_total > 0u) {
    PushC pc_kelp = pc;
    pc_kelp.p2 = 1.0f;
    pc_kelp.n_dyn = g_kelp_anim_v_total;
    dispatch_pipe(c, SH_SIM_BOIDS, &pc_kelp, (g_kelp_anim_v_total + 63u) / 64u, 1, 1);
    for (int k = 0; k < 6; k++) record_refit_blas(c, g_kelp_anim_meshes[k]);
    vk_barrier_compute(c);
    record_refit_tlas_static(c);
  }
  /* === [/OWNER: kelp-specialist] === */

  /* === [OWNER: fauna-physics-specialist] === */
  /* 2c. Act 2 Living XPBD Swaying Abyssal Sea-Fans & Glass Sponges Playback + BLAS/TLAS Refit (< 0.08 ms!) */
  if (act == 2 && g_act2_phys_v_total > 0u) {
    PushC pc_a2 = pc;
    pc_a2.p2 = 3.0f; /* exclusive 48-frame Act 2 abyssal flora cubic keyframe pass inside SH_SIM_BOIDS */
    dispatch_pipe(c, SH_SIM_BOIDS, &pc_a2, (g_act2_phys_v_total + 63u) / 64u, 1, 1);
    record_refit_blas(c, MESH_SEA_FAN);
    record_refit_blas(c, MESH_SEA_FAN1);
    record_refit_blas(c, MESH_GLASS_SPONGE);
    record_refit_blas(c, MESH_GLASS_SPONGE1);
    vk_barrier_compute(c);
    record_refit_tlas_static(c);
  }
  /* === [/OWNER: fauna-physics-specialist] === */

  /* 3. Main Hardware RT + Volumetric + Spectral Underwater + NRC Scene Pass */
  dispatch_pipe(c, SH_SCENE, &pc, (g_fw + 7u) / 8u, (g_fh + 7u) / 8u, 1);

  /* 4. Online Tensor Core NRC training step (learns bounce radiance from sparse tiles!) */
  if (g_nrc.enabled && do_nrc_train) {
    uint32_t nslots = ((g_fw + 15u) / 16u) * ((g_fh + 15u) / 16u);
    nrc_record_step(c, nslots);
  }

  /* 5. Temporal AA (or multi-spp Monte Carlo accumulation in offline export mode) */
  dispatch_pipe(c, SH_TAA, &pc, (g_fw + 7u) / 8u, (g_fh + 7u) / 8u, 1);

  /* 6. Generate mip chain of resolved HDR frame for rich bokeh DOF & 6-level bloom */
  gen_mips(c, &g_hist[g_hcur]);

  /* 7. Bokeh DOF + Multi-level Mip Bloom */
  dispatch_pipe(c, SH_DOF_BLOOM, &pc, (g_fw + 7u) / 8u, (g_fh + 7u) / 8u, 1);

  /* 8. Final Post: ACES Filmic, Per-Act Grade, Chromatic Dispersion, Palatino SDF Titles, SDR + 16-bit Out */
  dispatch_pipe(c, SH_POST, &pc, ((uint32_t)g_W + 7u) / 8u, ((uint32_t)g_H + 7u) / 8u, 1);

  vkCmdWriteTimestamp(c, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, g_qpool, 1);
}

static double submit_and_time(VkCommandBuffer c) {
  VCK(vkEndCommandBuffer(c));
  VCK(vkResetFences(g_dev, 1, &g_fence));
  VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 0, 0, 0, 1, &c };
  VCK(vkQueueSubmit(g_queue, 1, &si, g_fence));
  VCK(vkWaitForFences(g_dev, 1, &g_fence, 1, ~0ull));
  uint64_t ts[2] = { 0, 0 };
  vkGetQueryPoolResults(g_dev, g_qpool, 0, 2, sizeof ts, ts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
  return (double)(ts[1] - ts[0]) * (double)g_gpup.limits.timestampPeriod * 1e-6;
}

static void render_offline_frame(float t, int reset_hist, int do_nrc) {
  g_hcur ^= 1;
  VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, 0, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
  VCK(vkBeginCommandBuffer(g_cmd, &bi));
  record_frame(g_cmd, t, 0, 0, 1, reset_hist, do_nrc);
  g_gpu_ms = submit_and_time(g_cmd);
  g_prev_time = t;
  g_prev_act = act_at(t);
  g_frame_idx++;
}

// === [OWNER: fluid-magma-specialist + atlas-reef-specialist + fauna-physics-specialist] ===
/* Lightweight preload-only NRC training step (runs scene + online Tensor Core train, skips TAA/DOF/Bloom/Post -> ~2x faster!) */
static void record_nrc_warm_step(VkCommandBuffer c, float t, uint32_t warm_frame) {
  int act = act_at(t);
  uint32_t n_dyn = 1024u;
  if (act == 0 || act == 1) n_dyn = 10006u;
  else if (act == 3)        n_dyn = 4096u;
  else if (act == 4)        n_dyn = 1280u;
  else if (act == 5)        n_dyn = 6000u;
  else if (act == 6)        n_dyn = 1814u;

  PushC pc; memset(&pc, 0, sizeof pc);
  pc.time      = t;
  pc.prev_time = t;
  pc.w         = g_fw;
  pc.h         = g_fh;
  pc.out_w     = (uint32_t)g_W;
  pc.out_h     = (uint32_t)g_H;
  pc.frame     = warm_frame;
  pc.flags     = 4u | ((uint32_t)act << 8);
  pc.jx        = halton((warm_frame & 63u) + 1u, 2) - 0.5f;
  pc.jy        = halton((warm_frame & 63u) + 1u, 3) - 0.5f;
  pc.scale     = g_cur_scale;
  pc.exposure  = 1.0f;
  for (int l = 0; l < 5; l++) pc.nrc_off[l] = g_nrc.off16[l];
  pc.p1        = 1.0f;
  pc.sync_len  = NSYNC;
  pc.n_dyn     = n_dyn;

  if (act == 0 || act == 1 || (act == 4 && t < 138.2f) || act == 5 || act == 6) {
    vkCmdFillBuffer(c, g_caust_accum.b, 0, (VkDeviceSize)CAUST_SZ * CAUST_SZ * 16u, 0);
    vk_barrier_compute(c);
    pc.p2 = 0.0f; dispatch_pipe(c, SH_BAKE_CAUSTIC, &pc, CAUST_SZ / 8u, CAUST_SZ / 8u, 1);
    pc.p2 = 1.0f; dispatch_pipe(c, SH_BAKE_CAUSTIC, &pc, CAUST_SZ / 8u, CAUST_SZ / 8u, 1);
  }
  if (act == 5) {
    uint32_t n_skin = g_geo.ranges[MESH_DYN_NARWHAL].v_cnt * 3u;
    PushC pc_nar = pc;
    pc_nar.p2 = 2.0f;
    dispatch_pipe(c, SH_SIM_BOIDS, &pc_nar, (n_skin + 63u) / 64u, 1, 1);
    record_refit_blas(c, MESH_DYN_NARWHAL);
    record_refit_blas(c, MESH_DYN_NARWHAL1);
    record_refit_blas(c, MESH_DYN_NARWHAL2);
    vk_barrier_compute(c);
  }
  if (act == 6) {
    uint32_t n_bird_v = g_geo.ranges[MESH_DYN_BIRD].v_cnt * 4u;
    PushC pc_bird = pc;
    pc_bird.p2 = 4.0f;
    dispatch_pipe(c, SH_SIM_BOIDS, &pc_bird, (n_bird_v + 63u) / 64u, 1, 1);
    record_refit_blas(c, MESH_DYN_BIRD);
    record_refit_blas(c, MESH_DYN_BIRD1);
    record_refit_blas(c, MESH_DYN_BIRD2);
    record_refit_blas(c, MESH_DYN_BIRD3);
    vk_barrier_compute(c);
  }
  pc.p2 = 0.0f;
  dispatch_pipe(c, SH_SIM_BOIDS, &pc, (n_dyn + 63u) / 64u, 1, 1);
  record_rebuild_tlas_dyn(c, n_dyn);
  if ((act == 0 || act == 1) && g_kelp_anim_v_total > 0u) {
    PushC pc_kelp = pc;
    pc_kelp.p2 = 1.0f;
    pc_kelp.n_dyn = g_kelp_anim_v_total;
    dispatch_pipe(c, SH_SIM_BOIDS, &pc_kelp, (g_kelp_anim_v_total + 63u) / 64u, 1, 1);
    for (int k = 0; k < 6; k++) record_refit_blas(c, g_kelp_anim_meshes[k]);
    vk_barrier_compute(c);
    record_refit_tlas_static(c);
  }
  if (act == 2 && g_act2_phys_v_total > 0u) {
    PushC pc_a2 = pc;
    pc_a2.p2 = 3.0f;
    dispatch_pipe(c, SH_SIM_BOIDS, &pc_a2, (g_act2_phys_v_total + 63u) / 64u, 1, 1);
    record_refit_blas(c, MESH_SEA_FAN);
    record_refit_blas(c, MESH_SEA_FAN1);
    record_refit_blas(c, MESH_GLASS_SPONGE);
    record_refit_blas(c, MESH_GLASS_SPONGE1);
    vk_barrier_compute(c);
    record_refit_tlas_static(c);
  }
  dispatch_pipe(c, SH_SCENE, &pc, (g_fw + 7u) / 8u, (g_fh + 7u) / 8u, 1);
  uint32_t nslots = ((g_fw + 15u) / 16u) * ((g_fh + 15u) / 16u);
  nrc_record_step(c, nslots);
}
// === [/OWNER: fluid-magma-specialist + atlas-reef-specialist + fauna-physics-specialist] ===

/* ---- Background soundtrack rendering thread ---- */
static void *music_preload_thread(void *arg) {
  (void)arg;
  audio_render();
  return 0;
}

/* ---- Vulkan Initialization ---- */
static void vulkan_init(void) {
  vk_load_global();
  const char *iexts[2] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_XLIB_SURFACE_EXTENSION_NAME };
  VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO, 0, "HALOCLINE", 1, "HALOCLINE", 1, VK_API_VERSION_1_3 };
  VkInstanceCreateInfo ici = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, 0, 0, &app, 0, 0, g_headless ? 0u : 2u, iexts };
  VCK(vkCreateInstance(&ici, 0, &g_inst));
  vk_load_instance(g_inst);

  if (!g_headless) {
    VkXlibSurfaceCreateInfoKHR sci = { VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR, 0, 0, x_dpy, x_win };
    VCK(vkCreateXlibSurfaceKHR(g_inst, &sci, 0, &g_surf));
  }

  /* Pick the discrete RTX GPU (never accidentally choose the integrated CPU iGPU!) */
  uint32_t ng = 0;
  vkEnumeratePhysicalDevices(g_inst, &ng, 0);
  VkPhysicalDevice gpus[8]; if (ng > 8) ng = 8;
  vkEnumeratePhysicalDevices(g_inst, &ng, gpus);
  g_gpu = gpus[0];
  for (uint32_t i = 0; i < ng; i++) {
    VkPhysicalDeviceProperties p; vkGetPhysicalDeviceProperties(gpus[i], &p);
    if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) { g_gpu = gpus[i]; break; }
  }
  vkGetPhysicalDeviceProperties(g_gpu, &g_gpup);
  vkGetPhysicalDeviceMemoryProperties(g_gpu, &g_memp);

  /* Find queue family with compute + graphics (+ present if windowed) */
  uint32_t nq = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(g_gpu, &nq, 0);
  VkQueueFamilyProperties qp[16]; if (nq > 16) nq = 16;
  vkGetPhysicalDeviceQueueFamilyProperties(g_gpu, &nq, qp);
  g_qfam = 0;
  for (uint32_t i = 0; i < nq; i++) {
    VkBool32 sup = 1;
    if (!g_headless) vkGetPhysicalDeviceSurfaceSupportKHR(g_gpu, i, g_surf, &sup);
    if ((qp[i].queueFlags & (VK_QUEUE_COMPUTE_BIT | VK_QUEUE_GRAPHICS_BIT)) == (VK_QUEUE_COMPUTE_BIT | VK_QUEUE_GRAPHICS_BIT) && sup) {
      g_qfam = i; break;
    }
  }

  /* Check NV cooperative vector availability */
  int have_cv = 0;
  uint32_t ne = 0;
  vkEnumerateDeviceExtensionProperties(g_gpu, 0, &ne, 0);
  VkExtensionProperties *ep = (VkExtensionProperties *)malloc(ne * sizeof *ep);
  vkEnumerateDeviceExtensionProperties(g_gpu, 0, &ne, ep);
  for (uint32_t i = 0; i < ne; i++)
    if (!strcmp(ep[i].extensionName, VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME)) have_cv = 1;
  free(ep);
#ifdef HALOCLINE_DEV
  if (dev_no_nrc) have_cv = 0;
#endif

  const char *dexts[8]; uint32_t nd = 0;
  if (!g_headless) dexts[nd++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
  dexts[nd++] = VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME;
  dexts[nd++] = VK_KHR_RAY_QUERY_EXTENSION_NAME;
  dexts[nd++] = VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME;
  if (have_cv) dexts[nd++] = VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME;

  VkPhysicalDeviceCooperativeVectorFeaturesNV f_cv = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_VECTOR_FEATURES_NV, 0, 1, 1 };
  VkPhysicalDeviceRayQueryFeaturesKHR f_rq = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR, have_cv ? &f_cv : 0, 1 };
  VkPhysicalDeviceAccelerationStructureFeaturesKHR f_as = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR, &f_rq, 1, 0, 0, 0, 0 };
  VkPhysicalDeviceVulkan13Features f13 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &f_as };
  f13.synchronization2 = 1; f13.maintenance4 = 1;
  VkPhysicalDeviceVulkan12Features f12 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &f13 };
  f12.bufferDeviceAddress = 1; f12.shaderFloat16 = 1; f12.vulkanMemoryModel = 1; f12.vulkanMemoryModelDeviceScope = 1;
  VkPhysicalDeviceFeatures2 f2 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f12 };
  f2.features.shaderInt64 = 1;
  f2.features.samplerAnisotropy = 1;

  float prio = 1.0f;
  VkDeviceQueueCreateInfo qci = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, 0, 0, g_qfam, 1, &prio };
  VkDeviceCreateInfo dci = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f2, 0, 1, &qci, 0, 0, nd, dexts, 0 };
  VCK(vkCreateDevice(g_gpu, &dci, 0, &g_dev));
  vk_load_device(g_dev);
  vkGetDeviceQueue(g_dev, g_qfam, 0, &g_queue);

  VkCommandPoolCreateInfo cpi = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, 0, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, g_qfam };
  VCK(vkCreateCommandPool(g_dev, &cpi, 0, &g_cpool));
  VkCommandBufferAllocateInfo cbai = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, g_cpool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1 };
  VCK(vkAllocateCommandBuffers(g_dev, &cbai, &g_cmd));

  VkFenceCreateInfo fci = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, 0, VK_FENCE_CREATE_SIGNALED_BIT };
  VCK(vkCreateFence(g_dev, &fci, 0, &g_fence));
  VCK(vkCreateFence(g_dev, &fci, 0, &g_fence_ot));
  VkSemaphoreCreateInfo smci = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
  VCK(vkCreateSemaphore(g_dev, &smci, 0, &g_sem_acq));
  for (int i = 0; i < 8; i++) VCK(vkCreateSemaphore(g_dev, &smci, 0, &g_sem_done[i]));

  VkQueryPoolCreateInfo qpi = { VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, 0, 0, VK_QUERY_TYPE_TIMESTAMP, 4, 0 };
  VCK(vkCreateQueryPool(g_dev, &qpi, 0, &g_qpool));

  VkSamplerCreateInfo sri = { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, 0, 0,
    VK_FILTER_LINEAR, VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR,
    VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT,
    0, 1, 16.0f, 0, VK_COMPARE_OP_ALWAYS, 0, 16.0f, VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK, 0 };
  VCK(vkCreateSampler(g_dev, &sri, 0, &g_smp_rep));
  sri.addressModeU = sri.addressModeV = sri.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  sri.anisotropyEnable = 0; sri.maxAnisotropy = 1.0f;
  VCK(vkCreateSampler(g_dev, &sri, 0, &g_smp_clamp));
  // === [OWNER: fluid-magma-specialist] ===
  sri.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  sri.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
  sri.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  VCK(vkCreateSampler(g_dev, &sri, 0, &g_smp_plume));
  // === [/OWNER: fluid-magma-specialist] ===

  // === [OWNER: fluid-magma-specialist] ===
  VkDescriptorPoolSize dps[4] = {
    { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 128 },
    { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 128 },
    { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 128 },
    { VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 16 }
  };
  VkDescriptorPoolCreateInfo dpci = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, 0, 0, 16, 4, dps };
  // === [/OWNER: fluid-magma-specialist] ===
  VCK(vkCreateDescriptorPool(g_dev, &dpci, 0, &g_dpool));

  g_staging = vk_mkbuf(STAGING_SZ, 1);
  make_swapchain();

  /* Unified 36-binding descriptor set layout */
  VkDescriptorSetLayoutBinding b[36];
  static const VkDescriptorType types[36] = {
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, /* 0 uNoise3D */
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, /* 1 uPlume3D */
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, /* 2 uCaustic */
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, /* 3 uWorldMap */
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, /* 4 uFontSDF */
    VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, /* 5 uTLASStatic */
    VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, /* 6 uTLASDyn */
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, /* 7 bGeoVert */
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, /* 8 bGeoIdx */
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, /* 9 bMeshRange */
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, /* 10 bDynInst */
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, /* 11 bBoids */
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, /* 12 bCaustAccum */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  /* 13 imgNoise3D */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  /* 14 imgPlume3D */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  /* 15 imgCaustic */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  /* 16 imgWorldMap */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  /* 17 imgScene */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  /* 18 imgAux */
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, /* 19 uScene */
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, /* 20 uHistory */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  /* 21 imgTAA */
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, /* 22 uTAA */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  /* 23 imgBloom */
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, /* 24 uBloom */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  /* 25 imgFinal */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  /* 26 imgFinal16 */
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, /* 27 bNrcW16 */
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, /* 28 bNrcB16 */
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, /* 29 bNrcSF */
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, /* 30 bNrcST */
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, /* 31 bSync */
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, /* 32 uMatAlb (2048^2 x 8 mipmapped PBR albedo+AO) */
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, /* 33 uMatNrm (2048^2 x 8 mipmapped Sobel normals+rough+aux) */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  /* 34 imgMatAlb */
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE   /* 35 imgMatNrm */
  };
  for (uint32_t i = 0; i < 36; i++)
    b[i] = (VkDescriptorSetLayoutBinding){ i, types[i], 1, VK_SHADER_STAGE_COMPUTE_BIT, 0 };
  VkDescriptorSetLayoutCreateInfo dli = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, 36, b };
  VCK(vkCreateDescriptorSetLayout(g_dev, &dli, 0, &g_dsl));
  VkPushConstantRange pr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(PushC) };
  VkPipelineLayoutCreateInfo pli = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0, 0, 1, &g_dsl, 1, &pr };
  VCK(vkCreatePipelineLayout(g_dev, &pli, 0, &g_pl));
  VkDescriptorSetLayout dls[2] = { g_dsl, g_dsl };
  VkDescriptorSetAllocateInfo dai = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, g_dpool, 2, dls };
  VCK(vkAllocateDescriptorSets(g_dev, &dai, g_ds));
  // === [OWNER: fluid-magma-specialist] ===
  VCK(vkAllocateDescriptorSets(g_dev, &dai, g_ds_magma));
  // === [/OWNER: fluid-magma-specialist] ===

  /* Remember cooperative vector capability for NRC init */
  g_nrc.enabled = have_cv;
}

/* ---- Full Preload Sequence ---- */
static void preload_all(void) {
  double t0 = now_sec();
  draw_loading(0.05f);

  /* 1. Start soundtrack synthesis asynchronously on CPU threads while GPU & shaders prepare */
  pthread_t mus_thr;
  pthread_create(&mus_thr, 0, music_preload_thread, 0);

  /* 2. Compile the 9 main compute shaders in parallel using libshaderc.so.1 */
  int use_nrc = g_nrc.enabled;
  VkShaderModule sms[9];
  #pragma omp parallel for schedule(dynamic) num_threads(9)
  for (int i = 0; i < 9; i++) {
    int want_nrc = (i == SH_SCENE) && use_nrc;
    const char *defs = (i == SH_SCENE && use_nrc) ? "#define USE_NRC 1\n" : "";
    sms[i] = vk_compile_stage(i, SH_FILES[i], 1, want_nrc, defs);
  }
  VkComputePipelineCreateInfo pci[9];
  for (int i = 0; i < 9; i++) {
    pci[i] = (VkComputePipelineCreateInfo){
      VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, 0, 0,
      { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, 0, 0, VK_SHADER_STAGE_COMPUTE_BIT, sms[i], "main", 0 },
      g_pl, 0, -1
    };
  }
  VCK(vkCreateComputePipelines(g_dev, 0, 9, pci, 0, g_pipes));
  for (int i = 0; i < 9; i++) vkDestroyShaderModule(g_dev, sms[i], 0);
  draw_loading(0.25f);

  /* 3. Bake Palatino SDF title atlas via FreeType & upload */
  {
    float *sdf = bake_font_sdf_atlas();
    g_fontsdf = vk_mkimg(FONT_W, FONT_H, 1, VK_FORMAT_R32_SFLOAT, 1, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    size_t bytes = (size_t)FONT_W * FONT_H * sizeof(float);
    memcpy(g_staging.map, sdf, bytes);
    free(sdf);
    VkCommandBuffer c = vk_oneshot_begin();
    img_bar(c, g_fontsdf.i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, 1);
    VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { FONT_W, FONT_H, 1 } };
    vkCmdCopyBufferToImage(c, g_staging.b, g_fontsdf.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
    img_bar(c, g_fontsdf.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, 0, 1);
    vk_oneshot_end(c);
  }
  draw_loading(0.40f);

  /* 4. Generate all procedural 3D meshes & build BLASes + static & dynamic TLASes */
  /* === [OWNER: fauna-physics-specialist] === */
  double t_geo0 = now_sec();
  /* === [/OWNER: fauna-physics-specialist] === */
  generate_all_geometry();
  /* === [OWNER: fauna-physics-specialist] === */
#ifdef HALOCLINE_DEV
  fprintf(stderr, "[RAM-PRECOMPUTE #3 Subdiv] coarse_q=%u -> fine_tris=%u | peak_RAM=%.2f KB\n",
          g_subdiv_total_coarse_q, g_subdiv_total_fine_tri, (double)g_subdiv_peak_ram_bytes / 1024.0);
  fprintf(stderr, "[RAM-PRECOMPUTE #4 PhysKF] 48-frame loops | peak_RAM=%.2f MB | VRAM=%.2f MB | geo+bake=%.2fs\n",
          (double)g_phys_peak_ram_bytes / (1024.0 * 1024.0),
          (double)g_phys_vram_bytes / (1024.0 * 1024.0), now_sec() - t_geo0);
  dev_audit_act5_narwhal_clearance();
#else
  (void)t_geo0;
#endif
  /* === [/OWNER: fauna-physics-specialist] === */
  /* === [OWNER: kelp-specialist] === */
  /* Append read-only rest-pose vertices for Acts 0-1 animated kelp & sea-fans inside g_geo_vert
   * (strictly after g_narwhal_rest_voff rest block appended inside generate_all_geometry -> disjoint offsets!) */
  g_kelp_rest_off = g_geo.nv;
  {
    uint32_t kelp_vsum = 0;
    for (int k = 0; k < 6; k++) kelp_vsum += g_geo.ranges[g_kelp_anim_meshes[k]].v_cnt;
    geo_reserve_v(kelp_vsum);
    for (int k = 0; k < 6; k++) {
      MeshRange *mr = &g_geo.ranges[g_kelp_anim_meshes[k]];
      memcpy(g_geo.verts + g_geo.nv, g_geo.verts + mr->v_off, (size_t)mr->v_cnt * sizeof(GeoVert));
      g_geo.nv += mr->v_cnt;
    }
    g_kelp_anim_v_total = kelp_vsum;
  }
  /* === [/OWNER: kelp-specialist] === */
  g_geo_vert   = vk_mkbuf((VkDeviceSize)g_geo.nv * sizeof(GeoVert), 0);
  g_geo_idx    = vk_mkbuf((VkDeviceSize)g_geo.ni * sizeof(uint32_t), 0);
  g_mesh_range = vk_mkbuf(sizeof(g_geo.ranges), 0);
  vk_upload(&g_geo_vert, g_geo.verts, (VkDeviceSize)g_geo.nv * sizeof(GeoVert));
  vk_upload(&g_geo_idx, g_geo.idx, (VkDeviceSize)g_geo.ni * sizeof(uint32_t));
  vk_upload(&g_mesh_range, g_geo.ranges, sizeof(g_geo.ranges));

  for (int m = 0; m < MESH_COUNT; m++) build_blas(m);

  /* Build static TLAS from g_geo.insts */
  {
    VkAccelerationStructureInstanceKHR *inst = (VkAccelerationStructureInstanceKHR *)calloc(g_geo.ninst, sizeof *inst);
    for (uint32_t i = 0; i < g_geo.ninst; i++) {
      memcpy(&inst[i].transform, g_geo.insts[i].m, 48);
      inst[i].instanceCustomIndex = g_geo.insts[i].custom_idx;
      inst[i].mask = 0xFF;
      inst[i].instanceShaderBindingTableRecordOffset = 0;
      inst[i].flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
      inst[i].accelerationStructureReference = g_blas[g_geo.insts[i].blas_id].addr;
    }
    g_static_inst_buf = vk_mkbuf((VkDeviceSize)g_geo.ninst * sizeof *inst, 0);
    vk_upload(&g_static_inst_buf, inst, (VkDeviceSize)g_geo.ninst * sizeof *inst);
    free(inst);
    init_tlas(&g_tlas_static, g_static_inst_buf.addr, g_geo.ninst, 0);
  }

  /* Dynamic instance & boids buffers + initial empty dynamic TLAS */
  g_dyn_inst    = vk_mkbuf((VkDeviceSize)N_DYN_MAX * sizeof(VkAccelerationStructureInstanceKHR), 0);
  g_boids       = vk_mkbuf((VkDeviceSize)N_DYN_MAX * 48u, 0);
  g_caust_accum = vk_mkbuf((VkDeviceSize)CAUST_SZ * CAUST_SZ * 16u, 0);
  vk_zero(&g_dyn_inst); vk_zero(&g_boids); vk_zero(&g_caust_accum);
  init_tlas(&g_tlas_dyn, g_dyn_inst.addr, N_DYN_MAX, 1);

  free(g_geo.verts); free(g_geo.idx); free(g_geo.insts);
  draw_loading(0.60f);

  /* 5. Allocate 256^3 3D volumes, 2048^2x10 mipmapped PBR material atlas, 3D Navier-Stokes plume, caustic map, world map, sync buffer, NRC & render targets */
  VkImageUsageFlags u_rw = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  g_noise3d  = vk_mkimg(256, 256, 256, VK_FORMAT_R16G16B16A16_SFLOAT, 1, u_rw);
  g_plume3d  = vk_mkimg(256, 256, 256, VK_FORMAT_R16G16B16A16_SFLOAT, 1, u_rw);
  // === [OWNER: fluid-magma-specialist] ===
  g_fluid3d  = vk_mkimg(FLUID_NX, FLUID_NY, FLUID_NZ, VK_FORMAT_R16G16B16A16_SFLOAT, 1, u_rw);
  // === [/OWNER: fluid-magma-specialist] ===
  g_caustic  = vk_mkimg(CAUST_SZ, CAUST_SZ, 1, VK_FORMAT_R16G16B16A16_SFLOAT, 1, u_rw);
  g_worldmap = vk_mkimg(1024, 1024, 1, VK_FORMAT_R16G16B16A16_SFLOAT, 1, u_rw);
  g_mat_alb  = vk_mkimg_arr(MAT_SZ, MAT_SZ, MAT_LAYERS, VK_FORMAT_R8G8B8A8_UNORM, MAT_MIPS, u_rw);
  g_mat_nrm  = vk_mkimg_arr(MAT_SZ, MAT_SZ, MAT_LAYERS, VK_FORMAT_R8G8B8A8_UNORM, MAT_MIPS, u_rw);
  g_sync_buf = vk_mkbuf((VkDeviceSize)SYNC_BUF_UINTS * 4u, 1); /* host-visible coherent for instant dev stat readback & upload */
  memset(g_sync_buf.map, 0, (size_t)SYNC_BUF_UINTS * 4u);
  /* Write the 3 dynamic BLAS 64-bit addresses + exact 24 chimney vent mouths right after sync data */
  {
    uint64_t *addrs = (uint64_t *)((uint32_t *)g_sync_buf.map + SYNC_HDR_FLOATS);
    addrs[0] = g_blas[MESH_DYN_FISH].addr;
    addrs[1] = g_blas[MESH_DYN_MANTA].addr;
    addrs[2] = g_blas[MESH_DYN_CRYSTAL].addr;
    addrs[3] = g_blas[MESH_DYN_NARWHAL].addr;
    /* === [OWNER: magma-cryo-designer] === */
    addrs[8] = g_blas[MESH_DYN_BUBBLE].addr;  /* syncRaw[SYNC_HDR_FLOATS + 16u/+17u] */
    /* === [/OWNER: magma-cryo-designer] === */
    /* === [OWNER: halocline-designer] === */
    addrs[9] = g_blas[MESH_DYN_VSQUID].addr;  /* syncRaw[SYNC_HDR_FLOATS + 18u/+19u] */
    /* === [/OWNER: halocline-designer] === */
    /* === [OWNER: aurora-optics-designer] === */
    addrs[10] = g_blas[MESH_DYN_BIRD].addr;   /* syncRaw[SYNC_HDR_FLOATS + 20u/+21u] */
    /* === [END OWNER: aurora-optics-designer] === */
    /* === [OWNER: kelp-specialist] === */
    {
      uint32_t *sync_u = (uint32_t *)g_sync_buf.map + SYNC_HDR_FLOATS;
      sync_u[22] = g_kelp_rest_off;
      sync_u[23] = ((uint32_t)MESH_KELP3 & 0xFFFFu) | (((uint32_t)MESH_REEF_SEAFAN & 0xFFFFu) << 16);
      sync_u[24] = ((uint32_t)MESH_REEF_SEAFAN1 & 0xFFFFu);
      sync_u[25] = g_kelp_anim_v_total;
    }
    /* === [/OWNER: kelp-specialist] === */
    /* === [OWNER: narwhal-specialist] === */
    addrs[13] = g_blas[MESH_DYN_NARWHAL1].addr; /* syncRaw[SYNC_HDR_FLOATS + 26u/+27u] */
    addrs[14] = g_blas[MESH_DYN_NARWHAL2].addr; /* syncRaw[SYNC_HDR_FLOATS + 28u/+29u] */
    {
      uint32_t *su = (uint32_t *)g_sync_buf.map + SYNC_HDR_FLOATS;
      su[30] = g_narwhal_rest_voff;
      su[31] = ((uint32_t)MESH_DYN_NARWHAL1 & 0xFFFFu) | (((uint32_t)MESH_DYN_NARWHAL2 & 0xFFFFu) << 16u);
    }
    /* === [/OWNER: narwhal-specialist] === */
    memcpy((float *)g_sync_buf.map + SYNC_HDR_FLOATS + 32u, g_vent_mouths, sizeof g_vent_mouths);
    /* === [OWNER: fauna-physics-specialist] === */
    /* Dedicated syncRaw[SYNC_HDR_FLOATS + 128u..+159u] slice: 48-frame physics offsets, mesh IDs & bird BLAS addrs */
    {
      uint32_t *su = (uint32_t *)g_sync_buf.map + SYNC_HDR_FLOATS;
      su[128] = g_phys_seafan0_kf_voff;
      su[129] = g_phys_seafan1_kf_voff;
      su[130] = g_phys_sponge_kf_voff;
      su[131] = g_phys_bird_kf_voff;
      su[132] = ((uint32_t)MESH_SEA_FAN1 & 0xFFFFu) | (((uint32_t)MESH_GLASS_SPONGE1 & 0xFFFFu) << 16u);
      su[133] = ((uint32_t)MESH_DYN_BIRD1 & 0xFFFFu) | (((uint32_t)MESH_DYN_BIRD2 & 0xFFFFu) << 16u);
      su[134] = ((uint32_t)MESH_DYN_BIRD3 & 0xFFFFu);
      su[135] = g_act2_phys_v_total;
      addrs[68] = g_blas[MESH_DYN_BIRD1].addr; /* syncRaw[SYNC_HDR_FLOATS + 136u/+137u] */
      addrs[69] = g_blas[MESH_DYN_BIRD2].addr; /* syncRaw[SYNC_HDR_FLOATS + 138u/+139u] */
      addrs[70] = g_blas[MESH_DYN_BIRD3].addr; /* syncRaw[SYNC_HDR_FLOATS + 140u/+141u] */
    }
    /* === [/OWNER: fauna-physics-specialist] === */
  }

  nrc_init(g_dev, g_dpool, use_nrc);
  resize_targets(1.0f);

  /* 6. GPU Bake 256^3 Perlin-Worley noise, 256^3 plume volume, and GPU PBR material layers 2..7 */
  {
    PushC pc; memset(&pc, 0, sizeof pc);
    VkCommandBuffer c = vk_oneshot_begin();
    dispatch_pipe(c, SH_BAKE_NOISE, &pc, 256 / 4, 256 / 4, 256 / 4);
    dispatch_pipe(c, SH_BAKE_WORLD, &pc, 256 / 4, 256 / 4, 256 / 4);
    /* === [OWNER: atlas-reef-specialist] === */
    pc.p2 = 0.0f; dispatch_pipe(c, SH_BAKE_MATS, &pc, MAT_SZ / 8, MAT_SZ / 8, 8);
    pc.p2 = 1.0f; dispatch_pipe(c, SH_BAKE_MATS, &pc, MAT_SZ / 8, MAT_SZ / 8, 8);
    pc.p2 = 2.0f; dispatch_pipe(c, SH_BAKE_MATS, &pc, MAT_SZ / 8, MAT_SZ / 8, 8);
    /* === [/OWNER: atlas-reef-specialist] === */
    vk_oneshot_end(c);
  }
  draw_loading(0.74f);

  /* 7. Join soundtrack thread & upload 12-channel 100 Hz audio sync table to GPU */
  pthread_join(mus_thr, 0);
  memcpy(g_sync_buf.map, audio_sync, sizeof audio_sync);

  /* === [OWNER: atlas-reef-specialist] === */
  /* 7b. RAM-Precompute #1: 16-Thread OpenMP Grey-Scott RD & 2048^2 PBR Synthesizer (Layers 0, 1, 8, 9) + Full Mip Chain */
  {
    TexSynthStats ts = tex_synth_generate(upload_mat_layer_2k);
    VkCommandBuffer c = vk_oneshot_begin();
    gen_mips(c, &g_mat_alb);
    gen_mips(c, &g_mat_nrm);
    vk_oneshot_end(c);
#ifdef HALOCLINE_DEV
    fprintf(stderr, "RAM-Precompute #1 (tex_synth): %dx 2048^2 PBR layers in %.2fs (Grey-Scott RD %.2fs, upload %.2fs) | RAM %.1f MB | VRAM +%.1f MB\n",
            ts.n_layers, ts.synth_sec, ts.rd_sec, ts.upload_sec, ts.ram_mb, ts.vram_delta_mb);
#else
    (void)ts;
#endif
  }
  /* === [/OWNER: atlas-reef-specialist] === */
  draw_loading(0.82f);

  // === [OWNER: fluid-magma-specialist] ===
  /* 7c. RAM-Precompute #2: Real 3D Vorticity-Confinement Navier-Stokes Plume Volume -> GPU g_fluid3d (10.1 MiB RGBA16F!) */
  {
    uint16_t *fluid_fp16 = fluid_sim_bake_plume(now_sec);
    size_t fbytes = FLUID_N * 4u * sizeof(uint16_t);
    memcpy(g_staging.map, fluid_fp16, fbytes);
    free(fluid_fp16);
    VkCommandBuffer c = vk_oneshot_begin();
    img_bar(c, g_fluid3d.i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, 1);
    VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { FLUID_NX, FLUID_NY, FLUID_NZ } };
    vkCmdCopyBufferToImage(c, g_staging.b, g_fluid3d.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
    img_bar(c, g_fluid3d.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, 0, 1);
    vk_oneshot_end(c);
  }
  draw_loading(0.88f);

  /* 8. RAM-Precompute #5: Pre-Warm Per-Act Tensor Core NRC Weight Snapshots (runs LAST after all PBR/Fluid/Phys assets!) */
  if (g_nrc.enabled) {
    double tw0 = now_sec();
    static const float act_warm_t[N_ACTS][4] = {
      {   1.5f,   8.5f,  16.5f,  24.5f }, /* Act 0: I PHOTIC */
      {  31.0f,  38.0f,  46.0f,  54.0f }, /* Act 1: II PELAGIA */
      {  61.0f,  69.0f,  77.0f,  84.0f }, /* Act 2: III TWILIGHT */
      {  91.0f,  99.0f, 108.0f, 116.0f }, /* Act 3: IV MAGMA */
      { 121.0f, 127.0f, 134.0f, 140.0f }, /* Act 4: V HALOCLINE */
      { 143.5f, 150.0f, 157.0f, 164.0f }, /* Act 5: VI CRYOSPHERE */
      { 169.0f, 169.5f, 170.0f, 173.0f }  /* Act 6: VII EMERGENCE */
    };
    for (int a = 0; a < N_ACTS; a++) {
      nrc_reset_to_init();
      int nsteps = (a == 6) ? 16 : 28;
      /* Batch 4 warm-up steps per command buffer submit to eliminate CPU-GPU sync bubbles */
      for (int s = 0; s < nsteps; s += 4) {
        VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, 0, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
        VCK(vkBeginCommandBuffer(g_cmd, &bi));
        int batch = (s + 4 <= nsteps) ? 4 : (nsteps - s);
        for (int b = 0; b < batch; b++) {
          int k = s + b;
          /* Final 4 steps emphasize the act opening zone so frame 0 right after every cut is razor-converged! */
          int ti = (k >= nsteps - 4) ? (k & 1) : (k & 3);
          record_nrc_warm_step(g_cmd, act_warm_t[a][ti], (uint32_t)(k * 17u + a * 31u));
        }
        VCK(vkEndCommandBuffer(g_cmd));
        VCK(vkResetFences(g_dev, 1, &g_fence));
        VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 0, 0, 0, 1, &g_cmd };
        VCK(vkQueueSubmit(g_queue, 1, &si, g_fence));
        VCK(vkWaitForFences(g_dev, 1, &g_fence, 1, ~0ull));
      }
      nrc_save_act_snapshot(a);
    }
    g_nrc.warm_sec = now_sec() - tw0;
    g_nrc.active_snap_act = -1;
    g_prev_act = -1;
    g_prev_time = -10.0f;
#ifdef HALOCLINE_DEV
    fprintf(stderr, "NRC Pre-Warm: 7 per-act snapshots (28/16 steps) in %.2f s | Snapshot VRAM %.2f MiB\n",
            g_nrc.warm_sec, g_nrc.snap_vram_mb);
#endif
  }
  // === [/OWNER: fluid-magma-specialist] ===
  draw_loading(0.95f);

  /* 9. Probe per-act GPU time at 1.0x and spend headroom on supersampling (target ~12.5 ms/frame @ 1080p!) */
  int do_probe = !g_headless;
#ifdef HALOCLINE_DEV
  if (dev_fixed_scale > 0.0f) {
    for (int a = 0; a < N_ACTS; a++) g_act_scale[a] = dev_fixed_scale;
    do_probe = 0;
  }
#endif
  if (do_probe) {
    static const float probe_t[N_ACTS][2] = {
      { 12.0f, 24.0f }, { 36.0f, 50.0f }, { 68.0f, 82.0f },
      { 96.0f, 112.0f }, { 126.0f, 138.0f }, { 148.0f, 162.0f }, { 171.0f, 176.0f }
    };
    for (int a = 0; a < N_ACTS; a++) {
      double worst = 0.0;
      for (int s = 0; s < 2; s++) {
        render_offline_frame(probe_t[a][s], 1, 0);
        if (g_gpu_ms > worst) worst = g_gpu_ms;
      }
      /* Budget: spend RTX 4080 SUPER headroom on crisp supersampling (target ~12.8 ms of 16.7 ms frame, up to 1.75x!) */
      float sc = (worst > 0.5) ? sqrtf(12.8f / (float)worst) : 1.25f;
      sc = floorf(sc * 8.0f) * 0.125f;
      if (sc < 0.75f) sc = 0.75f;
      if (sc > 1.75f) sc = 1.75f;
      g_act_scale[a] = sc;
    }
    resize_targets(g_act_scale[0]);
  }
#ifdef HALOCLINE_DEV
  else if (dev_fixed_scale > 0.0f) {
    resize_targets(dev_fixed_scale);
  }
  fprintf(stderr, "HALOCLINE preloaded in %.2f s on %s (NRC %s)\n",
          now_sec() - t0, g_gpup.deviceName, g_nrc.enabled ? "ON (Tensor Core)" : "OFF");
#else
  (void)t0;
#endif
  draw_loading(1.0f);
}

#ifdef HALOCLINE_DEV
/* ---- Dev readback helpers (shots, sweep, nancheck, lumacheck, 4K60 32-spp export) ---- */
static void readback_final8(uint8_t *rgb) {
  VkCommandBuffer c = vk_oneshot_begin();
  img_bar(c, g_final_img.i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, 0, 1);
  VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { (uint32_t)g_W, (uint32_t)g_H, 1 } };
  vkCmdCopyImageToBuffer(c, g_final_img.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_staging.b, 1, &cp);
  img_bar(c, g_final_img.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, 0, 1);
  vk_oneshot_end(c);
  const uint8_t *src = (const uint8_t *)g_staging.map;
  size_t npix = (size_t)g_W * (size_t)g_H;
  for (size_t i = 0; i < npix; i++) {
    rgb[3 * i + 0] = src[4 * i + 0];
    rgb[3 * i + 1] = src[4 * i + 1];
    rgb[3 * i + 2] = src[4 * i + 2];
  }
}

static void readback_final16_accum(float *acc_rgb) {
  VkCommandBuffer c = vk_oneshot_begin();
  img_bar(c, g_final16_img.i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, 0, 1);
  VkBufferImageCopy cp = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { (uint32_t)g_W, (uint32_t)g_H, 1 } };
  vkCmdCopyImageToBuffer(c, g_final16_img.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_staging.b, 1, &cp);
  img_bar(c, g_final16_img.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, 0, 1);
  vk_oneshot_end(c);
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
  /* 1. Stills (--shot t) */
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

  /* 2. Timing sweep (--sweep) */
  if (dev_sweep) {
    double act_sum[N_ACTS] = {0}, act_max[N_ACTS] = {0};
    int act_cnt[N_ACTS] = {0};
    double overall_max = 0.0; float worst_t = 0.0f;
    for (int s = 0; s < SONG_SEC; s += 2) {
      float t = (float)s + 0.5f;
      int a = act_at(t);
      render_offline_frame(t, 1, 1); /* warm */
      render_offline_frame(t + 1.0f / 60.0f, 0, 1); /* steady state */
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

  /* 3. NaN/Inf check (--nancheck t0 t1) */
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

  /* 4. Flash/strobe check (--lumacheck t0 t1) */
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

  /* 5. Offline 4K60 High-Quality Export (--export dir) */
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
        VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, 0, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
        VCK(vkBeginCommandBuffer(g_cmd, &bi));
        record_frame(g_cmd, t, 1, s, dev_exp_spp, s == 0, s == 0);
        submit_and_time(g_cmd);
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
  if (g_headless) {
    int rc = run_dev_headless();
    _exit(rc); /* avoid NVIDIA cooperative-vector driver teardown futex hang */
  }
  double t_from = dev_from, t_to = dev_to;
#else
  double t_from = 0.0, t_to = (double)SONG_SEC;
#endif

  audio_start(t_from);
  int cur_act = -1;
  double ema_ms = 10.0;

  while (!g_quit) {
    double seek_d = 0.0;
    platform_poll(&seek_d);
    if (g_quit) break;
    if (g_resized) {
      g_resized = 0;
      make_swapchain();
      resize_targets(g_cur_scale);
    }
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
    VkResult ar = vkAcquireNextImageKHR(g_dev, g_swc, ~0ull, g_sem_acq, 0, &sc_idx);
    if (ar == VK_ERROR_OUT_OF_DATE_KHR) { make_swapchain(); resize_targets(g_cur_scale); continue; }

    g_hcur ^= 1;
    VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, 0, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
    VCK(vkBeginCommandBuffer(g_cmd, &bi));
    record_frame(g_cmd, (float)t, 0, 0, 1, 0, 1);

    /* Blit final 8-bit image into swapchain image (handles RGBA->BGRA format conversion automatically!) */
    img_bar(g_cmd, g_final_img.i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, 0, 1);
    img_bar(g_cmd, g_sci[sc_idx], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, 1);
    VkImageBlit bl = {
      { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { { 0, 0, 0 }, { g_W, g_H, 1 } },
      { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { { 0, 0, 0 }, { g_W, g_H, 1 } }
    };
    vkCmdBlitImage(g_cmd, g_final_img.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_sci[sc_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_NEAREST);
    img_bar(g_cmd, g_final_img.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, 0, 1);
    img_bar(g_cmd, g_sci[sc_idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, 0, 1);
    VCK(vkEndCommandBuffer(g_cmd));

    VCK(vkResetFences(g_dev, 1, &g_fence));
    VkPipelineStageFlags wait = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 1, &g_sem_acq, &wait, 1, &g_cmd, 1, &g_sem_done[sc_idx] };
    VCK(vkQueueSubmit(g_queue, 1, &si, g_fence));
    VkPresentInfoKHR pi = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, 0, 1, &g_sem_done[sc_idx], 1, &g_swc, &sc_idx };
    vkQueuePresentKHR(g_queue, &pi);
    VCK(vkWaitForFences(g_dev, 1, &g_fence, 1, ~0ull));

    uint64_t ts[2] = { 0, 0 };
    vkGetQueryPoolResults(g_dev, g_qpool, 0, 2, sizeof ts, ts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
    g_gpu_ms = (double)(ts[1] - ts[0]) * (double)g_gpup.limits.timestampPeriod * 1e-6;
    ema_ms = ema_ms * 0.92 + g_gpu_ms * 0.08;

    /* Emergency safety downscale only if sustained GPU time exceeds 15.2 ms */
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
