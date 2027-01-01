#version 450

layout(location = 0) in vec3 vDir;
layout(location = 0) out vec4 outColor;

layout(push_constant) uniform SkyPC {
    mat4 uInvViewProj;
    vec4 uSunDir;
    vec4 uSkyZenith;
    vec4 uSkyHorizon;
    vec4 uSunColor;
} pc;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec3 d = normalize(vDir);
    float h = clamp(d.y, 0.0, 1.0);
    vec3 col = mix(pc.uSkyHorizon.rgb, pc.uSkyZenith.rgb, pow(h, 0.55));

    vec3 sunDir = normalize(pc.uSunDir.xyz);
    float sunDot = max(dot(d, sunDir), 0.0);
    float night = pc.uSunDir.w;
    col += pc.uSunColor.rgb * pow(sunDot, 28.0) * (0.48 - 0.30 * night);
    col += pc.uSunColor.rgb * smoothstep(0.9985, 0.9996, sunDot) * 4.5 * (1.0 - night * 0.65);

    // Drifting procedural clouds
    if (d.y > 0.03) {
        vec2 cuv = (d.xz / (d.y + 0.16)) * 1.4 + vec2(pc.uSkyHorizon.w * 0.015, 0.0);
        float n = sin(cuv.x * 2.1 + sin(cuv.y * 1.7)) * cos(cuv.y * 2.4 - sin(cuv.x * 1.4));
        float cloud = smoothstep(0.75 - pc.uSkyZenith.w * 0.75, 1.05, n * 0.5 + 0.5);
        vec3 cCol = mix(vec3(0.95, 0.96, 0.98), pc.uSkyHorizon.rgb * 0.55, night * 0.7 + pc.uSkyZenith.w * 0.35);
        col = mix(col, cCol, cloud * 0.52 * smoothstep(0.03, 0.25, d.y));
    }

    // Night stars (hidden under heavy monsoon cloud cover)
    if (night > 0.25 && pc.uSkyZenith.w < 0.65 && d.y > 0.08) {
        vec2 suv = floor(d.xz / (d.y + 0.1) * 140.0);
        float st = step(0.994, hash21(suv));
        col += vec3(0.85, 0.90, 1.0) * st * night * (1.0 - pc.uSkyZenith.w) * smoothstep(0.08, 0.35, d.y);
    }

    outColor = vec4(col, 1.0);
}
