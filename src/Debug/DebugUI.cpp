#include "Debug/DebugUI.hpp"
#include "Core/Swapchain.hpp"
#include "Core/VulkanContext.hpp"
#include "Core/VulkanDevice.hpp"
#include "Core/Window.hpp"
#include "Scene/Camera.hpp"
#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_vulkan.h>
#include <glm/geometric.hpp>
#include <algorithm>

namespace vr {
void DebugOverlay::init(const VulkanContext& context, VulkanDevice& device,
                        const Swapchain& chain, vk::Format depth)
{
    color_ = static_cast<VkFormat>(chain.format());
    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = VK_API_VERSION_1_3;
    info.Instance = *context.instance();
    info.PhysicalDevice = *device.physical();
    info.Device = *device.logical();
    info.QueueFamily = device.queueFamilies().graphicsPresent;
    info.Queue = *device.graphicsQueue();
    info.DescriptorPoolSize = 32;
    info.MinImageCount = 2;
    // Backend vertex/index buffers rotate independently from acquired image indices.
    info.ImageCount = std::max({2U, kFramesInFlight, static_cast<unsigned>(chain.imageCount())});
    info.UseDynamicRendering = true;
    auto& pipeline = info.PipelineInfoMain;
    pipeline.MSAASamples = static_cast<VkSampleCountFlagBits>(device.msaaSamples());
    auto& rendering = pipeline.PipelineRenderingCreateInfo;
    rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &color_;
    rendering.depthAttachmentFormat = static_cast<VkFormat>(depth);
    info.CheckVkResultFn = [](VkResult r) { require(r >= 0, "ImGui Vulkan operation failed"); };
    ready_ = ImGui_ImplVulkan_Init(&info);
    require(ready_, "ImGui Vulkan initialization failed");
}

void DebugOverlay::shutdown()
{
    if (ImGui::GetIO().BackendRendererUserData) ImGui_ImplVulkan_Shutdown();
    ready_ = false;
}

void DebugOverlay::draw(vk::CommandBuffer cmd)
{
    if (ready_ && ImGui::GetDrawData() && ImGui::GetDrawData()->CmdListsCount)
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);
}

void DebugUI::init(Window& window, const VulkanContext& context, VulkanDevice& device,
                   const Swapchain& chain, vk::Format depth)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    window_ = &window;
    context_ = &context;
    device_ = &device;
    chain_ = &chain;
    depth_ = depth;
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().WindowRounding = 6;
    require(ImGui_ImplGlfw_InitForVulkan(window.handle(), true), "ImGui GLFW initialization failed");
    rebuild();
}

void DebugUI::rebuild()
{
    if (!context_) return;
    overlay.shutdown();
    overlay.init(*context_, *device_, *chain_, depth_);
}

DebugUI::~DebugUI()
{
    if (!context_) return;
    overlay.shutdown();
    if (ImGui::GetIO().BackendPlatformUserData) ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void DebugUI::testToggle(unsigned frame)
{
    // Exercise the same edge-triggered shortcut as the GLFW backend.
    if (frame == 0 || frame == 180 || frame == 195) ImGui::GetIO().AddKeyEvent(ImGuiKey_F1, true);
    if (frame == 1 || frame == 181 || frame == 196) ImGui::GetIO().AddKeyEvent(ImGuiKey_F1, false);
    if (frame == 10 || frame == 198) require(visible_, "F1 did not open panel");
    if (frame == 184) require(!visible_, "F1 did not close panel");
}

void DebugUI::update(float dt, DebugStats s, Camera& camera, glm::vec3& sun,
                     ShadowMode& mode, DebugSettings& settings)
{
    if (!context_) return;
    history_[cursor_] = dt * 1000;
    cursor_ = (cursor_ + 1) % history_.size();
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    if (ImGui::IsKeyPressed(ImGuiKey_F1, false)) visible_ = !visible_;
    if (visible_) {
        ImGui::SetNextWindowPos({16, 16}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({368, 580}, ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Renderer | F1", &visible_)) {
            constexpr auto open = ImGuiTreeNodeFlags_DefaultOpen;
            if (ImGui::CollapsingHeader("Performance", open)) {
                ImGui::Text("%.1f FPS   %.2f ms (loop)", ImGui::GetIO().Framerate, dt * 1000);
                ImGui::PlotLines("##ms", history_.data(), 120, cursor_, nullptr, 0, FLT_MAX, {-1, 46});
                ImGui::Text("Main %u   Shadow %u   Instances %u", s.main, s.shadow, s.instances);
            }
            if (ImGui::CollapsingHeader("Debug View", open)) {
                ImGui::Combo("F2", &settings.view, viewNames, IM_ARRAYSIZE(viewNames));
                if (ImGui::Button("Final (F3)")) settings.view = 0;
            }
            if (ImGui::CollapsingHeader("Lighting", open)) {
                auto v = sun;
                if (ImGui::SliderFloat3("To sun", &v.x, -1, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp)
                    && v.x*v.x + v.y*v.y > 0.000001F) sun = glm::normalize(v);
                ImGui::SliderFloat("Ambient", &settings.ambient, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                ImGui::SliderFloat("Direct", &settings.direct, 0, 2, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            }
            if (ImGui::CollapsingHeader("Shadow | 2048 x 2048", open)) {
                int algorithm = static_cast<int>(mode);
                if (ImGui::Combo("Algorithm", &algorithm, "Off\0Hard\0PCF\0"))
                    mode = static_cast<ShadowMode>(algorithm);
                ImGui::SliderFloat("Bias", &settings.bias, 0, 0.005F, "%.6f", ImGuiSliderFlags_AlwaysClamp);
                ImGui::SliderInt("Radius", &settings.radius, 0, 3, "%d", ImGuiSliderFlags_AlwaysClamp);
            }
            if (ImGui::Button("Restore defaults")) {
                settings = {};
                mode = ShadowMode::Pcf;
                sun = glm::normalize(glm::vec3{-0.3F, -1, 0.75F});
            }
            if (ImGui::CollapsingHeader("Renderer")) {
                ImGui::TextUnformatted(device_->properties().deviceName.data());
                ImGui::Text("%u x %u   MSAA %ux   Frames %u", chain_->extent().width,
                    chain_->extent().height, static_cast<unsigned>(device_->msaaSamples()), kFramesInFlight);
            }
            if (ImGui::CollapsingHeader("Scene")) {
                ImGui::Text("Objects %zu   Visible %zu", s.objects, s.visible);
                ImGui::Text("Meshes %zu   Textures %zu   Materials %zu", s.meshes, s.textures, s.materials);
            }
            if (ImGui::CollapsingHeader("Camera")) {
                const auto p = camera.position(), f = camera.forward();
                ImGui::Text("Position %.2f %.2f %.2f", p.x,p.y,p.z);
                ImGui::Text("Forward %.2f %.2f %.2f", f.x,f.y,f.z);
                ImGui::Text("FOV %.1f", config::cameraFieldOfViewDegrees);
                if (ImGui::Button("Reset camera")) camera.reset();
            }
            if (ImGui::CollapsingHeader("Validation"))
                ImGui::Text("%s   Warnings %u   Errors %u", context_->validationEnabled() ? "Enabled" : "Disabled",
                            context_->validationWarningCount(), context_->validationErrorCount());
        }
        ImGui::End();
    }
    // A combo can own the interaction without requesting keyboard navigation.
    const bool popup = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
    ImGui::Render();
    window_->captureInput(visible_ && (popup || ImGui::GetIO().WantCaptureKeyboard),
                          visible_ && ImGui::GetIO().WantCaptureMouse);
}
}
