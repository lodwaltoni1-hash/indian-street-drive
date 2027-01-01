#version 450

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec4 aColor;

layout(push_constant) uniform ShadowPC {
    mat4 uLightMVP;
} pc;

void main() {
    gl_Position = pc.uLightMVP * vec4(aPos, 1.0);
}
