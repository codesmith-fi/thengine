#version 450

// Reuses Vertex3D layout:
//   loc 0 (position): seedPos in [0, boxSize]^3
//   loc 1 (normal):   (isTail [0/1], brightness [0.4..1.0], unused)
//   loc 2 (localPos): unused
//   loc 3 (color):    subtle blue-white to warm-yellow tint
layout(location = 0) in vec3 inSeedPos;
layout(location = 1) in vec3 inParams;
layout(location = 2) in vec3 inUnused;
layout(location = 3) in vec4 inColor;

layout(location = 0) out vec4 outColor;

// Slot 0: Scene UBO (camera-relative Reversed-Z ViewProj, pushed once per pass)
layout(set = 1, binding = 0) uniform SceneVertexUBO {
    mat4 viewProj;
} scene;

// Slot 1: Space Dust UBO (pushed once for the entire 1500-particle batch)
layout(set = 1, binding = 1) uniform SpaceDustUBO {
    vec4 cameraPosBoxSize; // xyz = world cameraPos, w = boxSize
    vec4 velocityStreak;   // xyz = ship velocity, w = streakFactor
    vec4 streakLimits;     // x = minLen, y = maxLen, z = nearFadeDist, w = edgeMarginRatio
} dust;

void main() {
    float boxSize = max(dust.cameraPosBoxSize.w, 1.0);
    float isTail = inParams.x;
    float brightness = inParams.y;

    // Wrap particle seamlessly around camera in [-boxSize/2, +boxSize/2]^3
    vec3 relPos = (fract((inSeedPos - dust.cameraPosBoxSize.xyz) / boxSize) - 0.5) * boxSize;

    vec3 vel = dust.velocityStreak.xyz;
    float speed = length(vel);
    float minLen = dust.streakLimits.x;
    float maxLen = dust.streakLimits.y;

    vec3 streakVec;
    if (speed > 0.15) {
        float streakLen = clamp(speed * dust.velocityStreak.w, minLen, maxLen);
        streakVec = (vel / speed) * streakLen;
    } else {
        // Stationary: tiny screen-visible perpendicular stub so stars appear as crisp points
        vec3 refUp = (abs(relPos.y) < 0.9 * max(length(relPos), 1.0e-3))
                         ? vec3(0.0, 1.0, 0.0)
                         : vec3(1.0, 0.0, 0.0);
        vec3 perp = normalize(cross(relPos, refUp));
        streakVec = perp * (minLen * 0.45);
    }

    vec3 finalPos = relPos - streakVec * isTail;

    // Smooth fade near cube boundaries (eliminates wrapping pop)
    vec3 edgeDist = (boxSize * 0.5) - abs(relPos);
    float minEdge = min(edgeDist.x, min(edgeDist.y, edgeDist.z));
    float edgeFade = smoothstep(0.0, boxSize * dust.streakLimits.w, minEdge);

    // Smooth fade very close to camera
    float dist = length(relPos);
    float nearDist = max(dust.streakLimits.z, 0.5);
    float nearFade = smoothstep(nearDist, nearDist * 2.8, dist);

    // Bright head tapering softly into the trailing tail
    float tailFade = mix(1.0, 0.18, isTail);
    float speedBoost = mix(0.75, 1.15, clamp(speed / 60.0, 0.0, 1.0));

    float alpha = edgeFade * nearFade * tailFade * brightness * inColor.a * speedBoost;
    outColor = vec4(inColor.rgb * brightness, clamp(alpha, 0.0, 1.0));

    gl_Position = scene.viewProj * vec4(finalPos, 1.0);
}
