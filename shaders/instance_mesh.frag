#version 450

layout(location = 0) in vec3 fragColor;
layout(location = 1) in vec2 fragTexCoord;
layout(location = 2) in vec3 worldNormal;

layout(set = 0, binding = 0) uniform CameraBuffer {
    mat4 view;
    mat4 proj;
    vec4 toSun;
} camera;
layout(set = 1, binding = 0) uniform sampler2D colorTexture;

layout(location = 0) out vec4 outColor;

void main() {
    float lambert = max(dot(normalize(worldNormal), camera.toSun.xyz), 0.0);
    outColor = texture(colorTexture, fragTexCoord) * vec4(fragColor * (0.30 + 0.70 * lambert), 1.0);
}
