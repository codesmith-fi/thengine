#version 450

// World-space black-hole quad (SDL3 GPU / Vulkan GLSL).
// Port of the user Gargantua vert (#version 330): model → world → clip.
// Combat currently composites via fullscreen.vert + black_hole.frag mid-bloom;
// this vert is kept for a future true world-quad draw path / ContentManager load.

layout(location = 0) in vec2 inPos;
layout(location = 1) in vec2 inUV;
layout(location = 2) in vec4 inColor;

layout(location = 0) out vec2 outUV;
layout(location = 1) out vec2 outWorldPos;

layout(set = 1, binding = 0) uniform Constants {
    mat4 transform; // viewProjection * model (engine SpriteBatch convention)
    vec4 tint;
} pc;

void main() {
    outUV = inUV;
    // inPos is already in world space when the CPU builds a translated/scaled quad;
    // transform is the camera viewProjection only in that path.
    outWorldPos = inPos;
    gl_Position = pc.transform * vec4(inPos, 0.0, 1.0);
}
