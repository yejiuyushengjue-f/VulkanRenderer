#version 450
#extension GL_GOOGLE_include_directive : require
#include "material.glsl"
layout(location=0) in vec4 coords;
layout(location=1) in float alpha;
void main() {
    if (mat.flags.y == 1u)
        alphaTest(alpha * mat.base.a * texture(colorTexture, mat.uv.x == 0u ? coords.xy : coords.zw).a);
}
