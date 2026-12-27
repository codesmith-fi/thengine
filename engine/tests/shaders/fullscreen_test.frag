#version 450

// Used by FullscreenPassTests.cpp: tints the sum of four inputs with the LAST
// element of a 512-byte uniform block.
layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 2, binding = 0) uniform sampler2D tex0;
layout(set = 2, binding = 1) uniform sampler2D tex1;
layout(set = 2, binding = 2) uniform sampler2D tex2;
layout(set = 2, binding = 3) uniform sampler2D tex3;

layout(set = 3, binding = 0) uniform Params {
    vec4 values[32];
} params;

void main() {
    vec4 sum = texture(tex0, inUV) + texture(tex1, inUV) + texture(tex2, inUV) + texture(tex3, inUV);
    outFragColor = vec4(sum.rgb, 1.0) * params.values[31];
}
