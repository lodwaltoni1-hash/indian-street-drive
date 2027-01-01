#version 450

layout(location = 0) in vec2 vUV;
layout(location = 1) in vec4 vColor;
layout(location = 0) out vec4 outColor;

void main() {
    vec2 p = vUV * 2.0 - 1.0;
    float d = dot(p, p);
    if (d > 1.0) discard;
    float alpha = (1.0 - d) * (1.0 - d) * vColor.a;
    outColor = vec4(vColor.rgb, alpha);
}
