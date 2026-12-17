#include "Core/Window.hpp"

namespace vr {

Window::Window(uint32_t width, uint32_t height, const char* title)
{
    require(glfwInit() == GLFW_TRUE, "Failed to initialize GLFW");
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    window_ = glfwCreateWindow(static_cast<int>(width), static_cast<int>(height), title, nullptr, nullptr);
    if (!window_) {
        glfwTerminate();
        throw std::runtime_error("Failed to create GLFW window");
    }
    glfwSetWindowUserPointer(window_, this);
    glfwSetFramebufferSizeCallback(window_, framebufferResizeCallback);
}

Window::~Window()
{
    if (window_) {
        glfwDestroyWindow(window_);
    }
    glfwTerminate();
}

bool Window::shouldClose() const noexcept { return glfwWindowShouldClose(window_) == GLFW_TRUE; }
bool Window::keyDown(int key) const noexcept { return !blockKeys_ && glfwGetKey(window_, key) == GLFW_PRESS; }
bool Window::mouseButtonDown(int button) const noexcept { return glfwGetMouseButton(window_, button) == GLFW_PRESS; }

std::pair<int, int> Window::framebufferSize() const noexcept
{
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window_, &width, &height);
    return {width, height};
}

bool Window::consumeFramebufferResized() noexcept
{
    return std::exchange(framebufferResized_, false);
}

glm::dvec2 Window::consumeMouseDelta()
{
    const bool wantsCapture = !blockMouse_ && mouseButtonDown(GLFW_MOUSE_BUTTON_RIGHT);
    if (wantsCapture != mouseCaptured_) {
        mouseCaptured_ = wantsCapture;
        firstMouseSample_ = true;
        glfwSetInputMode(window_, GLFW_CURSOR, mouseCaptured_ ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    }
    if (!mouseCaptured_) {
        return {0.0, 0.0};
    }

    glm::dvec2 current{};
    glfwGetCursorPos(window_, &current.x, &current.y);
    if (firstMouseSample_) {
        firstMouseSample_ = false;
        lastMousePosition_ = current;
        return {0.0, 0.0};
    }
    const glm::dvec2 delta = current - lastMousePosition_;
    lastMousePosition_ = current;
    return delta;
}

void Window::pollEvents() const noexcept { glfwPollEvents(); }
void Window::waitEvents() const noexcept { glfwWaitEvents(); }
void Window::requestClose() noexcept { glfwSetWindowShouldClose(window_, GLFW_TRUE); }
void Window::setTitle(const std::string& title) const { glfwSetWindowTitle(window_, title.c_str()); }
void Window::setSize(int width, int height) const { glfwSetWindowSize(window_, width, height); }

void Window::framebufferResizeCallback(GLFWwindow* window, int, int)
{
    auto* owner = static_cast<Window*>(glfwGetWindowUserPointer(window));
    if (owner) {
        owner->framebufferResized_ = true;
    }
}

} // namespace vr
