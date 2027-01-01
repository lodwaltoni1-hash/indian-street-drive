#version 450

layout(location = 0) in vec3 vWorldPos;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec2 vUV;
layout(location = 3) in vec4 vColor;
layout(location = 4) in vec4 vLightPos;

layout(set = 0, binding = 0) uniform FrameUBO {
    mat4 uViewProj;
    mat4 uLightSpace;
    vec4 uCamPos;
    vec4 uSunDir;
    vec4 uSunColor;
    vec4 uSkyZenith;
    vec4 uSkyHorizon;
    vec4 uFogColor;
    vec4 uHeadPosL;
    vec4 uHeadPosR;
    vec4 uHeadDir;
    vec4 uBrakePos;
    vec4 uFlags;
} frame;

layout(set = 0, binding = 1) uniform sampler2D uAlbedoTex;
layout(set = 0, binding = 2) uniform sampler2D uNormalTex;
layout(set = 0, binding = 3) uniform sampler2D uEmissiveTex;
layout(set = 0, binding = 4) uniform sampler2D uShadowMap;
layout(set = 0, binding = 5) uniform samplerCube uEnvCube;
layout(set = 0, binding = 6) uniform sampler2D uMirrorTex;

layout(push_constant) uniform ObjectPC {
    mat4 uModel;
    vec4 uBaseColor;
    vec4 uMatParams; // x=metallic, y=roughness, z=emissiveScale, w=flags
} obj;

layout(location = 0) out vec4 outColor;

const float PI = 3.14159265359;

float computeShadow(vec4 lp, vec3 N, vec3 L) {
    if (frame.uHeadPosR.w < 0.5) return 1.0;
    vec3 proj = lp.xyz / max(lp.w, 1e-5);
    proj.xy = proj.xy * 0.5 + 0.5;
    if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) return 1.0;
    float bias = max(0.0018 * (1.0 - max(dot(N, L), 0.0)), 0.0005);
    vec2 texel = 1.0 / vec2(textureSize(uShadowMap, 0));
    float s = 0.0;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y)
            s += (proj.z - bias > texture(uShadowMap, proj.xy + vec2(x, y) * texel).r) ? 0.0 : 1.0;
    return mix(0.28, 1.0, s / 9.0);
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
    float flags = obj.uMatParams.w;
    bool isRoad = (mod(flags, 2.0) >= 1.0);
    bool isGlass = (mod(floor(flags / 2.0), 2.0) >= 1.0);
    bool isMirror = (mod(floor(flags / 4.0), 2.0) >= 1.0);

    vec4 tex = texture(uAlbedoTex, vUV);
    vec3 albedo = tex.rgb * vColor.rgb;
    float alpha = tex.a * vColor.a;

    vec3 N = normalize(vNormal);
    vec3 V = normalize(frame.uCamPos.xyz - vWorldPos);
    vec3 L = normalize(frame.uSunDir.xyz);
    vec3 H = normalize(V + L);

    float metal = clamp(obj.uMatParams.x, 0.0, 1.0);
    float rough = clamp(obj.uMatParams.y, 0.05, 0.98);
    float wetness = frame.uSkyHorizon.a;
    float nightFactor = frame.uSkyZenith.a;

    // Live rear-view & side mirror reflection quad!
    if (isMirror) {
        if (frame.uFlags.y > 0.5) {
            vec2 muv = vec2(1.0 - clamp(vUV.x, 0.0, 1.0), clamp(vUV.y, 0.0, 1.0));
            vec3 mCol = texture(uMirrorTex, muv).rgb;
            outColor = vec4(mCol * 0.96 + vec3(0.03), 1.0);
        } else {
            vec3 R = reflect(-V, N);
            outColor = vec4(texture(uEnvCube, R).rgb, 1.0);
        }
        return;
    }

    // Wet road puddles & darkened asphalt
    if (isRoad) {
        float puddle = smoothstep(0.42, 0.78, sin(vWorldPos.x * 0.17) * cos(vWorldPos.z * 0.19) * 0.5 + 0.5);
        float wet = wetness * (0.45 + 0.55 * puddle);
        albedo *= mix(1.0, 0.42, wet);
        rough = mix(rough, 0.09, wet);
        vec3 nPert = texture(uNormalTex, vUV * 4.0).xyz * 2.0 - 1.0;
        N = normalize(N + vec3(nPert.x, 0.0, nPert.y) * mix(0.18, 0.03, wet));
    }

    float ndl = max(dot(N, L), 0.0);
    float ndv = max(dot(N, V), 0.001);
    vec3 F0 = mix(vec3(0.05), albedo, metal * 0.65);
    vec3 F = F0 + (1.0 - F0) * pow(1.0 - max(dot(H, V), 0.0), 5.0);
    float D = distributionGGX(N, H, rough);
    float G = geometrySchlick(ndv, rough) * geometrySchlick(ndl, rough);
    vec3 spec = (D * G * F) / max(4.0 * ndv * ndl, 0.001);
    vec3 kD = (vec3(1.0) - F) * (1.0 - metal * 0.52);

    float sh = computeShadow(vLightPos, N, L);
    vec3 sunCol = frame.uSunColor.rgb * frame.uSunColor.a;
    vec3 col = (kD * albedo / PI + spec * 1.15) * sunCol * ndl * sh;

    // Hemisphere IBL + contact AO
    float ao = 1.0;
    if (frame.uFlags.x > 0.5 && !isRoad) {
        ao = mix(0.64, 1.0, clamp(vWorldPos.y / 2.2, 0.0, 1.0));
    }
    vec3 ambCol = mix(vec3(0.24, 0.22, 0.20), mix(frame.uSkyHorizon.rgb, frame.uSkyZenith.rgb, 0.55), N.y * 0.5 + 0.5);
    col += kD * albedo * ambCol * (0.72 + 0.28 * (1.0 - nightFactor)) * ao;

    // Environment cubemap reflection probe!
    if (frame.uHeadDir.w > 0.5) {
        vec3 R = reflect(-V, N);
        vec3 env = textureLod(uEnvCube, R, rough * 4.0).rgb;
        float fr = mix(0.04, 1.0, pow(1.0 - ndv, 4.0));
        float reflW = mix(0.08, 0.68, max(metal * 0.8, (1.0 - rough) * 0.58));
        col += env * fr * reflW;
        if (isGlass) {
            float gFr = pow(1.0 - ndv, 3.0);
            col = mix(albedo * 0.35, env * 0.85, clamp(gFr * 0.9 + 0.14, 0.0, 0.75));
            alpha = clamp(vColor.a * (0.45 + gFr * 0.85), 0.14, 0.62);
        }
    }

    // Dynamic headlight cones on road / nearby surfaces at dusk & night
    if (frame.uHeadPosL.w > 0.5 && (nightFactor > 0.18 || wetness > 0.35)) {
        vec3 hDir = normalize(frame.uHeadDir.xyz);
        for (int i = 0; i < 2; ++i) {
            vec3 hp = (i == 0) ? frame.uHeadPosL.xyz : frame.uHeadPosR.xyz;
            vec3 toP = vWorldPos - hp;
            float dist = length(toP);
            if (dist < 40.0 && dist > 0.4) {
                vec3 dir = toP / dist;
                float cone = smoothstep(0.75, 0.95, dot(dir, hDir));
                float att = 1.0 / (1.0 + dist * dist * 0.022);
                col += albedo * vec3(1.0, 0.94, 0.78) * cone * att * (1.1 + nightFactor * 1.1);
            }
        }
        // Subtle localized red brake glow behind car
        vec3 toB = vWorldPos - frame.uBrakePos.xyz;
        float bd = length(toB);
        if (bd < 2.6 && isRoad) {
            col += vec3(1.0, 0.08, 0.06) * (0.28 / (1.0 + bd * bd * 2.2)) * nightFactor;
        }
    }

    // Emissive lights & lit skyscraper windows at night
    vec3 em = texture(uEmissiveTex, vUV).rgb;
    col += albedo * obj.uMatParams.z * (isGlass ? 0.5 : (0.55 + 0.85 * nightFactor));
    col += em * obj.uMatParams.z * nightFactor * 1.45;

    // Exponential-squared distance atmospheric fog
    float distCam = length(frame.uCamPos.xyz - vWorldPos);
    float fogAmt = 1.0 - exp(-pow(distCam * frame.uFogColor.a, 1.85));
    col = mix(col, frame.uFogColor.rgb, clamp(fogAmt, 0.0, 1.0));

    outColor = vec4(col, alpha);
}
