#version 450

layout(location = 0) out vec3 vDir;

layout(push_constant) uniform SkyPC {
    mat4 uInvViewProj;
    vec4 uSunDir;      // w=nightFactor
    vec4 uSkyZenith;   // w=cloudCover
    vec4 uSkyHorizon;  // w=timeSec
    vec4 uSunColor;
} pc;

void main() {
    vec2 pos[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    vec2 p = pos[gl_VertexIndex];
    gl_Position = vec4(p, 0.9999, 1.0);
    vec4 world = pc.uInvViewProj * vec4(p, 1.0, 1.0);
    vDir = normalize(world.xyz / max(abs(world.w), 1e-5));
}
