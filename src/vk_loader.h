/* vk_loader.h — Ultra-compact dynamic Vulkan 1.4 + KHR RT + NV Cooperative Vector loader.
 * Strips "vk" prefixes from symbol tables and omits dev-only/teardown symbols in HALOCLINE_SHIP. */
#pragma once
#define VK_USE_PLATFORM_XLIB_KHR
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef HALOCLINE_USE_NRC
#define HALOCLINE_USE_NRC 1
#endif

/* Shared NUL-separated dlsym table loader (Vulkan, libshaderc, FreeType) */
static void *dl_load_tbl(const char *lib, const char *p, void **dst) {
  void *so = dlopen(lib, RTLD_LAZY);
#ifdef HALOCLINE_DEV
  if (!so) { fprintf(stderr, "Cannot load %s\n", lib); _exit(1); }
#else
  if (!so) _exit(1);
#endif
  while (*p) {
    *dst++ = dlsym(so, p);
    while (*p++) {}
  }
  return so;
}

#if HALOCLINE_USE_NRC
#define VK_IPROC_NRC_FUNCS X(EnumerateDeviceExtensionProperties)
#define VK_DPROC_NRC_FUNCS \
  X(ConvertCooperativeVectorMatrixNV) \
  X(CmdConvertCooperativeVectorMatrixNV)
#else
#define VK_IPROC_NRC_FUNCS
#define VK_DPROC_NRC_FUNCS
#endif

#ifdef HALOCLINE_DEV
#define VK_IPROC_DEV_FUNCS \
  X(GetPhysicalDeviceQueueFamilyProperties) \
  X(GetPhysicalDeviceSurfaceSupportKHR) \
  X(GetPhysicalDeviceSurfaceFormatsKHR)
#define VK_DPROC_DEV_FUNCS \
  X(DestroySwapchainKHR) \
  X(DestroyImage) \
  X(FreeMemory) \
  X(DestroyImageView) \
  X(DestroyShaderModule) \
  X(CmdClearColorImage) \
  X(CmdCopyImageToBuffer)
#else
#define VK_IPROC_DEV_FUNCS
#define VK_DPROC_DEV_FUNCS
#endif

#define VK_IPROC_FUNCS \
  X(EnumeratePhysicalDevices) \
  X(GetPhysicalDeviceProperties) \
  X(GetPhysicalDeviceMemoryProperties) \
  VK_IPROC_NRC_FUNCS \
  VK_IPROC_DEV_FUNCS \
  X(CreateDevice) \
  X(GetDeviceProcAddr) \
  X(CreateXlibSurfaceKHR) \
  X(GetPhysicalDeviceSurfaceCapabilitiesKHR)

#define VK_DPROC_FUNCS \
  X(GetDeviceQueue) \
  X(CreateSwapchainKHR) \
  X(GetSwapchainImagesKHR) \
  X(AcquireNextImageKHR) \
  X(QueuePresentKHR) \
  X(CreateImage) \
  X(GetImageMemoryRequirements) \
  X(AllocateMemory) \
  X(BindImageMemory) \
  X(CreateImageView) \
  X(CreateBuffer) \
  X(GetBufferMemoryRequirements) \
  X(BindBufferMemory) \
  X(MapMemory) \
  X(GetBufferDeviceAddress) \
  X(CreateSampler) \
  X(CreateShaderModule) \
  X(CreateDescriptorSetLayout) \
  X(CreatePipelineLayout) \
  X(CreateComputePipelines) \
  X(CreateDescriptorPool) \
  X(AllocateDescriptorSets) \
  X(UpdateDescriptorSets) \
  X(CreateCommandPool) \
  X(AllocateCommandBuffers) \
  X(BeginCommandBuffer) \
  X(EndCommandBuffer) \
  X(QueueSubmit) \
  X(DeviceWaitIdle) \
  X(CreateFence) \
  X(WaitForFences) \
  X(ResetFences) \
  X(CreateSemaphore) \
  X(CmdPipelineBarrier2) \
  X(CmdBindPipeline) \
  X(CmdBindDescriptorSets) \
  X(CmdPushConstants) \
  X(CmdDispatch) \
  X(CmdBlitImage) \
  X(CmdCopyBuffer) \
  X(CmdFillBuffer) \
  X(CmdCopyBufferToImage) \
  VK_DPROC_DEV_FUNCS \
  X(CreateQueryPool) \
  X(CmdResetQueryPool) \
  X(CmdWriteTimestamp) \
  X(GetQueryPoolResults) \
  X(CreateAccelerationStructureKHR) \
  X(GetAccelerationStructureBuildSizesKHR) \
  X(CmdBuildAccelerationStructuresKHR) \
  X(GetAccelerationStructureDeviceAddressKHR) \
  VK_DPROC_NRC_FUNCS

#define X(n) PFN_vk##n vk##n;
static struct {
  PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr;
  PFN_vkCreateInstance vkCreateInstance;
  VK_IPROC_FUNCS
  VK_DPROC_FUNCS
} vkf;
#undef X

#define X(n) #n "\0"
static const char vk_iproc_names[] = VK_IPROC_FUNCS;
static const char vk_dproc_names[] = VK_DPROC_FUNCS;
#undef X

static void vk_load_global(void) {
  dl_load_tbl("libvulkan.so.1", "vkGetInstanceProcAddr\0", (void **)&vkf.vkGetInstanceProcAddr);
  vkf.vkCreateInstance = (PFN_vkCreateInstance)vkf.vkGetInstanceProcAddr(0, "vkCreateInstance");
}

static void vk_load_list(VkInstance inst, VkDevice dev, const char *p, PFN_vkVoidFunction *dst) {
  char buf[64] = "vk";
  while (*p) {
    char *q = buf + 2;
    while ((*q++ = *p++) != 0) {}
    *dst++ = dev ? vkf.vkGetDeviceProcAddr(dev, buf) : vkf.vkGetInstanceProcAddr(inst, buf);
  }
}

static void vk_load_instance(VkInstance inst) {
  vk_load_list(inst, 0, vk_iproc_names, (PFN_vkVoidFunction *)&vkf.vkEnumeratePhysicalDevices);
}

static void vk_load_device(VkDevice dev) {
  vk_load_list(0, dev, vk_dproc_names, (PFN_vkVoidFunction *)&vkf.vkGetDeviceQueue);
}

#define vkCreateInstance vkf.vkCreateInstance
#define vkEnumeratePhysicalDevices vkf.vkEnumeratePhysicalDevices
#define vkGetPhysicalDeviceProperties vkf.vkGetPhysicalDeviceProperties
#define vkGetPhysicalDeviceQueueFamilyProperties vkf.vkGetPhysicalDeviceQueueFamilyProperties
#define vkGetPhysicalDeviceMemoryProperties vkf.vkGetPhysicalDeviceMemoryProperties
#define vkEnumerateDeviceExtensionProperties vkf.vkEnumerateDeviceExtensionProperties
#define vkCreateDevice vkf.vkCreateDevice
#define vkCreateXlibSurfaceKHR vkf.vkCreateXlibSurfaceKHR
#define vkGetPhysicalDeviceSurfaceSupportKHR vkf.vkGetPhysicalDeviceSurfaceSupportKHR
#define vkGetPhysicalDeviceSurfaceCapabilitiesKHR vkf.vkGetPhysicalDeviceSurfaceCapabilitiesKHR
#define vkGetPhysicalDeviceSurfaceFormatsKHR vkf.vkGetPhysicalDeviceSurfaceFormatsKHR
#define vkGetDeviceQueue vkf.vkGetDeviceQueue
#define vkCreateSwapchainKHR vkf.vkCreateSwapchainKHR
#define vkDestroySwapchainKHR vkf.vkDestroySwapchainKHR
#define vkGetSwapchainImagesKHR vkf.vkGetSwapchainImagesKHR
#define vkAcquireNextImageKHR vkf.vkAcquireNextImageKHR
#define vkQueuePresentKHR vkf.vkQueuePresentKHR
#define vkCreateImage vkf.vkCreateImage
#define vkDestroyImage vkf.vkDestroyImage
#define vkGetImageMemoryRequirements vkf.vkGetImageMemoryRequirements
#define vkAllocateMemory vkf.vkAllocateMemory
#define vkFreeMemory vkf.vkFreeMemory
#define vkBindImageMemory vkf.vkBindImageMemory
#define vkCreateImageView vkf.vkCreateImageView
#define vkDestroyImageView vkf.vkDestroyImageView
#define vkCreateBuffer vkf.vkCreateBuffer
#define vkGetBufferMemoryRequirements vkf.vkGetBufferMemoryRequirements
#define vkBindBufferMemory vkf.vkBindBufferMemory
#define vkMapMemory vkf.vkMapMemory
#define vkGetBufferDeviceAddress vkf.vkGetBufferDeviceAddress
#define vkCreateSampler vkf.vkCreateSampler
#define vkCreateShaderModule vkf.vkCreateShaderModule
#define vkDestroyShaderModule vkf.vkDestroyShaderModule
#define vkCreateDescriptorSetLayout vkf.vkCreateDescriptorSetLayout
#define vkCreatePipelineLayout vkf.vkCreatePipelineLayout
#define vkCreateComputePipelines vkf.vkCreateComputePipelines
#define vkCreateDescriptorPool vkf.vkCreateDescriptorPool
#define vkAllocateDescriptorSets vkf.vkAllocateDescriptorSets
#define vkUpdateDescriptorSets vkf.vkUpdateDescriptorSets
#define vkCreateCommandPool vkf.vkCreateCommandPool
#define vkAllocateCommandBuffers vkf.vkAllocateCommandBuffers
#define vkBeginCommandBuffer vkf.vkBeginCommandBuffer
#define vkEndCommandBuffer vkf.vkEndCommandBuffer
#define vkQueueSubmit vkf.vkQueueSubmit
#define vkDeviceWaitIdle vkf.vkDeviceWaitIdle
#define vkCreateFence vkf.vkCreateFence
#define vkWaitForFences vkf.vkWaitForFences
#define vkResetFences vkf.vkResetFences
#define vkCreateSemaphore vkf.vkCreateSemaphore
#define vkCmdPipelineBarrier2 vkf.vkCmdPipelineBarrier2
#define vkCmdBindPipeline vkf.vkCmdBindPipeline
#define vkCmdBindDescriptorSets vkf.vkCmdBindDescriptorSets
#define vkCmdPushConstants vkf.vkCmdPushConstants
#define vkCmdDispatch vkf.vkCmdDispatch
#define vkCmdBlitImage vkf.vkCmdBlitImage
#define vkCmdCopyBuffer vkf.vkCmdCopyBuffer
#define vkCmdFillBuffer vkf.vkCmdFillBuffer
#define vkCmdCopyBufferToImage vkf.vkCmdCopyBufferToImage
#define vkCmdCopyImageToBuffer vkf.vkCmdCopyImageToBuffer
#define vkCmdClearColorImage vkf.vkCmdClearColorImage
#define vkCreateQueryPool vkf.vkCreateQueryPool
#define vkCmdResetQueryPool vkf.vkCmdResetQueryPool
#define vkCmdWriteTimestamp vkf.vkCmdWriteTimestamp
#define vkGetQueryPoolResults vkf.vkGetQueryPoolResults
#define vkCreateAccelerationStructureKHR vkf.vkCreateAccelerationStructureKHR
#define vkGetAccelerationStructureBuildSizesKHR vkf.vkGetAccelerationStructureBuildSizesKHR
#define vkCmdBuildAccelerationStructuresKHR vkf.vkCmdBuildAccelerationStructuresKHR
#define vkGetAccelerationStructureDeviceAddressKHR vkf.vkGetAccelerationStructureDeviceAddressKHR
#define vkConvertCooperativeVectorMatrixNV vkf.vkConvertCooperativeVectorMatrixNV
#define vkCmdConvertCooperativeVectorMatrixNV vkf.vkCmdConvertCooperativeVectorMatrixNV

#ifdef HALOCLINE_DEV
#define VCK(x) do { VkResult r_ = (x); if (r_ < 0) { fprintf(stderr, "VK err %d @ %s:%d (%s)\n", (int)r_, __FILE__, __LINE__, #x); _exit(1); } } while (0)
#define SHIP_FREE(p) free(p)
#else
#define VCK(x) (void)(x)
#define SHIP_FREE(p) ((void)0)
#endif
