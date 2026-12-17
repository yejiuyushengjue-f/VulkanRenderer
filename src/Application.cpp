#include "Application.hpp"
#include "Core/RuntimePaths.hpp"
#include <algorithm>

#include "RendererConfig.hpp"
#include "Render/Material.hpp"
#include "Resource/Mesh.hpp"
#include "Resource/Texture.hpp"
#include "Scene/Transform.hpp"

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace vr {

namespace {

constexpr double millisecondsPerSecond = 1000.0;
constexpr int fpsPrecision = 1;
constexpr int frameTimePrecision = 2;

} // namespace

Application::Application(ScenePreset preset, const std::filesystem::path& file)
    : window_(config::windowWidth, config::windowHeight, config::windowTitle.data()),
      context_(window_),
      device_(context_),
      renderer_(window_, context_, device_,
                preset == ScenePreset::Demo ? config::clearColor : config::estateClearColor,
                preset == ScenePreset::Instances),
      resources_(device_),
      materials_(device_, renderer_.materialDescriptorSetLayout())
{
    if (preset == ScenePreset::Gltf) {
        initializeGltf(file);
    } else if (preset == ScenePreset::Estate) {
        initializeEstateScene();
    } else if (preset == ScenePreset::Demo) {
        initializeDemoScene();
    }
    std::cout << "GPU: " << device_.properties().deviceName << " | MSAA: "
              << static_cast<uint32_t>(device_.msaaSamples()) << "x\n";
}

void Application::initializeGltf(const std::filesystem::path& file)
{
    const auto path = std::filesystem::canonical(std::filesystem::exists(file) ? file : runtimeFile(file.string()));
    const auto prefix = path.generic_string() + "#";
    auto asset = loadGltf(path);
    std::vector<const Material*> materials;
    for (const auto& source : asset.materials) {
        MaterialDescription d{source.params, {}};
        for (size_t i=0; i<SlotCount; ++i) {
            bool srgb = i == BaseColor || i == Emissive;
            if (const auto& t = source.textures[i]) {
                d.textures[i] = &resources_.uploadTexture(prefix + std::to_string(t->image),
                    asset.images.at(t->image), srgb, t->sampling);
            } else {
                const std::array<uint8_t,4> white{255,255,255,255}, flat{128,128,255,255};
                d.textures[i] = &resources_.uploadTexture(i==Normal ? "flat" : "white",
                    std::as_bytes(std::span(i==Normal ? flat : white)), srgb, {}, true);
                if (i==Normal) d.normalScale=0;
            }
        }
        materials.push_back(&materials_.getOrCreate(d));
    }
    glm::vec3 low(std::numeric_limits<float>::max()), high(-low);
    size_t draws=0, triangles=0;
    for (const auto& node : asset.nodes) {
        if (!node.mesh) continue;
        const Mesh& mesh = resources_.uploadMesh(prefix + std::to_string(*node.mesh), asset.meshes.at(*node.mesh));
        std::vector<const Material*> defaults;
        for (const auto& part : mesh.primitives()) {
            defaults.push_back(materials.at(part.material));
            for (unsigned k=0; k<8; ++k) {
                auto corner = glm::mix(part.low,part.high,glm::bvec3(k&1,k&2,k&4));
                glm::vec3 world(node.world * glm::vec4(corner,1));
                low = glm::min(low,world);
                high = glm::max(high,world);
            }
            ++draws;
            triangles += part.count/3;
        }
        scene_.addImported(mesh,std::move(defaults),node.world,node.name);
    }
    auto center = (low+high)*0.5f;
    float radius = glm::length(high-low)*0.5f;
    require(draws && radius > 0 && std::isfinite(radius), "Empty or invalid glTF scene");
    camera_.fit(center,radius);
    renderer_.fitLight(center,radius);
    std::cout << "glTF " << path << " nodes=" << asset.nodes.size() << " objects=" << scene_.objectCount()
              << " meshes=" << resources_.meshCount() << " primitives=" << draws << " triangles=" << triangles
              << " materials=" << materials_.size() << " textures=" << resources_.textureCount()
              << " generated normal/tangent primitives=" << asset.generatedNormals << "/" << asset.generatedTangents << '\n';
    importedNodes_ = std::move(asset.nodes);
}

Application::~Application() noexcept
{
    try {
        device_.waitIdle();
    } catch (const std::exception& error) {
        std::cerr << "Failed to wait for the device during Application destruction: "
                  << error.what() << '\n';
    }
}

void Application::runInstanceTest(uint32_t count, const std::filesystem::path& benchmarkOutput)
{
    require(count == 100 || count == 1000, "Unsupported instance count");
    const Mesh& mesh = resources_.loadMesh("assets/estate/palm.obj", ObjVertexColors::Read);
    const Material& material = materials_.getOrCreate(resources_.loadTexture("assets/estate/palm.jpg"));
    const std::array batch{RenderObject{.mesh = &mesh, .material = &material}};
    const uint32_t columns = count == 100 ? 10U : 40U;
    const uint32_t rows = count / columns;
    const float pitch = count == 100 ? 3.2F : 1.0F;
    std::vector<glm::mat4> models;
    models.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        const float x = (static_cast<float>(i % columns) - 0.5F * (columns - 1)) * pitch;
        const float y = (static_cast<float>(i / columns) - 0.5F * (rows - 1)) * pitch;
        const float scale = pitch * (0.15F + 0.005F * (i % 7));
        const Transform transform{
            .position = {x, y, 0.0F},
            .rotation = glm::angleAxis(glm::radians(static_cast<float>((i * 137) % 360)), glm::vec3{0, 0, 1}),
            .scale = glm::vec3{scale}};
        models.push_back(transform.matrix());
    }
    renderer_.prepareInstances(models);
    camera_.setHome({0, -12, 44}, {0, 0, 0});
    const glm::vec3 sun = glm::normalize(glm::vec3{-0.3F, -1.0F, 0.75F});
    constexpr uint32_t framesPerPath = 8;
    std::cout << "Instance test: palm grid=" << columns << 'x' << rows << " indices=" << mesh.indexCount()
              << " matrixBytes=" << models.size() * sizeof(glm::mat4) << '\n';
    const bool benchmark = !benchmarkOutput.empty();
    if (benchmark) renderer_.beginBenchmark();
    const auto frameCount = benchmark ? BenchmarkSchedule::frames : 2 * framesPerPath;
    for (uint32_t frame = 0; frame < frameCount; ++frame) {
        window_.pollEvents();
        require(!window_.shouldClose(), "Instance comparison interrupted");
        const bool instanced = benchmark ? BenchmarkSchedule::instanced(frame) : frame >= framesPerPath;
        const auto draws = renderer_.drawFrame(camera_, sun, ShadowMode::Off, batch, instanced ? count : 1U);
        if (!benchmark) {
            std::cout << "frame=" << frame + 1 << " path=" << (instanced ? "instanced" : "baseline")
                      << " main=" << draws.main << " shadow=" << draws.shadow
                      << " instances=" << draws.instances << '\n';
        }
        require(draws.main == (instanced ? 1U : count) && draws.shadow == 0 && draws.instances == count,
                "Instance comparison command count mismatch");
    }
    if (benchmark) renderer_.finishBenchmark(benchmarkOutput);
    else device_.waitIdle();
    std::cout << "Validation warnings: " << context_.validationWarningCount()
              << ", errors: " << context_.validationErrorCount() << '\n';
    require(context_.validationErrorCount() == 0, "Instance comparison validation failed");
}

void Application::initializeEstateScene()
{
    const auto addPart = [this](std::string_view meshPath, std::string_view texturePath,
                                const char* name, Transform transform = {}) {
        const Mesh& mesh = resources_.loadMesh(meshPath, ObjVertexColors::Read);
        const Texture& texture = resources_.loadTexture(texturePath);
        scene_.addObject(mesh, materials_.getOrCreate(texture), transform, name);
    };
    addPart("assets/estate/villa.obj", "assets/estate/villa.jpg", "villa-textured");
    addPart("assets/estate/villa-details.obj", "assets/estate/white.ppm", "villa-details");
    addPart("assets/estate/grounds.obj", "assets/estate/white.ppm", "estate-grounds");

    constexpr glm::vec3 palms[] = {{-12.0F, -7.5F, -0.02F}, {14.0F, -4.0F, -0.02F},
                                  {-13.0F, 8.5F, -0.02F}, {12.0F, 9.5F, -0.02F}};
    for (size_t index = 0; index < std::size(palms); ++index) {
        const float variation = static_cast<float>(index);
        addPart("assets/estate/palm.obj", "assets/estate/palm.jpg", "court-palm",
            {.position = palms[index],
             .rotation = glm::angleAxis(variation * 0.7F, glm::vec3{0.0F, 0.0F, 1.0F}),
             .scale = glm::vec3{0.90F + variation * 0.08F}});
    }
    for (int index = -5; index <= 5; ++index) {
        addPart("assets/estate/hedge.obj", "assets/estate/hedge.jpg", "garden-hedge",
            {.position = {static_cast<float>(index) * 1.95F, 11.8F, -0.02F}});
    }
    camera_.setHome({20.5F, -27.0F, 13.0F}, {0.0F, -0.9F, 2.4F});
    std::cout << "Coastal estate: objects=" << scene_.objectCount()
              << ", meshes=" << resources_.meshCount() << ", textures=" << resources_.textureCount()
              << ", materials=" << materials_.size() << '\n';
}

void Application::initializeDemoScene()
{
    scene_.clear();
    const Mesh& room = resources_.loadMesh(config::modelPath);
    const Mesh& quad = resources_.loadMesh(config::demoModelPath);
    const Texture& roomTexture = resources_.loadTexture(config::texturePath);
    const Texture& checkerTexture = resources_.loadTexture(config::demoTexturePath);
    const Material& roomMaterial = materials_.getOrCreate(roomTexture);
    const Material& checkerMaterial = materials_.getOrCreate(checkerTexture);

    animatedObject_ = scene_.addObject(room, roomMaterial,
        {.position = {-0.75F, 0.0F, 0.0F}, .scale = {0.45F, 0.45F, 0.45F}}, "room-primary");
    secondaryObject_ = scene_.addObject(room, checkerMaterial,
        {.position = {0.75F, 0.0F, 0.0F}, .scale = {0.45F, 0.45F, 0.45F}}, "room-checker");
    scene_.addObject(quad, roomMaterial,
        {.position = {0.0F, -0.9F, 0.15F}, .scale = {0.8F, 0.8F, 0.8F}}, "quad-primary");
    scene_.addObject(quad, checkerMaterial,
        {.position = {0.0F, 0.9F, 0.25F}, .scale = {0.6F, 0.6F, 0.6F}}, "quad-checker");
}

void Application::runSceneChecks()
{
    sceneTestCompletedStage_ = 0;
    sceneTestMeshCount_ = resources_.meshCount();
    sceneTestTextureCount_ = resources_.textureCount();
    sceneTestMaterialCount_ = materials_.size();
    const Mesh& firstMesh = resources_.loadMesh(config::modelPath);
    const Texture& firstTexture = resources_.loadTexture(config::texturePath);
    if (&firstMesh != &resources_.loadMesh(config::modelPath) ||
        &firstTexture != &resources_.loadTexture(config::texturePath) ||
        resources_.meshCount() != sceneTestMeshCount_ ||
        resources_.textureCount() != sceneTestTextureCount_) {
        throw std::logic_error("Scene test failed: resource cache did not reuse stable objects");
    }
    if (&materials_.getOrCreate(firstTexture) != &materials_.getOrCreate(firstTexture)) {
        throw std::logic_error("Scene test failed: material library did not reuse a material");
    }

    const Transform known{
        .position = {1.0F, 2.0F, 3.0F},
        .rotation = glm::angleAxis(glm::half_pi<float>(), glm::vec3{0.0F, 0.0F, 1.0F}),
        .scale = {2.0F, 3.0F, 4.0F},
    };
    const glm::vec3 transformed = glm::vec3(known.matrix() * glm::vec4{1.0F, 0.0F, 0.0F, 1.0F});
    const glm::vec3 difference = transformed - glm::vec3{1.0F, 4.0F, 3.0F};
    if (glm::dot(difference, difference) > 0.0001F) {
        throw std::logic_error("Scene test failed: Transform matrix is not T * R * S");
    }
    const Transform unitHalfTurn{.rotation = {0.0F, 1.0F, 0.0F, 0.0F}};
    const Transform largeHalfTurn{.rotation = {0.0F, 1.0e20F, 0.0F, 0.0F}};
    const glm::vec3 testPoint{0.0F, 1.0F, 0.0F};
    const glm::vec3 unitResult = glm::vec3(unitHalfTurn.matrix() * glm::vec4{testPoint, 1.0F});
    const glm::vec3 largeResult = glm::vec3(largeHalfTurn.matrix() * glm::vec4{testPoint, 1.0F});
    const glm::vec3 normalizationDifference = unitResult - largeResult;
    if (glm::dot(normalizationDifference, normalizationDifference) > 0.0001F) {
        throw std::logic_error("Scene test failed: large quaternion normalization changed rotation");
    }
    try {
        Transform{.scale = {1.0F, 0.0F, 1.0F}}.validate();
        throw std::logic_error("Scene test failed: invalid scale was accepted");
    } catch (const std::invalid_argument&) {
    }

    try {
        static_cast<void>(resources_.loadMesh("assets/models/scene-test-missing.obj"));
        throw std::logic_error("Scene test failed: missing resource was accepted");
    } catch (const std::runtime_error& error) {
        if (std::string_view{error.what()}.find("scene-test-missing.obj") == std::string_view::npos ||
            resources_.meshCount() != sceneTestMeshCount_) {
            throw;
        }
    }

    const Material& checkerMaterial = materials_.getOrCreate(
        resources_.loadTexture(config::demoTexturePath));
    const SceneObject* secondary = scene_.findObject(secondaryObject_);
    if (secondary == nullptr || secondary->material != &checkerMaterial || !secondary->visible) {
        throw std::logic_error("Scene test failed: initial secondary object state is incorrect");
    }
    verifySceneTestState(4, 4, "initial state");
}

void Application::verifySceneTestState(size_t expectedObjects, size_t expectedVisible,
                                       const char* stage)
{
    scene_.collectRenderObjects(renderObjects_);
    if (scene_.objectCount() != expectedObjects || renderObjects_.size() != expectedVisible) {
        throw std::logic_error(
            std::string{"Scene test failed at "} + stage + ": object or visible count mismatch");
    }
    if (resources_.meshCount() != sceneTestMeshCount_ ||
        resources_.textureCount() != sceneTestTextureCount_ ||
        materials_.size() != sceneTestMaterialCount_) {
        throw std::logic_error(
            std::string{"Scene test failed at "} + stage + ": resource count changed");
    }
}

void Application::completeSceneTestStage(uint32_t expectedPreviousStage,
                                         uint32_t completedStage, const char* stage)
{
    if (sceneTestCompletedStage_ != expectedPreviousStage) {
        throw std::logic_error(
            std::string{"Scene test executed stages out of order at "} + stage);
    }
    sceneTestCompletedStage_ = completedStage;
}

void Application::applySceneTestStep(uint32_t frameNumber)
{
    if (frameNumber == 30) {
        scene_.setVisible(secondaryObject_, false);
        const SceneObject* secondary = scene_.findObject(secondaryObject_);
        if (secondary == nullptr || secondary->visible) {
            throw std::logic_error("Scene test failed: hide did not update the target object");
        }
        verifySceneTestState(4, 3, "hide");
        completeSceneTestStage(0, 1, "hide");
    } else if (frameNumber == 45) {
        scene_.setVisible(secondaryObject_, true);
        const Texture& primaryTexture = resources_.loadTexture(config::texturePath);
        const Material& primaryMaterial = materials_.getOrCreate(primaryTexture);
        scene_.setMaterial(secondaryObject_, primaryMaterial);
        const SceneObject* secondary = scene_.findObject(secondaryObject_);
        if (secondary == nullptr || !secondary->visible || secondary->material != &primaryMaterial) {
            throw std::logic_error("Scene test failed: restore or material switch did not take effect");
        }
        verifySceneTestState(4, 4, "restore and material switch");
        completeSceneTestStage(1, 2, "restore and material switch");
    } else if (frameNumber == 60) {
        if (!scene_.removeObject(secondaryObject_) || scene_.removeObject(secondaryObject_)) {
            throw std::logic_error("Scene test failed: ObjectId removal semantics are incorrect");
        }
        if (scene_.findObject(secondaryObject_) != nullptr) {
            throw std::logic_error("Scene test failed: removed ObjectId still resolves");
        }
        verifySceneTestState(3, 3, "remove");
        completeSceneTestStage(2, 3, "remove");
    } else if (frameNumber == 75) {
        const Mesh& quad = resources_.loadMesh(config::demoModelPath);
        const Material& material = materials_.getOrCreate(resources_.loadTexture(config::demoTexturePath));
        std::vector<ObjectId> growthObjects;
        growthObjects.reserve(128);
        for (uint32_t index = 0; index < 128; ++index) {
            const ObjectId id = scene_.addObject(quad, material,
                {.position = {0.0F, 0.0F, -2.0F}}, "growth-check");
            scene_.setVisible(id, false);
            growthObjects.push_back(id);
        }
        lastGrowthObject_ = growthObjects.back();
        for (ObjectId id : growthObjects) {
            const SceneObject* object = scene_.findObject(id);
            if (object == nullptr || object->visible || object->mesh != &quad ||
                object->material != &material) {
                throw std::logic_error("Scene test failed: grown object state or ObjectId lookup is incorrect");
            }
        }
        if (scene_.findObject(animatedObject_) == nullptr) {
            throw std::logic_error("Scene test failed: growth invalidated an existing ObjectId");
        }
        verifySceneTestState(131, 3, "growth");
        completeSceneTestStage(3, 4, "growth");
    } else if (frameNumber == 90) {
        scene_.clear();
        if (scene_.findObject(animatedObject_) != nullptr ||
            scene_.findObject(secondaryObject_) != nullptr ||
            scene_.findObject(lastGrowthObject_) != nullptr) {
            throw std::logic_error("Scene test failed: clear left an ObjectId resolvable");
        }
        verifySceneTestState(0, 0, "clear");
        completeSceneTestStage(4, 5, "clear");
    } else if (frameNumber == 91) {
        const uint64_t previousHighWatermark = lastGrowthObject_.value;
        initializeDemoScene();
        if (animatedObject_.value <= previousHighWatermark ||
            secondaryObject_.value <= previousHighWatermark) {
            throw std::logic_error("Scene test failed: clear caused ObjectId reuse");
        }
        const Material& checkerMaterial = materials_.getOrCreate(
            resources_.loadTexture(config::demoTexturePath));
        const SceneObject* secondary = scene_.findObject(secondaryObject_);
        if (secondary == nullptr || secondary->material != &checkerMaterial || !secondary->visible) {
            throw std::logic_error("Scene test failed: restored scene state is incorrect");
        }
        verifySceneTestState(4, 4, "restore after clear");
        completeSceneTestStage(5, 6, "restore after clear");
    }
}

void Application::run(uint32_t maximumFrames, bool resizeSmokeTest, float maximumSeconds, bool sceneTest, bool sunTest,
                      bool shadowTest, bool debugTest, bool materialTest)
{
    using clock = std::chrono::steady_clock;
    auto previous = clock::now();
    auto titleUpdate = previous;
    uint32_t frameCounter = 0;
    double accumulatedMilliseconds = 0.0;
    float elapsedSeconds = 0.0F;
    uint32_t totalFrames = 0;
    // World-space surface-to-light directions, with equal elevation.
    const glm::vec3 frontSun = glm::normalize(glm::vec3{-0.3F, -1.0F, 0.75F});
    const glm::vec3 sideSun = glm::normalize(glm::vec3{1.0F, 0.3F, 0.75F});
    glm::vec3 toSun = frontSun;
    auto& settings = renderer_.settings;
    bool previousF2 = false;
    DrawCounts counts{};
#if VR_DEBUG_UI
    if (debugTest || (!maximumFrames && !maximumSeconds && !resizeSmokeTest))
        renderer_.startUI(window_, context_);

#endif
    ShadowMode mode = sunTest ? ShadowMode::Off : ShadowMode::Pcf;

    if (sceneTest) {
        runSceneChecks();
    }

    while (!window_.shouldClose()) {
        window_.pollEvents();
        const auto now = clock::now();
        const float deltaSeconds = std::chrono::duration<float>(now - previous).count();
        previous = now;
        elapsedSeconds += deltaSeconds;
        if (materialTest) {
            settings.view = totalFrames / 10;
            if (totalFrames % 10 == 0) std::cout << "Material view: " << viewNames[settings.view] << '\n';
        }
        if (debugTest) {
            settings.view = (totalFrames / 20) % 9;
            // Compare hard, wide PCF and high bias after the nine baseline views.
            if (totalFrames == 180) mode = ShadowMode::Hard;
            if (totalFrames == 185) { mode = ShadowMode::Pcf; settings.radius = 3; }
            if (totalFrames == 190) settings.bias = 0.005F;
            if (totalFrames == 195) settings = {};
#if VR_DEBUG_UI
            renderer_.ui.testToggle(totalFrames);
#endif
            if (totalFrames % 20 == 0) std::cout << "View: " << viewNames[settings.view] << '\n';
        }
#if VR_DEBUG_UI
        renderer_.ui.update(deltaSeconds, {counts.main, counts.shadow, counts.instances,
            scene_.objectCount(), renderObjects_.size(), resources_.meshCount(), resources_.textureCount(),
            materials_.size()}, camera_, toSun, mode, settings);
#endif
        if (shadowTest) {
            constexpr std::array modes{ShadowMode::Off, ShadowMode::Hard, ShadowMode::Pcf,
                                       ShadowMode::Depth, ShadowMode::Pcf};
            if (totalFrames == 100) {
                camera_.setHome({13.0F, -13.0F, 8.0F}, {6.5F, -4.5F, 0.8F});
            }
            const auto step = (totalFrames / 20) % modes.size();
            mode = modes[step];
            toSun = step == 4 ? frontSun : sideSun;
            if (totalFrames % 20 == 0) {
                std::cout << "Shadow test: loop=" << totalFrames + 1 << " mode=" << static_cast<uint32_t>(mode)
                          << " sun=" << (step == 4 ? 1 : 2) << " view=" << (totalFrames < 100 ? "home" : "deck") << '\n';
            }
        } else if (sunTest) {
            // Keep the initial R pose and change only the light for paired captures.
            toSun = totalFrames < 30 ? frontSun : sideSun;
            if (totalFrames == 0 || totalFrames == 30) {
                std::cout << "Sun test: loop=" << totalFrames + 1 << " direction="
                          << toSun.x << ',' << toSun.y << ',' << toSun.z << '\n';
            }
        } else if (!debugTest && !materialTest) {
            camera_.update(window_, deltaSeconds);
            if (window_.keyDown(GLFW_KEY_1)) toSun = frontSun;
            if (window_.keyDown(GLFW_KEY_2)) toSun = sideSun;
            const bool cycle = window_.keyDown(GLFW_KEY_F2);
            if (cycle && !previousF2) settings.view = (settings.view + 1) % std::size(viewNames);
            previousF2 = cycle;
            if (window_.keyDown(GLFW_KEY_F3) || window_.keyDown(GLFW_KEY_3) ||
                window_.keyDown(GLFW_KEY_4) || window_.keyDown(GLFW_KEY_5)) settings.view = 0;
            if (window_.keyDown(GLFW_KEY_3)) mode = ShadowMode::Off;
            if (window_.keyDown(GLFW_KEY_4)) mode = ShadowMode::Hard;
            if (window_.keyDown(GLFW_KEY_5)) mode = ShadowMode::Pcf;
            if (window_.keyDown(GLFW_KEY_6)) settings.view = 5;
        }
        if (sceneTest) {
            applySceneTestStep(totalFrames + 1);
        }
        if (const SceneObject* animated = scene_.findObject(animatedObject_)) {
            Transform transform = animated->transform;
            transform.rotation = glm::angleAxis(
                elapsedSeconds * glm::radians(config::modelRotationDegreesPerSecond),
                glm::vec3{0.0F, 0.0F, 1.0F});
            scene_.setTransform(animatedObject_, transform);
        }
        scene_.collectRenderObjects(renderObjects_);
        auto transparent = std::stable_partition(renderObjects_.begin(), renderObjects_.end(),
            [](const RenderObject& o){ return o.material->description().alphaMode != AlphaMode::Blend; });
        const auto forward = camera_.forward();
        std::stable_sort(transparent, renderObjects_.end(), [forward](const RenderObject& a, const RenderObject& b) {
            return glm::dot(a.center, forward) > glm::dot(b.center, forward);
        });
        counts = renderer_.drawFrame(camera_, toSun, mode, renderObjects_);

        ++totalFrames;
        if (resizeSmokeTest && totalFrames == config::smokeResize1Frame) {
            window_.setSize(config::smokeResize1[0], config::smokeResize1[1]);
        } else if (resizeSmokeTest && totalFrames == config::smokeResize2Frame) {
            window_.setSize(config::smokeResize2[0], config::smokeResize2[1]);
        }
        if (maximumFrames != 0 && totalFrames >= maximumFrames) {
            window_.requestClose();
        }
        if (maximumSeconds > 0.0F && elapsedSeconds >= maximumSeconds) {
            window_.requestClose();
        }

        ++frameCounter;
        accumulatedMilliseconds += static_cast<double>(deltaSeconds) * millisecondsPerSecond;
        if (std::chrono::duration<float>(now - titleUpdate).count() >= config::fpsUpdateSeconds) {
            const double fps = millisecondsPerSecond * frameCounter / accumulatedMilliseconds;
            const double frameMs = accumulatedMilliseconds / frameCounter;
            std::ostringstream title;
            title << config::windowTitle << " | " << std::fixed << std::setprecision(fpsPrecision) << fps
                  << " FPS | " << std::setprecision(frameTimePrecision) << frameMs << " ms";
            constexpr const char* algorithms[] = {"Off", "Hard", "PCF", "Depth"};
            title << " | " << viewNames[mode == ShadowMode::Depth ? 5 : settings.view]
                  << " | " << algorithms[static_cast<unsigned>(mode)];
            window_.setTitle(title.str());
            frameCounter = 0;
            accumulatedMilliseconds = 0.0;
            titleUpdate = now;
        }
    }
    device_.waitIdle();
    if (materialTest && totalFrames != 160) throw std::runtime_error("Incomplete material test");
    if (debugTest && totalFrames != 200) throw std::runtime_error("Incomplete debug view test");
    if (shadowTest && totalFrames != 200) {
        throw std::runtime_error("Shadow test stopped before both views completed");
    }
    if (sceneTest) {
        if (sceneTestCompletedStage_ != 6) {
            throw std::logic_error(
                "Scene test ended before all scheduled stages completed; completed stage " +
                std::to_string(sceneTestCompletedStage_));
        }
        verifySceneTestState(4, 4, "final state");
        std::cout << "Scene test: objects=" << scene_.objectCount()
                  << ", visible=" << renderObjects_.size()
                  << ", meshes=" << resources_.meshCount()
                  << ", textures=" << resources_.textureCount()
                  << ", materials=" << materials_.size()
                  << ", frame descriptor sets=" << renderer_.frameDescriptorCount()
                  << ", material descriptor sets=" << materials_.size()
                  << ", swapchain images=" << renderer_.swapchainImageCount() << '\n';
    }
    std::cout << "Validation warnings: " << context_.validationWarningCount()
              << ", errors: " << context_.validationErrorCount() << '\n';
    if (context_.validationErrorCount() != 0) {
        throw std::runtime_error("Vulkan validation reported errors");
    }
}

} // namespace vr
