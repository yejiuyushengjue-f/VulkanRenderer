#pragma once

#include "Core/VulkanContext.hpp"
#include "Core/VulkanDevice.hpp"
#include "Core/Window.hpp"
#include "Render/MaterialLibrary.hpp"
#include "Render/Renderer.hpp"
#include "Resource/ResourceCache.hpp"
#include "Resource/GltfLoader.hpp"
#include "Scene/Camera.hpp"
#include "Scene/RenderObject.hpp"
#include "Scene/Scene.hpp"

#include <cstddef>
#include <filesystem>
#include <vector>

namespace vr {

enum class ScenePreset { Estate, Demo, Instances, Gltf };

class Application {
public:
    explicit Application(ScenePreset preset, const std::filesystem::path& file = {});
    ~Application() noexcept;
    void runInstanceTest(uint32_t count, const std::filesystem::path& benchmarkOutput = {});
    void run(uint32_t maximumFrames = 0, bool resizeSmokeTest = false,
             float maximumSeconds = 0.0F, bool sceneTest = false, bool sunTest = false, bool shadowTest = false, bool debugTest = false,
             bool materialTest = false);

private:
    void initializeGltf(const std::filesystem::path&);
    void initializeEstateScene();
    void initializeDemoScene();
    void runSceneChecks();
    void applySceneTestStep(uint32_t frameNumber);
    void verifySceneTestState(size_t expectedObjects, size_t expectedVisible,
                              const char* stage);
    void completeSceneTestStage(uint32_t expectedPreviousStage, uint32_t completedStage,
                                const char* stage);

    Window window_;
    VulkanContext context_;
    VulkanDevice device_;
    Renderer renderer_;
    ResourceCache resources_;
    MaterialLibrary materials_;
    Camera camera_;
    Scene scene_;
    std::vector<ImportedNode> importedNodes_;
    std::vector<RenderObject> renderObjects_;
    ObjectId animatedObject_{};
    ObjectId secondaryObject_{};
    ObjectId lastGrowthObject_{};
    size_t sceneTestMeshCount_ = 0;
    size_t sceneTestTextureCount_ = 0;
    size_t sceneTestMaterialCount_ = 0;
    uint32_t sceneTestCompletedStage_ = 0;
};

} // namespace vr
