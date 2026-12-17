#version 450
layout(location = 0) in vec3 inPosition;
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

void main() {
    gl_Position = camera.lightVP * (object.model * vec4(inPosition, 1.0));
}
