#version 450

layout(location = 0) in vec4 fragColor;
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

#extension GL_GOOGLE_include_directive : require
#include "material.glsl"
layout(set=1,binding=1) uniform sampler2D normalMap;
layout(set=1,binding=2) uniform sampler2D metalRough;
layout(set=1,binding=3) uniform sampler2D occlusion;
layout(set=1,binding=4) uniform sampler2D emissive;
layout(location=4) in vec4 worldTangent;
layout(location=5) in vec2 secondUV;
layout(location=6) in vec3 toEye;

vec2 uv(uint index) { return index == 0u ? fragTexCoord : secondUV; }
vec3 mappedNormal(vec3 n, vec3 sampleN) {
    vec3 t = worldTangent.xyz - n*dot(worldTangent.xyz,n);
    if (dot(t,t)<1e-12 || mat.factors.y==0) return n;
    t = normalize(t);
    vec3 b = cross(n,t)*worldTangent.w;
    vec3 ts = (2.0*sampleN-1.0)*vec3(mat.factors.yy,1);
    return dot(ts,ts)>1e-10 ? normalize(mat3(t,b,n)*ts) : n;
}

float smith(float cosine, float a2) {
    return 2.0*cosine / max(cosine+sqrt(a2+(1-a2)*cosine*cosine),1e-6);
}

vec3 directLight(vec3 n, vec3 base, float metallic, float roughness) {
    const float pi = 3.14159265;
    vec3 l=camera.toSun.xyz, v=normalize(toEye);
    float nl=max(dot(n,l),0), nv=max(dot(n,v),0);
    if (nl<=0 || nv<=0) return vec3(0);
    vec3 h=normalize(l+v);
    float nh=clamp(dot(n,h),0,1), vh=clamp(dot(v,h),0,1);
    vec3 f0=mix(vec3(0.04),base,metallic);
    vec3 f=f0+(1-f0)*pow(1-vh,5);
    float a2=pow(max(roughness,0.045),4);
    float denom=nh*nh*(a2-1)+1;
    float d=a2/(pi*denom*denom);
    float g=smith(nv,a2)*smith(nl,a2);
    vec3 spec=d*g*f/max(4*nv*nl,1e-6);
    return pi*nl*((1-f)*(1-metallic)*base/pi+spec);
}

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
    bool pbr = mat.flags.w!=0u;
    vec4 base = texture(colorTexture,uv(mat.uv.x))*fragColor*mat.base;
    alphaTest(base.a);
    vec3 normalSample = pbr ? texture(normalMap,uv(mat.uv.y)).rgb : vec3(0.5,0.5,1);
    vec3 n = normalize(worldNormal);
    if (pbr) n = mappedNormal(n,normalSample);
    if (mat.flags.z!=0u && !gl_FrontFacing) n=-n;
    float lambert=max(dot(n,camera.toSun.xyz),0);
    vec2 mr=pbr ? texture(metalRough,uv(mat.uv.z)).bg : vec2(0,1);
    float metallic=mr.x*mat.emissionMetal.a, roughness=mr.y*mat.factors.x;
    float ao=pbr ? mix(1,texture(occlusion,uv(mat.uv.w)).r,mat.factors.z) : 1;
    vec3 emission=pbr ? mat.emissionMetal.rgb*texture(emissive,uv(mat.flags.x)).rgb : vec3(0);
    vec3 result;
    switch (camera.debugView) {
    case 1: result = base.rgb; break;
    case 2: result = n * 0.5 + 0.5; break;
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
    case 9: result=normalSample; break;
    case 10: result=vec3(metallic); break;
    case 11: result=vec3(roughness); break;
    case 12: result=vec3(ao); break;
    case 13: result=emission; break;
    case 14: result=vec3(fract(secondUV),0); break;
    case 15: result=vec3(base.a); break;
    default:
        if (pbr) {
            vec3 ambient=camera.ambient*base.rgb*(1.0-metallic)*ao;
            result=ambient+emission+camera.direct*visibility()*directLight(n,base.rgb,metallic,roughness);
            result=result/(1.0+result);
        } else result = base.rgb * (camera.ambient + camera.direct * lambert * visibility());
    }
    outColor = vec4(result, pbr && mat.flags.y!=2u ? 1.0 : base.a);
}
