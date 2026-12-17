#version 450

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inLocalPos;
layout(location = 3) in vec4 inColor;

layout(location = 0) out vec3 outWorldPos;
layout(location = 1) out vec3 outWorldNormal;
layout(location = 2) out vec3 outLocalPos;
layout(location = 3) out vec4 outColor;

// Slot 0: Scene UBO (bound once per 3D render pass)
layout(set = 1, binding = 0) uniform SceneVertexUBO {
    mat4 viewProj;
} scene;

// Slot 1: Per-object UBO (normalMatrix precomputed on CPU)
layout(set = 1, binding = 1) uniform ObjectVertexUBO {
    mat4 model;
    mat4 normalMatrix;
} obj;

void main() {
    vec4 worldPos = obj.model * vec4(inPos, 1.0);
    outWorldPos = worldPos.xyz;
    outWorldNormal = normalize(mat3(obj.normalMatrix) * inNormal);
    outLocalPos = inLocalPos;
    outColor = inColor;

    gl_Position = scene.viewProj * worldPos;
}
