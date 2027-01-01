#pragma once

#include "../core/RendererInterface.h"
#include <vector>
#include <string>
#include <cstdint>

#ifdef __ANDROID__
struct ANativeWindow;
struct AAssetManager;
#endif

namespace isd {

// Real Vulkan 1.1+ backend loaded dynamically via dlopen("libvulkan.so")
// Zero hard-link dependency: safely reports vulkanSupported=false and triggers
// clean OpenGL ES 3.1/3.0 fallback on unsupported devices!
class VulkanRenderer : public IRenderer {
public:
    VulkanRenderer() = default;
    ~VulkanRenderer() override { shutdown(); }

#ifdef __ANDROID__
    void setAndroidContext(ANativeWindow* window, AAssetManager* assets);
#endif
    void setShaderSearchDir(const std::string& dir) { shaderDir_ = dir; }

    // Static runtime capability probe (never crashes if Vulkan missing!)
    static bool probeVulkanSupport(GpuInfo& outInfo);

    bool init(int width, int height, const GraphicsSettings& settings) override;
    void resize(int width, int height) override;
    void applySettings(const GraphicsSettings& settings) override;
    void uploadWorld(const CityWorld& world) override;
    void rebuildPlayerModel(const VehicleCpuModel& model) override;
    void renderFrame(const FrameRenderInput& input, RenderStats& outStats) override;
    void shutdown() override;
    const GpuInfo& gpuInfo() const override { return gpuInfo_; }
    ActiveBackend backend() const override { return gpuInfo_.activeBackend; }

private:
    struct Impl;
    Impl* impl_ = nullptr;
    GpuInfo gpuInfo_;
    GraphicsSettings settings_;
    std::string shaderDir_;
    int width_ = 1280;
    int height_ = 720;
    uint32_t worldVer_ = 0;
#ifdef __ANDROID__
    ANativeWindow* window_ = nullptr;
    AAssetManager* assets_ = nullptr;
#endif
};

} // namespace isd
