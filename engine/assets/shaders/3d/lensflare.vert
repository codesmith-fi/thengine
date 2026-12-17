#version 450

layout(location = 0) out vec2 outUV;

void main() {
    // Vertexless fullscreen triangle covering [-1, 1]^2 in NDC
    vec2 ndc = vec2(
        (gl_VertexIndex == 1) ? 3.0 : -1.0,
        (gl_VertexIndex == 2) ? 3.0 : -1.0
    );

    // Map NDC (+Y up) to screen UV [0, 1] (top-left = (0,0), bottom-right = (1,1))
    outUV = vec2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    gl_Position = vec4(ndc, 0.0, 1.0);
}
