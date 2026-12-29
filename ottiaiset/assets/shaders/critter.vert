#version 450
// A critter's skin: every vertex follows one bone of the palette, as in the
// engine's skinned.vert, and carries what it is (skin, eye, pupil, jaw) so that
// one draw paints the whole animal.

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inLocalPos; // x: bone, y: kind of surface
layout(location = 3) in vec4 inColor;

layout(location = 0) out vec3 outWorldPos;
layout(location = 1) out vec3 outWorldNormal;
layout(location = 2) out vec3 outLocalPos;
layout(location = 3) out vec4 outColor;

layout(set = 1, binding = 0) uniform SceneVertexUBO {
    mat4 viewProj;
} scene;

layout(set = 1, binding = 1) uniform ObjectVertexUBO {
    mat4 model;
    mat4 normalMatrix;
} obj;

layout(set = 1, binding = 2) uniform Skin {
    mat4 bones[64]; // the last one holds the skin colour in its first column
} skin;

void main() {
    mat4 bone = skin.bones[uint(inLocalPos.x) & 63u];
    vec4 world = obj.model * bone * vec4(inPos, 1.0);
    // Cofactors: the normal matrix up to scale, safe for flattened bones.
    mat3 m = mat3(bone);
    vec3 n = mat3(cross(m[1], m[2]), cross(m[2], m[0]), cross(m[0], m[1])) * inNormal;
    int kind = int(inLocalPos.y + 0.5);
    vec3 colour = kind == 1 ? vec3(0.95, 0.96, 1.0)
                : kind == 2 ? vec3(0.03, 0.03, 0.06)
                : kind == 3 ? vec3(1.0, 0.22, 0.2)
                : kind == 4 ? skin.bones[63][0].rgb * 0.6
                : skin.bones[63][0].rgb;
    outWorldPos = world.xyz;
    outWorldNormal = normalize(mat3(obj.normalMatrix) * n + vec3(0.0, 1e-6, 0.0));
    outLocalPos = inPos;
    outColor = vec4(colour, 1.0);
    gl_Position = scene.viewProj * world;
}
