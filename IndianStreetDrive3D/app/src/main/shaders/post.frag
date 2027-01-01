#version 450

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D uScene;

layout(push_constant) uniform PostPC {
    vec4 uParams; // x=exposure, y=bloomStrength, z=rainDrops, w=timeSec
    vec4 uFlags;  // x=fxaa, y=speedLines, z=invW, w=invH
} pc;

vec3 acesToneMap(vec3 x) {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
    vec2 uv = vUV;
    // Rain droplets shimmer on windshield/lens during heavy rain
    if (pc.uParams.z > 0.05) {
        vec2 guv = uv * vec2(18.0, 10.0) + vec2(0.0, pc.uParams.w * 2.2);
        vec2 gv = fract(guv) - 0.5;
        float d = length(gv);
        float m = smoothstep(0.18, 0.04, d) * pc.uParams.z;
        uv += gv * m * 0.015;
    }

    vec3 col = texture(uScene, uv).rgb;

    // Simple crisp 5-tap FXAA-like smoothing + subtle bloom glow
    if (pc.uFlags.x > 0.5 || pc.uParams.y > 0.01) {
        vec2 tx = vec2(pc.uFlags.z, pc.uFlags.w);
        vec3 n = texture(uScene, uv + vec2(0.0, tx.y)).rgb;
        vec3 s = texture(uScene, uv - vec2(0.0, tx.y)).rgb;
        vec3 e = texture(uScene, uv + vec2(tx.x, 0.0)).rgb;
        vec3 w = texture(uScene, uv - vec2(tx.x, 0.0)).rgb;
        if (pc.uParams.y > 0.01) {
            vec3 avg = (n + s + e + w) * 0.25;
            float luma = dot(avg, vec3(0.299, 0.587, 0.114));
            col += avg * smoothstep(0.85, 2.0, luma) * pc.uParams.y;
        }
        if (pc.uFlags.x > 0.5) {
            vec3 edgeAvg = (n + s + e + w) * 0.25;
            float diff = length(col - edgeAvg);
            col = mix(col, edgeAvg, clamp(diff * 1.4, 0.0, 0.42));
        }
    }

    // Subtle high-speed vignette
    vec2 vig = vUV * 2.0 - 1.0;
    float vAmt = clamp(dot(vig, vig) * (0.14 + pc.uFlags.y * 0.22), 0.0, 0.45);
    col *= (1.0 - vAmt);

    col = acesToneMap(col * pc.uParams.x);
    col = pow(col, vec3(1.0 / 2.2));
    outColor = vec4(col, 1.0);
}
