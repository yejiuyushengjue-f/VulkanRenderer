#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec4 inColor;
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

layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec2 fragTexCoord;
layout(location = 2) out vec3 worldNormal;
layout(location = 3) out vec4 lightClip;

layout(location=8) in vec4 tangent;
layout(location=9) in vec2 uv1;
layout(location=4) out vec4 worldTangent;
layout(location=5) out vec2 secondUV;
layout(location=6) out vec3 toEye;

void main() {
    mat3 m = mat3(object.model);
    worldTangent = vec4(m * tangent.xyz, tangent.w * sign(determinant(m)));
    secondUV = uv1;
    vec4 world = object.model * vec4(inPosition, 1.0);
    toEye = -transpose(mat3(camera.view)) * (camera.view * world).xyz;
    gl_Position = camera.proj * camera.view * world;
    lightClip = camera.lightVP * world;
    worldNormal = normalize(transpose(inverse(mat3(object.model))) * inNormal);
    fragColor = inColor;
    fragTexCoord = inTexCoord;
}

