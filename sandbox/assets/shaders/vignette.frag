#version 450

// Example fragment shader for thengine::FullscreenPass.
layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 2, binding = 0) uniform sampler2D sceneTex;

layout(set = 3, binding = 0) uniform VignetteParams {
    vec4 color; // rgb = edge color, a = strength (0 = off)
    vec4 shape; // x = inner radius, y = outer radius, z = aspect (w/h)
} params;

void main() {
    vec3 scene = texture(sceneTex, inUV).rgb;
    vec2 p = inUV * 2.0 - 1.0;
    // Keep the falloff round when the window is wider than it is tall.
    p.x *= params.shape.z;
    float dist = length(p) / length(vec2(params.shape.z, 1.0));
    float edge = smoothstep(params.shape.x, params.shape.y, dist) * params.color.a;
    outFragColor = vec4(mix(scene, params.color.rgb, edge), 1.0);
}
