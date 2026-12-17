cmake_minimum_required(VERSION 3.29)

project(VulkanRenderer VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

find_package(Vulkan 1.3 REQUIRED COMPONENTS glslc)

set(VR_WINDOW_TITLE "Vulkan Renderer" CACHE STRING "Initial window title")
set(VR_WINDOW_WIDTH 1600 CACHE STRING "Initial window width")
set(VR_WINDOW_HEIGHT 1200 CACHE STRING "Initial window height")
set(VR_FRAMES_IN_FLIGHT 2 CACHE STRING "Maximum frames in flight")
set(VR_MODEL_FILE "demo_pyramid.obj" CACHE STRING "Model filename under assets/models")
set(VR_TEXTURE_FILE "demo_teal.ppm" CACHE STRING "Texture filename under assets/textures")
set(VR_DEMO_MODEL_FILE "demo_quad.obj" CACHE STRING "Demo model filename under assets/models")
set(VR_DEMO_TEXTURE_FILE "demo_checker.ppm" CACHE STRING "Demo texture filename under assets/textures")
set(VR_INSTANCE_VERTEX_SHADER "instance_mesh.vert" CACHE STRING "Instance test vertex shader")
set(VR_INSTANCE_FRAGMENT_SHADER "instance_mesh.frag" CACHE STRING "Instance test fragment shader")
set(VR_SHADOW_FRAGMENT_SHADER "shadow.frag" CACHE STRING "Light depth mask shader")
set(VR_SHADOW_SHADER "shadow.vert" CACHE STRING "Light depth vertex shader")
set(VR_DEBUG_VERTEX_SHADER "depth_debug.vert" CACHE STRING "Depth preview vertex shader")
set(VR_DEBUG_FRAGMENT_SHADER "depth_debug.frag" CACHE STRING "Depth preview fragment shader")
set(VR_VERTEX_SHADER "textured_mesh.vert" CACHE STRING "Vertex shader filename under shaders")
set(VR_FRAGMENT_SHADER "textured_mesh.frag" CACHE STRING "Fragment shader filename under shaders")

set(VR_CAMERA_POSITION_X 2.0 CACHE STRING "Initial camera X position")
set(VR_CAMERA_POSITION_Y 2.0 CACHE STRING "Initial camera Y position")
set(VR_CAMERA_POSITION_Z 2.0 CACHE STRING "Initial camera Z position")
set(VR_CAMERA_YAW_DEGREES -135.0 CACHE STRING "Initial camera yaw")
set(VR_CAMERA_PITCH_DEGREES -35.0 CACHE STRING "Initial camera pitch")
set(VR_CAMERA_MOVE_SPEED 2.5 CACHE STRING "Camera movement speed")
set(VR_CAMERA_SPRINT_MULTIPLIER 4.0 CACHE STRING "Camera sprint multiplier")
set(VR_CAMERA_MOUSE_SENSITIVITY 0.10 CACHE STRING "Camera mouse sensitivity")
set(VR_CAMERA_MAX_PITCH_DEGREES 89.0 CACHE STRING "Camera pitch limit")
set(VR_CAMERA_FIELD_OF_VIEW_DEGREES 45.0 CACHE STRING "Camera vertical field of view")
set(VR_CAMERA_NEAR_PLANE 0.1 CACHE STRING "Camera near clipping plane")
set(VR_CAMERA_FAR_PLANE 100.0 CACHE STRING "Camera far clipping plane")
set(VR_MODEL_ROTATION_DEGREES_PER_SECOND 20.0 CACHE STRING "Demo model rotation speed")
set(VR_MIN_SAMPLE_SHADING 0.2 CACHE STRING "Minimum fraction of samples shaded when MSAA is active")

set(VR_CLEAR_COLOR_R 0.02 CACHE STRING "Clear color red channel")
set(VR_CLEAR_COLOR_G 0.025 CACHE STRING "Clear color green channel")
set(VR_CLEAR_COLOR_B 0.04 CACHE STRING "Clear color blue channel")
set(VR_CLEAR_COLOR_A 1.0 CACHE STRING "Clear color alpha channel")
set(VR_ESTATE_CLEAR_COLOR_R 0.28 CACHE STRING "Estate sky clear color red channel")
set(VR_ESTATE_CLEAR_COLOR_G 0.46 CACHE STRING "Estate sky clear color green channel")
set(VR_ESTATE_CLEAR_COLOR_B 0.61 CACHE STRING "Estate sky clear color blue channel")
set(VR_SMOKE_TEST_FRAMES 180 CACHE STRING "Automated smoke test frame count")
set(VR_SMOKE_RESIZE1_FRAME 30 CACHE STRING "Frame that triggers the first smoke-test resize")
set(VR_SMOKE_RESIZE1_WIDTH 1280 CACHE STRING "First smoke-test resize width")
set(VR_SMOKE_RESIZE1_HEIGHT 720 CACHE STRING "First smoke-test resize height")
set(VR_SMOKE_RESIZE2_FRAME 90 CACHE STRING "Frame that triggers the second smoke-test resize")
set(VR_SMOKE_RESIZE2_WIDTH 1024 CACHE STRING "Second smoke-test resize width")
set(VR_SMOKE_RESIZE2_HEIGHT 768 CACHE STRING "Second smoke-test resize height")
set(VR_VALIDATION_TEST_SECONDS 60.0 CACHE STRING "Validation stability test duration")
set(VR_FPS_UPDATE_SECONDS 1.0 CACHE STRING "Window-title FPS update interval")

set(MODEL_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/${VR_MODEL_FILE}")
set(TEXTURE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/assets/textures/${VR_TEXTURE_FILE}")
set(DEMO_MODEL_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/${VR_DEMO_MODEL_FILE}")
set(DEMO_TEXTURE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/assets/textures/${VR_DEMO_TEXTURE_FILE}")
set(VERTEX_SHADER_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${VR_VERTEX_SHADER}")
set(FRAGMENT_SHADER_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${VR_FRAGMENT_SHADER}")
set(ESTATE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/estate")
set(ESTATE_FILES villa.obj villa.jpg villa-details.obj grounds.obj white.ppm
    palm.obj palm.jpg hedge.obj hedge.jpg LICENSE.txt)
list(TRANSFORM ESTATE_FILES PREPEND "${ESTATE_DIR}/")
foreach(ESTATE_FILE IN LISTS ESTATE_FILES)
    if(NOT EXISTS "${ESTATE_FILE}")
        message(FATAL_ERROR "Required estate asset does not exist: ${ESTATE_FILE}")
    endif()
endforeach()
foreach(REQUIRED_FILE MODEL_SOURCE TEXTURE_SOURCE DEMO_MODEL_SOURCE DEMO_TEXTURE_SOURCE VERTEX_SHADER_SOURCE FRAGMENT_SHADER_SOURCE)
    if(NOT EXISTS "${${REQUIRED_FILE}}")
        message(FATAL_ERROR "Required project file does not exist: ${${REQUIRED_FILE}}")
    endif()
endforeach()

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/RendererConfig.hpp.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/RendererConfig.hpp"
    @ONLY
)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(deps/glfw)

add_library(VulkanRendererGlm INTERFACE)
add_library(glm::glm ALIAS VulkanRendererGlm)
target_include_directories(VulkanRendererGlm SYSTEM INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/deps/glm"
)

# Pinned sources keep fastgltf's configure step offline.
foreach(lib simdjson simdutf)
    add_library(${lib} STATIC deps/${lib}/${lib}.cpp)
    add_library(${lib}::${lib} ALIAS ${lib})
    target_compile_features(${lib} PUBLIC cxx_std_17)
    target_include_directories(${lib} SYSTEM PUBLIC deps/${lib})
endforeach()
if(MINGW)
    # Avoid wide-vector ABI faults in unoptimized MinGW builds.
    target_compile_definitions(simdjson PUBLIC SIMDJSON_IMPLEMENTATION_ICELAKE=0 SIMDJSON_IMPLEMENTATION_HASWELL=0)
    target_compile_definitions(simdutf PUBLIC SIMDUTF_IMPLEMENTATION_ICELAKE=0 SIMDUTF_IMPLEMENTATION_HASWELL=0)
endif()
set(FASTGLTF_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(deps/fastgltf)
add_library(mikktspace STATIC deps/mikktspace/mikktspace.c)
target_include_directories(mikktspace SYSTEM PUBLIC deps/mikktspace)

set(RENDERER_SOURCES
    src/main.cpp
    src/Application.cpp
    src/Core/Window.cpp
    src/Core/VulkanContext.cpp
    src/Core/VulkanDevice.cpp
    src/Core/Swapchain.cpp
    src/Core/FrameContext.cpp
    src/Core/RuntimePaths.cpp
    src/Resource/MemoryAllocator.cpp
    src/Resource/Buffer.cpp
    src/Resource/Image.cpp
    src/Resource/ImageView.cpp
    src/Resource/Texture.cpp
    src/Resource/Mesh.cpp
    src/Resource/GltfLoader.cpp
    src/Resource/ResourceCache.cpp
    src/Render/Pipeline.cpp
    src/Render/Material.cpp
    src/Render/MaterialLibrary.cpp
    src/Render/Renderer.cpp
    src/Render/InstanceBenchmark.cpp
    src/Scene/Camera.cpp
    src/Scene/Transform.cpp
    src/Scene/Scene.cpp
)

set(VR_ENABLE_DEBUG_UI AUTO CACHE STRING "Dear ImGui: AUTO (Debug only), ON or OFF")
set_property(CACHE VR_ENABLE_DEBUG_UI PROPERTY STRINGS AUTO ON OFF)
set(ui_enabled "${VR_ENABLE_DEBUG_UI}")
if(VR_ENABLE_DEBUG_UI STREQUAL "AUTO")
    set(ui_enabled "$<CONFIG:Debug>")
endif()
add_library(debug_imgui STATIC EXCLUDE_FROM_ALL
    deps/imgui/imgui.cpp deps/imgui/imgui_draw.cpp deps/imgui/imgui_tables.cpp
    deps/imgui/imgui_widgets.cpp deps/imgui/backends/imgui_impl_glfw.cpp
    deps/imgui/backends/imgui_impl_vulkan.cpp)
target_include_directories(debug_imgui SYSTEM PUBLIC deps/imgui)
target_link_libraries(debug_imgui PUBLIC Vulkan::Vulkan glfw)
list(APPEND RENDERER_SOURCES "$<$<BOOL:${ui_enabled}>:src/Debug/DebugUI.cpp>")
add_executable(VulkanRenderer ${RENDERER_SOURCES})
target_link_libraries(VulkanRenderer PRIVATE "$<$<BOOL:${ui_enabled}>:debug_imgui>")
target_compile_definitions(VulkanRenderer PRIVATE VR_DEBUG_UI=$<BOOL:${ui_enabled}>)
set_target_properties(VulkanRenderer PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_compile_definitions(VulkanRenderer PRIVATE
    VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1
    VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS=1
    VULKAN_HPP_NO_STRUCT_CONSTRUCTORS=1
)
target_include_directories(VulkanRenderer PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
target_include_directories(VulkanRenderer SYSTEM PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/deps/stb"
    "${CMAKE_CURRENT_SOURCE_DIR}/deps/tinyobjloader"
)
target_link_libraries(VulkanRenderer PRIVATE Vulkan::Vulkan glfw glm::glm fastgltf::fastgltf mikktspace)
if(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # Keep GCC runtimes independent of other toolchains on the desktop PATH.
    target_link_options(VulkanRenderer PRIVATE -static)
endif()
target_compile_options(VulkanRenderer PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall;-Wextra;-Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4;/permissive->
)

set(SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated-shaders")
set(VERTEX_SHADER_OUTPUT "${SHADER_OUTPUT_DIR}/${VR_VERTEX_SHADER}.spv")
set(FRAGMENT_SHADER_OUTPUT "${SHADER_OUTPUT_DIR}/${VR_FRAGMENT_SHADER}.spv")
set(SHADER_OUTPUTS "${VERTEX_SHADER_OUTPUT}" "${FRAGMENT_SHADER_OUTPUT}")
foreach(STAGE SHADOW SHADOW_FRAGMENT DEBUG_VERTEX DEBUG_FRAGMENT INSTANCE_VERTEX INSTANCE_FRAGMENT)
    set(${STAGE}_SHADER_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${VR_${STAGE}_SHADER}")
    set(${STAGE}_SHADER_OUTPUT "${SHADER_OUTPUT_DIR}/${VR_${STAGE}_SHADER}.spv")
    list(APPEND SHADER_OUTPUTS "${${STAGE}_SHADER_OUTPUT}")
endforeach()
foreach(STAGE VERTEX FRAGMENT SHADOW SHADOW_FRAGMENT DEBUG_VERTEX DEBUG_FRAGMENT INSTANCE_VERTEX INSTANCE_FRAGMENT)
    set(SHADER_INCLUDES "")
    if(STAGE STREQUAL "FRAGMENT" OR STAGE STREQUAL "SHADOW_FRAGMENT")
        set(SHADER_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/shaders/material.glsl")
    endif()
    add_custom_command(
        OUTPUT "${${STAGE}_SHADER_OUTPUT}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${SHADER_OUTPUT_DIR}"
        # Use OpKill for discard without requiring shaderDemoteToHelperInvocation.
        COMMAND Vulkan::glslc --target-env=vulkan1.3 --target-spv=spv1.5 -O
            "${${STAGE}_SHADER_SOURCE}" -o "${${STAGE}_SHADER_OUTPUT}"
        DEPENDS "${${STAGE}_SHADER_SOURCE}" ${SHADER_INCLUDES}
        COMMENT "Compiling GLSL shader ${${STAGE}_SHADER_SOURCE}"
        VERBATIM
    )
endforeach()

add_custom_target(VulkanRendererRuntime ALL
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/gltf" "$<TARGET_FILE_DIR:VulkanRenderer>/assets/gltf"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "$<TARGET_FILE_DIR:VulkanRenderer>/assets/models"
        "$<TARGET_FILE_DIR:VulkanRenderer>/assets/textures"
        "$<TARGET_FILE_DIR:VulkanRenderer>/assets/estate"
        "$<TARGET_FILE_DIR:VulkanRenderer>/shaders"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        ${ESTATE_FILES} "$<TARGET_FILE_DIR:VulkanRenderer>/assets/estate"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${MODEL_SOURCE}"
        "$<TARGET_FILE_DIR:VulkanRenderer>/assets/models/${VR_MODEL_FILE}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${TEXTURE_SOURCE}"
        "$<TARGET_FILE_DIR:VulkanRenderer>/assets/textures/${VR_TEXTURE_FILE}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${DEMO_MODEL_SOURCE}"
        "$<TARGET_FILE_DIR:VulkanRenderer>/assets/models/${VR_DEMO_MODEL_FILE}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${DEMO_TEXTURE_SOURCE}"
        "$<TARGET_FILE_DIR:VulkanRenderer>/assets/textures/${VR_DEMO_TEXTURE_FILE}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        ${SHADER_OUTPUTS} "$<TARGET_FILE_DIR:VulkanRenderer>/shaders"
    DEPENDS
        ${ESTATE_FILES}
        ${SHADER_OUTPUTS}
        "${MODEL_SOURCE}"
        "${TEXTURE_SOURCE}"
        "${DEMO_MODEL_SOURCE}"
        "${DEMO_TEXTURE_SOURCE}"
    COMMENT "Deploying renderer assets beside the executable"
    VERBATIM
)
add_dependencies(VulkanRenderer VulkanRendererRuntime)
