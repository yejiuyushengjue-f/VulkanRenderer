layout(set=1,binding=0) uniform sampler2D colorTexture;
layout(set=1,binding=5,std140) uniform Material {
    vec4 base;
    vec4 emissionMetal;
    vec4 factors; // roughness, normal scale, AO strength, cutoff
    uvec4 uv;
    uvec4 flags; // emissive UV, alpha mode, two-sided, PBR
} mat;

void alphaTest(float alpha) {
    if (mat.flags.y == 1u && alpha < mat.factors.w) discard;
}
