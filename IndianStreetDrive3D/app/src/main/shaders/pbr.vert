#version 450

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec4 aColor;

layout(set = 0, binding = 0) uniform FrameUBO {
    mat4 uViewProj;
    mat4 uLightSpace;
    vec4 uCamPos;
    vec4 uSunDir;
    vec4 uSunColor;        // rgb=color, a=intensity
    vec4 uSkyZenith;       // rgb, a=nightFactor
    vec4 uSkyHorizon;      // rgb, a=wetness
    vec4 uFogColor;        // rgb, a=fogDensity
    vec4 uHeadPosL;        // xyz, w=headlightsOn
    vec4 uHeadPosR;        // xyz, w=useShadows
    vec4 uHeadDir;         // xyz, w=useReflections
    vec4 uBrakePos;        // xyz, w=timeSec
    vec4 uFlags;           // x=useAO, y=useMirrorTex, z=ssrEnable, w=cloudCover
} frame;

layout(push_constant) uniform ObjectPC {
    mat4 uModel;
    vec4 uBaseColor;
    vec4 uMatParams;       // x=metallic, y=roughness, z=emissiveScale, w=flags(1=road,2=glass,4=mirror)
} obj;

layout(location = 0) out vec3 vWorldPos;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec2 vUV;
layout(location = 3) out vec4 vColor;
layout(location = 4) out vec4 vLightPos;

void main() {
    vec4 wp = obj.uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vNormal = normalize(mat3(obj.uModel) * aNormal);
    vUV = aUV;
    vColor = aColor * obj.uBaseColor;
    vLightPos = frame.uLightSpace * wp;
    gl_Position = frame.uViewProj * wp;
}
