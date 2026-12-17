#version 450

layout(location = 0) out vec2 outUV;

// Fullscreen triangle; UV (0,0) at top-left to match sprite/ortho convention.
void main() {
    vec2 uv = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    outUV = uv;
    gl_Position = vec4(uv * vec2(2.0, -2.0) + vec2(-1.0, 1.0), 0.0, 1.0);
}
