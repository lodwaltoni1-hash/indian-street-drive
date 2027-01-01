#include "VulkanRenderer.h"
#include "../core/TextureGen.h"
#include "../core/Catalog.h"
#include "../core/Math3D.h"

#define VK_NO_PROTOTYPES
#ifdef __ANDROID__
#define VK_USE_PLATFORM_ANDROID_KHR
#include <android/native_window.h>
#include <android/asset_manager.h>
#include <android/log.h>
#define ISD_VLOGI(...) __android_log_print(ANDROID_LOG_INFO, "ISD_VK", __VA_ARGS__)
#define ISD_VLOGE(...) __android_log_print(ANDROID_LOG_ERROR, "ISD_VK", __VA_ARGS__)
#else
#define ISD_VLOGI(...) do { std::printf("[VK] "); std::printf(__VA_ARGS__); std::printf("\n"); } while(0)
#define ISD_VLOGE(...) do { std::fprintf(stderr, "[VK ERR] "); std::fprintf(stderr, __VA_ARGS__); std::fprintf(stderr, "\n"); } while(0)
#endif

#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <chrono>
#include <fstream>
#include <algorithm>
#include <vector>

namespace isd {

namespace {
constexpr int kMaxFrames = 2;

struct FrameUBO {
    float uViewProj[16];
    float uLightSpace[16];
    float uCamPos[4];
    float uSunDir[4];
    float uSunColor[4];
    float uSkyZenith[4];
    float uSkyHorizon[4];
    float uFogColor[4];
    float uHeadPosL[4];
    float uHeadPosR[4];
    float uHeadDir[4];
    float uBrakePos[4];
    float uFlags[4];
};

struct ObjectPC {
    float uModel[16];
    float uBaseColor[4];
    float uMatParams[4];
};

struct SkyPC {
    float uInvViewProj[16];
    float uSunDir[4];
    float uSkyZenith[4];
    float uSkyHorizon[4];
    float uSunColor[4];
};

struct PartPC {
    float uViewProj[16];
    float uCenterSize[4];
    float uCamRight[4];
    float uCamUp[4];
    float uColor[4];
};

struct VkFn {
    PFN_vkGetInstanceProcAddr getInstanceProcAddr = nullptr;
    PFN_vkCreateInstance createInstance = nullptr;
    PFN_vkDestroyInstance destroyInstance = nullptr;
    PFN_vkEnumeratePhysicalDevices enumeratePhysicalDevices = nullptr;
    PFN_vkGetPhysicalDeviceProperties getPhysicalDeviceProperties = nullptr;
    PFN_vkGetPhysicalDeviceMemoryProperties getPhysicalDeviceMemoryProperties = nullptr;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties getPhysicalDeviceQueueFamilyProperties = nullptr;
    PFN_vkGetPhysicalDeviceFeatures getPhysicalDeviceFeatures = nullptr;
    PFN_vkGetPhysicalDeviceFormatProperties getPhysicalDeviceFormatProperties = nullptr;
    PFN_vkEnumerateDeviceExtensionProperties enumerateDeviceExtensionProperties = nullptr;
    PFN_vkCreateDevice createDevice = nullptr;
    PFN_vkDestroyDevice destroyDevice = nullptr;
    PFN_vkGetDeviceQueue getDeviceQueue = nullptr;
    PFN_vkDeviceWaitIdle deviceWaitIdle = nullptr;
    PFN_vkDestroySurfaceKHR destroySurfaceKHR = nullptr;
    PFN_vkGetPhysicalDeviceSurfaceSupportKHR getPhysicalDeviceSurfaceSupportKHR = nullptr;
    PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR getPhysicalDeviceSurfaceCapabilitiesKHR = nullptr;
    PFN_vkGetPhysicalDeviceSurfaceFormatsKHR getPhysicalDeviceSurfaceFormatsKHR = nullptr;
    PFN_vkGetPhysicalDeviceSurfacePresentModesKHR getPhysicalDeviceSurfacePresentModesKHR = nullptr;
#ifdef __ANDROID__
    PFN_vkCreateAndroidSurfaceKHR createAndroidSurfaceKHR = nullptr;
#endif
    PFN_vkCreateSwapchainKHR createSwapchainKHR = nullptr;
    PFN_vkDestroySwapchainKHR destroySwapchainKHR = nullptr;
    PFN_vkGetSwapchainImagesKHR getSwapchainImagesKHR = nullptr;
    PFN_vkAcquireNextImageKHR acquireNextImageKHR = nullptr;
    PFN_vkQueuePresentKHR queuePresentKHR = nullptr;
    PFN_vkCreateImage createImage = nullptr;
    PFN_vkDestroyImage destroyImage = nullptr;
    PFN_vkGetImageMemoryRequirements getImageMemoryRequirements = nullptr;
    PFN_vkAllocateMemory allocateMemory = nullptr;
    PFN_vkFreeMemory freeMemory = nullptr;
    PFN_vkBindImageMemory bindImageMemory = nullptr;
    PFN_vkCreateImageView createImageView = nullptr;
    PFN_vkDestroyImageView destroyImageView = nullptr;
    PFN_vkCreateSampler createSampler = nullptr;
    PFN_vkDestroySampler destroySampler = nullptr;
    PFN_vkCreateBuffer createBuffer = nullptr;
    PFN_vkDestroyBuffer destroyBuffer = nullptr;
    PFN_vkGetBufferMemoryRequirements getBufferMemoryRequirements = nullptr;
    PFN_vkBindBufferMemory bindBufferMemory = nullptr;
    PFN_vkMapMemory mapMemory = nullptr;
    PFN_vkUnmapMemory unmapMemory = nullptr;
    PFN_vkCreateShaderModule createShaderModule = nullptr;
    PFN_vkDestroyShaderModule destroyShaderModule = nullptr;
    PFN_vkCreateDescriptorSetLayout createDescriptorSetLayout = nullptr;
    PFN_vkDestroyDescriptorSetLayout destroyDescriptorSetLayout = nullptr;
    PFN_vkCreateDescriptorPool createDescriptorPool = nullptr;
    PFN_vkDestroyDescriptorPool destroyDescriptorPool = nullptr;
    PFN_vkAllocateDescriptorSets createDescriptorSets = nullptr;
    PFN_vkUpdateDescriptorSets updateDescriptorSets = nullptr;
    PFN_vkCreatePipelineLayout createPipelineLayout = nullptr;
    PFN_vkDestroyPipelineLayout destroyPipelineLayout = nullptr;
    PFN_vkCreateRenderPass createRenderPass = nullptr;
    PFN_vkDestroyRenderPass destroyRenderPass = nullptr;
    PFN_vkCreateGraphicsPipelines createGraphicsPipelines = nullptr;
    PFN_vkDestroyPipeline destroyPipeline = nullptr;
    PFN_vkCreateFramebuffer createFramebuffer = nullptr;
    PFN_vkDestroyFramebuffer destroyFramebuffer = nullptr;
    PFN_vkCreateCommandPool createCommandPool = nullptr;
    PFN_vkDestroyCommandPool destroyCommandPool = nullptr;
    PFN_vkAllocateCommandBuffers allocateCommandBuffers = nullptr;
    PFN_vkResetCommandBuffer resetCommandBuffer = nullptr;
    PFN_vkBeginCommandBuffer beginCommandBuffer = nullptr;
    PFN_vkEndCommandBuffer endCommandBuffer = nullptr;
    PFN_vkQueueSubmit queueSubmit = nullptr;
    PFN_vkQueueWaitIdle queueWaitIdle = nullptr;
    PFN_vkCreateSemaphore createSemaphore = nullptr;
    PFN_vkDestroySemaphore destroySemaphore = nullptr;
    PFN_vkCreateFence createFence = nullptr;
    PFN_vkDestroyFence destroyFence = nullptr;
    PFN_vkWaitForFences waitForFences = nullptr;
    PFN_vkResetFences resetFences = nullptr;
    PFN_vkCmdBeginRenderPass cmdBeginRenderPass = nullptr;
    PFN_vkCmdEndRenderPass cmdEndRenderPass = nullptr;
    PFN_vkCmdBindPipeline cmdBindPipeline = nullptr;
    PFN_vkCmdSetViewport cmdSetViewport = nullptr;
    PFN_vkCmdSetScissor cmdSetScissor = nullptr;
    PFN_vkCmdBindVertexBuffers cmdBindVertexBuffers = nullptr;
    PFN_vkCmdBindIndexBuffer cmdBindIndexBuffer = nullptr;
    PFN_vkCmdBindDescriptorSets cmdBindDescriptorSets = nullptr;
    PFN_vkCmdPushConstants cmdPushConstants = nullptr;
    PFN_vkCmdDraw cmdDraw = nullptr;
    PFN_vkCmdDrawIndexed cmdDrawIndexed = nullptr;
    PFN_vkCmdPipelineBarrier cmdPipelineBarrier = nullptr;
    PFN_vkCmdCopyBufferToImage cmdCopyBufferToImage = nullptr;
    PFN_vkCmdCopyBuffer cmdCopyBuffer = nullptr;
};

struct VkGpuBuffer {
    VkBuffer buf = VK_NULL_HANDLE;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    VkDeviceSize size = 0;
};

struct VkGpuImage {
    VkImage img = VK_NULL_HANDLE;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    int width = 0, height = 0;
};

struct VkMeshBuf {
    VkGpuBuffer vbo;
    VkGpuBuffer ibo;
    uint32_t indexCount = 0;
    MaterialParams mat;
    Vec3 boundsCenter{0, 0, 0};
    float boundsRadius = 100.0f;
};

struct VkVehicleMesh {
    VkMeshBuf bodyPaint, trimDark, glass, chrome, interiorWheel, mirrorGlass;
    VkMeshBuf headlight, brakeLight, revLight, indLeft, indRight;
    VkMeshBuf tire, rim, caliper;
    Vec3 wheelOffsets[4];
    int wheelCount = 4;
    bool built = false;
};

Mat4 invertMat4(const Mat4& mat) {
    const float* m = mat.m;
    float inv[16];
    inv[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
    inv[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
    inv[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
    inv[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
    inv[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
    inv[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];
    float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    Mat4 out = Mat4::identity();
    if (std::fabs(det) > 1e-8f) {
        float id = 1.0f / det;
        for (int i = 0; i < 16; ++i) out.m[i] = inv[i] * id;
    }
    return out;
}
} // namespace

struct VulkanRenderer::Impl {
    void* lib = nullptr;
    VkFn fn;
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physDev = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue gfxQueue = VK_NULL_HANDLE;
    VkQueue presentQueue = VK_NULL_HANDLE;
    uint32_t gfxFamily = 0, presentFamily = 0;
    VkPhysicalDeviceMemoryProperties memProps{};

    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkFormat swapFmt = VK_FORMAT_B8G8R8A8_UNORM;
    VkFormat depthFmt = VK_FORMAT_D24_UNORM_S8_UINT;
    VkExtent2D swapExtent{1280, 720};
    std::vector<VkImage> swapImages;
    std::vector<VkImageView> swapViews;
    std::vector<VkFramebuffer> swapFbs;
    VkGpuImage depthImg;

    VkRenderPass mainRP = VK_NULL_HANDLE;
    VkRenderPass shadowRP = VK_NULL_HANDLE;
    VkGpuImage shadowImg;
    VkFramebuffer shadowFb = VK_NULL_HANDLE;
    int shadowSize = 1024;
    VkGpuImage envCube;
    VkGpuImage mirrorDummy;

    VkSampler linearSampler = VK_NULL_HANDLE;
    VkSampler shadowSampler = VK_NULL_HANDLE;
    VkDescriptorSetLayout pbrDSL = VK_NULL_HANDLE;
    VkDescriptorPool descPool = VK_NULL_HANDLE;
    VkPipelineLayout pbrLayout = VK_NULL_HANDLE, skyLayout = VK_NULL_HANDLE, partLayout = VK_NULL_HANDLE, shadowLayout = VK_NULL_HANDLE;
    VkPipeline pipePbr = VK_NULL_HANDLE, pipePbrBlend = VK_NULL_HANDLE, pipeSky = VK_NULL_HANDLE, pipePart = VK_NULL_HANDLE, pipeShadow = VK_NULL_HANDLE;

    VkCommandPool cmdPool = VK_NULL_HANDLE;
    VkCommandBuffer cmds[kMaxFrames]{};
    VkSemaphore imgAvail[kMaxFrames]{};
    VkSemaphore renderDone[kMaxFrames]{};
    VkFence inFlight[kMaxFrames]{};
    VkGpuBuffer frameUBOs[kMaxFrames];
    void* frameUBOMap[kMaxFrames]{};
    int curFrame = 0;

    VkGpuImage textures[static_cast<int>(TexId::Count)];
    std::vector<VkDescriptorSet> texSets; // One desc set per TexId (rebound per draw!)
    std::vector<VkMeshBuf> worldMeshes;
    struct VkInstGroup { VkMeshBuf mesh; std::vector<Mat4> xforms; std::vector<Vec4> cols; float maxDist = 260.0f; };
    std::vector<VkInstGroup> worldInst;
    std::vector<VkVehicleMesh> catalogMeshes;
    VkVehicleMesh playerMesh;
    VkMeshBuf pedMesh;
    bool catalogUploaded = false;
    uint64_t gpuMemEst = 0;
    float smoothMs = 16.6f;

    bool loadLibrary() {
        lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
        if (!lib) lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
        if (!lib) return false;
        fn.getInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(lib, "vkGetInstanceProcAddr"));
        if (!fn.getInstanceProcAddr) return false;
        fn.createInstance = reinterpret_cast<PFN_vkCreateInstance>(fn.getInstanceProcAddr(nullptr, "vkCreateInstance"));
        return fn.createInstance != nullptr;
    }

    void loadInstanceFns() {
#define LOAD_I(field, name) fn.field = reinterpret_cast<PFN_##name>(fn.getInstanceProcAddr(instance, #name))
        LOAD_I(destroyInstance, vkDestroyInstance);
        LOAD_I(enumeratePhysicalDevices, vkEnumeratePhysicalDevices);
        LOAD_I(getPhysicalDeviceProperties, vkGetPhysicalDeviceProperties);
        LOAD_I(getPhysicalDeviceMemoryProperties, vkGetPhysicalDeviceMemoryProperties);
        LOAD_I(getPhysicalDeviceQueueFamilyProperties, vkGetPhysicalDeviceQueueFamilyProperties);
        LOAD_I(getPhysicalDeviceFeatures, vkGetPhysicalDeviceFeatures);
        LOAD_I(getPhysicalDeviceFormatProperties, vkGetPhysicalDeviceFormatProperties);
        LOAD_I(enumerateDeviceExtensionProperties, vkEnumerateDeviceExtensionProperties);
        LOAD_I(createDevice, vkCreateDevice);
        LOAD_I(destroyDevice, vkDestroyDevice);
        LOAD_I(getDeviceQueue, vkGetDeviceQueue);
        LOAD_I(deviceWaitIdle, vkDeviceWaitIdle);
        LOAD_I(destroySurfaceKHR, vkDestroySurfaceKHR);
        LOAD_I(getPhysicalDeviceSurfaceSupportKHR, vkGetPhysicalDeviceSurfaceSupportKHR);
        LOAD_I(getPhysicalDeviceSurfaceCapabilitiesKHR, vkGetPhysicalDeviceSurfaceCapabilitiesKHR);
        LOAD_I(getPhysicalDeviceSurfaceFormatsKHR, vkGetPhysicalDeviceSurfaceFormatsKHR);
        LOAD_I(getPhysicalDeviceSurfacePresentModesKHR, vkGetPhysicalDeviceSurfacePresentModesKHR);
#ifdef __ANDROID__
        LOAD_I(createAndroidSurfaceKHR, vkCreateAndroidSurfaceKHR);
#endif
        LOAD_I(createSwapchainKHR, vkCreateSwapchainKHR);
        LOAD_I(destroySwapchainKHR, vkDestroySwapchainKHR);
        LOAD_I(getSwapchainImagesKHR, vkGetSwapchainImagesKHR);
        LOAD_I(acquireNextImageKHR, vkAcquireNextImageKHR);
        LOAD_I(queuePresentKHR, vkQueuePresentKHR);
        LOAD_I(createImage, vkCreateImage);
        LOAD_I(destroyImage, vkDestroyImage);
        LOAD_I(getImageMemoryRequirements, vkGetImageMemoryRequirements);
        LOAD_I(allocateMemory, vkAllocateMemory);
        LOAD_I(freeMemory, vkFreeMemory);
        LOAD_I(bindImageMemory, vkBindImageMemory);
        LOAD_I(createImageView, vkCreateImageView);
        LOAD_I(destroyImageView, vkDestroyImageView);
        LOAD_I(createSampler, vkCreateSampler);
        LOAD_I(destroySampler, vkDestroySampler);
        LOAD_I(createBuffer, vkCreateBuffer);
        LOAD_I(destroyBuffer, vkDestroyBuffer);
        LOAD_I(getBufferMemoryRequirements, vkGetBufferMemoryRequirements);
        LOAD_I(bindBufferMemory, vkBindBufferMemory);
        LOAD_I(mapMemory, vkMapMemory);
        LOAD_I(unmapMemory, vkUnmapMemory);
        LOAD_I(createShaderModule, vkCreateShaderModule);
        LOAD_I(destroyShaderModule, vkDestroyShaderModule);
        LOAD_I(createDescriptorSetLayout, vkCreateDescriptorSetLayout);
        LOAD_I(destroyDescriptorSetLayout, vkDestroyDescriptorSetLayout);
        LOAD_I(createDescriptorPool, vkCreateDescriptorPool);
        LOAD_I(destroyDescriptorPool, vkDestroyDescriptorPool);
        LOAD_I(createDescriptorSets, vkAllocateDescriptorSets);
        LOAD_I(updateDescriptorSets, vkUpdateDescriptorSets);
        LOAD_I(createPipelineLayout, vkCreatePipelineLayout);
        LOAD_I(destroyPipelineLayout, vkDestroyPipelineLayout);
        LOAD_I(createRenderPass, vkCreateRenderPass);
        LOAD_I(destroyRenderPass, vkDestroyRenderPass);
        LOAD_I(createGraphicsPipelines, vkCreateGraphicsPipelines);
        LOAD_I(destroyPipeline, vkDestroyPipeline);
        LOAD_I(createFramebuffer, vkCreateFramebuffer);
        LOAD_I(destroyFramebuffer, vkDestroyFramebuffer);
        LOAD_I(createCommandPool, vkCreateCommandPool);
        LOAD_I(destroyCommandPool, vkDestroyCommandPool);
        LOAD_I(allocateCommandBuffers, vkAllocateCommandBuffers);
        LOAD_I(resetCommandBuffer, vkResetCommandBuffer);
        LOAD_I(beginCommandBuffer, vkBeginCommandBuffer);
        LOAD_I(endCommandBuffer, vkEndCommandBuffer);
        LOAD_I(queueSubmit, vkQueueSubmit);
        LOAD_I(queueWaitIdle, vkQueueWaitIdle);
        LOAD_I(createSemaphore, vkCreateSemaphore);
        LOAD_I(destroySemaphore, vkDestroySemaphore);
        LOAD_I(createFence, vkCreateFence);
        LOAD_I(destroyFence, vkDestroyFence);
        LOAD_I(waitForFences, vkWaitForFences);
        LOAD_I(resetFences, vkResetFences);
        LOAD_I(cmdBeginRenderPass, vkCmdBeginRenderPass);
        LOAD_I(cmdEndRenderPass, vkCmdEndRenderPass);
        LOAD_I(cmdBindPipeline, vkCmdBindPipeline);
        LOAD_I(cmdSetViewport, vkCmdSetViewport);
        LOAD_I(cmdSetScissor, vkCmdSetScissor);
        LOAD_I(cmdBindVertexBuffers, vkCmdBindVertexBuffers);
        LOAD_I(cmdBindIndexBuffer, vkCmdBindIndexBuffer);
        LOAD_I(cmdBindDescriptorSets, vkCmdBindDescriptorSets);
        LOAD_I(cmdPushConstants, vkCmdPushConstants);
        LOAD_I(cmdDraw, vkCmdDraw);
        LOAD_I(cmdDrawIndexed, vkCmdDrawIndexed);
        LOAD_I(cmdPipelineBarrier, vkCmdPipelineBarrier);
        LOAD_I(cmdCopyBufferToImage, vkCmdCopyBufferToImage);
        LOAD_I(cmdCopyBuffer, vkCmdCopyBuffer);
#undef LOAD_I
    }

    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags props) {
        for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
            if ((typeFilter & (1u << i)) && (memProps.memoryTypes[i].propertyFlags & props) == props) return i;
        }
        return UINT32_MAX;
    }

    bool createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props, VkGpuBuffer& out) {
        VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        bi.size = size; bi.usage = usage; bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (fn.createBuffer(device, &bi, nullptr, &out.buf) != VK_SUCCESS) return false;
        VkMemoryRequirements req{};
        fn.getBufferMemoryRequirements(device, out.buf, &req);
        uint32_t mt = findMemoryType(req.memoryTypeBits, props);
        if (mt == UINT32_MAX) return false;
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        ai.allocationSize = req.size; ai.memoryTypeIndex = mt;
        if (fn.allocateMemory(device, &ai, nullptr, &out.mem) != VK_SUCCESS) return false;
        fn.bindBufferMemory(device, out.buf, out.mem, 0);
        out.size = size;
        gpuMemEst += req.size;
        return true;
    }

    void destroyBuffer(VkGpuBuffer& b) {
        if (b.buf) { fn.destroyBuffer(device, b.buf, nullptr); b.buf = VK_NULL_HANDLE; }
        if (b.mem) { fn.freeMemory(device, b.mem, nullptr); b.mem = VK_NULL_HANDLE; }
        b.size = 0;
    }

    void destroyImage(VkGpuImage& im) {
        if (im.view) { fn.destroyImageView(device, im.view, nullptr); im.view = VK_NULL_HANDLE; }
        if (im.img) { fn.destroyImage(device, im.img, nullptr); im.img = VK_NULL_HANDLE; }
        if (im.mem) { fn.freeMemory(device, im.mem, nullptr); im.mem = VK_NULL_HANDLE; }
    }

    VkCommandBuffer beginOneShot() {
        VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        ai.commandPool = cmdPool; ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ai.commandBufferCount = 1;
        VkCommandBuffer cb = VK_NULL_HANDLE;
        fn.allocateCommandBuffers(device, &ai, &cb);
        VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        fn.beginCommandBuffer(cb, &bi);
        return cb;
    }

    void endOneShot(VkCommandBuffer cb) {
        fn.endCommandBuffer(cb);
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        si.commandBufferCount = 1; si.pCommandBuffers = &cb;
        fn.queueSubmit(gfxQueue, 1, &si, VK_NULL_HANDLE);
        fn.queueWaitIdle(gfxQueue);
        // Command pool keeps small transient allocations cleaned on shutdown
    }

    bool uploadImage2D(int w, int h, const uint8_t* rgba, VkFormat fmt, VkImageUsageFlags usage,
                       VkImageAspectFlags aspect, VkGpuImage& out, bool isCube = false) {
        out.width = w; out.height = h;
        VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ii.imageType = VK_IMAGE_TYPE_2D;
        ii.format = fmt;
        ii.extent = {uint32_t(w), uint32_t(h), 1};
        ii.mipLevels = 1;
        ii.arrayLayers = isCube ? 6 : 1;
        ii.samples = VK_SAMPLE_COUNT_1_BIT;
        ii.tiling = VK_IMAGE_TILING_OPTIMAL;
        ii.usage = usage;
        ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        if (isCube) ii.flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
        if (fn.createImage(device, &ii, nullptr, &out.img) != VK_SUCCESS) return false;
        VkMemoryRequirements req{};
        fn.getImageMemoryRequirements(device, out.img, &req);
        uint32_t mt = findMemoryType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (mt == UINT32_MAX) return false;
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        ai.allocationSize = req.size; ai.memoryTypeIndex = mt;
        if (fn.allocateMemory(device, &ai, nullptr, &out.mem) != VK_SUCCESS) return false;
        fn.bindImageMemory(device, out.img, out.mem, 0);
        gpuMemEst += req.size;

        if (rgba) {
            uint32_t layers = isCube ? 6 : 1;
            VkDeviceSize layerSize = VkDeviceSize(w) * h * 4;
            VkGpuBuffer stage;
            createBuffer(layerSize * layers, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, stage);
            void* p = nullptr;
            fn.mapMemory(device, stage.mem, 0, layerSize * layers, 0, &p);
            for (uint32_t l = 0; l < layers; ++l) {
                std::memcpy(static_cast<uint8_t*>(p) + l * layerSize, rgba, size_t(layerSize));
            }
            fn.unmapMemory(device, stage.mem);

            VkCommandBuffer cb = beginOneShot();
            VkImageMemoryBarrier b1{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            b1.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            b1.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            b1.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            b1.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            b1.image = out.img;
            b1.subresourceRange = {aspect, 0, 1, 0, layers};
            b1.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            fn.cmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b1);

            std::vector<VkBufferImageCopy> regions(layers);
            for (uint32_t l = 0; l < layers; ++l) {
                regions[l].bufferOffset = l * layerSize;
                regions[l].imageSubresource = {aspect, 0, l, 1};
                regions[l].imageExtent = {uint32_t(w), uint32_t(h), 1};
            }
            fn.cmdCopyBufferToImage(cb, stage.buf, out.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, layers, regions.data());

            VkImageMemoryBarrier b2 = b1;
            b2.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            b2.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            b2.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            b2.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            fn.cmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b2);
            endOneShot(cb);
            destroyBuffer(stage);
        }

        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vi.image = out.img;
        vi.viewType = isCube ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D;
        vi.format = fmt;
        vi.subresourceRange = {aspect, 0, 1, 0, uint32_t(isCube ? 6 : 1)};
        return fn.createImageView(device, &vi, nullptr, &out.view) == VK_SUCCESS;
    }

    bool uploadMesh(const CpuMesh& cpu, VkMeshBuf& out) {
        destroyBuffer(out.vbo);
        destroyBuffer(out.ibo);
        out.mat = cpu.mat;
        out.boundsCenter = cpu.boundsCenter;
        out.boundsRadius = cpu.boundsRadius;
        out.indexCount = static_cast<uint32_t>(cpu.indices.size());
        if (cpu.indices.empty()) return true;

        VkDeviceSize vSize = cpu.vertices.size() * sizeof(Vertex);
        VkDeviceSize iSize = cpu.indices.size() * sizeof(uint32_t);
        if (!createBuffer(vSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, out.vbo)) return false;
        if (!createBuffer(iSize, VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, out.ibo)) return false;
        void* p = nullptr;
        fn.mapMemory(device, out.vbo.mem, 0, vSize, 0, &p);
        std::memcpy(p, cpu.vertices.data(), size_t(vSize));
        fn.unmapMemory(device, out.vbo.mem);
        fn.mapMemory(device, out.ibo.mem, 0, iSize, 0, &p);
        std::memcpy(p, cpu.indices.data(), size_t(iSize));
        fn.unmapMemory(device, out.ibo.mem);
        return true;
    }

    void destroyMesh(VkMeshBuf& m) { destroyBuffer(m.vbo); destroyBuffer(m.ibo); m.indexCount = 0; }
    void destroyVehicle(VkVehicleMesh& vm) {
        destroyMesh(vm.bodyPaint); destroyMesh(vm.trimDark); destroyMesh(vm.glass);
        destroyMesh(vm.chrome); destroyMesh(vm.interiorWheel); destroyMesh(vm.mirrorGlass);
        destroyMesh(vm.headlight); destroyMesh(vm.brakeLight); destroyMesh(vm.revLight);
        destroyMesh(vm.indLeft); destroyMesh(vm.indRight); destroyMesh(vm.tire);
        destroyMesh(vm.rim); destroyMesh(vm.caliper);
        vm.built = false;
    }
    void uploadVehicle(const VehicleCpuModel& cpu, VkVehicleMesh& vm) {
        destroyVehicle(vm);
        uploadMesh(cpu.bodyPaint, vm.bodyPaint); uploadMesh(cpu.trimDark, vm.trimDark);
        uploadMesh(cpu.glass, vm.glass); uploadMesh(cpu.chrome, vm.chrome);
        uploadMesh(cpu.interiorWheel, vm.interiorWheel); uploadMesh(cpu.mirrorGlass, vm.mirrorGlass);
        uploadMesh(cpu.headlightMesh, vm.headlight); uploadMesh(cpu.brakeLightMesh, vm.brakeLight);
        uploadMesh(cpu.revLightMesh, vm.revLight); uploadMesh(cpu.indLeftMesh, vm.indLeft);
        uploadMesh(cpu.indRightMesh, vm.indRight); uploadMesh(cpu.tireMesh, vm.tire);
        uploadMesh(cpu.rimMesh, vm.rim); uploadMesh(cpu.caliperMesh, vm.caliper);
        vm.wheelCount = cpu.wheelCount;
        for (int i = 0; i < 4; ++i) vm.wheelOffsets[i] = cpu.wheelOffsets[i];
        vm.built = true;
    }

    std::vector<uint8_t> readSpv(const std::string& name, const std::string& searchDir
#ifdef __ANDROID__
                                 , AAssetManager* assets
#endif
    ) {
        std::vector<uint8_t> data;
#ifdef __ANDROID__
        if (assets) {
            std::string path = "shaders/" + name;
            AAsset* a = AAssetManager_open(assets, path.c_str(), AASSET_MODE_BUFFER);
            if (a) {
                size_t len = static_cast<size_t>(AAsset_getLength(a));
                data.resize(len);
                AAsset_read(a, data.data(), len);
                AAsset_close(a);
                return data;
            }
        }
#endif
        if (!searchDir.empty()) {
            std::ifstream fs(searchDir + "/" + name, std::ios::binary | std::ios::ate);
            if (fs) {
                size_t sz = static_cast<size_t>(fs.tellg());
                fs.seekg(0);
                data.resize(sz);
                fs.read(reinterpret_cast<char*>(data.data()), sz);
            }
        }
        return data;
    }

    VkShaderModule makeShader(const std::vector<uint8_t>& spv) {
        if (spv.empty() || (spv.size() % 4 != 0)) return VK_NULL_HANDLE;
        VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        ci.codeSize = spv.size();
        ci.pCode = reinterpret_cast<const uint32_t*>(spv.data());
        VkShaderModule sm = VK_NULL_HANDLE;
        if (fn.createShaderModule(device, &ci, nullptr, &sm) != VK_SUCCESS) return VK_NULL_HANDLE;
        return sm;
    }
};

#ifdef __ANDROID__
void VulkanRenderer::setAndroidContext(ANativeWindow* window, AAssetManager* assets) {
    window_ = window;
    assets_ = assets;
}
#endif

bool VulkanRenderer::probeVulkanSupport(GpuInfo& outInfo) {
    outInfo = GpuInfo{};
    void* lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!lib) { outInfo.fallbackReason = "libvulkan.so not found on device"; return false; }
    auto getProc = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(lib, "vkGetInstanceProcAddr"));
    if (!getProc) { dlclose(lib); outInfo.fallbackReason = "vkGetInstanceProcAddr missing"; return false; }
    auto createInst = reinterpret_cast<PFN_vkCreateInstance>(getProc(nullptr, "vkCreateInstance"));
    if (!createInst) { dlclose(lib); outInfo.fallbackReason = "vkCreateInstance missing"; return false; }

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "Indian Street Drive 3D";
    app.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo = &app;
    VkInstance inst = VK_NULL_HANDLE;
    if (createInst(&ci, nullptr, &inst) != VK_SUCCESS || !inst) {
        dlclose(lib);
        outInfo.fallbackReason = "Vulkan 1.1 instance creation failed";
        return false;
    }
    auto enumPD = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(getProc(inst, "vkEnumeratePhysicalDevices"));
    auto getProps = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(getProc(inst, "vkGetPhysicalDeviceProperties"));
    auto enumDevExt = reinterpret_cast<PFN_vkEnumerateDeviceExtensionProperties>(getProc(inst, "vkEnumerateDeviceExtensionProperties"));
    auto destroyInst = reinterpret_cast<PFN_vkDestroyInstance>(getProc(inst, "vkDestroyInstance"));
    uint32_t count = 0;
    bool ok = false;
    if (enumPD && getProps && enumPD(inst, &count, nullptr) == VK_SUCCESS && count > 0) {
        std::vector<VkPhysicalDevice> pds(count);
        enumPD(inst, &count, pds.data());
        VkPhysicalDeviceProperties props{};
        getProps(pds[0], &props);
        outInfo.deviceName = props.deviceName;
        outInfo.vendorId = props.vendorID;
        outInfo.deviceType = static_cast<uint32_t>(props.deviceType);
        outInfo.vulkanSupported = (props.apiVersion >= VK_API_VERSION_1_1);
        outInfo.rtHwSupported = false;
        if (enumDevExt) {
            uint32_t extN = 0;
            enumDevExt(pds[0], nullptr, &extN, nullptr);
            std::vector<VkExtensionProperties> exts(extN);
            enumDevExt(pds[0], nullptr, &extN, exts.data());
            bool hasAS = false, hasRQ = false;
            for (const auto& e : exts) {
                if (std::strcmp(e.extensionName, "VK_KHR_acceleration_structure") == 0) hasAS = true;
                if (std::strcmp(e.extensionName, "VK_KHR_ray_query") == 0) hasRQ = true;
            }
            outInfo.rtHwSupported = hasAS && hasRQ;
        }
        outInfo.apiName = outInfo.rtHwSupported ? "Vulkan 1.1 + HW-RT" : "Vulkan 1.1 + RTX FX";
        ok = outInfo.vulkanSupported;
    } else {
        outInfo.fallbackReason = "No Vulkan physical GPU enumerated";
    }
    if (destroyInst) destroyInst(inst, nullptr);
    dlclose(lib);
    return ok;
}

bool VulkanRenderer::init(int width, int height, const GraphicsSettings& settings) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    settings_ = settings;
    impl_ = new Impl();

    if (!impl_->loadLibrary()) {
        gpuInfo_.fallbackReason = "libvulkan.so unavailable";
        shutdown();
        return false;
    }

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "Indian Street Drive 3D";
    app.applicationVersion = VK_MAKE_VERSION(2, 0, 0);
    app.pEngineName = "ISD Native Engine";
    app.engineVersion = VK_MAKE_VERSION(2, 0, 0);
    app.apiVersion = VK_API_VERSION_1_1;

    const char* instExts[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
#ifdef __ANDROID__
        VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
#endif
    };
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
#ifdef __ANDROID__
    ici.enabledExtensionCount = 2;
#else
    ici.enabledExtensionCount = 0;
#endif
    ici.ppEnabledExtensionNames = instExts;
    if (impl_->fn.createInstance(&ici, nullptr, &impl_->instance) != VK_SUCCESS) {
        gpuInfo_.fallbackReason = "vkCreateInstance failed";
        shutdown();
        return false;
    }
    impl_->loadInstanceFns();

#ifdef __ANDROID__
    if (!window_ || !impl_->fn.createAndroidSurfaceKHR) {
        gpuInfo_.fallbackReason = "No Android window surface for Vulkan";
        shutdown();
        return false;
    }
    VkAndroidSurfaceCreateInfoKHR sci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
    sci.window = window_;
    if (impl_->fn.createAndroidSurfaceKHR(impl_->instance, &sci, nullptr, &impl_->surface) != VK_SUCCESS) {
        gpuInfo_.fallbackReason = "vkCreateAndroidSurfaceKHR failed";
        shutdown();
        return false;
    }
#else
    gpuInfo_.fallbackReason = "Non-Android headless Vulkan window omitted; use GLES preview";
    shutdown();
    return false;
#endif

    // Pick best Vulkan GPU via explicit capability & device-type scoring!
    uint32_t pdCount = 0;
    if (impl_->fn.enumeratePhysicalDevices(impl_->instance, &pdCount, nullptr) != VK_SUCCESS || pdCount == 0) {
        gpuInfo_.fallbackReason = "No Vulkan physical devices";
        shutdown();
        return false;
    }
    std::vector<VkPhysicalDevice> pds(pdCount);
    impl_->fn.enumeratePhysicalDevices(impl_->instance, &pdCount, pds.data());
    int bestScore = -1;
    for (auto pd : pds) {
        VkPhysicalDeviceProperties p{};
        impl_->fn.getPhysicalDeviceProperties(pd, &p);
        if (p.apiVersion < VK_API_VERSION_1_1) continue;
        uint32_t qCount = 0;
        impl_->fn.getPhysicalDeviceQueueFamilyProperties(pd, &qCount, nullptr);
        std::vector<VkQueueFamilyProperties> qs(qCount);
        impl_->fn.getPhysicalDeviceQueueFamilyProperties(pd, &qCount, qs.data());
        uint32_t gFam = UINT32_MAX, pFam = UINT32_MAX;
        for (uint32_t qi = 0; qi < qCount; ++qi) {
            if (qs[qi].queueFlags & VK_QUEUE_GRAPHICS_BIT) gFam = qi;
            VkBool32 sup = VK_FALSE;
            impl_->fn.getPhysicalDeviceSurfaceSupportKHR(pd, qi, impl_->surface, &sup);
            if (sup) pFam = qi;
        }
        if (gFam == UINT32_MAX || pFam == UINT32_MAX) continue;
        int score = (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) ? 1000
                  : (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 500 : 100);
        if (score > bestScore) {
            bestScore = score;
            impl_->physDev = pd;
            impl_->gfxFamily = gFam;
            impl_->presentFamily = pFam;
            gpuInfo_.deviceName = p.deviceName;
            gpuInfo_.vendorId = p.vendorID;
            gpuInfo_.deviceType = uint32_t(p.deviceType);
            char vbuf[32];
            std::snprintf(vbuf, sizeof(vbuf), "%u.%u.%u",
                          VK_VERSION_MAJOR(p.driverVersion), VK_VERSION_MINOR(p.driverVersion), VK_VERSION_PATCH(p.driverVersion));
            gpuInfo_.driverVersion = vbuf;
        }
    }
    if (!impl_->physDev) {
        gpuInfo_.fallbackReason = "No suitable Vulkan 1.1+ GPU with graphics+present queues";
        shutdown();
        return false;
    }
    impl_->fn.getPhysicalDeviceMemoryProperties(impl_->physDev, &impl_->memProps);

    // Logical device + swapchain extension
    float prio = 1.0f;
    std::vector<VkDeviceQueueCreateInfo> qcis;
    VkDeviceQueueCreateInfo q0{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q0.queueFamilyIndex = impl_->gfxFamily; q0.queueCount = 1; q0.pQueuePriorities = &prio;
    qcis.push_back(q0);
    if (impl_->presentFamily != impl_->gfxFamily) {
        VkDeviceQueueCreateInfo q1{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        q1.queueFamilyIndex = impl_->presentFamily; q1.queueCount = 1; q1.pQueuePriorities = &prio;
        qcis.push_back(q1);
    }
    const char* devExts[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = uint32_t(qcis.size());
    dci.pQueueCreateInfos = qcis.data();
    dci.enabledExtensionCount = 1;
    dci.ppEnabledExtensionNames = devExts;
    if (impl_->fn.createDevice(impl_->physDev, &dci, nullptr, &impl_->device) != VK_SUCCESS) {
        gpuInfo_.fallbackReason = "vkCreateDevice failed";
        shutdown();
        return false;
    }
    impl_->fn.getDeviceQueue(impl_->device, impl_->gfxFamily, 0, &impl_->gfxQueue);
    impl_->fn.getDeviceQueue(impl_->device, impl_->presentFamily, 0, &impl_->presentQueue);

    // Pick depth format
    VkFormat candidates[] = {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D16_UNORM};
    impl_->depthFmt = VK_FORMAT_D16_UNORM;
    for (auto cf : candidates) {
        VkFormatProperties fp{};
        impl_->fn.getPhysicalDeviceFormatProperties(impl_->physDev, cf, &fp);
        if (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
            impl_->depthFmt = cf;
            break;
        }
    }

    // Create command pool + sync primitives
    VkCommandPoolCreateInfo cpci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpci.queueFamilyIndex = impl_->gfxFamily;
    cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    impl_->fn.createCommandPool(impl_->device, &cpci, nullptr, &impl_->cmdPool);
    VkCommandBufferAllocateInfo cbai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cbai.commandPool = impl_->cmdPool; cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; cbai.commandBufferCount = kMaxFrames;
    impl_->fn.allocateCommandBuffers(impl_->device, &cbai, impl_->cmds);
    VkSemaphoreCreateInfo smi{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    for (int i = 0; i < kMaxFrames; ++i) {
        impl_->fn.createSemaphore(impl_->device, &smi, nullptr, &impl_->imgAvail[i]);
        impl_->fn.createSemaphore(impl_->device, &smi, nullptr, &impl_->renderDone[i]);
        impl_->fn.createFence(impl_->device, &fci, nullptr, &impl_->inFlight[i]);
        impl_->createBuffer(sizeof(FrameUBO), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, impl_->frameUBOs[i]);
        impl_->fn.mapMemory(impl_->device, impl_->frameUBOs[i].mem, 0, sizeof(FrameUBO), 0, &impl_->frameUBOMap[i]);
    }

    // Create samplers
    VkSamplerCreateInfo samp{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    samp.magFilter = VK_FILTER_LINEAR; samp.minFilter = VK_FILTER_LINEAR;
    samp.addressModeU = samp.addressModeV = samp.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samp.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    impl_->fn.createSampler(impl_->device, &samp, nullptr, &impl_->linearSampler);
    VkSamplerCreateInfo ssamp = samp;
    ssamp.addressModeU = ssamp.addressModeV = ssamp.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    impl_->fn.createSampler(impl_->device, &ssamp, nullptr, &impl_->shadowSampler);

    // Swapchain setup
    resize(width_, height_);
    if (!impl_->swapchain) {
        gpuInfo_.fallbackReason = "VkSwapchainKHR creation failed";
        shutdown();
        return false;
    }

    // Render pass (color + depth)
    VkAttachmentDescription atts[2]{};
    atts[0].format = impl_->swapFmt;
    atts[0].samples = VK_SAMPLE_COUNT_1_BIT;
    atts[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    atts[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[0].finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    atts[1].format = impl_->depthFmt;
    atts[1].samples = VK_SAMPLE_COUNT_1_BIT;
    atts[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    VkAttachmentReference colRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference depRef{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1; sub.pColorAttachments = &colRef; sub.pDepthStencilAttachment = &depRef;
    VkRenderPassCreateInfo rpi{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpi.attachmentCount = 2; rpi.pAttachments = atts; rpi.subpassCount = 1; rpi.pSubpasses = &sub;
    impl_->fn.createRenderPass(impl_->device, &rpi, nullptr, &impl_->mainRP);

    // Shadow image + cube fallback + mirror target
    uint8_t skyFallback[4] = {130, 175, 228, 255};
    uint8_t whitePx[4] = {255, 255, 255, 255};
    impl_->uploadImage2D(1, 1, whitePx, VK_FORMAT_R8G8B8A8_UNORM,
                         VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, impl_->shadowImg);
    impl_->uploadImage2D(1, 1, skyFallback, VK_FORMAT_R8G8B8A8_UNORM,
                         VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, impl_->envCube, true);
    impl_->uploadImage2D(1, 1, skyFallback, VK_FORMAT_R8G8B8A8_UNORM,
                         VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, impl_->mirrorDummy);

    // Framebuffers for swapchain images
    impl_->swapFbs.resize(impl_->swapViews.size());
    for (size_t i = 0; i < impl_->swapViews.size(); ++i) {
        VkImageView views[2] = {impl_->swapViews[i], impl_->depthImg.view};
        VkFramebufferCreateInfo fbi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fbi.renderPass = impl_->mainRP;
        fbi.attachmentCount = 2; fbi.pAttachments = views;
        fbi.width = impl_->swapExtent.width; fbi.height = impl_->swapExtent.height; fbi.layers = 1;
        impl_->fn.createFramebuffer(impl_->device, &fbi, nullptr, &impl_->swapFbs[i]);
    }

    // Upload baked 1K Horizon PBR textures (falls back cleanly to procedural)
    int texSize = (settings_.textureQuality == 0) ? 256 : (settings_.textureQuality == 1 ? 512 : 1024);
    for (int i = 0; i < static_cast<int>(TexId::Count); ++i) {
        TextureData td = (i == int(TexId::White))
                         ? generateProceduralTexture(TexId::White, 64)
                         : loadTextureAsset(static_cast<TexId>(i), texSize);
        impl_->uploadImage2D(td.width, td.height, td.rgba.data(), VK_FORMAT_R8G8B8A8_UNORM,
                             VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, impl_->textures[i]);
    }

    // Descriptor Set Layout matching pbr.vert / pbr.frag
    VkDescriptorSetLayoutBinding bindings[7]{};
    bindings[0] = {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    for (uint32_t b = 1; b <= 6; ++b) {
        bindings[b] = {b, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    }
    VkDescriptorSetLayoutCreateInfo dslci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dslci.bindingCount = 7; dslci.pBindings = bindings;
    impl_->fn.createDescriptorSetLayout(impl_->device, &dslci, nullptr, &impl_->pbrDSL);

    // Descriptor Pool & per-texture sets
    uint32_t numSets = uint32_t(TexId::Count) * kMaxFrames;
    VkDescriptorPoolSize psizes[2] = {
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, numSets},
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, numSets * 6}
    };
    VkDescriptorPoolCreateInfo dpci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpci.maxSets = numSets; dpci.poolSizeCount = 2; dpci.pPoolSizes = psizes;
    impl_->fn.createDescriptorPool(impl_->device, &dpci, nullptr, &impl_->descPool);
    impl_->texSets.resize(numSets);
    std::vector<VkDescriptorSetLayout> layouts(numSets, impl_->pbrDSL);
    VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    dsai.descriptorPool = impl_->descPool; dsai.descriptorSetCount = numSets; dsai.pSetLayouts = layouts.data();
    impl_->fn.createDescriptorSets(impl_->device, &dsai, impl_->texSets.data());

    for (int f = 0; f < kMaxFrames; ++f) {
        for (int t = 0; t < int(TexId::Count); ++t) {
            VkDescriptorSet ds = impl_->texSets[f * int(TexId::Count) + t];
            VkDescriptorBufferInfo bi{impl_->frameUBOs[f].buf, 0, sizeof(FrameUBO)};
            VkDescriptorImageInfo iAlb{impl_->linearSampler, impl_->textures[t].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iNrm{impl_->linearSampler, impl_->textures[int(TexId::AsphaltNormal)].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iEm{impl_->linearSampler, impl_->textures[int(TexId::EmissiveWindows)].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iSh{impl_->shadowSampler, impl_->shadowImg.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iCu{impl_->shadowSampler, impl_->envCube.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkDescriptorImageInfo iMi{impl_->shadowSampler, impl_->mirrorDummy.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet w[7]{};
            w[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &bi, nullptr};
            VkDescriptorImageInfo imgs[6] = {iAlb, iNrm, iEm, iSh, iCu, iMi};
            for (int k = 0; k < 6; ++k) {
                w[1 + k] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, uint32_t(1 + k), 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &imgs[k], nullptr, nullptr};
            }
            impl_->fn.updateDescriptorSets(impl_->device, 7, w, 0, nullptr);
        }
    }

    // Pipeline layouts & SPIR-V pipelines!
#ifdef __ANDROID__
    auto smPbrV = impl_->makeShader(impl_->readSpv("pbr.vert.spv", shaderDir_, assets_));
    auto smPbrF = impl_->makeShader(impl_->readSpv("pbr.frag.spv", shaderDir_, assets_));
    auto smSkyV = impl_->makeShader(impl_->readSpv("sky.vert.spv", shaderDir_, assets_));
    auto smSkyF = impl_->makeShader(impl_->readSpv("sky.frag.spv", shaderDir_, assets_));
    auto smParV = impl_->makeShader(impl_->readSpv("particle.vert.spv", shaderDir_, assets_));
    auto smParF = impl_->makeShader(impl_->readSpv("particle.frag.spv", shaderDir_, assets_));
#else
    auto smPbrV = impl_->makeShader(impl_->readSpv("pbr.vert.spv", shaderDir_));
    auto smPbrF = impl_->makeShader(impl_->readSpv("pbr.frag.spv", shaderDir_));
    auto smSkyV = impl_->makeShader(impl_->readSpv("sky.vert.spv", shaderDir_));
    auto smSkyF = impl_->makeShader(impl_->readSpv("sky.frag.spv", shaderDir_));
    auto smParV = impl_->makeShader(impl_->readSpv("particle.vert.spv", shaderDir_));
    auto smParF = impl_->makeShader(impl_->readSpv("particle.frag.spv", shaderDir_));
#endif
    if (!smPbrV || !smPbrF || !smSkyV || !smSkyF || !smParV || !smParF) {
        gpuInfo_.fallbackReason = "Missing or invalid Vulkan SPIR-V shader assets";
        shutdown();
        return false;
    }

    VkPushConstantRange pbrPCR{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ObjectPC)};
    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    plci.setLayoutCount = 1; plci.pSetLayouts = &impl_->pbrDSL; plci.pushConstantRangeCount = 1; plci.pPushConstantRanges = &pbrPCR;
    impl_->fn.createPipelineLayout(impl_->device, &plci, nullptr, &impl_->pbrLayout);

    VkPushConstantRange skyPCR{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(SkyPC)};
    VkPipelineLayoutCreateInfo slci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    slci.pushConstantRangeCount = 1; slci.pPushConstantRanges = &skyPCR;
    impl_->fn.createPipelineLayout(impl_->device, &slci, nullptr, &impl_->skyLayout);

    VkPushConstantRange parPCR{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PartPC)};
    VkPipelineLayoutCreateInfo parLci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    parLci.pushConstantRangeCount = 1; parLci.pPushConstantRanges = &parPCR;
    impl_->fn.createPipelineLayout(impl_->device, &parLci, nullptr, &impl_->partLayout);

    auto makePipeline = [&](VkShaderModule vs, VkShaderModule fs, VkPipelineLayout layout,
                            bool hasVertexInput, bool depthWrite, bool blend, VkPipeline& outPipe) -> bool {
        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vs, "main", nullptr};
        stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, fs, "main", nullptr};
        VkVertexInputBindingDescription bind{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
        VkVertexInputAttributeDescription attrs[4] = {
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, px)},
            {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, nx)},
            {2, 0, VK_FORMAT_R32G32_SFLOAT,    offsetof(Vertex, u)},
            {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, cr)}
        };
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        if (hasVertexInput) { vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &bind; vi.vertexAttributeDescriptionCount = 4; vi.pVertexAttributeDescriptions = attrs; }
        VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        vp.viewportCount = 1; vp.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; rs.lineWidth = 1.0f;
        VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        ds.depthTestEnable = VK_TRUE; ds.depthWriteEnable = depthWrite ? VK_TRUE : VK_FALSE; ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
        VkPipelineColorBlendAttachmentState cba{};
        cba.colorWriteMask = 0xF;
        if (blend) {
            cba.blendEnable = VK_TRUE;
            cba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            cba.colorBlendOp = VK_BLEND_OP_ADD;
            cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            cba.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        cb.attachmentCount = 1; cb.pAttachments = &cba;
        VkDynamicState dynStates[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dyn.dynamicStateCount = 2; dyn.pDynamicStates = dynStates;
        VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        pci.stageCount = 2; pci.pStages = stages;
        pci.pVertexInputState = &vi; pci.pInputAssemblyState = &ia; pci.pViewportState = &vp;
        pci.pRasterizationState = &rs; pci.pMultisampleState = &ms; pci.pDepthStencilState = &ds;
        pci.pColorBlendState = &cb; pci.pDynamicState = &dyn; pci.layout = layout; pci.renderPass = impl_->mainRP;
        return impl_->fn.createGraphicsPipelines(impl_->device, VK_NULL_HANDLE, 1, &pci, nullptr, &outPipe) == VK_SUCCESS;
    };

    bool okPipes = makePipeline(smPbrV, smPbrF, impl_->pbrLayout, true, true, false, impl_->pipePbr) &&
                   makePipeline(smPbrV, smPbrF, impl_->pbrLayout, true, false, true, impl_->pipePbrBlend) &&
                   makePipeline(smSkyV, smSkyF, impl_->skyLayout, false, false, false, impl_->pipeSky) &&
                   makePipeline(smParV, smParF, impl_->partLayout, false, false, true, impl_->pipePart);

    impl_->fn.destroyShaderModule(impl_->device, smPbrV, nullptr);
    impl_->fn.destroyShaderModule(impl_->device, smPbrF, nullptr);
    impl_->fn.destroyShaderModule(impl_->device, smSkyV, nullptr);
    impl_->fn.destroyShaderModule(impl_->device, smSkyF, nullptr);
    impl_->fn.destroyShaderModule(impl_->device, smParV, nullptr);
    impl_->fn.destroyShaderModule(impl_->device, smParF, nullptr);

    if (!okPipes) {
        gpuInfo_.fallbackReason = "Vulkan graphics pipeline creation failed";
        shutdown();
        return false;
    }

    impl_->uploadMesh(buildPedestrianMesh(), impl_->pedMesh);

    gpuInfo_.vulkanSupported = true;
    gpuInfo_.activeBackend = ActiveBackend::Vulkan11;
    gpuInfo_.apiName = "Vulkan 1.1";
    gpuInfo_.deviceMemoryMB = impl_->gpuMemEst / (1024 * 1024);
    ISD_VLOGI("Initialized Vulkan 1.1 on %s", gpuInfo_.deviceName.c_str());
    return true;
}

void VulkanRenderer::resize(int width, int height) {
    if (!impl_ || !impl_->device || !impl_->surface) return;
    impl_->fn.deviceWaitIdle(impl_->device);
    for (auto fb : impl_->swapFbs) impl_->fn.destroyFramebuffer(impl_->device, fb, nullptr);
    impl_->swapFbs.clear();
    for (auto v : impl_->swapViews) impl_->fn.destroyImageView(impl_->device, v, nullptr);
    impl_->swapViews.clear();
    impl_->destroyImage(impl_->depthImg);
    if (impl_->swapchain) { impl_->fn.destroySwapchainKHR(impl_->device, impl_->swapchain, nullptr); impl_->swapchain = VK_NULL_HANDLE; }

    VkSurfaceCapabilitiesKHR caps{};
    if (impl_->fn.getPhysicalDeviceSurfaceCapabilitiesKHR(impl_->physDev, impl_->surface, &caps) != VK_SUCCESS) return;
    width_ = std::max(1, width); height_ = std::max(1, height);
    impl_->swapExtent.width = (caps.currentExtent.width != UINT32_MAX) ? caps.currentExtent.width : uint32_t(width_);
    impl_->swapExtent.height = (caps.currentExtent.height != UINT32_MAX) ? caps.currentExtent.height : uint32_t(height_);

    uint32_t fmtCount = 0;
    impl_->fn.getPhysicalDeviceSurfaceFormatsKHR(impl_->physDev, impl_->surface, &fmtCount, nullptr);
    std::vector<VkSurfaceFormatKHR> fmts(fmtCount);
    impl_->fn.getPhysicalDeviceSurfaceFormatsKHR(impl_->physDev, impl_->surface, &fmtCount, fmts.data());
    impl_->swapFmt = (!fmts.empty()) ? fmts[0].format : VK_FORMAT_B8G8R8A8_UNORM;
    VkColorSpaceKHR cs = (!fmts.empty()) ? fmts[0].colorSpace : VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;

    uint32_t imgCount = std::max(caps.minImageCount, 2u);
    if (caps.maxImageCount > 0 && imgCount > caps.maxImageCount) imgCount = caps.maxImageCount;

    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface = impl_->surface; ci.minImageCount = imgCount;
    ci.imageFormat = impl_->swapFmt; ci.imageColorSpace = cs;
    ci.imageExtent = impl_->swapExtent; ci.imageArrayLayers = 1;
    ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ci.preTransform = caps.currentTransform;
    ci.compositeAlpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    ci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    ci.clipped = VK_TRUE;
    if (impl_->fn.createSwapchainKHR(impl_->device, &ci, nullptr, &impl_->swapchain) != VK_SUCCESS) return;

    uint32_t sc = 0;
    impl_->fn.getSwapchainImagesKHR(impl_->device, impl_->swapchain, &sc, nullptr);
    impl_->swapImages.resize(sc);
    impl_->fn.getSwapchainImagesKHR(impl_->device, impl_->swapchain, &sc, impl_->swapImages.data());
    impl_->swapViews.resize(sc);
    for (uint32_t i = 0; i < sc; ++i) {
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vi.image = impl_->swapImages[i]; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = impl_->swapFmt;
        vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        impl_->fn.createImageView(impl_->device, &vi, nullptr, &impl_->swapViews[i]);
    }

    impl_->uploadImage2D(int(impl_->swapExtent.width), int(impl_->swapExtent.height), nullptr, impl_->depthFmt,
                         VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT, impl_->depthImg);

    if (impl_->mainRP) {
        impl_->swapFbs.resize(sc);
        for (uint32_t i = 0; i < sc; ++i) {
            VkImageView views[2] = {impl_->swapViews[i], impl_->depthImg.view};
            VkFramebufferCreateInfo fbi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            fbi.renderPass = impl_->mainRP; fbi.attachmentCount = 2; fbi.pAttachments = views;
            fbi.width = impl_->swapExtent.width; fbi.height = impl_->swapExtent.height; fbi.layers = 1;
            impl_->fn.createFramebuffer(impl_->device, &fbi, nullptr, &impl_->swapFbs[i]);
        }
    }
}

void VulkanRenderer::applySettings(const GraphicsSettings& settings) { settings_ = settings; }

void VulkanRenderer::uploadWorld(const CityWorld& world) {
    if (!impl_ || !impl_->device) return;
    impl_->fn.deviceWaitIdle(impl_->device);
    for (auto& m : impl_->worldMeshes) impl_->destroyMesh(m);
    impl_->worldMeshes.clear();
    for (auto& g : impl_->worldInst) impl_->destroyMesh(g.mesh);
    impl_->worldInst.clear();
    for (const auto& cm : world.staticMeshes()) {
        VkMeshBuf vm;
        impl_->uploadMesh(cm, vm);
        impl_->worldMeshes.push_back(vm);
    }
    for (const auto& ig : world.instancedGroups()) {
        Impl::VkInstGroup g;
        impl_->uploadMesh(ig.mesh, g.mesh);
        g.xforms = ig.transforms;
        g.cols = ig.colors;
        g.maxDist = ig.maxDrawDist;
        impl_->worldInst.push_back(std::move(g));
    }
    worldVer_ = world.worldVersion();
}

void VulkanRenderer::rebuildPlayerModel(const VehicleCpuModel& model) {
    if (!impl_ || !impl_->device) return;
    impl_->fn.deviceWaitIdle(impl_->device);
    impl_->uploadVehicle(model, impl_->playerMesh);
}

void VulkanRenderer::renderFrame(const FrameRenderInput& in, RenderStats& outStats) {
    if (!impl_ || !impl_->device || !impl_->swapchain || !in.world || !in.camera || !in.playerState || !in.playerSpec) return;
    auto t0 = std::chrono::steady_clock::now();
    if (in.world->worldVersion() != worldVer_) uploadWorld(*in.world);

    int fi = impl_->curFrame;
    impl_->fn.waitForFences(impl_->device, 1, &impl_->inFlight[fi], VK_TRUE, UINT64_MAX);
    uint32_t imgIdx = 0;
    VkResult ar = impl_->fn.acquireNextImageKHR(impl_->device, impl_->swapchain, UINT64_MAX, impl_->imgAvail[fi], VK_NULL_HANDLE, &imgIdx);
    if (ar == VK_ERROR_OUT_OF_DATE_KHR) { resize(width_, height_); return; }
    impl_->fn.resetFences(impl_->device, 1, &impl_->inFlight[fi]);

    if (!impl_->catalogUploaded && in.catalogModels) {
        impl_->catalogMeshes.resize(in.catalogModels->size());
        for (size_t i = 0; i < in.catalogModels->size(); ++i) {
            impl_->uploadVehicle((*in.catalogModels)[i], impl_->catalogMeshes[i]);
        }
        impl_->catalogUploaded = true;
    }

    EnvLighting env = computeEnvironmentLighting(in.timeOfDayHours, in.weather);
    float aspect = float(impl_->swapExtent.width) / float(std::max(1u, impl_->swapExtent.height));
    Mat4 proj = Mat4::perspective(in.camera->fovDeg() * kDegToRad, aspect, 0.35f, settings_.drawDistance + 120.0f, true);
    Mat4 view = Mat4::lookAt(in.camera->eye(), in.camera->target(), {0, 1, 0});
    Mat4 vp = proj * view;
    Mat4 lightVP = Mat4::ortho(-70, 70, -70, 70, 10, 200, true) * Mat4::lookAt(in.playerState->pos + env.sunDir * 90.0f, in.playerState->pos, {0, 1, 0});

    FrameUBO ubo{};
    std::memcpy(ubo.uViewProj, vp.m, 64);
    std::memcpy(ubo.uLightSpace, lightVP.m, 64);
    Vec3 eye = in.camera->eye();
    ubo.uCamPos[0] = eye.x; ubo.uCamPos[1] = eye.y; ubo.uCamPos[2] = eye.z;
    ubo.uSunDir[0] = env.sunDir.x; ubo.uSunDir[1] = env.sunDir.y; ubo.uSunDir[2] = env.sunDir.z;
    ubo.uSunColor[0] = env.sunColor.x; ubo.uSunColor[1] = env.sunColor.y; ubo.uSunColor[2] = env.sunColor.z; ubo.uSunColor[3] = env.sunIntensity;
    ubo.uSkyZenith[0] = env.skyZenith.x; ubo.uSkyZenith[1] = env.skyZenith.y; ubo.uSkyZenith[2] = env.skyZenith.z; ubo.uSkyZenith[3] = env.nightFactor;
    ubo.uSkyHorizon[0] = env.skyHorizon.x; ubo.uSkyHorizon[1] = env.skyHorizon.y; ubo.uSkyHorizon[2] = env.skyHorizon.z; ubo.uSkyHorizon[3] = env.wetness;
    ubo.uFogColor[0] = env.fogColor.x; ubo.uFogColor[1] = env.fogColor.y; ubo.uFogColor[2] = env.fogColor.z; ubo.uFogColor[3] = env.fogDensity;
    Vec3 f = forwardFromYaw(in.playerState->yaw);
    Vec3 r = rightFromYaw(in.playerState->yaw);
    Vec3 hpL = in.playerState->pos + r * in.playerModel->headPosL.x + Vec3{0, in.playerModel->headPosL.y, 0} + f * in.playerModel->headPosL.z;
    Vec3 hpR = in.playerState->pos + r * in.playerModel->headPosR.x + Vec3{0, in.playerModel->headPosR.y, 0} + f * in.playerModel->headPosR.z;
    Vec3 bp = in.playerState->pos + f * in.playerModel->brakePos.z + Vec3{0, in.playerModel->brakePos.y, 0};
    ubo.uHeadPosL[0] = hpL.x; ubo.uHeadPosL[1] = hpL.y; ubo.uHeadPosL[2] = hpL.z; ubo.uHeadPosL[3] = in.playerState->headlightsOn ? 1.0f : 0.0f;
    ubo.uHeadPosR[0] = hpR.x; ubo.uHeadPosR[1] = hpR.y; ubo.uHeadPosR[2] = hpR.z; ubo.uHeadPosR[3] = 0.0f;
    ubo.uHeadDir[0] = f.x; ubo.uHeadDir[1] = -0.09f; ubo.uHeadDir[2] = f.z; ubo.uHeadDir[3] = settings_.reflectionQuality > 0 ? 1.0f : 0.0f;
    ubo.uBrakePos[0] = bp.x; ubo.uBrakePos[1] = bp.y; ubo.uBrakePos[2] = bp.z; ubo.uBrakePos[3] = in.elapsedSec;
    ubo.uFlags[0] = settings_.enableAO ? 1.0f : 0.0f; ubo.uFlags[1] = 0.0f; ubo.uFlags[2] = 0.0f; ubo.uFlags[3] = env.cloudCover;
    std::memcpy(impl_->frameUBOMap[fi], &ubo, sizeof(ubo));

    VkCommandBuffer cb = impl_->cmds[fi];
    impl_->fn.resetCommandBuffer(cb, 0);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    impl_->fn.beginCommandBuffer(cb, &bi);

    VkClearValue clears[2]{};
    clears[0].color = {{env.fogColor.x, env.fogColor.y, env.fogColor.z, 1.0f}};
    clears[1].depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo rpbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rpbi.renderPass = impl_->mainRP; rpbi.framebuffer = impl_->swapFbs[imgIdx];
    rpbi.renderArea = {{0, 0}, impl_->swapExtent}; rpbi.clearValueCount = 2; rpbi.pClearValues = clears;
    impl_->fn.cmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport vport{0, 0, float(impl_->swapExtent.width), float(impl_->swapExtent.height), 0.0f, 1.0f};
    VkRect2D scis{{0, 0}, impl_->swapExtent};
    impl_->fn.cmdSetViewport(cb, 0, 1, &vport);
    impl_->fn.cmdSetScissor(cb, 0, 1, &scis);

    // 1. Sky pass
    SkyPC spc{};
    Mat4 invVP = invertMat4(vp);
    std::memcpy(spc.uInvViewProj, invVP.m, 64);
    spc.uSunDir[0] = env.sunDir.x; spc.uSunDir[1] = env.sunDir.y; spc.uSunDir[2] = env.sunDir.z; spc.uSunDir[3] = env.nightFactor;
    spc.uSkyZenith[0] = env.skyZenith.x; spc.uSkyZenith[1] = env.skyZenith.y; spc.uSkyZenith[2] = env.skyZenith.z; spc.uSkyZenith[3] = env.cloudCover;
    spc.uSkyHorizon[0] = env.skyHorizon.x; spc.uSkyHorizon[1] = env.skyHorizon.y; spc.uSkyHorizon[2] = env.skyHorizon.z; spc.uSkyHorizon[3] = in.elapsedSec;
    spc.uSunColor[0] = env.sunColor.x; spc.uSunColor[1] = env.sunColor.y; spc.uSunColor[2] = env.sunColor.z; spc.uSunColor[3] = 1.0f;
    impl_->fn.cmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, impl_->pipeSky);
    impl_->fn.cmdPushConstants(cb, impl_->skyLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(spc), &spc);
    impl_->fn.cmdDraw(cb, 3, 1, 0, 0);

    // 2. PBR World & Vehicle draws
    outStats = RenderStats{};
    outStats.backend = ActiveBackend::Vulkan11;
    outStats.gpuMemoryBytes = impl_->gpuMemEst;
    outStats.dynamicResScale = 1.0f;

    auto drawVkMesh = [&](const VkMeshBuf& m, const Mat4& model, const Vec4& col, float metal, float rough, float em, int flags, bool blend) {
        if (m.indexCount == 0) return;
        impl_->fn.cmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, blend ? impl_->pipePbrBlend : impl_->pipePbr);
        VkDescriptorSet ds = impl_->texSets[fi * int(TexId::Count) + int(m.mat.albedoTex)];
        impl_->fn.cmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, impl_->pbrLayout, 0, 1, &ds, 0, nullptr);
        ObjectPC pc{};
        std::memcpy(pc.uModel, model.m, 64);
        pc.uBaseColor[0] = col.x; pc.uBaseColor[1] = col.y; pc.uBaseColor[2] = col.z; pc.uBaseColor[3] = col.w;
        pc.uMatParams[0] = metal; pc.uMatParams[1] = rough; pc.uMatParams[2] = em; pc.uMatParams[3] = float(flags);
        impl_->fn.cmdPushConstants(cb, impl_->pbrLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(pc), &pc);
        VkDeviceSize off = 0;
        impl_->fn.cmdBindVertexBuffers(cb, 0, 1, &m.vbo.buf, &off);
        impl_->fn.cmdBindIndexBuffer(cb, m.ibo.buf, 0, VK_INDEX_TYPE_UINT32);
        impl_->fn.cmdDrawIndexed(cb, m.indexCount, 1, 0, 0, 0);
        outStats.drawCalls++;
        outStats.triangles += int(m.indexCount / 3);
    };

    Frustum frustum; frustum.setFromVP(vp);
    Mat4 idM = Mat4::identity();
    for (const auto& m : impl_->worldMeshes) {
        if (!frustum.sphereVisible(m.boundsCenter, m.boundsRadius)) continue;
        drawVkMesh(m, idM, m.mat.baseColor, m.mat.metallic, m.mat.roughness, m.mat.emissiveScale, m.mat.isRoad ? 1 : 0, false);
    }
    for (const auto& g : impl_->worldInst) {
        for (size_t i = 0; i < g.xforms.size(); ++i) {
            Vec3 p{g.xforms[i].m[12], g.xforms[i].m[13], g.xforms[i].m[14]};
            if (distXZ(p, eye) < std::min(g.maxDist, settings_.drawDistance) && frustum.sphereVisible(p, 6.0f)) {
                drawVkMesh(g.mesh, g.xforms[i], g.cols[i], g.mesh.mat.metallic, g.mesh.mat.roughness, g.mesh.mat.emissiveScale, 0, false);
            }
        }
    }

    auto drawVkVehicle = [&](const VkVehicleMesh& vm, const VehicleState& st, const VehicleSpec& spec, const Vec4& paintCol, float metal, float rough) {
        if (!vm.built) return;
        Mat4 bm = Mat4::trs(st.pos, st.yaw, st.pitch, st.roll, {1, 1, 1});
        drawVkMesh(vm.bodyPaint, bm, paintCol, metal, rough, 0, 0, false);
        drawVkMesh(vm.trimDark, bm, {1, 1, 1, 1}, 0.14f, 0.72f, 0, 0, false);
        drawVkMesh(vm.chrome, bm, {1, 1, 1, 1}, 0.96f, 0.12f, 0, 0, false);
        drawVkMesh(vm.headlight, bm, st.headlightsOn ? Vec4{1, 0.96f, 0.85f, 1} : Vec4{0.4f, 0.4f, 0.42f, 1}, 0.1f, 0.2f, st.headlightsOn ? 3.2f : 0.15f, 0, false);
        drawVkMesh(vm.brakeLight, bm, st.braking ? Vec4{1, 0.12f, 0.08f, 1} : Vec4{0.45f, 0.05f, 0.05f, 1}, 0.1f, 0.2f, st.braking ? 4.2f : 1.0f, 0, false);
        if (st.reversing) drawVkMesh(vm.revLight, bm, {1, 1, 1, 1}, 0.1f, 0.2f, 3.5f, 0, false);
        if (st.indicatorLit && (st.indicators == IndicatorState::Left || st.indicators == IndicatorState::Hazard)) drawVkMesh(vm.indLeft, bm, {1, 0.62f, 0.06f, 1}, 0.1f, 0.2f, 3.8f, 0, false);
        if (st.indicatorLit && (st.indicators == IndicatorState::Right || st.indicators == IndicatorState::Hazard)) drawVkMesh(vm.indRight, bm, {1, 0.62f, 0.06f, 1}, 0.1f, 0.2f, 3.8f, 0, false);
        for (int i = 0; i < vm.wheelCount; ++i) {
            Vec3 off = vm.wheelOffsets[i];
            float suspShift = (st.wheels[i].compression - 0.35f) * spec.suspensionRest * 0.45f;
            Mat4 wm = bm * Mat4::translate({off.x, off.y + suspShift, off.z}) * Mat4::rotateY(st.wheels[i].steerAngle) * Mat4::rotateX(st.wheels[i].spinAngle);
            drawVkMesh(vm.tire, wm, {1, 1, 1, 1}, 0.05f, 0.88f, 0, 0, false);
            drawVkMesh(vm.rim, wm, vm.rim.mat.baseColor, vm.rim.mat.metallic, vm.rim.mat.roughness, 0, 0, false);
        }
        drawVkMesh(vm.mirrorGlass, bm, {1, 1, 1, 1}, 1.0f, 0.02f, 0, 4, false);
        drawVkMesh(vm.glass, bm, vm.glass.mat.baseColor, 0.85f, 0.06f, 0, 2, true);
    };

    const auto& paints = getPaintCatalog();
    const PaintSpec& pp = paints[std::clamp(in.paintIndex, 0, int(paints.size()) - 1)];
    drawVkVehicle(impl_->playerMesh, *in.playerState, *in.playerSpec, pp.color, pp.metallic, pp.roughness);

    if (in.livingAI && impl_->catalogUploaded && in.gameplay && in.gameplay->mode() != GameMode::Garage) {
        int vt = 0;
        for (const auto& t : in.livingAI->traffic()) {
            if (distXZ(t.pos, eye) > settings_.drawDistance * 0.72f) continue;
            int id = std::clamp(t.vehicleCatalogId, 0, int(impl_->catalogMeshes.size()) - 1);
            VehicleState d{}; d.pos = t.pos; d.yaw = t.yaw; d.braking = t.braking; d.headlightsOn = env.nightFactor > 0.2f;
            for (int w = 0; w < 4; ++w) { d.wheels[w].spinAngle = t.wheelSpin; d.wheels[w].compression = 0.35f; }
            drawVkVehicle(impl_->catalogMeshes[id], d, getVehicleSpec(id), t.color, 0.45f, 0.32f);
            vt++;
        }
        outStats.visibleTraffic = vt;
        int vpCount = 0;
        for (const auto& ped : in.livingAI->pedestrians()) {
            if (distXZ(ped.pos, eye) > 120.0f) continue;
            drawVkMesh(impl_->pedMesh, Mat4::trs(ped.pos, ped.yaw, 0, 0, {1, 1, 1}), ped.shirtColor, 0.0f, 0.85f, 0, 0, false);
            vpCount++;
        }
        outStats.visiblePedestrians = vpCount;
    }

    if (in.aiRacing && in.aiRacing->isActive() && impl_->catalogUploaded) {
        for (const auto& r : in.aiRacing->racers()) {
            int id = std::clamp(r.vehicleCatalogId, 0, int(impl_->catalogMeshes.size()) - 1);
            const PaintSpec& rp = paints[std::clamp(r.paintIndex, 0, int(paints.size()) - 1)];
            drawVkVehicle(impl_->catalogMeshes[id], r.state, r.spec, rp.color, rp.metallic, rp.roughness);
        }
    }

    // 3. Particles (smoke, dust, nitro flames, sparks, rain)
    if (in.particles && !in.particles->empty()) {
        Vec3 fwd = norm3(in.camera->target() - eye);
        Vec3 rgt = norm3(cross3(fwd, {0, 1, 0}));
        Vec3 up = cross3(rgt, fwd);
        impl_->fn.cmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, impl_->pipePart);
        int active = 0;
        for (const auto& p : *in.particles) {
            if (p.life <= 0.0f) continue;
            float fade = clampf(p.life / std::max(0.01f, p.maxLife), 0.0f, 1.0f);
            PartPC pc{};
            std::memcpy(pc.uViewProj, vp.m, 64);
            pc.uCenterSize[0] = p.pos.x; pc.uCenterSize[1] = p.pos.y; pc.uCenterSize[2] = p.pos.z; pc.uCenterSize[3] = p.size;
            pc.uCamRight[0] = rgt.x; pc.uCamRight[1] = rgt.y; pc.uCamRight[2] = rgt.z; pc.uCamRight[3] = (p.kind == 4) ? 1.0f : 0.0f;
            pc.uCamUp[0] = up.x; pc.uCamUp[1] = up.y; pc.uCamUp[2] = up.z;
            pc.uColor[0] = p.color.x; pc.uColor[1] = p.color.y; pc.uColor[2] = p.color.z; pc.uColor[3] = p.color.w * fade;
            impl_->fn.cmdPushConstants(cb, impl_->partLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(pc), &pc);
            impl_->fn.cmdDraw(cb, 6, 1, 0, 0);
            active++;
        }
        outStats.activeParticles = active;
    }

    impl_->fn.cmdEndRenderPass(cb);
    impl_->fn.endCommandBuffer(cb);

    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.waitSemaphoreCount = 1; si.pWaitSemaphores = &impl_->imgAvail[fi]; si.pWaitDstStageMask = &waitStage;
    si.commandBufferCount = 1; si.pCommandBuffers = &cb;
    si.signalSemaphoreCount = 1; si.pSignalSemaphores = &impl_->renderDone[fi];
    impl_->fn.queueSubmit(impl_->gfxQueue, 1, &si, impl_->inFlight[fi]);

    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &impl_->renderDone[fi];
    pi.swapchainCount = 1; pi.pSwapchains = &impl_->swapchain; pi.pImageIndices = &imgIdx;
    VkResult pr = impl_->fn.queuePresentKHR(impl_->presentQueue, &pi);
    if (pr == VK_ERROR_OUT_OF_DATE_KHR || pr == VK_SUBOPTIMAL_KHR) resize(width_, height_);

    impl_->curFrame = (impl_->curFrame + 1) % kMaxFrames;
    auto t1 = std::chrono::steady_clock::now();
    float ms = std::chrono::duration<float, std::milli>(t1 - t0).count();
    impl_->smoothMs = lerpf(impl_->smoothMs, std::max(0.5f, ms), 0.12f);
    outStats.frameTimeMs = impl_->smoothMs;
    outStats.fps = clampf(1000.0f / impl_->smoothMs, 1.0f, 240.0f);
}

void VulkanRenderer::shutdown() {
    if (!impl_) return;
    if (impl_->device && impl_->fn.deviceWaitIdle) impl_->fn.deviceWaitIdle(impl_->device);
    if (impl_->device) {
        for (auto& m : impl_->worldMeshes) impl_->destroyMesh(m);
        for (auto& g : impl_->worldInst) impl_->destroyMesh(g.mesh);
        for (auto& v : impl_->catalogMeshes) impl_->destroyVehicle(v);
        impl_->destroyVehicle(impl_->playerMesh);
        impl_->destroyMesh(impl_->pedMesh);
        for (int i = 0; i < int(TexId::Count); ++i) impl_->destroyImage(impl_->textures[i]);
        impl_->destroyImage(impl_->shadowImg);
        impl_->destroyImage(impl_->envCube);
        impl_->destroyImage(impl_->mirrorDummy);
        for (int i = 0; i < kMaxFrames; ++i) {
            if (impl_->frameUBOMap[i]) impl_->fn.unmapMemory(impl_->device, impl_->frameUBOs[i].mem);
            impl_->destroyBuffer(impl_->frameUBOs[i]);
            if (impl_->imgAvail[i]) impl_->fn.destroySemaphore(impl_->device, impl_->imgAvail[i], nullptr);
            if (impl_->renderDone[i]) impl_->fn.destroySemaphore(impl_->device, impl_->renderDone[i], nullptr);
            if (impl_->inFlight[i]) impl_->fn.destroyFence(impl_->device, impl_->inFlight[i], nullptr);
        }
        if (impl_->pipePbr) impl_->fn.destroyPipeline(impl_->device, impl_->pipePbr, nullptr);
        if (impl_->pipePbrBlend) impl_->fn.destroyPipeline(impl_->device, impl_->pipePbrBlend, nullptr);
        if (impl_->pipeSky) impl_->fn.destroyPipeline(impl_->device, impl_->pipeSky, nullptr);
        if (impl_->pipePart) impl_->fn.destroyPipeline(impl_->device, impl_->pipePart, nullptr);
        if (impl_->pbrLayout) impl_->fn.destroyPipelineLayout(impl_->device, impl_->pbrLayout, nullptr);
        if (impl_->skyLayout) impl_->fn.destroyPipelineLayout(impl_->device, impl_->skyLayout, nullptr);
        if (impl_->partLayout) impl_->fn.destroyPipelineLayout(impl_->device, impl_->partLayout, nullptr);
        if (impl_->descPool) impl_->fn.destroyDescriptorPool(impl_->device, impl_->descPool, nullptr);
        if (impl_->pbrDSL) impl_->fn.destroyDescriptorSetLayout(impl_->device, impl_->pbrDSL, nullptr);
        if (impl_->linearSampler) impl_->fn.destroySampler(impl_->device, impl_->linearSampler, nullptr);
        if (impl_->shadowSampler) impl_->fn.destroySampler(impl_->device, impl_->shadowSampler, nullptr);
        for (auto fb : impl_->swapFbs) impl_->fn.destroyFramebuffer(impl_->device, fb, nullptr);
        for (auto v : impl_->swapViews) impl_->fn.destroyImageView(impl_->device, v, nullptr);
        impl_->destroyImage(impl_->depthImg);
        if (impl_->swapchain) impl_->fn.destroySwapchainKHR(impl_->device, impl_->swapchain, nullptr);
        if (impl_->mainRP) impl_->fn.destroyRenderPass(impl_->device, impl_->mainRP, nullptr);
        if (impl_->cmdPool) impl_->fn.destroyCommandPool(impl_->device, impl_->cmdPool, nullptr);
        impl_->fn.destroyDevice(impl_->device, nullptr);
    }
    if (impl_->surface && impl_->instance) impl_->fn.destroySurfaceKHR(impl_->instance, impl_->surface, nullptr);
    if (impl_->instance) impl_->fn.destroyInstance(impl_->instance, nullptr);
    if (impl_->lib) dlclose(impl_->lib);
    delete impl_;
    impl_ = nullptr;
}

} // namespace isd
