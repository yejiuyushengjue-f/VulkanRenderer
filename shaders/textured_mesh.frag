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
    int debugView;
    int radius;
    float bias;
    float ambient;
    float direct;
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
    int radius = camera.shadowMode == 2u ? camera.radius : 0;
    float lit = 0.0;
    for (int y = -radius; y <= radius; ++y) {
        for (int x = -radius; x <= radius; ++x) {
            // Border depth 1 keeps taps outside the map lit.
            float depth = textureLod(shadowMap, uv + vec2(x, y) * texel, 0.0).r;
            lit += ndc.z - camera.bias <= depth ? 1.0 : 0.0;
        }
    }
    int width = radius * 2 + 1;
    return lit / float(width * width);
}

void main() {
    float lambert = max(dot(normalize(worldNormal), camera.toSun.xyz), 0.0);
    vec4 base = texture(colorTexture, fragTexCoord) * vec4(fragColor, 1.0);
    vec3 result;
    switch (camera.debugView) {
    case 1: result = base.rgb; break;
    case 2: result = normalize(worldNormal) * 0.5 + 0.5; break;
    case 3: result = vec3(fract(fragTexCoord), 0); break;
    case 4: result = vec3(lambert); break;
    case 6: result = vec3(visibility()); break;
    case 7:
    case 8: {
        vec3 p = lightClip.xyz / max(lightClip.w, 1e-8);
        vec2 uv = p.xy * 0.5 + 0.5;
        result = camera.debugView == 7 ? vec3(uv, 0) : vec3(p.z);
        if (lightClip.w <= 0 || p.z < 0 || p.z > 1 ||
            any(lessThan(uv, vec2(0))) || any(greaterThanEqual(uv, vec2(1))))
            result = vec3(1, 0, 1);
        break;
    }
    default: result = base.rgb * (camera.ambient + camera.direct * lambert * visibility());
    }
    outColor = vec4(result, base.a);
}
