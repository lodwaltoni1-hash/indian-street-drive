#version 450

layout(location = 0) out vec2 vUV;
layout(location = 1) out vec4 vColor;

layout(push_constant) uniform PartPC {
    mat4 uViewProj;
    vec4 uCenterSize; // xyz=center, w=size
    vec4 uCamRight;   // w=isRain
    vec4 uCamUp;
    vec4 uColor;
} pc;

void main() {
    vec2 corners[6] = vec2[6](
        vec2(-0.5, -0.5), vec2(0.5, -0.5), vec2(0.5, 0.5),
        vec2(-0.5, -0.5), vec2(0.5, 0.5),  vec2(-0.5, 0.5)
    );
    vec2 c = corners[gl_VertexIndex];
    vUV = c + 0.5;
    vColor = pc.uColor;
    float s = pc.uCenterSize.w;
    float h = (pc.uCamRight.w > 0.5) ? s * 9.0 : s;
    vec3 wp = pc.uCenterSize.xyz + pc.uCamRight.xyz * (c.x * s) + pc.uCamUp.xyz * (c.y * h);
    gl_Position = pc.uViewProj * vec4(wp, 1.0);
}
