#version 450

layout(location = 0) out vec3 outRayDir;

// Slot 1: Camera rotation basis + perspective tangent scales (pure rotation, camera at infinity)
layout(set = 1, binding = 1) uniform SkyboxUBO {
    vec4 camRight;   // xyz = camera.right(),   w = aspect * tan(fovY * 0.5)
    vec4 camUp;      // xyz = camera.up(),      w = tan(fovY * 0.5)
    vec4 camForward; // xyz = camera.forward(), w = unused
} sky;

void main() {
    // Single fullscreen triangle covering [-1, 1]^2 in NDC at Reversed-Z far plane (z = 0.0)
    vec2 ndc = vec2(
        (gl_VertexIndex == 1) ? 3.0 : -1.0,
        (gl_VertexIndex == 2) ? 3.0 : -1.0
    );

    outRayDir = sky.camForward.xyz
              + sky.camRight.xyz * (ndc.x * sky.camRight.w)
              + sky.camUp.xyz    * (ndc.y * sky.camUp.w);

    gl_Position = vec4(ndc, 0.0, 1.0);
}
