#version 450

// Metaball water. The input holds a soft white dot for each particle on black;
// where the dots add up past a threshold there is water, so nearby particles
// flow together into one body with a bright surface.

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D u_field;

const float kSurface = 0.42;

void main() {
    float v = texture(u_field, inUV).r;
    float body = smoothstep(kSurface - 0.05, kSurface + 0.05, v);
    if (body <= 0.0) {
        discard;
    }
    // A thin bright skin just inside the edge, darker towards the middle.
    float skin = 1.0 - smoothstep(kSurface + 0.05, kSurface + 0.28, v);
    float depth = smoothstep(kSurface, 0.7, v); // flat inside, no dot pattern
    vec3 color = mix(vec3(0.10, 0.40, 0.90), vec3(0.02, 0.17, 0.55), depth);
    color = mix(color, vec3(0.45, 0.85, 1.00), skin);
    outColor = vec4(color, body * mix(0.72, 0.95, skin));
}
