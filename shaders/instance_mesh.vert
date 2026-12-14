#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec2 inTexCoord;
layout(location = 3) in vec3 inNormal;
// Binding 1 advances once per instance, starting at firstInstance.
layout(location = 4) in mat4 model;

layout(set = 0, binding = 0) uniform CameraBuffer {
    mat4 view;
    mat4 proj;
    vec4 toSun;
} camera;

layout(location = 0) out vec3 fragColor;
layout(location = 1) out vec2 fragTexCoord;
layout(location = 2) out vec3 worldNormal;

void main() {
    gl_Position = camera.proj * camera.view * (model * vec4(inPosition, 1.0));
    worldNormal = normalize(transpose(inverse(mat3(model))) * inNormal);
    fragColor = inColor;
    fragTexCoord = inTexCoord;
}
