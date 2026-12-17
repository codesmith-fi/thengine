#version 450

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inLocalPos;
layout(location = 3) in vec4 inColor;

// Per-instance: column-major model matrix + tint (vertex buffer slot 1)
layout(location = 4) in vec4 inInstModel0;
layout(location = 5) in vec4 inInstModel1;
layout(location = 6) in vec4 inInstModel2;
layout(location = 7) in vec4 inInstModel3;
layout(location = 8) in vec4 inInstColor;

layout(location = 0) out vec3 outWorldPos;
layout(location = 1) out vec3 outWorldNormal;
layout(location = 2) out vec3 outLocalPos;
layout(location = 3) out vec4 outColor;

layout(set = 1, binding = 0) uniform SceneVertexUBO {
    mat4 viewProj;
} scene;

void main() {
    mat4 model = mat4(inInstModel0, inInstModel1, inInstModel2, inInstModel3);
    vec4 worldPos = model * vec4(inPos, 1.0);
    outWorldPos = worldPos.xyz;
    // Uniform / rigid scale: mat3(model) is a valid normal transform.
    outWorldNormal = normalize(mat3(model) * inNormal);
    outLocalPos = inLocalPos;
    outColor = inColor * inInstColor;
    gl_Position = scene.viewProj * worldPos;
}
