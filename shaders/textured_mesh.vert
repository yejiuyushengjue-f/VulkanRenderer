#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec2 inTexCoord;
layout(location = 3) in vec3 inNormal;

layout(set = 0, binding = 0) uniform CameraBuffer {
    mat4 view;
    mat4 proj;
    vec4 toSun;
    mat4 lightVP;
    uint shadowMode;
    int debugView;
    int radius;
    float bias;
    float ambient;
    float direct;
} camera;

layout(push_constant) uniform ObjectPushConstants {
    mat4 model;
} object;

layout(location = 0) out vec3 fragColor;
layout(location = 1) out vec2 fragTexCoord;
layout(location = 2) out vec3 worldNormal;
layout(location = 3) out vec4 lightClip;

void main() {
    vec4 world = object.model * vec4(inPosition, 1.0);
    gl_Position = camera.proj * camera.view * world;
    lightClip = camera.lightVP * world;
    worldNormal = normalize(transpose(inverse(mat3(object.model))) * inNormal);
    fragColor = inColor;
    fragTexCoord = inTexCoord;
}

