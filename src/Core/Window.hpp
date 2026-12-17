#pragma once

#include "Core/VulkanCommon.hpp"

#include <glm/vec2.hpp>

#include <string>
#include <utility>

namespace vr {

class Window {
public:
    Window(uint32_t width, uint32_t height, const char* title);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    [[nodiscard]] GLFWwindow* handle() const noexcept { return window_; }
    [[nodiscard]] bool shouldClose() const noexcept;
    [[nodiscard]] bool keyDown(int key) const noexcept;
    [[nodiscard]] bool mouseButtonDown(int button) const noexcept;
    [[nodiscard]] std::pair<int, int> framebufferSize() const noexcept;
    [[nodiscard]] bool consumeFramebufferResized() noexcept;
    [[nodiscard]] glm::dvec2 consumeMouseDelta();

    void captureInput(bool keyboard, bool mouse) { blockKeys_ = keyboard; blockMouse_ = mouse; }
    void pollEvents() const noexcept;
    void waitEvents() const noexcept;
    void requestClose() noexcept;
    void setTitle(const std::string& title) const;
    void setSize(int width, int height) const;

private:
    static void framebufferResizeCallback(GLFWwindow* window, int width, int height);

    GLFWwindow* window_ = nullptr;
    bool framebufferResized_ = false;
    bool blockKeys_ = false, blockMouse_ = false;
    bool mouseCaptured_ = false;
    bool firstMouseSample_ = true;
    glm::dvec2 lastMousePosition_{0.0, 0.0};
};

} // namespace vr
