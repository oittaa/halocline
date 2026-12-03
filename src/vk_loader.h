/* vk_loader.h — Compact dynamic Vulkan 1.4 + KHR RT + NV Cooperative Vector loader.
 * Single contiguous function-pointer struct filled from a NUL-separated name table
 * so both dev and 64k release builds avoid static libvulkan PLT/relocation bloat. */
#pragma once
#define VK_USE_PLATFORM_XLIB_KHR
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

#define VK_INST_FUNCS \
  X(vkCreateInstance)

#define VK_IPROC_FUNCS \
  X(vkEnumeratePhysicalDevices) \
  X(vkGetPhysicalDeviceProperties) \
  X(vkGetPhysicalDeviceQueueFamilyProperties) \
  X(vkGetPhysicalDeviceMemoryProperties) \
  X(vkEnumerateDeviceExtensionProperties) \
  X(vkCreateDevice) \
  X(vkGetDeviceProcAddr) \
  X(vkCreateXlibSurfaceKHR) \
  X(vkGetPhysicalDeviceSurfaceSupportKHR) \
  X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) \
  X(vkGetPhysicalDeviceSurfaceFormatsKHR)

#ifdef HALOCLINE_DEV
#define VK_DPROC_DEV_FUNCS \
  X(vkCmdCopyImageToBuffer) \
  X(vkCmdClearColorImage)
#else
#define VK_DPROC_DEV_FUNCS
#endif

#define VK_DPROC_FUNCS \
  X(vkGetDeviceQueue) \
  X(vkCreateSwapchainKHR) \
  X(vkDestroySwapchainKHR) \
  X(vkGetSwapchainImagesKHR) \
  X(vkAcquireNextImageKHR) \
  X(vkQueuePresentKHR) \
  X(vkCreateImage) \
  X(vkDestroyImage) \
  X(vkGetImageMemoryRequirements) \
  X(vkAllocateMemory) \
  X(vkFreeMemory) \
  X(vkBindImageMemory) \
  X(vkCreateImageView) \
  X(vkDestroyImageView) \
  X(vkCreateBuffer) \
  X(vkGetBufferMemoryRequirements) \
  X(vkBindBufferMemory) \
  X(vkMapMemory) \
  X(vkGetBufferDeviceAddress) \
  X(vkCreateSampler) \
  X(vkCreateShaderModule) \
  X(vkDestroyShaderModule) \
  X(vkCreateDescriptorSetLayout) \
  X(vkCreatePipelineLayout) \
  X(vkCreateComputePipelines) \
  X(vkCreateDescriptorPool) \
  X(vkAllocateDescriptorSets) \
  X(vkUpdateDescriptorSets) \
  X(vkCreateCommandPool) \
  X(vkAllocateCommandBuffers) \
  X(vkFreeCommandBuffers) \
  X(vkBeginCommandBuffer) \
  X(vkEndCommandBuffer) \
  X(vkQueueSubmit) \
  X(vkDeviceWaitIdle) \
  X(vkCreateFence) \
  X(vkWaitForFences) \
  X(vkResetFences) \
  X(vkCreateSemaphore) \
  X(vkCmdPipelineBarrier2) \
  X(vkCmdBindPipeline) \
  X(vkCmdBindDescriptorSets) \
  X(vkCmdPushConstants) \
  X(vkCmdDispatch) \
  X(vkCmdBlitImage) \
  X(vkCmdCopyBuffer) \
  X(vkCmdFillBuffer) \
  X(vkCmdCopyBufferToImage) \
  VK_DPROC_DEV_FUNCS \
  X(vkCreateQueryPool) \
  X(vkCmdResetQueryPool) \
  X(vkCmdWriteTimestamp) \
  X(vkGetQueryPoolResults) \
  X(vkCreateAccelerationStructureKHR) \
  X(vkGetAccelerationStructureBuildSizesKHR) \
  X(vkCmdBuildAccelerationStructuresKHR) \
  X(vkGetAccelerationStructureDeviceAddressKHR) \
  X(vkConvertCooperativeVectorMatrixNV) \
  X(vkCmdConvertCooperativeVectorMatrixNV)

#define X(n) PFN_##n n;
static struct {
  PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr;
  VK_INST_FUNCS
  VK_IPROC_FUNCS
  VK_DPROC_FUNCS
} vkf;
#undef X

#define X(n) #n "\0"
static const char vk_iproc_names[] = VK_IPROC_FUNCS;
static const char vk_dproc_names[] = VK_DPROC_FUNCS;
#undef X

static void vk_load_global(void) {
  void *so = dlopen("libvulkan.so.1", RTLD_LAZY);
#ifdef HALOCLINE_DEV
  if (!so) { fprintf(stderr, "Cannot load libvulkan.so.1\n"); _exit(1); }
#else
  if (!so) _exit(1);
#endif
  vkf.vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)dlsym(so, "vkGetInstanceProcAddr");
  vkf.vkCreateInstance = (PFN_vkCreateInstance)vkf.vkGetInstanceProcAddr(0, "vkCreateInstance");
}

static void vk_load_instance(VkInstance inst) {
  PFN_vkVoidFunction *dst = (PFN_vkVoidFunction *)&vkf.vkEnumeratePhysicalDevices;
  const char *p = vk_iproc_names;
  while (*p) {
    *dst++ = vkf.vkGetInstanceProcAddr(inst, p);
    while (*p++) {}
  }
}

static void vk_load_device(VkDevice dev) {
  PFN_vkVoidFunction *dst = (PFN_vkVoidFunction *)&vkf.vkGetDeviceQueue;
  const char *p = vk_dproc_names;
  while (*p) {
    *dst++ = vkf.vkGetDeviceProcAddr(dev, p);
    while (*p++) {}
  }
}

#define vkCreateInstance vkf.vkCreateInstance
#define vkEnumeratePhysicalDevices vkf.vkEnumeratePhysicalDevices
#define vkGetPhysicalDeviceProperties vkf.vkGetPhysicalDeviceProperties
#define vkGetPhysicalDeviceProperties2 vkf.vkGetPhysicalDeviceProperties2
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
#define vkDestroyBuffer vkf.vkDestroyBuffer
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
#define vkCreatePipelineCache vkf.vkCreatePipelineCache
#define vkDestroyPipelineCache vkf.vkDestroyPipelineCache
#define vkGetPipelineCacheData vkf.vkGetPipelineCacheData
#define vkCreateDescriptorPool vkf.vkCreateDescriptorPool
#define vkAllocateDescriptorSets vkf.vkAllocateDescriptorSets
#define vkUpdateDescriptorSets vkf.vkUpdateDescriptorSets
#define vkCreateCommandPool vkf.vkCreateCommandPool
#define vkAllocateCommandBuffers vkf.vkAllocateCommandBuffers
#define vkFreeCommandBuffers vkf.vkFreeCommandBuffers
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
#define vkCmdCopyImage vkf.vkCmdCopyImage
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
#define vkDestroyAccelerationStructureKHR vkf.vkDestroyAccelerationStructureKHR
#define vkGetAccelerationStructureBuildSizesKHR vkf.vkGetAccelerationStructureBuildSizesKHR
#define vkCmdBuildAccelerationStructuresKHR vkf.vkCmdBuildAccelerationStructuresKHR
#define vkGetAccelerationStructureDeviceAddressKHR vkf.vkGetAccelerationStructureDeviceAddressKHR
#define vkConvertCooperativeVectorMatrixNV vkf.vkConvertCooperativeVectorMatrixNV
#define vkCmdConvertCooperativeVectorMatrixNV vkf.vkCmdConvertCooperativeVectorMatrixNV

#ifdef HALOCLINE_DEV
#define VCK(x) do { VkResult r_ = (x); if (r_ < 0) { fprintf(stderr, "VK err %d @ %s:%d (%s)\n", (int)r_, __FILE__, __LINE__, #x); _exit(1); } } while (0)
#else
#define VCK(x) (void)(x)
#endif
