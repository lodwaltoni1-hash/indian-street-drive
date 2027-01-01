#include "renderer.hpp"
#include "../world/city.hpp"
#include "../world/traffic.hpp"
#include "../vehicle/physics.hpp"
#include "../vehicle/vehicle_mesh.hpp"
#include "../vehicle/vehicle_catalog.hpp"
#include "../camera/camera.hpp"
#include "../gameplay/game_modes.hpp"
#include <cmath>
#include <algorithm>
#include <cstdio>

namespace isd {

namespace {

const char* kPbrVert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aColor;
layout(location = 4) in vec4 aInst0;
layout(location = 5) in vec4 aInst1;
layout(location = 6) in vec4 aInst2;
layout(location = 7) in vec4 aInst3;
layout(location = 8) in vec4 aInstColor;

uniform mat4 uViewProj;
uniform mat4 uLightSpace;
uniform mat4 uModel;
uniform vec4 uBaseColor;
uniform int uInstanced;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out vec4 vColor;
out vec4 vLightPos;

void main() {
    mat4 M = (uInstanced != 0) ? mat4(aInst0, aInst1, aInst2, aInst3) : uModel;
    vec4 wp = M * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vNormal = normalize(mat3(M) * aNormal);
    vUV = aUV;
    vec4 ic = (uInstanced != 0) ? aInstColor : uBaseColor;
    vColor = vec4(aColor * ic.rgb, ic.a);
    vLightPos = uLightSpace * wp;
    gl_Position = uViewProj * wp;
}
)";

const char* kPbrFrag = R"(#version 300 es
precision highp float;

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec4 vColor;
in vec4 vLightPos;

uniform sampler2D uAlbedoTex;
uniform sampler2D uEmissiveTex;
uniform sampler2D uShadowMap;

uniform vec3 uCamPos;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform float uSunIntensity;
uniform vec3 uSkyZenith;
uniform vec3 uSkyHorizon;
uniform vec3 uGroundAmbient;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform float uNightFactor;
uniform float uWetness;
uniform float uRoughness;
uniform float uMetallic;
uniform float uEmissiveScale;
uniform int uUseShadows;
uniform int uIsRoad;
uniform int uIsGlass;
uniform int uUseReflections;
uniform int uUseAO;
uniform int uHeadlightsOn;
uniform vec3 uHeadPosL;
uniform vec3 uHeadPosR;
uniform vec3 uHeadDir;
uniform vec3 uBrakeGlowPos;

out vec4 fragColor;

float computeShadow(vec4 lp, vec3 N, vec3 L) {
    if (uUseShadows == 0) return 1.0;
    vec3 proj = lp.xyz / max(lp.w, 0.0001);
    proj = proj * 0.5 + 0.5;
    if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0)
        return 1.0;
    float bias = max(0.0022 * (1.0 - max(dot(N, L), 0.0)), 0.0007);
    vec2 texel = 1.0 / vec2(textureSize(uShadowMap, 0));
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float d = texture(uShadowMap, proj.xy + vec2(x, y) * texel).r;
            shadow += (proj.z - bias > d) ? 0.0 : 1.0;
        }
    }
    return mix(0.28, 1.0, shadow / 9.0);
}

vec3 envSample(vec3 R, float rough) {
    float t = clamp(R.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 sky = mix(uSkyHorizon, uSkyZenith, pow(clamp(R.y, 0.0, 1.0), 0.55));
    // Fake warm city horizon glow / sun reflection highlight
    float sunSpec = pow(max(dot(R, normalize(uSunDir)), 0.0), mix(140.0, 6.0, rough));
    vec3 col = mix(uGroundAmbient * 0.75, sky, smoothstep(0.45, 0.55, t));
    col += uSunColor * sunSpec * (1.0 - uNightFactor * 0.75) * 1.4;
    // Night city skyscraper reflection bands
    float bands = smoothstep(0.4, 0.9, sin(R.x * 22.0) * sin(R.z * 19.0)) * smoothstep(0.0, 0.25, R.y) * smoothstep(0.55, 0.1, R.y);
    col += vec3(1.0, 0.76, 0.42) * bands * uNightFactor * 0.35;
    return col;
}

float distributionGGX(float NdotH, float r) {
    float a = r * r;
    float a2 = a * a;
    float d = (NdotH * NdotH * (a2 - 1.0) + 1.0);
    return a2 / max(3.1415926 * d * d, 0.0001);
}

float geometrySchlick(float NdotV, float r) {
    float k = (r + 1.0);
    k = (k * k) / 8.0;
    return NdotV / max(NdotV * (1.0 - k) + k, 0.0001);
}

void main() {
    vec4 tex = texture(uAlbedoTex, vUV);
    vec3 albedo = pow(tex.rgb * vColor.rgb, vec3(2.2));
    float texRough = tex.a;

    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(uSunDir);
    vec3 H = normalize(V + L);

    float rough = clamp(uRoughness * mix(0.7, 1.15, texRough), 0.06, 0.98);
    float metal = clamp(uMetallic, 0.0, 1.0);

    // Wet road puddles! Rain darkens asphalt and mirrors sky/headlights
    float puddle = 0.0;
    if (uIsRoad != 0 && uWetness > 0.02) {
        puddle = smoothstep(0.60, 0.32, texRough) * uWetness;
        albedo *= mix(1.0, 0.48, uWetness * 0.75 + puddle * 0.25);
        rough = mix(rough, 0.07, clamp(puddle * 1.15 + uWetness * 0.32, 0.0, 0.95));
    }

    float NdotL = max(dot(N, L), 0.0);
    float NdotV = max(dot(N, V), 0.001);
    float NdotH = max(dot(N, H), 0.0);
    float HdotV = max(dot(H, V), 0.0);

    vec3 F0 = mix(vec3(0.04), albedo, metal);
    vec3 F = F0 + (1.0 - F0) * pow(1.0 - HdotV, 5.0);
    float D = distributionGGX(NdotH, rough);
    float G = geometrySchlick(NdotV, rough) * geometrySchlick(NdotL, rough);
    vec3 spec = (D * G * F) / max(4.0 * NdotV * NdotL, 0.001);

    vec3 kD = (vec3(1.0) - F) * (1.0 - metal);
    float sh = computeShadow(vLightPos, N, L);

    vec3 direct = (kD * albedo / 3.1415926 + spec) * uSunColor * uSunIntensity * NdotL * sh;

    // Hemisphere IBL ambient + AO approximation near ground contact
    float hemi = N.y * 0.5 + 0.5;
    vec3 ambColor = mix(uGroundAmbient, mix(uSkyHorizon, uSkyZenith, 0.45), hemi);
    float ao = 1.0;
    if (uUseAO != 0 && uIsRoad == 0) {
        ao = mix(0.62, 1.0, clamp(vWorldPos.y / 2.2, 0.0, 1.0));
    }
    vec3 ambient = kD * albedo * ambColor * (0.48 + 0.22 * (1.0 - uNightFactor)) * ao;

    // Environment reflection probe approximation
    if (uUseReflections != 0) {
        vec3 R = reflect(-V, N);
        vec3 env = envSample(R, rough);
        vec3 fRough = F0 + (max(vec3(1.0 - rough), F0) - F0) * pow(1.0 - NdotV, 5.0);
        float reflStrength = mix(0.95, 0.14, rough);
        if (uIsRoad != 0) reflStrength *= clamp(puddle * 1.65 + uWetness * 0.35, 0.0, 1.0);
        ambient += env * fRough * reflStrength * (0.65 + 0.35 * (1.0 - rough));
    }

    // Dynamic player headlight spot projection onto road & nearby buildings!
    vec3 headLight = vec3(0.0);
    float headStrength = clamp(uNightFactor * 1.15 + uWetness * 0.45, 0.0, 1.35);
    if (uHeadlightsOn != 0 && headStrength > 0.02) {
        for (int i = 0; i < 2; ++i) {
            vec3 lp = (i == 0) ? uHeadPosL : uHeadPosR;
            vec3 toP = vWorldPos - lp;
            float dist = length(toP);
            if (dist < 52.0) {
                vec3 dir = toP / max(dist, 0.01);
                float cone = smoothstep(0.70, 0.94, dot(dir, normalize(uHeadDir)));
                float atten = 1.0 / (1.0 + dist * dist * 0.013);
                float ndl = max(dot(N, -dir), 0.16);
                headLight += vec3(1.0, 0.94, 0.82) * cone * atten * ndl * (headStrength * 4.5);
            }
        }
    }

    // Periodic warm streetlight pools along avenues at dusk/night
    vec3 streetPool = vec3(0.0);
    if (uNightFactor > 0.15 && uIsRoad != 0) {
        float px = abs(mod(vWorldPos.x + 24.0, 48.0) - 24.0);
        float pz = abs(mod(vWorldPos.z + 24.0, 48.0) - 24.0);
        float nearLamp = exp(-(px * px + pz * pz) * 0.0085);
        streetPool = vec3(1.0, 0.78, 0.44) * nearLamp * uNightFactor * (0.75 + uWetness * 0.9);
    }

    // Emissive windows, glowing Indian shop signboards, vehicle headlights & brake lights
    vec3 emi = texture(uEmissiveTex, vUV).rgb * uEmissiveScale;
    if (uEmissiveScale > 1.2) {
        emi = mix(emi, albedo * uEmissiveScale * 0.92, 0.72);
    }

    vec3 color = direct + ambient + headLight * albedo * 1.35 + streetPool * (albedo + 0.08) + emi;

    // Glass transparency + Fresnel sky sheen
    float outAlpha = vColor.a;
    if (uIsGlass != 0) {
        vec3 R = reflect(-V, N);
        float fr = 0.25 + 0.72 * pow(1.0 - NdotV, 4.0);
        color = mix(albedo * 0.45, envSample(R, 0.06) * 1.15, fr);
        outAlpha = clamp(0.46 + fr * 0.50, 0.42, 0.94);
    }

    // Exponential squared atmospheric fog (thicker in fog & rain!)
    float distCam = length(uCamPos - vWorldPos);
    float fogAmt = 1.0 - exp(-pow(distCam * uFogDensity, 1.85));
    color = mix(color, uFogColor, clamp(fogAmt, 0.0, 1.0));

    fragColor = vec4(color, outAlpha);
}
)";

const char* kSkyVert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
uniform mat4 uViewProjNoTrans;
out vec3 vDir;
void main() {
    vDir = aPos;
    vec4 p = uViewProjNoTrans * vec4(aPos, 1.0);
    gl_Position = p.xyww;
}
)";

const char* kSkyFrag = R"(#version 300 es
precision highp float;
in vec3 vDir;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uSkyZenith;
uniform vec3 uSkyHorizon;
uniform float uNightFactor;
uniform float uCloudCover;
uniform float uTime;
out vec4 fragColor;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x),
               mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) {
    return vnoise(p) * 0.52 + vnoise(p * 2.1) * 0.28 + vnoise(p * 4.2) * 0.14 + vnoise(p * 8.1) * 0.06;
}

void main() {
    vec3 d = normalize(vDir);
    float up = clamp(d.y, 0.0, 1.0);
    vec3 col = mix(uSkyHorizon, uSkyZenith, pow(up, 0.52));

    // Sun disc + warm atmospheric halo
    vec3 sDir = normalize(uSunDir);
    float sd = max(dot(d, sDir), 0.0);
    float sunDisc = smoothstep(0.9988, 0.9994, sd) * (1.0 - uCloudCover * 0.75);
    float sunHalo = pow(sd, 12.0) * 0.35 + pow(sd, 96.0) * 0.85;
    col += uSunColor * (sunHalo + sunDisc * 4.2) * (1.0 - uNightFactor * 0.85);

    // Moon & twinkling stars at night
    if (uNightFactor > 0.1 && d.y > 0.03) {
        vec3 mDir = normalize(vec3(-sDir.x, max(-sDir.y, 0.28), -sDir.z));
        float md = max(dot(d, mDir), 0.0);
        col += vec3(0.82, 0.88, 1.0) * smoothstep(0.9989, 0.9993, md) * 1.6 * uNightFactor * (1.0 - uCloudCover * 0.7);
        vec2 suv = d.xz / max(d.y, 0.1) * 95.0;
        float star = pow(hash(floor(suv)), 38.0) * (0.7 + 0.3 * sin(uTime * 2.5 + hash(floor(suv)) * 60.0));
        col += vec3(0.9, 0.95, 1.0) * star * uNightFactor * (1.0 - uCloudCover * 0.9) * smoothstep(0.06, 0.25, d.y);
    }

    // Soft drifting procedural clouds
    if (d.y > 0.02) {
        vec2 cuv = d.xz / (d.y + 0.18) * 1.4 + vec2(uTime * 0.012, uTime * 0.006);
        float c = fbm(cuv);
        float cov = smoothstep(mix(0.66, 0.30, uCloudCover), 0.86, c);
        vec3 cCol = mix(uSkyHorizon * 0.95, mix(vec3(0.95, 0.96, 1.0), uSunColor, 0.25), 0.55 - uNightFactor * 0.42);
        cCol = mix(cCol, uSkyZenith * 0.65, uCloudCover * 0.45);
        col = mix(col, cCol, cov * smoothstep(0.02, 0.20, d.y) * 0.82);
    }

    fragColor = vec4(col, 1.0);
}
)";

const char* kShadowVert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
layout(location = 4) in vec4 aInst0;
layout(location = 5) in vec4 aInst1;
layout(location = 6) in vec4 aInst2;
layout(location = 7) in vec4 aInst3;
uniform mat4 uLightVP;
uniform mat4 uModel;
uniform int uInstanced;
void main() {
    mat4 M = (uInstanced != 0) ? mat4(aInst0, aInst1, aInst2, aInst3) : uModel;
    gl_Position = uLightVP * M * vec4(aPos, 1.0);
}
)";

const char* kShadowFrag = R"(#version 300 es
precision highp float;
void main() {}
)";

const char* kConeVert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
layout(location = 2) in vec2 aUV;
uniform mat4 uMVP;
out float vHeight;
void main() {
    vHeight = aUV.y;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

const char* kConeFrag = R"(#version 300 es
precision highp float;
in float vHeight;
uniform vec4 uColor;
out vec4 fragColor;
void main() {
    float fade = smoothstep(0.0, 0.88, vHeight);
    fragColor = vec4(uColor.rgb * fade, uColor.a * fade);
}
)";

const char* kParticleVert = R"(#version 300 es
precision highp float;
precision highp int;
layout(location = 0) in vec3 aPos;
layout(location = 2) in vec2 aUV;
uniform mat4 uViewProj;
uniform vec3 uCamRight;
uniform vec3 uCamUp;
uniform vec3 uCenter;
uniform float uSize;
uniform int uIsRain;
out vec2 vUV;
void main() {
    vUV = aUV;
    vec3 worldPos;
    if (uIsRain != 0) {
        worldPos = uCenter + uCamRight * (aPos.x * uSize * 0.14) + vec3(0.0, aPos.y * uSize * 3.8, 0.0);
    } else {
        worldPos = uCenter + uCamRight * (aPos.x * uSize) + uCamUp * (aPos.y * uSize);
    }
    gl_Position = uViewProj * vec4(worldPos, 1.0);
}
)";

const char* kParticleFrag = R"(#version 300 es
precision highp float;
precision highp int;
in vec2 vUV;
uniform vec4 uColor;
uniform int uIsRain;
out vec4 fragColor;
void main() {
    vec2 p = vUV * 2.0 - 1.0;
    float a = (uIsRain != 0)
        ? smoothstep(1.0, 0.1, abs(p.x)) * smoothstep(1.0, 0.0, abs(p.y))
        : smoothstep(1.0, 0.15, length(p));
    fragColor = vec4(uColor.rgb, uColor.a * a);
}
)";

const char* kPostVert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
layout(location = 2) in vec2 aUV;
out vec2 vUV;
void main() {
    vUV = aUV;
    gl_Position = vec4(aPos.xy, 0.0, 1.0);
}
)";

const char* kBloomBrightFrag = R"(#version 300 es
precision highp float;
in vec2 vUV;
uniform sampler2D uScene;
out vec4 fragColor;
void main() {
    vec2 t = 1.0 / vec2(textureSize(uScene, 0));
    vec3 c = texture(uScene, vUV).rgb * 0.36;
    c += texture(uScene, vUV + vec2(t.x * 2.0, 0.0)).rgb * 0.16;
    c += texture(uScene, vUV - vec2(t.x * 2.0, 0.0)).rgb * 0.16;
    c += texture(uScene, vUV + vec2(0.0, t.y * 2.0)).rgb * 0.16;
    c += texture(uScene, vUV - vec2(0.0, t.y * 2.0)).rgb * 0.16;
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    float soft = clamp((lum - 0.88) / 0.65, 0.0, 1.0);
    fragColor = vec4(c * soft, 1.0);
}
)";

const char* kPostFrag = R"(#version 300 es
precision highp float;
in vec2 vUV;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform float uExposure;
uniform int uEnableBloom;
uniform int uEnableFXAA;
uniform float uMotionBlur;
uniform float uRainDrops;
uniform float uTime;
out vec4 fragColor;

vec3 acesToneMap(vec3 x) {
    float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec2 uv = vUV;
    // Rain droplets refraction shimmer on windshield / lens
    if (uRainDrops > 0.05) {
        vec2 grid = vec2(26.0, 15.0);
        vec2 st = uv * grid;
        vec2 id = floor(st);
        vec2 gv = fract(st) - 0.5;
        float n = fract(sin(dot(id, vec2(127.1, 311.7))) * 43758.54);
        float dropY = fract(n + uTime * (0.18 + n * 0.25)) - 0.5;
        float d = length(vec2(gv.x, (gv.y - dropY) * 1.4));
        float m = smoothstep(0.16, 0.03, d) * step(0.66 - uRainDrops * 0.25, n);
        uv += (gv - vec2(0.0, dropY)) * m * 0.025 * uRainDrops;
    }

    vec3 col;
    if (uMotionBlur > 0.01) {
        vec2 dir = (uv - 0.5) * uMotionBlur * 0.014;
        col = texture(uScene, uv).rgb * 0.44
            + texture(uScene, uv - dir).rgb * 0.24
            + texture(uScene, uv - dir * 2.0).rgb * 0.18
            + texture(uScene, uv - dir * 3.0).rgb * 0.14;
    } else if (uEnableFXAA != 0) {
        vec2 px = 1.0 / vec2(textureSize(uScene, 0));
        vec3 cM = texture(uScene, uv).rgb;
        vec3 cN = texture(uScene, uv + vec2(0, px.y)).rgb;
        vec3 cS = texture(uScene, uv - vec2(0, px.y)).rgb;
        vec3 cE = texture(uScene, uv + vec2(px.x, 0)).rgb;
        vec3 cW = texture(uScene, uv - vec2(px.x, 0)).rgb;
        float lM = dot(cM, vec3(0.299, 0.587, 0.114));
        float lEdge = abs(lM - dot((cN + cS + cE + cW) * 0.25, vec3(0.299, 0.587, 0.114)));
        col = mix(cM, (cN + cS + cE + cW) * 0.25, smoothstep(0.06, 0.22, lEdge) * 0.55);
    } else {
        col = texture(uScene, uv).rgb;
    }

    if (uEnableBloom != 0) {
        col += texture(uBloom, vUV).rgb * 0.58;
    }

    col = acesToneMap(col * uExposure);
    // Subtle cinematic vignette
    float vig = 1.0 - smoothstep(0.55, 1.08, length((vUV - 0.5) * vec2(1.15, 1.05)));
    col *= mix(0.86, 1.0, vig);
    // Gamma correction to sRGB
    col = pow(col, vec3(1.0 / 2.2));
    fragColor = vec4(col, 1.0);
}
)";

} // namespace

bool Renderer::compileShaders() {
    bool ok = true;
    ok &= pbrShader_.compile(kPbrVert, kPbrFrag, "PBR");
    ok &= skyShader_.compile(kSkyVert, kSkyFrag, "Sky");
    ok &= shadowShader_.compile(kShadowVert, kShadowFrag, "Shadow");
    ok &= fxConeShader_.compile(kConeVert, kConeFrag, "Cone");
    ok &= particleShader_.compile(kParticleVert, kParticleFrag, "Particle");
    ok &= bloomBrightShader_.compile(kPostVert, kBloomBrightFrag, "Bloom");
    ok &= postShader_.compile(kPostVert, kPostFrag, "Post");
    return ok;
}

void Renderer::destroyFramebuffers() {
    if (shadowFbo_) { glDeleteFramebuffers(1, &shadowFbo_); shadowFbo_ = 0; }
    if (shadowTex_) { glDeleteTextures(1, &shadowTex_); shadowTex_ = 0; }
    if (sceneFbo_) { glDeleteFramebuffers(1, &sceneFbo_); sceneFbo_ = 0; }
    if (sceneColorTex_) { glDeleteTextures(1, &sceneColorTex_); sceneColorTex_ = 0; }
    if (sceneDepthRbo_) { glDeleteRenderbuffers(1, &sceneDepthRbo_); sceneDepthRbo_ = 0; }
    if (bloomFbo_) { glDeleteFramebuffers(1, &bloomFbo_); bloomFbo_ = 0; }
    if (bloomTex_) { glDeleteTextures(1, &bloomTex_); bloomTex_ = 0; }
}

void Renderer::createFramebuffers() {
    destroyFramebuffers();

    sceneW_ = std::max(320, int(screenW_ * quality_.renderScale));
    sceneH_ = std::max(180, int(screenH_ * quality_.renderScale));

    // 1. Directional shadow map (depth texture)
    shadowSize_ = quality_.shadowMapSize;
    glGenFramebuffers(1, &shadowFbo_);
    glGenTextures(1, &shadowTex_);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shadowSize_, shadowSize_, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_, 0);
    glDrawBuffers(0, nullptr);
    glReadBuffer(GL_NONE);

    // 2. Scene HDR/LDR offscreen FBO (graceful fallback to RGBA8 on weak GPUs!)
    glGenFramebuffers(1, &sceneFbo_);
    glGenTextures(1, &sceneColorTex_);
    glBindTexture(GL_TEXTURE_2D, sceneColorTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, sceneW_, sceneH_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenRenderbuffers(1, &sceneDepthRbo_);
    glBindRenderbuffer(GL_RENDERBUFFER, sceneDepthRbo_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, sceneW_, sceneH_);

    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColorTex_, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, sceneDepthRbo_);

    // 3. Half-res Bloom FBO
    glGenFramebuffers(1, &bloomFbo_);
    glGenTextures(1, &bloomTex_);
    glBindTexture(GL_TEXTURE_2D, bloomTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, std::max(160, sceneW_ / 2), std::max(90, sceneH_ / 2),
                 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bloomTex_, 0);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

bool Renderer::init(int width, int height, GraphicsPreset preset) {
    screenW_ = std::max(320, width);
    screenH_ = std::max(180, height);
    preset_ = preset;
    quality_ = getQualitySettings(preset);

    if (!compileShaders()) return false;

    textures_.generateAll(quality_.textureSize);
    quadMesh_ = GpuMesh::createFullscreenQuad();

    {
        MeshBuilder sky;
        sky.addSphere({0, 0, 0}, 1.0f, 12, 20, {1, 1, 1});
        skyDomeMesh_.upload(sky);
    }
    {
        MeshBuilder bcn;
        bcn.addCylinderY({0, 4.0f, 0}, 3.6f, 2.2f, 8.0f, 18, {0.1f, 0.9f, 1.0f}, false);
        beaconMesh_.upload(bcn);
    }
    {
        MeshBuilder rq;
        rq.addQuad({-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0},
                   {0, 0, 1}, {0, 0}, {1, 0}, {1, 1}, {0, 1});
        rainQuadMesh_.upload(rq);
    }

    createFramebuffers();

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glClearColor(0.05f, 0.08f, 0.14f, 1.0f);

    initialized_ = true;
    return true;
}

void Renderer::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    if (width == screenW_ && height == screenH_) return;
    screenW_ = width;
    screenH_ = height;
    if (initialized_) createFramebuffers();
}

void Renderer::setPreset(GraphicsPreset preset) {
    if (preset == preset_) return;
    preset_ = preset;
    quality_ = getQualitySettings(preset);
    if (initialized_) {
        textures_.generateAll(quality_.textureSize);
        createFramebuffers();
    }
}

void Renderer::destroy() {
    destroyFramebuffers();
    textures_.destroy();
    quadMesh_.destroy();
    skyDomeMesh_.destroy();
    beaconMesh_.destroy();
    rainQuadMesh_.destroy();
    pbrShader_.destroy();
    skyShader_.destroy();
    shadowShader_.destroy();
    fxConeShader_.destroy();
    particleShader_.destroy();
    bloomBrightShader_.destroy();
    postShader_.destroy();
    initialized_ = false;
}

EnvLighting Renderer::computeEnvironment(float timeOfDayHours, WeatherType weather) const {
    float h = std::fmod(timeOfDayHours, 24.0f);
    if (h < 0.0f) h += 24.0f;

    // Keyframe palette: Night (0/24), Morning (7), Afternoon (13), Sunset (18.2), Evening (19.6)
    struct Key {
        float h;
        Color3 zen, hor, sun, amb;
        float sunI, night;
    };
    static const Key keys[] = {
        { 0.0f, Color3::hex(0x050918), Color3::hex(0x111A33), Color3::hex(0x6D88B8), Color3::hex(0x161D30), 0.35f, 1.00f },
        { 5.5f, Color3::hex(0x151E40), Color3::hex(0x47395A), Color3::hex(0xFF9C66), Color3::hex(0x282334), 0.70f, 0.72f },
        { 7.5f, Color3::hex(0x2B5FA6), Color3::hex(0xF0C79C), Color3::hex(0xFFD2A1), Color3::hex(0x52463A), 2.10f, 0.12f },
        {13.0f, Color3::hex(0x1D5FB8), Color3::hex(0xA4C8E8), Color3::hex(0xFFF6E6), Color3::hex(0x5B5852), 2.95f, 0.00f },
        {17.0f, Color3::hex(0x2B5598), Color3::hex(0xE8B480), Color3::hex(0xFFC47A), Color3::hex(0x4C4138), 2.35f, 0.08f },
        {18.3f, Color3::hex(0x262658), Color3::hex(0xE86A3B), Color3::hex(0xFF7B3E), Color3::hex(0x3D2624), 1.65f, 0.38f },
        {19.7f, Color3::hex(0x0D142E), Color3::hex(0x332D4A), Color3::hex(0x9C84BA), Color3::hex(0x1E1E30), 0.55f, 0.85f },
        {24.0f, Color3::hex(0x050918), Color3::hex(0x111A33), Color3::hex(0x6D88B8), Color3::hex(0x161D30), 0.35f, 1.00f }
    };

    EnvLighting env;
    int k0 = 0;
    for (int i = 0; i < 7; ++i) {
        if (h >= keys[i].h && h <= keys[i + 1].h) { k0 = i; break; }
    }
    const Key& a = keys[k0];
    const Key& b = keys[k0 + 1];
    float t = smoothstep(a.h, b.h, h);

    env.skyZenith = Color3::lerp(a.zen, b.zen, t);
    env.skyHorizon = Color3::lerp(a.hor, b.hor, t);
    env.sunColor = Color3::lerp(a.sun, b.sun, t);
    env.groundAmbient = Color3::lerp(a.amb, b.amb, t);
    env.sunIntensity = lerpf(a.sunI, b.sunI, t);
    env.nightFactor = lerpf(a.night, b.night, t);
    env.fogColor = env.skyHorizon;
    env.fogDensity = lerpf(0.0016f, 0.0028f, env.nightFactor);

    // Sun angle around sky arc
    float elev = std::sin(((h - 6.0f) / 12.0f) * PI);
    if (elev < 0.14f) elev = 0.25f; // gentle moon angle at night
    float az = ((h - 6.0f) / 12.0f) * PI;
    env.sunDir = Vec3{std::cos(az) * 0.85f, elev, 0.45f}.normalized();

    // Weather modulation
    switch (weather) {
        case WeatherType::CLEAR:
            env.cloudCover = 0.18f; env.wetness = 0.0f; env.exposure = 1.05f;
            break;
        case WeatherType::CLOUDY:
            env.cloudCover = 0.72f; env.wetness = 0.08f; env.sunIntensity *= 0.68f;
            env.skyZenith = Color3::lerp(env.skyZenith, Color3{0.35f, 0.39f, 0.46f}, 0.55f);
            env.fogDensity += 0.0012f; env.exposure = 1.08f;
            break;
        case WeatherType::LIGHT_RAIN:
            env.cloudCover = 0.84f; env.wetness = 0.58f; env.sunIntensity *= 0.50f;
            env.skyZenith = Color3::lerp(env.skyZenith, Color3{0.22f, 0.27f, 0.34f}, 0.68f);
            env.skyHorizon = Color3::lerp(env.skyHorizon, Color3{0.38f, 0.43f, 0.50f}, 0.55f);
            env.fogColor = env.skyHorizon;
            env.fogDensity += 0.0028f; env.exposure = 1.12f;
            break;
        case WeatherType::HEAVY_RAIN:
            env.cloudCover = 0.96f; env.wetness = 1.00f; env.sunIntensity *= 0.36f;
            env.skyZenith = Color3::lerp(env.skyZenith, Color3{0.14f, 0.18f, 0.24f}, 0.78f);
            env.skyHorizon = Color3::lerp(env.skyHorizon, Color3{0.26f, 0.31f, 0.38f}, 0.72f);
            env.fogColor = env.skyHorizon;
            env.fogDensity += 0.0046f; env.exposure = 1.18f;
            break;
        case WeatherType::FOG:
            env.cloudCover = 0.65f; env.wetness = 0.22f; env.sunIntensity *= 0.48f;
            env.skyHorizon = Color3::lerp(env.skyHorizon, Color3{0.68f, 0.72f, 0.76f}, 0.72f);
            env.fogColor = env.skyHorizon;
            env.fogDensity = 0.0115f; env.exposure = 1.06f;
            break;
    }
    return env;
}

void Renderer::updateParticles(float dt, const VehicleState& player, const VehicleSpec& spec,
                               const Vec3& camEye, WeatherType weather, float rainIntensity) {
    // Advance & prune existing
    for (size_t i = 0; i < particles_.size();) {
        Particle& p = particles_[i];
        p.life -= dt;
        if (p.life <= 0.0f) {
            particles_[i] = particles_.back();
            particles_.pop_back();
            continue;
        }
        p.pos += p.vel * dt;
        if (p.color.w > 0.0f && p.vel.y < -8.0f && p.pos.y < -4.0f) {
            particles_[i] = particles_.back();
            particles_.pop_back();
            continue;
        }
        ++i;
    }

    int maxP = quality_.maxParticles;
    Vec3 fwd = player.forward();
    Vec3 rgt = player.right();

    // Tire spray in rain or drift smoke (soft misty wisps!)
    if ((player.isDrifting || (rainIntensity > 0.2f && player.speedKmh > 25.0f)) && int(particles_.size()) < maxP) {
        int emitCount = player.isDrifting ? 2 : 1;
        for (int i = 0; i < emitCount && int(particles_.size()) < maxP; ++i) {
            float side = (i & 1) ? 1.0f : -1.0f;
            Particle p;
            p.pos = player.pos - fwd * (spec.wheelbase * 0.56f) + rgt * (side * spec.width * 0.44f) + Vec3{0, 0.14f, 0};
            p.vel = Vec3{(randFloat(rng_) - 0.5f) * 1.6f, 0.65f + randFloat(rng_) * 1.1f, (randFloat(rng_) - 0.5f) * 1.6f} - player.vel * 0.22f;
            p.maxLife = player.isDrifting ? 0.55f : 0.36f;
            p.life = p.maxLife;
            p.size = player.isDrifting ? 0.38f : 0.24f;
            p.color = player.isDrifting ? Vec4{0.82f, 0.84f, 0.88f, 0.26f} : Vec4{0.76f, 0.82f, 0.90f, 0.18f};
            particles_.push_back(p);
        }
    }

    // Impact sparks!
    if (player.impactPulse > 0.25f) {
        for (int i = 0; i < 8 && int(particles_.size()) < maxP; ++i) {
            Particle p;
            p.pos = player.pos + fwd * (spec.length * 0.45f) + Vec3{0, 0.65f, 0};
            p.vel = {(randFloat(rng_) - 0.5f) * 14.0f, 2.0f + randFloat(rng_) * 7.0f, (randFloat(rng_) - 0.5f) * 14.0f};
            p.maxLife = 0.35f; p.life = 0.35f; p.size = 0.18f;
            p.color = {1.0f, 0.78f, 0.25f, 0.95f};
            particles_.push_back(p);
        }
    }

    // Rain streaks around camera!
    if (weather == WeatherType::LIGHT_RAIN || weather == WeatherType::HEAVY_RAIN) {
        int spawnRain = (weather == WeatherType::HEAVY_RAIN ? 26 : 12);
        for (int i = 0; i < spawnRain && int(particles_.size()) < maxP; ++i) {
            Particle p;
            p.pos = camEye + Vec3{(randFloat(rng_) - 0.5f) * 46.0f, 12.0f + randFloat(rng_) * 10.0f, (randFloat(rng_) - 0.5f) * 46.0f};
            p.vel = {1.6f, -34.0f, 0.8f};
            p.maxLife = 0.65f; p.life = 0.65f; p.size = 0.35f;
            p.color = {0.78f, 0.86f, 0.96f, (weather == WeatherType::HEAVY_RAIN) ? 0.52f : 0.36f};
            particles_.push_back(p);
        }
    }
}

void Renderer::bindPbrTextures(TexId albedo, TexId emissive, float roughness, float metallic,
                               float emissiveScale, bool isRoad, bool isGlass) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textures_.get(albedo));
    pbrShader_.setInt("uAlbedoTex", 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, textures_.get(emissive));
    pbrShader_.setInt("uEmissiveTex", 1);

    pbrShader_.setFloat("uRoughness", roughness);
    pbrShader_.setFloat("uMetallic", metallic);
    pbrShader_.setFloat("uEmissiveScale", emissiveScale);
    pbrShader_.setInt("uIsRoad", isRoad ? 1 : 0);
    pbrShader_.setInt("uIsGlass", isGlass ? 1 : 0);
}

void Renderer::drawVehicle(const VehicleModel& model, const VehicleState& vs, const VehicleSpec& spec,
                           int paintIndex, bool headlightsOn, bool isNight, bool isShadowPass,
                           const EnvLighting&, const Mat4&) {
    const auto& paints = getPaintCatalog();
    const PaintColor& pc = paints[clampf(float(paintIndex), 0.0f, float(paints.size() - 1))];
    Color3 pcol = Color3::hex(pc.hex);
    Vec4 paintVec{pcol.r, pcol.g, pcol.b, 1.0f};

    Mat4 chassis = Mat4::trs(vs.pos, vs.yaw, -vs.groundPitch + vs.bodyPitch, vs.bodyRoll);

    if (isShadowPass) {
        shadowShader_.setInt("uInstanced", 0);
        shadowShader_.setMat4("uModel", chassis);
        model.bodyPaint.draw();
        triangles_ += model.bodyPaint.triCount();
        return;
    }

    pbrShader_.setInt("uInstanced", 0);

    // 1. Metallic car paint body
    bindPbrTextures(TexId::WHITE, TexId::WHITE, pc.roughness, pc.metallic, 0.0f, false, false);
    pbrShader_.setMat4("uModel", chassis);
    pbrShader_.setVec4("uBaseColor", paintVec);
    model.bodyPaint.draw();
    drawCalls_++; triangles_ += model.bodyPaint.triCount();

    // 2. Dark trim / grille / bumpers / wheel wells
    bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.72f, 0.15f, 0.0f, false, false);
    pbrShader_.setVec4("uBaseColor", {1, 1, 1, 1});
    model.trimDark.draw();
    drawCalls_++; triangles_ += model.trimDark.triCount();

    // 3. Chrome mirrors, badges, exhaust tips, plates
    bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.16f, 0.92f, 0.0f, false, false);
    model.mirrorsAndChrome.draw();
    drawCalls_++; triangles_ += model.mirrorsAndChrome.triCount();

    // 4. Roof accent (yellow auto canopy / SUV roof rails)
    if (model.roofAccent.valid()) {
        bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.50f, 0.10f, 0.0f, false, false);
        model.roofAccent.draw();
        drawCalls_++; triangles_ += model.roofAccent.triCount();
    }

    // 5. Interior (dashboard, seats, center console)
    bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.80f, 0.05f, 0.0f, false, false);
    model.interior.draw();
    drawCalls_++; triangles_ += model.interior.triCount();

    // 6. Animated rotating steering wheel!
    Mat4 steerMat = chassis * Mat4::translation(model.steeringWheelPos)
                  * Mat4::rotationX(-0.35f) * Mat4::rotationZ(-vs.steerAngle * 4.5f);
    pbrShader_.setMat4("uModel", steerMat);
    model.steeringWheel.draw();
    drawCalls_++; triangles_ += model.steeringWheel.triCount();

    // 7. Emissive headlights + DRLs
    float hlGlow = headlightsOn ? (isNight ? 3.2f : 1.7f) : 0.25f;
    bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.12f, 0.1f, hlGlow, false, false);
    pbrShader_.setMat4("uModel", chassis);
    model.headlights.draw();
    drawCalls_++; triangles_ += model.headlights.triCount();

    // 8. Emissive brake / taillights
    float blGlow = vs.brakeActive ? 3.6f : (isNight || headlightsOn ? 1.4f : 0.18f);
    bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.14f, 0.1f, blGlow, false, false);
    model.brakeLights.draw();
    drawCalls_++; triangles_ += model.brakeLights.triCount();

    // 9. Animated rotating & front-steering wheels (tires, customizable alloy rims, brake calipers!)
    for (int i = 0; i < 4; ++i) {
        if (spec.isThreeWheeler && i == 1) continue;
        Vec3 wo = model.wheelOffsets[i];
        wo.y += vs.suspCompression[i];
        bool isFront = (i < 2);
        Mat4 wheelBase = chassis * Mat4::translation(wo);
        if (isFront) wheelBase = wheelBase * Mat4::rotationY(vs.steerAngle);
        Mat4 wheelRot = wheelBase * Mat4::rotationX(vs.wheelSpin);

        bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.88f, 0.04f, 0.0f, false, false);
        pbrShader_.setMat4("uModel", wheelRot);
        pbrShader_.setVec4("uBaseColor", {1, 1, 1, 1});
        model.wheelTire.draw();
        drawCalls_++; triangles_ += model.wheelTire.triCount();

        bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.22f, 0.88f, 0.0f, false, false);
        model.wheelRim.draw();
        drawCalls_++; triangles_ += model.wheelRim.triCount();

        bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.35f, 0.65f, 0.0f, false, false);
        pbrShader_.setMat4("uModel", wheelBase);
        model.wheelCaliper.draw();
        drawCalls_++; triangles_ += model.wheelCaliper.triCount();
    }

    // 10. Reflective glass cabin (drawn slightly blended last for interior visibility!)
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.08f, 0.20f, 0.0f, false, true);
    pbrShader_.setMat4("uModel", chassis);
    pbrShader_.setVec4("uBaseColor", {0.22f, 0.34f, 0.44f, 0.56f});
    model.glass.draw();
    drawCalls_++; triangles_ += model.glass.triCount();
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Renderer::drawSimplifiedCar(const VehicleModel& model, const Vec3& pos, float yaw, float pitch,
                                 const Vec4& paintCol, bool brakeOn, bool headlightsOn, bool isNight,
                                 bool isShadowPass) {
    Mat4 m = Mat4::trs(pos, yaw, -pitch, 0.0f);
    if (isShadowPass) {
        shadowShader_.setInt("uInstanced", 0);
        shadowShader_.setMat4("uModel", m);
        model.lodBody.draw();
        return;
    }
    pbrShader_.setInt("uInstanced", 0);
    pbrShader_.setMat4("uModel", m);
    bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.28f, 0.50f, 0.0f, false, false);
    pbrShader_.setVec4("uBaseColor", paintCol);
    model.lodBody.draw();
    drawCalls_++; triangles_ += model.lodBody.triCount();

    // Headlights & brake lights even on AI traffic!
    bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.14f, 0.1f, headlightsOn ? (isNight ? 2.8f : 1.1f) : 0.0f, false, false);
    model.headlights.draw();
    drawCalls_++;
    bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.14f, 0.1f, brakeOn ? 3.2f : (isNight ? 1.2f : 0.0f), false, false);
    model.brakeLights.draw();
    drawCalls_++;

    // Wheels
    bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.85f, 0.1f, 0.0f, false, false);
    pbrShader_.setVec4("uBaseColor", {1, 1, 1, 1});
    for (int i = 0; i < 4; ++i) {
        Mat4 wm = m * Mat4::translation(model.wheelOffsets[i]);
        pbrShader_.setMat4("uModel", wm);
        model.wheelTire.draw();
        drawCalls_++;
    }
}

void Renderer::renderFrame(const CityWorld& world,
                           const TrafficSystem& traffic,
                           const VehicleState& player,
                           const VehicleSpec& playerSpec,
                           const VehicleModel& playerModel,
                           const VehicleModel* trafficModels,
                           const CameraController& camera,
                           const GameplayManager& gameplay,
                           int paintIndex,
                           float timeOfDayHours,
                           WeatherType weather,
                           float timeSec,
                           bool headlightsOn,
                           RenderStats& outStats) {
    if (!initialized_) return;
    drawCalls_ = 0;
    triangles_ = 0;
    visibleBuildings_ = 0;
    timeSec_ = timeSec;

    EnvLighting env = computeEnvironment(timeOfDayHours, weather);
    currentEnv_ = env;
    bool isNight = env.nightFactor > 0.35f;

    // Player headlight world positions
    Mat4 playerMat = Mat4::trs(player.pos, player.yaw, -player.groundPitch + player.bodyPitch, player.bodyRoll);
    playerHeadL_ = playerMat.transformPoint(playerModel.headlightPosL);
    playerHeadR_ = playerMat.transformPoint(playerModel.headlightPosR);
    playerHeadDir_ = (player.forward() + Vec3{0, -0.09f, 0}).normalized();
    playerHeadOn_ = headlightsOn;

    // --- PASS 1: DIRECTIONAL SHADOW MAP ---
    Vec3 lightTarget = player.pos;
    Vec3 lightEye = lightTarget + env.sunDir * 110.0f;
    Mat4 lightView = Mat4::lookAt(lightEye, lightTarget, {0, 1, 0});
    Mat4 lightProj = Mat4::ortho(-78, 78, -78, 78, 10.0f, 240.0f);
    lightSpaceMat_ = lightProj * lightView;

    if (quality_.enableShadows) {
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
        glViewport(0, 0, shadowSize_, shadowSize_);
        glClear(GL_DEPTH_BUFFER_BIT);
        glCullFace(GL_FRONT);
        shadowShader_.use();
        shadowShader_.setMat4("uLightVP", lightSpaceMat_);

        // Player shadow
        drawVehicle(playerModel, player, playerSpec, paintIndex, headlightsOn, isNight, true, env, lightSpaceMat_);

        // Nearby city buildings shadow (instanced!)
        auto drawShadowBatch = [&](const GpuMesh& mesh, const std::vector<BuildingBatchItem>& items) {
            scratchMats_.clear(); scratchCols_.clear();
            for (const auto& it : items) {
                float d2 = (it.center - player.pos).lengthSq();
                if (d2 > 110.0f * 110.0f) continue;
                scratchMats_.push_back(it.model);
                scratchCols_.push_back(it.color);
            }
            if (!scratchMats_.empty()) {
                shadowShader_.setInt("uInstanced", 1);
                mesh.drawInstanced(scratchMats_.data(), scratchCols_.data(), int(scratchMats_.size()));
            }
        };
        drawShadowBatch(world.aptWarmMesh(), world.aptWarmItems());
        drawShadowBatch(world.aptWarmMesh(), world.aptBlueItems());
        drawShadowBatch(world.glassTowerMesh(), world.glassTowerItems());
        drawShadowBatch(world.shopUnitMesh(), world.shopItems());
        shadowShader_.setInt("uInstanced", 0);
        shadowShader_.setMat4("uModel", Mat4::identity());
        world.concreteMesh().draw();
        glCullFace(GL_BACK);
    }

    // --- PASS 2: MAIN SCENE TO OFFSCREEN FBO ---
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo_);
    glViewport(0, 0, sceneW_, sceneH_);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 2A. Atmospheric Sky Dome
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    glCullFace(GL_FRONT);
    skyShader_.use();
    Mat4 viewNoTrans = camera.view();
    viewNoTrans.m[12] = viewNoTrans.m[13] = viewNoTrans.m[14] = 0.0f;
    skyShader_.setMat4("uViewProjNoTrans", camera.proj() * viewNoTrans);
    skyShader_.setVec3("uSunDir", env.sunDir);
    skyShader_.setVec3("uSunColor", env.sunColor.toVec3());
    skyShader_.setVec3("uSkyZenith", env.skyZenith.toVec3());
    skyShader_.setVec3("uSkyHorizon", env.skyHorizon.toVec3());
    skyShader_.setFloat("uNightFactor", env.nightFactor);
    skyShader_.setFloat("uCloudCover", env.cloudCover);
    skyShader_.setFloat("uTime", timeSec_);
    skyDomeMesh_.draw();
    drawCalls_++; triangles_ += skyDomeMesh_.triCount();
    glCullFace(GL_BACK);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);

    // 2B. Setup PBR shader globals
    pbrShader_.use();
    pbrShader_.setMat4("uViewProj", camera.viewProj());
    pbrShader_.setMat4("uLightSpace", lightSpaceMat_);
    pbrShader_.setVec3("uCamPos", camera.eye());
    pbrShader_.setVec3("uSunDir", env.sunDir);
    pbrShader_.setVec3("uSunColor", env.sunColor.toVec3());
    pbrShader_.setFloat("uSunIntensity", env.sunIntensity);
    pbrShader_.setVec3("uSkyZenith", env.skyZenith.toVec3());
    pbrShader_.setVec3("uSkyHorizon", env.skyHorizon.toVec3());
    pbrShader_.setVec3("uGroundAmbient", env.groundAmbient.toVec3());
    pbrShader_.setVec3("uFogColor", env.fogColor.toVec3());
    pbrShader_.setFloat("uFogDensity", env.fogDensity);
    pbrShader_.setFloat("uNightFactor", env.nightFactor);
    pbrShader_.setFloat("uWetness", env.wetness);
    pbrShader_.setInt("uUseShadows", quality_.enableShadows ? 1 : 0);
    pbrShader_.setInt("uUseReflections", quality_.enableReflections ? 1 : 0);
    pbrShader_.setInt("uUseAO", quality_.enableAO ? 1 : 0);
    pbrShader_.setInt("uHeadlightsOn", headlightsOn ? 1 : 0);
    pbrShader_.setVec3("uHeadPosL", playerHeadL_);
    pbrShader_.setVec3("uHeadPosR", playerHeadR_);
    pbrShader_.setVec3("uHeadDir", playerHeadDir_);

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);
    pbrShader_.setInt("uShadowMap", 2);

    // Static world geometry
    pbrShader_.setInt("uInstanced", 0);
    pbrShader_.setMat4("uModel", Mat4::identity());
    pbrShader_.setVec4("uBaseColor", {1, 1, 1, 1});

    bindPbrTextures(TexId::GRASS_GROUND, TexId::WHITE, 0.94f, 0.0f, 0.0f, false, false);
    world.groundMesh().draw(); drawCalls_++; triangles_ += world.groundMesh().triCount();

    bindPbrTextures(TexId::ASPHALT_ROAD, TexId::WHITE, 0.72f, 0.04f, 0.0f, true, false);
    world.roadMesh().draw(); drawCalls_++; triangles_ += world.roadMesh().triCount();
    world.parkingMesh().draw(); drawCalls_++; triangles_ += world.parkingMesh().triCount();

    bindPbrTextures(TexId::ASPHALT_HIGHWAY, TexId::WHITE, 0.68f, 0.04f, 0.0f, true, false);
    world.highwayMesh().draw(); drawCalls_++; triangles_ += world.highwayMesh().triCount();

    bindPbrTextures(TexId::PAVER_SIDEWALK, TexId::WHITE, 0.80f, 0.02f, 0.0f, false, false);
    world.sidewalkMesh().draw(); drawCalls_++; triangles_ += world.sidewalkMesh().triCount();

    bindPbrTextures(TexId::CONCRETE, TexId::WHITE, 0.84f, 0.02f, 0.0f, false, false);
    world.concreteMesh().draw(); drawCalls_++; triangles_ += world.concreteMesh().triCount();

    bindPbrTextures(TexId::CURB_STRIPES, TexId::WHITE, 0.82f, 0.02f, 0.0f, false, false);
    world.curbMesh().draw(); drawCalls_++; triangles_ += world.curbMesh().triCount();

    bindPbrTextures(TexId::ROAD_SIGN_BOARD, TexId::WHITE, 0.36f, 0.18f, 0.2f * env.nightFactor, false, false);
    world.roadSignMesh().draw(); drawCalls_++; triangles_ += world.roadSignMesh().triCount();

    // Instanced culled city batches!
    const Frustum& fr = camera.frustum();
    float maxDistSq = quality_.viewDistance * quality_.viewDistance;
    auto drawInstancedBatch = [&](const GpuMesh& mesh, const std::vector<BuildingBatchItem>& items,
                                  TexId alb, TexId emi, float rough, float metal, float emiScale, bool countBldg) {
        scratchMats_.clear(); scratchCols_.clear();
        for (const auto& it : items) {
            float d2 = (it.center - camera.eye()).lengthSq();
            if (d2 > maxDistSq + it.radius * it.radius) continue;
            if (!fr.sphereVisible(it.center, it.radius)) continue;
            scratchMats_.push_back(it.model);
            scratchCols_.push_back(it.color);
        }
        if (!scratchMats_.empty()) {
            pbrShader_.setInt("uInstanced", 1);
            bindPbrTextures(alb, emi, rough, metal, emiScale, false, false);
            mesh.drawInstanced(scratchMats_.data(), scratchCols_.data(), int(scratchMats_.size()));
            drawCalls_++;
            triangles_ += mesh.triCount() * int(scratchMats_.size());
            if (countBldg) visibleBuildings_ += int(scratchMats_.size());
        }
    };

    float nightWinGlow = env.nightFactor * 1.45f;
    drawInstancedBatch(world.aptWarmMesh(), world.aptWarmItems(),
                       TexId::FACADE_APT_WARM, TexId::FACADE_EMISSIVE_APT, 0.80f, 0.04f, nightWinGlow, true);
    drawInstancedBatch(world.aptWarmMesh(), world.aptBlueItems(),
                       TexId::FACADE_APT_BLUE, TexId::FACADE_EMISSIVE_APT, 0.78f, 0.04f, nightWinGlow, true);
    drawInstancedBatch(world.glassTowerMesh(), world.glassTowerItems(),
                       TexId::FACADE_GLASS_TOWER, TexId::FACADE_EMISSIVE_GLASS, 0.14f, 0.68f, nightWinGlow * 1.15f, true);
    drawInstancedBatch(world.shopUnitMesh(), world.shopItems(),
                       TexId::FACADE_SHOPFRONT, TexId::FACADE_EMISSIVE_SHOP, 0.72f, 0.06f, 0.15f + env.nightFactor * 1.65f, true);
    drawInstancedBatch(world.stallMesh(), world.stalls(),
                       TexId::WHITE, TexId::WHITE, 0.78f, 0.04f, 0.0f, false);
    drawInstancedBatch(world.treeTrunkMesh(), world.treeTrunks(),
                       TexId::WHITE, TexId::WHITE, 0.90f, 0.02f, 0.0f, false);
    drawInstancedBatch(world.treeCrownMesh(), world.treeCrowns(),
                       TexId::WHITE, TexId::WHITE, 0.86f, 0.0f, 0.0f, false);

    // Pedestrians
    {
        scratchMats_.clear(); scratchCols_.clear();
        for (const auto& p : world.pedestrians()) {
            if ((p.pos - camera.eye()).lengthSq() > 160.0f * 160.0f) continue;
            scratchMats_.push_back(Mat4::translation(p.pos));
            scratchCols_.push_back(p.shirtColor);
        }
        if (!scratchMats_.empty()) {
            pbrShader_.setInt("uInstanced", 1);
            bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.85f, 0.0f, 0.0f, false, false);
            world.personMesh().drawInstanced(scratchMats_.data(), scratchCols_.data(), int(scratchMats_.size()));
            drawCalls_++; triangles_ += world.personMesh().triCount() * int(scratchMats_.size());
        }
    }

    // Streetlight poles & emissive bulbs (instanced!)
    {
        scratchMats_.clear(); scratchCols_.clear();
        for (const auto& sl : world.streetLights()) {
            if ((sl.pos - camera.eye()).lengthSq() > maxDistSq) continue;
            if (!fr.sphereVisible(sl.pos + Vec3{0, 4, 0}, 6.0f)) continue;
            scratchMats_.push_back(Mat4::translation(sl.pos) * Mat4::rotationY(sl.yaw));
            scratchCols_.push_back({1, 1, 1, 1});
        }
        if (!scratchMats_.empty()) {
            pbrShader_.setInt("uInstanced", 1);
            bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.42f, 0.65f, 0.0f, false, false);
            world.lampPostMesh().drawInstanced(scratchMats_.data(), scratchCols_.data(), int(scratchMats_.size()));
            drawCalls_++;
            bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.2f, 0.0f, env.nightFactor > 0.2f ? 3.4f : 0.2f, false, false);
            world.lampBulbMesh().drawInstanced(scratchMats_.data(), scratchCols_.data(), int(scratchMats_.size()));
            drawCalls_++;
        }
    }

    // Animated Traffic Signals (3-aspect red/amber/green bulbs!)
    {
        pbrShader_.setInt("uInstanced", 0);
        for (const auto& sp : world.signalPoles()) {
            if ((sp.pos - camera.eye()).lengthSq() > 190.0f * 190.0f) continue;
            Mat4 m = Mat4::translation(sp.pos) * Mat4::rotationY(sp.yaw);
            bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.55f, 0.35f, 0.0f, false, false);
            pbrShader_.setMat4("uModel", m);
            pbrShader_.setVec4("uBaseColor", {1, 1, 1, 1});
            world.signalHousingMesh().draw();
            drawCalls_++;

            int st = world.getSignalState(sp.axisZ);
            Vec3 bPos = (st == 0) ? Vec3{0, 5.05f, 2.98f} : (st == 1 ? Vec3{0, 5.40f, 2.98f} : Vec3{0, 5.75f, 2.98f});
            Vec4 bCol = (st == 0) ? Vec4{0.1f, 1.0f, 0.35f, 1} : (st == 1 ? Vec4{1.0f, 0.78f, 0.1f, 1} : Vec4{1.0f, 0.12f, 0.12f, 1});
            bindPbrTextures(TexId::WHITE, TexId::WHITE, 0.1f, 0.0f, 3.6f, false, false);
            pbrShader_.setMat4("uModel", m * Mat4::translation(bPos));
            pbrShader_.setVec4("uBaseColor", bCol);
            world.bulbSphereMesh().draw();
            drawCalls_++;
        }
    }

    // Parked vehicles
    for (const auto& pv : world.parkedVehicles()) {
        Vec3 pos{pv.model.m[12], pv.model.m[13], pv.model.m[14]};
        if ((pos - camera.eye()).lengthSq() > 180.0f * 180.0f) continue;
        float yaw = std::atan2(pv.model.m[8], pv.model.m[10]);
        drawSimplifiedCar(trafficModels[pv.vehicleSpecId % 7], pos, yaw, 0.0f, pv.color, false, false, isNight, false);
    }

    // AI Traffic vehicles (LOD switching: detailed close, simplified far!)
    for (const auto& tc : traffic.cars()) {
        if (!tc.active) continue;
        float d2 = (tc.pos - camera.eye()).lengthSq();
        if (d2 > 260.0f * 260.0f) continue;
        if (!fr.sphereVisible(tc.pos + Vec3{0, 1, 0}, 3.5f)) continue;
        Vec4 col{tc.paint.r, tc.paint.g, tc.paint.b, 1.0f};
        drawSimplifiedCar(trafficModels[tc.vehicleSpecId % 7], tc.pos, tc.yaw, tc.groundPitch,
                          col, tc.brakeOn, isNight || weather == WeatherType::HEAVY_RAIN || weather == WeatherType::FOG, isNight, false);
    }

    // Player high-detail vehicle (skip exterior body when in cockpit camera? keep interior + hood!)
    drawVehicle(playerModel, player, playerSpec, paintIndex, headlightsOn, isNight, false, env, camera.viewProj());

    // 2C. Checkpoint Beacon / Parking Bay Guide
    if (gameplay.missionActive()) {
        Vec3 tgt = gameplay.currentTarget();
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        fxConeShader_.use();
        float pulse = 1.0f + 0.08f * std::sin(timeSec_ * 5.0f);
        fxConeShader_.setMat4("uMVP", camera.viewProj() * Mat4::translation(tgt) * Mat4::scale({pulse, 1.8f, pulse}));
        fxConeShader_.setVec4("uColor", gameplay.mode() == GameMode::PARKING ? Vec4{0.1f, 1.0f, 0.45f, 0.35f} : Vec4{0.15f, 0.88f, 1.0f, 0.38f});
        beaconMesh_.draw();
        glEnable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        drawCalls_++;
    }

    // 2D. Volumetric Streetlight & Headlight Cones (soft additive night/fog atmosphere!)
    if (quality_.enableVolumetrics && (env.nightFactor > 0.25f || weather == WeatherType::FOG)) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        fxConeShader_.use();
        float alpha = (env.nightFactor * 0.055f + (weather == WeatherType::FOG ? 0.035f : 0.0f));
        for (const auto& sl : world.streetLights()) {
            float d2 = (sl.bulbPos - camera.eye()).lengthSq();
            if (d2 > 130.0f * 130.0f) continue;
            if (!fr.sphereVisible(sl.bulbPos - Vec3{0, 3.5f, 0}, 6.0f)) continue;
            fxConeShader_.setMat4("uMVP", camera.viewProj() * Mat4::translation(sl.bulbPos));
            fxConeShader_.setVec4("uColor", {1.0f, 0.80f, 0.44f, alpha});
            world.lightConeMesh().draw();
            drawCalls_++;
        }
        glEnable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // 2E. Particles (rain streaks, road spray, drift smoke, sparks)
    if (!particles_.empty()) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        particleShader_.use();
        particleShader_.setMat4("uViewProj", camera.viewProj());
        Vec3 camFwd = (camera.target() - camera.eye()).normalized();
        Vec3 camRight = camFwd.cross({0, 1, 0}).normalized();
        Vec3 camUp = camRight.cross(camFwd).normalized();
        particleShader_.setVec3("uCamRight", camRight);
        particleShader_.setVec3("uCamUp", camUp);

        for (const auto& p : particles_) {
            float t = clampf(p.life / p.maxLife, 0.0f, 1.0f);
            bool isRain = p.vel.y < -20.0f;
            particleShader_.setInt("uIsRain", isRain ? 1 : 0);
            particleShader_.setVec3("uCenter", p.pos);
            particleShader_.setFloat("uSize", isRain ? p.size : p.size * (1.8f - t * 0.8f));
            particleShader_.setVec4("uColor", {p.color.x, p.color.y, p.color.z, p.color.w * t});
            rainQuadMesh_.draw();
        }
        drawCalls_++;
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // --- PASS 3: BLOOM BRIGHT PASS ---
    if (quality_.enableBloom) {
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo_);
        glViewport(0, 0, std::max(160, sceneW_ / 2), std::max(90, sceneH_ / 2));
        glDisable(GL_DEPTH_TEST);
        bloomBrightShader_.use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneColorTex_);
        bloomBrightShader_.setInt("uScene", 0);
        quadMesh_.draw();
        drawCalls_++;
    }

    // --- PASS 4: ACES TONE MAP, FXAA, MOTION BLUR, RAIN DROPS -> SCREEN ---
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, screenW_, screenH_);
    glDisable(GL_DEPTH_TEST);
    postShader_.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneColorTex_);
    postShader_.setInt("uScene", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloomTex_);
    postShader_.setInt("uBloom", 1);
    postShader_.setFloat("uExposure", env.exposure);
    postShader_.setInt("uEnableBloom", quality_.enableBloom ? 1 : 0);
    postShader_.setInt("uEnableFXAA", quality_.enableFXAA ? 1 : 0);
    float mblur = quality_.enableMotionBlur ? clampf((player.speedKmh - 85.0f) / 180.0f, 0.0f, 1.0f) : 0.0f;
    postShader_.setFloat("uMotionBlur", mblur);
    float rainDrops = (quality_.enableRainDrops && (weather == WeatherType::LIGHT_RAIN || weather == WeatherType::HEAVY_RAIN))
                      ? (weather == WeatherType::HEAVY_RAIN ? 1.0f : 0.55f) : 0.0f;
    postShader_.setFloat("uRainDrops", rainDrops);
    postShader_.setFloat("uTime", timeSec_);
    quadMesh_.draw();
    drawCalls_++;
    glEnable(GL_DEPTH_TEST);

    // Fill real telemetry
    outStats.drawCalls = drawCalls_;
    outStats.triangles = triangles_;
    outStats.visibleBuildings = visibleBuildings_;
    outStats.activeParticles = int(particles_.size());
    outStats.renderScale = quality_.renderScale;
}

} // namespace isd
