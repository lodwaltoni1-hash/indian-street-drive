#pragma once

namespace isd {
namespace glsl {

static const char* kShadowVert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec4 aColor;
uniform mat4 uLightMVP;
void main() {
    gl_Position = uLightMVP * vec4(aPos, 1.0);
}
)";

static const char* kShadowFrag = R"(#version 300 es
precision mediump float;
void main() {}
)";

static const char* kSkyVert = R"(#version 300 es
precision highp float;
out vec3 vDir;
uniform mat4 uInvViewProj;
void main() {
    vec2 pos[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    vec2 p = pos[gl_VertexID];
    gl_Position = vec4(p, 0.9999, 1.0);
    vec4 w = uInvViewProj * vec4(p, 1.0, 1.0);
    vDir = normalize(w.xyz / max(abs(w.w), 1e-5));
}
)";

static const char* kSkyFrag = R"(#version 300 es
precision highp float;
in vec3 vDir;
out vec4 outColor;
uniform sampler2D uSkyTex;
uniform int uUseSkyTex;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uSkyZenith;
uniform vec3 uSkyHorizon;
uniform float uNightFactor;
uniform float uCloudCover;
uniform float uTime;

const float PI = 3.14159265359;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec3 d = normalize(vDir);
    vec3 col;
    if (uUseSkyTex != 0) {
        float u = atan(d.z, d.x) / (2.0 * PI) + 0.5 + uTime * 0.002;
        float v = 0.5 - asin(clamp(d.y, -1.0, 1.0)) / PI;
        col = texture(uSkyTex, vec2(u, v)).rgb;
        col = mix(col, uSkyHorizon, clamp(uCloudCover * 0.38, 0.0, 0.65));
    } else {
        float h = clamp(d.y, 0.0, 1.0);
        col = mix(uSkyHorizon, uSkyZenith, pow(h, 0.55));
    }
    // Blazing Horizon Mie sun scattering corona
    float sunDot = max(dot(d, normalize(uSunDir)), 0.0);
    col += uSunColor * pow(sunDot, 22.0) * (0.55 - 0.32 * uNightFactor);
    col += uSunColor * smoothstep(0.9985, 0.9996, sunDot) * 4.2 * (1.0 - uNightFactor * 0.7);
    if (uNightFactor > 0.25 && uCloudCover < 0.65 && d.y > 0.08) {
        vec2 suv = floor(d.xz / (d.y + 0.1) * 140.0);
        col += vec3(0.85, 0.90, 1.0) * step(0.994, hash21(suv)) * uNightFactor * (1.0 - uCloudCover) * smoothstep(0.08, 0.35, d.y);
    }
    outColor = vec4(col, 1.0);
}
)";

static const char* kPbrVert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec4 aColor;
layout(location = 4) in vec4 iCol0;
layout(location = 5) in vec4 iCol1;
layout(location = 6) in vec4 iCol2;
layout(location = 7) in vec4 iCol3;
layout(location = 8) in vec4 iColor;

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
    mat4 M = (uInstanced != 0) ? mat4(iCol0, iCol1, iCol2, iCol3) : uModel;
    vec4 wp = M * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vNormal = normalize(mat3(M) * aNormal);
    vUV = aUV;
    vColor = aColor * ((uInstanced != 0) ? iColor : uBaseColor);
    vLightPos = uLightSpace * wp;
    gl_Position = uViewProj * wp;
}
)";

static const char* kPbrFrag = R"(#version 300 es
precision highp float;
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec4 vColor;
in vec4 vLightPos;
out vec4 outColor;

uniform sampler2D uAlbedoTex;
uniform sampler2D uNormalTex;
uniform sampler2D uEmissiveTex;
uniform sampler2D uShadowMap;
uniform samplerCube uEnvCube;
uniform sampler2D uMirrorTex;

uniform vec3 uCamPos;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform float uSunIntensity;
uniform vec3 uSkyZenith;
uniform vec3 uSkyHorizon;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform float uNightFactor;
uniform float uWetness;

uniform float uMetallic;
uniform float uRoughness;
uniform float uEmissiveScale;
uniform int uIsRoad;
uniform int uIsGlass;
uniform int uIsMirror;
uniform int uUseShadows;
uniform int uUseReflections;
uniform int uUseMirrorTex;
uniform int uUseAO;
uniform int uUseSSR;
uniform int uHeadlightsOn;
uniform vec3 uHeadPosL;
uniform vec3 uHeadPosR;
uniform vec3 uHeadDir;
uniform vec3 uBrakePos;

const float PI = 3.14159265359;

float computeShadow(vec4 lp, vec3 N, vec3 L) {
    if (uUseShadows == 0) return 1.0;
    vec3 proj = lp.xyz / max(lp.w, 1e-5);
    proj.xy = proj.xy * 0.5 + 0.5;
    proj.z = proj.z * 0.5 + 0.5;
    if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) return 1.0;
    float bias = max(0.0022 * (1.0 - max(dot(N, L), 0.0)), 0.0006);
    vec2 texel = 1.0 / vec2(textureSize(uShadowMap, 0));
    float s = 0.0;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y)
            s += (proj.z - bias > texture(uShadowMap, proj.xy + vec2(x, y) * texel).r) ? 0.0 : 1.0;
    return mix(0.32, 1.0, s / 9.0);
}

float distributionGGX(vec3 N, vec3 H, float rough) {
    float a = rough * rough;
    float a2 = a * a;
    float ndh = max(dot(N, H), 0.0);
    float d = ndh * ndh * (a2 - 1.0) + 1.0;
    return a2 / max(PI * d * d, 0.0001);
}

float geometrySchlick(float ndv, float rough) {
    float r = rough + 1.0;
    float k = (r * r) / 8.0;
    return ndv / max(ndv * (1.0 - k) + k, 0.0001);
}

void main() {
    vec4 tex = texture(uAlbedoTex, vUV);
    vec3 albedo = tex.rgb * vColor.rgb;
    float alpha = tex.a * vColor.a;

    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(uSunDir);
    vec3 H = normalize(V + L);

    float metal = clamp(uMetallic, 0.0, 1.0);
    float rough = clamp(uRoughness, 0.05, 0.98);

    // Real-time rear-view & side mirrors showing actual traffic/city behind the car!
    if (uIsMirror != 0) {
        if (uUseMirrorTex != 0) {
            vec2 muv = vec2(1.0 - clamp(vUV.x, 0.0, 1.0), clamp(vUV.y, 0.0, 1.0));
            vec3 mc = texture(uMirrorTex, muv).rgb;
            outColor = vec4(mc * 0.98 + vec3(0.02), 1.0);
        } else {
            vec3 R = reflect(-V, N);
            outColor = vec4(texture(uEnvCube, R).rgb, 1.0);
        }
        return;
    }

    // Wet road puddles reflecting sky & city lights
    float puddle = 0.0;
    if (uIsRoad != 0) {
        puddle = smoothstep(0.42, 0.78, sin(vWorldPos.x * 0.16) * cos(vWorldPos.z * 0.18) * 0.5 + 0.5);
        float wet = uWetness * (0.45 + 0.55 * puddle);
        albedo *= mix(1.0, 0.40, wet);
        rough = mix(rough, 0.07, wet);
        vec3 nP = texture(uNormalTex, vUV * 4.0).xyz * 2.0 - 1.0;
        N = normalize(N + vec3(nP.x, 0.0, nP.y) * mix(0.18, 0.025, wet));
    }

    float ndl = max(dot(N, L), 0.0);
    float ndv = max(dot(N, V), 0.001);
    // Automotive clearcoat preserves rich base paint hue even at high metallic values!
    vec3 F0 = mix(vec3(0.05), albedo, metal * 0.65);
    vec3 F = F0 + (1.0 - F0) * pow(1.0 - max(dot(H, V), 0.0), 5.0);
    float D = distributionGGX(N, H, rough);
    float G = geometrySchlick(ndv, rough) * geometrySchlick(ndl, rough);
    vec3 spec = (D * G * F) / max(4.0 * ndv * ndl, 0.001);
    vec3 kD = (vec3(1.0) - F) * (1.0 - metal * 0.52);

    float sh = computeShadow(vLightPos, N, L);
    vec3 col = (kD * albedo / PI + spec * 1.15) * (uSunColor * uSunIntensity) * ndl * sh;

    // Hemisphere ambient + contact AO
    float ao = (uUseAO != 0 && uIsRoad == 0) ? mix(0.64, 1.0, clamp(vWorldPos.y / 2.2, 0.0, 1.0)) : 1.0;
    vec3 ambCol = mix(vec3(0.24, 0.22, 0.20), mix(uSkyHorizon, uSkyZenith, 0.55), N.y * 0.5 + 0.5);
    col += kD * albedo * ambCol * (0.72 + 0.28 * (1.0 - uNightFactor)) * ao;

    // Dynamic Environment Cubemap Reflection Probe!
    if (uUseReflections != 0) {
        vec3 R = reflect(-V, N);
        vec3 env = textureLod(uEnvCube, R, rough * 4.0).rgb;
        float fr = mix(0.04, 1.0, pow(1.0 - ndv, 4.0));
        float reflW = mix(0.08, 0.68, max(metal * 0.8, (1.0 - rough) * 0.58));
        if (uIsRoad != 0) {
            float wetRefl = uWetness * (0.35 + 0.65 * puddle);
            reflW = wetRefl * (uUseSSR != 0 ? 0.78 : 0.52);
        }
        col += env * fr * reflW;
        if (uIsGlass != 0) {
            float gFr = pow(1.0 - ndv, 3.0);
            col = mix(albedo * 0.35, env * 0.85, clamp(gFr * 0.9 + 0.14, 0.0, 0.75));
            alpha = clamp(vColor.a * (0.45 + gFr * 0.85), 0.14, 0.62);
        }
    }

    // Dynamic headlight beam cones + subtle localized brake glow
    if (uHeadlightsOn != 0 && (uNightFactor > 0.16 || uWetness > 0.30)) {
        vec3 hDir = normalize(uHeadDir);
        for (int i = 0; i < 2; ++i) {
            vec3 hp = (i == 0) ? uHeadPosL : uHeadPosR;
            vec3 toP = vWorldPos - hp;
            float dist = length(toP);
            if (dist < 40.0 && dist > 0.4) {
                float cone = smoothstep(0.75, 0.95, dot(toP / dist, hDir));
                float att = 1.0 / (1.0 + dist * dist * 0.022);
                col += albedo * vec3(1.0, 0.94, 0.78) * cone * att * (1.1 + uNightFactor * 1.1);
            }
        }
        vec3 toB = vWorldPos - uBrakePos;
        float bd = length(toB);
        if (bd < 2.8 && uIsRoad != 0) {
            float fade = 1.0 - smoothstep(0.6, 2.8, bd);
            fade *= fade;
            col += vec3(1.0, 0.08, 0.06) * (0.34 / (1.0 + bd * bd * 1.4)) * fade * uNightFactor;
        }
    }

    // Emissive lights & lit skyscraper windows at night
    vec3 em = texture(uEmissiveTex, vUV).rgb;
    col += albedo * uEmissiveScale * ((uIsGlass != 0) ? 0.45 : (0.50 + 0.85 * uNightFactor));
    col += em * uEmissiveScale * uNightFactor * 1.45;

    // Atmospheric distance fog
    float distCam = length(uCamPos - vWorldPos);
    float fogAmt = 1.0 - exp(-pow(distCam * uFogDensity, 1.85));
    col = mix(col, uFogColor, clamp(fogAmt, 0.0, 1.0));

    outColor = vec4(col, alpha);
}
)";

static const char* kParticleVert = R"(#version 300 es
precision highp float;
uniform mat4 uViewProj;
uniform vec3 uCenter;
uniform float uSize;
uniform vec3 uCamRight;
uniform vec3 uCamUp;
uniform int uIsRain;
out vec2 vUV;
void main() {
    vec2 corners[6] = vec2[6](
        vec2(-0.5, -0.5), vec2(0.5, -0.5), vec2(0.5, 0.5),
        vec2(-0.5, -0.5), vec2(0.5, 0.5),  vec2(-0.5, 0.5)
    );
    vec2 c = corners[gl_VertexID];
    vUV = c + 0.5;
    float w = (uIsRain != 0) ? uSize * 0.28 : uSize;
    float h = (uIsRain != 0) ? uSize * 12.0 : uSize;
    vec3 wp = uCenter + uCamRight * (c.x * w) + uCamUp * (c.y * h);
    gl_Position = uViewProj * vec4(wp, 1.0);
}
)";

static const char* kParticleFrag = R"(#version 300 es
precision mediump float;
in vec2 vUV;
uniform vec4 uColor;
out vec4 outColor;
void main() {
    vec2 p = vUV * 2.0 - 1.0;
    float d = dot(p, p);
    if (d > 1.0) discard;
    float a = (1.0 - d) * (1.0 - d) * uColor.a;
    outColor = vec4(uColor.rgb, a);
}
)";

static const char* kPostVert = R"(#version 300 es
precision highp float;
out vec2 vUV;
void main() {
    vec2 pos[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    vec2 p = pos[gl_VertexID];
    gl_Position = vec4(p, 0.0, 1.0);
    vUV = p * 0.5 + 0.5;
}
)";

static const char* kPostFrag = R"(#version 300 es
precision highp float;
in vec2 vUV;
out vec4 outColor;
uniform sampler2D uScene;
uniform float uExposure;
uniform float uBloomStrength;
uniform float uRainDrops;
uniform float uTime;
uniform int uEnableFXAA;
uniform int uEnableRTX;
uniform vec2 uSunScreenPos;
uniform float uSunVis;
uniform float uSpeedVig;
uniform vec2 uInvRes;

vec3 acesToneMap(vec3 x) {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
    vec2 uv = vUV;
    if (uRainDrops > 0.05) {
        vec2 guv = uv * vec2(18.0, 10.0) + vec2(0.0, uTime * 2.2);
        vec2 gv = fract(guv) - 0.5;
        float m = smoothstep(0.18, 0.04, length(gv)) * uRainDrops;
        uv += gv * m * 0.015;
    }

    vec3 col;
    if (uEnableRTX != 0 && uSpeedVig > 0.08) {
        // Subtle optical chromatic aberration at high speeds / nitro!
        vec2 ca = (uv - 0.5) * uSpeedVig * 0.0045;
        col.r = texture(uScene, uv + ca).r;
        col.g = texture(uScene, uv).g;
        col.b = texture(uScene, uv - ca).b;
    } else {
        col = texture(uScene, uv).rgb;
    }

    vec3 n = texture(uScene, uv + vec2(0.0, uInvRes.y)).rgb;
    vec3 s = texture(uScene, uv - vec2(0.0, uInvRes.y)).rgb;
    vec3 e = texture(uScene, uv + vec2(uInvRes.x, 0.0)).rgb;
    vec3 w = texture(uScene, uv - vec2(uInvRes.x, 0.0)).rgb;
    vec3 avg = (n + s + e + w) * 0.25;
    if (uBloomStrength > 0.01) {
        float luma = dot(avg, vec3(0.299, 0.587, 0.114));
        col += avg * smoothstep(0.80, 1.9, luma) * uBloomStrength;
    }
    if (uEnableFXAA != 0) {
        col = mix(col, avg, clamp(length(col - avg) * 1.4, 0.0, 0.42));
    }

    // RTX Volumetric Sun God-Rays (Crepuscular radial scattering, smooth & HDR-clamped)
    if (uEnableRTX != 0 && uSunVis > 0.01) {
        vec2 clampedSun = clamp(uSunScreenPos, vec2(-0.15), vec2(1.15));
        float offX = max(0.0, abs(uSunScreenPos.x - 0.5) - 0.55);
        float offY = max(0.0, abs(uSunScreenPos.y - 0.5) - 0.55);
        float sunMask = 1.0 - smoothstep(0.0, 0.55, max(offX, offY));
        if (sunMask > 0.01) {
            float dither = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
            vec2 delta = (uv - clampedSun) * (0.34 / 20.0);
            vec2 suv = uv - delta * dither;
            float illum = 1.0;
            vec3 rays = vec3(0.0);
            for (int i = 0; i < 20; ++i) {
                suv -= delta;
                vec2 sClamped = clamp(suv, 0.0, 1.0);
                vec3 sp = min(texture(uScene, sClamped).rgb, vec3(1.8));
                float luma = dot(sp, vec3(0.299, 0.587, 0.114));
                // Only scatter warm sky/sunlight near the sun direction, never red taillights
                float br = smoothstep(0.82, 1.45, luma);
                float nearSun = 1.0 - smoothstep(0.08, 0.72, length(sClamped - clampedSun));
                float skyMask = smoothstep(0.18, 0.48, sClamped.y);
                rays += sp * br * nearSun * skyMask * illum * 0.032;
                illum *= 0.92;
            }
            col += rays * vec3(1.0, 0.85, 0.62) * uSunVis * sunMask;
        }
    }

    vec2 vig = vUV * 2.0 - 1.0;
    col *= (1.0 - clamp(dot(vig, vig) * (0.14 + uSpeedVig * 0.22), 0.0, 0.45));
    col = acesToneMap(col * uExposure);
    // Warm Forza-Horizon filmic color grade (subtle golden highlights, crisp shadows)
    col = mix(col, pow(col, vec3(0.96, 0.99, 1.04)), 0.28);
    col = pow(clamp(col, 0.0, 1.0), vec3(1.0 / 2.2));
    outColor = vec4(col, 1.0);
}
)";

} // namespace glsl
} // namespace isd
