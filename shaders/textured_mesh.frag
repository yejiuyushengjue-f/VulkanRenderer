#version 450

layout(location = 0) in vec3 fragColor;
layout(location = 1) in vec2 fragTexCoord;
layout(location = 2) in vec3 worldNormal;
layout(location = 3) in vec4 lightClip;
layout(set = 0, binding = 1) uniform sampler2D shadowMap;

layout(set = 0, binding = 0) uniform CameraBuffer {
    mat4 view;
    mat4 proj;
    vec4 toSun;
    mat4 lightVP;
    uint shadowMode;
} camera;

layout(set = 1, binding = 0) uniform sampler2D colorTexture;

layout(location = 0) out vec4 outColor;

float visibility() {
    if (camera.shadowMode == 0u || lightClip.w <= 0.0) return 1.0;
    vec3 ndc = lightClip.xyz / lightClip.w;
    // Vulkan Z is already [0,1]. Both passes use positive-height viewports.
    vec2 uv = ndc.xy * 0.5 + 0.5;
    if (ndc.z < 0.0 || ndc.z > 1.0 || any(lessThan(uv, vec2(0.0))) ||
        any(greaterThanEqual(uv, vec2(1.0)))) return 1.0;

    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));
    int radius = camera.shadowMode == 2u ? 1 : 0;
    float lit = 0.0;
    for (int y = -radius; y <= radius; ++y) {
        for (int x = -radius; x <= radius; ++x) {
            // Border depth 1 keeps taps outside the map lit.
            float depth = textureLod(shadowMap, uv + vec2(x, y) * texel, 0.0).r;
            lit += ndc.z - 0.00005 <= depth ? 1.0 : 0.0;
        }
    }
    return radius == 0 ? lit : lit / 9.0;
}

void main() {
    float lambert = max(dot(normalize(worldNormal), camera.toSun.xyz), 0.0);
    float lighting = 0.30 + 0.70 * lambert * visibility();
    outColor = texture(colorTexture, fragTexCoord) * vec4(fragColor * lighting, 1.0);
}
