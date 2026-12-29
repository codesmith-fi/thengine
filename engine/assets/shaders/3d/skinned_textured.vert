#version 450

// skinned.vert for mesh3d_textured.frag: localPos.yz of the vertex is the
// texture coordinate, passed on as outLocalPos.xy. Keep the two in step.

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

layout(set = 1, binding = 2) uniform Skin {
    mat4 bones[64];
} skin;

void main() {
    uint packed = uint(inLocalPos.x);
    mat4 transform = mat4(0.0);
    for (uint i = 0; i < 4; ++i) {
        transform += inColor[i] * skin.bones[packed & 63u];
        packed >>= 6u;
    }
    vec4 world = obj.model * transform * vec4(inPos, 1.0);
    mat3 linear = mat3(transform);
    vec3 n = inNormal;
    if (abs(determinant(linear)) > 1e-7)
        n = transpose(inverse(linear)) * n;
    outWorldPos = world.xyz;
    outWorldNormal = normalize(mat3(obj.normalMatrix) * n);
    outLocalPos = vec3(inLocalPos.yz, 0.0);
    outColor = vec4(1.0);
    gl_Position = scene.viewProj * world;
}
