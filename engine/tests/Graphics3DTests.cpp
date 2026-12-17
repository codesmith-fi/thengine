#include "thengine/graphics3d/Camera3D.h"
#include "thengine/graphics3d/Frustum3D.h"
#include "thengine/graphics3d/InstanceBatch3D.h"
#include "thengine/graphics3d/Light3D.h"
#include "thengine/graphics3d/MeshRenderer3D.h"
#include "thengine/graphics3d/ParticleSystem3D.h"
#include "thengine/graphics3d/Primitives3D.h"
#include "thengine/graphics3d/Vertex3D.h"
#include "thengine/primitives/Color.h"
#include "thengine/math/Math.h"
#include "thengine/math/Matrix4x4.h"
#include "thengine/math/Quaternion.h"
#include "thengine/math/Vector3.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace thengine;
using namespace thengine::g3d;

int g_failures = 0;

void expect(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++g_failures;
    }
}

bool nearEqual(float a, float b, float eps = 1.0e-4f) {
    return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) <= eps;
}

bool vecNear(const Vector3& a, const Vector3& b, float eps = 1.0e-4f) {
    return nearEqual(a.x, b.x, eps) && nearEqual(a.y, b.y, eps) && nearEqual(a.z, b.z, eps);
}

bool isFiniteVec3(const Vector3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

void projectPoint(const Matrix4x4& m, const Vector3& p, float& ndcX, float& ndcY, float& ndcZ) {
    const float cx = m.m[0] * p.x + m.m[4] * p.y + m.m[8]  * p.z + m.m[12];
    const float cy = m.m[1] * p.x + m.m[5] * p.y + m.m[9]  * p.z + m.m[13];
    const float cz = m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z + m.m[14];
    const float cw = m.m[3] * p.x + m.m[7] * p.y + m.m[11] * p.z + m.m[15];
    ndcX = cx / cw;
    ndcY = cy / cw;
    ndcZ = cz / cw;
}

void testMatrix4x4() {
    const float nearZ = 0.5f;
    const float farZ = 1000.0f;
    const float fovY = math::degToRad(60.0f);
    const float aspect = 16.0f / 9.0f;

    const Matrix4x4 proj = Matrix4x4::createPerspectiveZeroToOne(fovY, aspect, nearZ, farZ);

    float nx = 0.0f, ny = 0.0f, nz = 0.0f;
    projectPoint(proj, Vector3(0.0f, 0.0f, -nearZ), nx, ny, nz);
    expect(nearEqual(nx, 0.0f) && nearEqual(ny, 0.0f) && nearEqual(nz, 0.0f, 1.0e-5f),
           "PerspectiveZeroToOne: -nearZ maps to depth 0.0");

    projectPoint(proj, Vector3(0.0f, 0.0f, -farZ), nx, ny, nz);
    expect(nearEqual(nx, 0.0f) && nearEqual(ny, 0.0f) && nearEqual(nz, 1.0f, 1.0e-5f),
           "PerspectiveZeroToOne: -farZ maps to depth 1.0");

    projectPoint(proj, Vector3(1.0f, 2.0f, -10.0f), nx, ny, nz);
    expect(nx > 0.0f && ny > 0.0f && nz > 0.0f && nz < 1.0f,
           "PerspectiveZeroToOne: (+X, +Y, -10) maps to +X, +Y, depth in (0, 1)");

    const Matrix4x4 trs =
        Matrix4x4::createTranslation(10.0f, -20.0f, 30.0f) *
        Matrix4x4::createRotationZ(math::PI * 0.5f) *
        Matrix4x4::createScale(2.0f, 3.0f, 4.0f);

    const Vector3 pt = trs.transformPoint(Vector3(1.0f, 0.0f, 0.0f));
    // Scale (2, 0, 0) -> RotZ(+90 deg) (0, 2, 0) -> Translate (10, -18, 30)
    expect(vecNear(pt, Vector3(10.0f, -18.0f, 30.0f)),
           "Matrix4x4::transformPoint applies scale, rotation, and translation");

    const Vector3 dir = trs.transformDirection(Vector3(1.0f, 0.0f, 0.0f));
    // Direction ignores translation -> (0, 2, 0)
    expect(vecNear(dir, Vector3(0.0f, 2.0f, 0.0f)),
           "Matrix4x4::transformDirection ignores translation");

    // Reversed-Z perspective (near -> 1.0, far -> 0.0, star-system scale)
    const float revNear = 0.1f;
    const float revFar = 500000.0f;
    const Matrix4x4 projRev = Matrix4x4::createPerspectiveReversedZ(fovY, aspect, revNear, revFar);
    projectPoint(projRev, Vector3(0.0f, 0.0f, -revNear), nx, ny, nz);
    expect(nearEqual(nx, 0.0f) && nearEqual(ny, 0.0f) && nearEqual(nz, 1.0f, 1.0e-5f),
           "PerspectiveReversedZ: -nearZ maps to depth 1.0");

    projectPoint(projRev, Vector3(0.0f, 0.0f, -revFar), nx, ny, nz);
    expect(nearEqual(nx, 0.0f) && nearEqual(ny, 0.0f) && nearEqual(nz, 0.0f, 1.0e-5f),
           "PerspectiveReversedZ: -farZ maps to depth 0.0");

    float zClose = 0.0f, zMid = 0.0f, zFarObj = 0.0f;
    projectPoint(projRev, Vector3(0.0f, 0.0f, -10.0f), nx, ny, zClose);
    projectPoint(projRev, Vector3(0.0f, 0.0f, -1000.0f), nx, ny, zMid);
    projectPoint(projRev, Vector3(0.0f, 0.0f, -100000.0f), nx, ny, zFarObj);
    expect(zClose > zMid && zMid > zFarObj && zFarObj > 0.0f,
           "PerspectiveReversedZ: closer objects have strictly greater depth across star-system range");

    // Infinite Far-Plane Reversed-Z perspective (near -> 1.0, infinity -> 0.0)
    const Matrix4x4 projInf = Matrix4x4::createPerspectiveInfiniteReversedZ(fovY, aspect, revNear);
    projectPoint(projInf, Vector3(0.0f, 0.0f, -revNear), nx, ny, nz);
    expect(nearEqual(nx, 0.0f) && nearEqual(ny, 0.0f) && nearEqual(nz, 1.0f, 1.0e-5f),
           "PerspectiveInfiniteReversedZ: -nearZ maps to depth 1.0");
    float zInf10 = 0.0f, zInf100k = 0.0f, zInf10M = 0.0f;
    projectPoint(projInf, Vector3(0.0f, 0.0f, -10.0f), nx, ny, zInf10);
    projectPoint(projInf, Vector3(0.0f, 0.0f, -100000.0f), nx, ny, zInf100k);
    projectPoint(projInf, Vector3(0.0f, 0.0f, -10000000.0f), nx, ny, zInf10M);
    expect(zInf10 > zInf100k && zInf100k > zInf10M && zInf10M > 0.0f,
           "PerspectiveInfiniteReversedZ: strictly positive monotonic depth across 10,000 km");

    // CPU computeNormalMatrix fast-path (rigid & massive uniform stellar scale)
    const Quaternion starRot =
        Quaternion::fromAxisAngle(Vector3(0.3f, 0.9f, -0.2f).normalized(), math::degToRad(47.0f));
    const Matrix4x4 uniformStar =
        Matrix4x4::createTranslation(12000.0f, -4000.0f, 35000.0f) *
        starRot.toMatrix4x4() *
        Matrix4x4::createScale(680.0f, 680.0f, 680.0f);
    const Matrix4x4 starNormMat = Matrix4x4::computeNormalMatrix(uniformStar);
    const Vector3 testLocalN = Vector3(0.5f, -0.7f, 0.4f).normalized();
    expect(vecNear(starNormMat.transformDirection(testLocalN).normalized(),
                   starRot.rotate(testLocalN), 1.0e-4f),
           "Matrix4x4::computeNormalMatrix fast-path matches rotation on massive uniform scale");

    // CPU computeNormalMatrix under non-uniform scale + rotation
    const Matrix4x4 nonUniform =
        Matrix4x4::createRotationY(math::degToRad(33.0f)) *
        Matrix4x4::createScale(4.0f, 0.5f, 2.0f);
    const Matrix4x4 normMat = Matrix4x4::computeNormalMatrix(nonUniform);
    const Vector3 t1 = nonUniform.transformDirection(Vector3(1.0f, 1.0f, 0.0f)).normalized();
    const Vector3 t2 = nonUniform.transformDirection(Vector3(0.0f, 1.0f, 1.0f)).normalized();
    const Vector3 origNormal = Vector3(1.0f, 1.0f, 0.0f).cross(Vector3(0.0f, 1.0f, 1.0f)).normalized();
    const Vector3 xformNormal = normMat.transformDirection(origNormal).normalized();
    expect(nearEqual(xformNormal.dot(t1), 0.0f, 1.0e-4f) &&
           nearEqual(xformNormal.dot(t2), 0.0f, 1.0e-4f),
           "Matrix4x4::computeNormalMatrix keeps normals orthogonal to tangents under non-uniform scale");
}

void testQuaternion() {
    const Quaternion q =
        Quaternion::fromAxisAngle(Vector3(0.0f, 1.0f, 0.0f), math::degToRad(37.0f)) *
        Quaternion::fromAxisAngle(Vector3(1.0f, 0.0f, 0.0f), math::degToRad(-23.0f)) *
        Quaternion::fromAxisAngle(Vector3(0.0f, 0.0f, 1.0f), math::degToRad(61.0f));
    const Matrix4x4 m = q.toMatrix4x4();

    const std::vector<Vector3> testVecs = {
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f},
        {0.0f, 0.0f, 1.0f},
        {3.5f, -2.0f, 4.25f},
    };
    for (const Vector3& v : testVecs) {
        expect(vecNear(q.rotate(v), m.transformDirection(v), 1.0e-4f),
               "Quaternion::toMatrix4x4 matches Quaternion::rotate");
    }

    // slerp endpoints, midpoint, unit length, and antipodal shortest path
    const Quaternion qa = Quaternion::identity();
    const Quaternion qb = Quaternion::fromAxisAngle(Vector3(0.0f, 1.0f, 0.0f), math::PI * 0.5f);
    const Quaternion q0 = Quaternion::slerp(qa, qb, 0.0f);
    const Quaternion q1 = Quaternion::slerp(qa, qb, 1.0f);
    const Quaternion qHalf = Quaternion::slerp(qa, qb, 0.5f);
    const Quaternion qExpectedHalf =
        Quaternion::fromAxisAngle(Vector3(0.0f, 1.0f, 0.0f), math::PI * 0.25f);

    expect(vecNear(q0.rotate({1.0f, 0.0f, 0.0f}), qa.rotate({1.0f, 0.0f, 0.0f})),
           "Quaternion::slerp t=0 matches start");
    expect(vecNear(q1.rotate({1.0f, 0.0f, 0.0f}), qb.rotate({1.0f, 0.0f, 0.0f})),
           "Quaternion::slerp t=1 matches end");
    expect(vecNear(qHalf.rotate({1.0f, 0.0f, 0.0f}), qExpectedHalf.rotate({1.0f, 0.0f, 0.0f})),
           "Quaternion::slerp t=0.5 matches half-angle rotation");

    const float halfLen = std::sqrt(qHalf.w * qHalf.w + qHalf.x * qHalf.x +
                                    qHalf.y * qHalf.y + qHalf.z * qHalf.z);
    expect(nearEqual(halfLen, 1.0f, 1.0e-5f), "Quaternion::slerp result is unit length");

    // Negated quaternion represents the same rotation; slerp must take shortest path
    const Quaternion negQb(-qb.w, -qb.x, -qb.y, -qb.z);
    const Quaternion qHalfNeg = Quaternion::slerp(qa, negQb, 0.5f);
    expect(vecNear(qHalfNeg.rotate({1.0f, 0.0f, 0.0f}), qExpectedHalf.rotate({1.0f, 0.0f, 0.0f})),
           "Quaternion::slerp takes shortest path across negated quaternion");

    // integrateAngularVelocity (world space): +90 deg around +Y maps (0,0,1) -> (1,0,0)
    const Quaternion qWorld = Quaternion::identity().integrateAngularVelocity(
        Vector3(0.0f, math::PI * 0.5f, 0.0f), 1.0f);
    const float worldLen = std::sqrt(qWorld.w * qWorld.w + qWorld.x * qWorld.x +
                                     qWorld.y * qWorld.y + qWorld.z * qWorld.z);
    expect(nearEqual(worldLen, 1.0f, 1.0e-5f),
           "integrateAngularVelocity keeps unit length");
    expect(vecNear(qWorld.rotate({0.0f, 0.0f, 1.0f}), Vector3(1.0f, 0.0f, 0.0f)),
           "integrateAngularVelocity rotates right-handed around world +Y");

    // integrateLocalAngularVelocity: start pitched +90 deg around X, then yaw +90 deg around local Y
    const Quaternion pitched = Quaternion::fromAxisAngle(Vector3(1.0f, 0.0f, 0.0f), math::PI * 0.5f);
    const Quaternion qLocal = pitched.integrateLocalAngularVelocity(
        Vector3(0.0f, math::PI * 0.5f, 0.0f), 1.0f);
    const float localLen = std::sqrt(qLocal.w * qLocal.w + qLocal.x * qLocal.x +
                                     qLocal.y * qLocal.y + qLocal.z * qLocal.z);
    expect(nearEqual(localLen, 1.0f, 1.0e-5f),
           "integrateLocalAngularVelocity keeps unit length");
    // Local +Y of `pitched` is world +Z, so local +Y yaw rotates local +Z (world -Y) to local +X (world +X)
    expect(vecNear(qLocal.rotate({0.0f, 0.0f, 1.0f}), Vector3(1.0f, 0.0f, 0.0f)),
           "integrateLocalAngularVelocity rotates around body-local axis");
}

void testCamera3D() {
    Camera3D cam;
    cam.position = Vector3(10.0f, 5.0f, 20.0f);
    cam.setPerspective(math::degToRad(60.0f), 16.0f / 9.0f, 0.1f, 5000.0f);

    const Vector3 target(2.0f, -3.0f, -10.0f);
    cam.lookAt(target);

    const Vector3 r = cam.right();
    const Vector3 u = cam.up();
    const Vector3 f = cam.forward();

    expect(nearEqual(r.length(), 1.0f) && nearEqual(u.length(), 1.0f) && nearEqual(f.length(), 1.0f),
           "Camera3D basis vectors are unit length");
    expect(nearEqual(r.dot(u), 0.0f) && nearEqual(r.dot(f), 0.0f) && nearEqual(u.dot(f), 0.0f),
           "Camera3D basis vectors are mutually orthogonal");
    expect(vecNear(u.cross(r), f),
           "Camera3D basis is right-handed (+X right, +Y up, -Z forward)");

    const Vector3 expectedFwd = (target - cam.position).normalized();
    expect(vecNear(f, expectedFwd),
           "Camera3D::lookAt aims forward vector at target");

    const Matrix4x4 view = cam.getViewMatrix();
    expect(vecNear(view.transformPoint(cam.position), Vector3(0.0f, 0.0f, 0.0f)),
           "Camera3D::getViewMatrix maps camera position to origin");
    expect(vecNear(view.transformPoint(cam.position + f * 15.0f), Vector3(0.0f, 0.0f, -15.0f)),
           "Camera3D::getViewMatrix maps forward direction onto -Z axis");

    // Gimbal-lock edge case: looking straight up along world +Y must stay valid and finite
    cam.lookAt(cam.position + Vector3(0.0f, 100.0f, 0.0f));
    expect(isFiniteVec3(cam.right()) && isFiniteVec3(cam.up()) && isFiniteVec3(cam.forward()),
           "Camera3D::lookAt straight up stays finite without gimbal lock");
    expect(vecNear(cam.forward(), Vector3(0.0f, 1.0f, 0.0f)),
           "Camera3D::lookAt straight up aims along +Y");

    // Camera-relative view matrix & Reversed-Z projection at large star-system coordinates
    Camera3D deepSpaceCam;
    deepSpaceCam.position = Vector3(50000.0f, -12000.0f, 80000.0f);
    deepSpaceCam.setPerspective(math::degToRad(60.0f), 16.0f / 9.0f, 0.1f, 200000.0f);
    deepSpaceCam.lookAt(deepSpaceCam.position + Vector3(0.0f, 0.0f, -100.0f));

    const Matrix4x4 relView = deepSpaceCam.getCameraRelativeViewMatrix();
    expect(nearEqual(relView.m[12], 0.0f) && nearEqual(relView.m[13], 0.0f) && nearEqual(relView.m[14], 0.0f),
           "Camera3D::getCameraRelativeViewMatrix has zero translation (camera at origin)");

    const Matrix4x4 relVP = deepSpaceCam.getCameraRelativeViewProjectionReversedZ();
    float rx = 0.0f, ry = 0.0f, rz = 0.0f;
    projectPoint(relVP, Vector3(0.0f, 0.0f, -50.0f), rx, ry, rz);
    expect(nearEqual(rx, 0.0f) && nearEqual(ry, 0.0f) && rz > 0.0f && rz < 1.0f,
           "Camera3D::getCameraRelativeViewProjectionReversedZ projects forward point into [0,1]");

    // Infinite far-plane opt-in + camera-relative projectWorldToNdc at astronomical distances
    expect(!deepSpaceCam.isInfiniteFarPlane(), "Camera3D defaults to finite far plane");
    float ndcX = 0.0f, ndcY = 0.0f, viewDepth = 0.0f;
    const Vector3 ultraFarStar = deepSpaceCam.position + Vector3(0.0f, 0.0f, -950000.0f);
    expect(!deepSpaceCam.projectWorldToNdc(ultraFarStar, ndcX, ndcY, viewDepth),
           "Camera3D::projectWorldToNdc rejects points beyond finite farZ when infinite far disabled");

    deepSpaceCam.setInfiniteFarPlane(true);
    expect(deepSpaceCam.isInfiniteFarPlane(), "Camera3D::setInfiniteFarPlane enables infinite far");
    expect(deepSpaceCam.projectWorldToNdc(ultraFarStar, ndcX, ndcY, viewDepth) &&
               nearEqual(ndcX, 0.0f, 1.0e-5f) && nearEqual(ndcY, 0.0f, 1.0e-5f) &&
               nearEqual(viewDepth, 950000.0f, 1.0f),
           "Camera3D::projectWorldToNdc projects astronomical star with zero cancellation");
}

void testFrustum3D() {
    Camera3D cam;
    cam.position = Vector3(1000.0f, 0.0f, 1000.0f);
    cam.orientation = Quaternion::identity(); // looks along -Z
    cam.setPerspective(math::degToRad(60.0f), 16.0f / 9.0f, 1.0f, 1000.0f);

    const Matrix4x4 relVP = cam.getCameraRelativeViewProjectionReversedZ();
    const Frustum3D frustum = Frustum3D::fromViewProjectionReversedZ(relVP);

    expect(frustum.intersectsSphere(Vector3(0.0f, 0.0f, -50.0f), 5.0f),
           "Frustum3D: sphere directly ahead inside frustum is visible");
    expect(!frustum.intersectsSphere(Vector3(0.0f, 0.0f, 50.0f), 5.0f),
           "Frustum3D: sphere behind camera is culled");
    expect(!frustum.intersectsSphere(Vector3(0.0f, 0.0f, -1200.0f), 50.0f),
           "Frustum3D: sphere beyond far plane is culled");
    expect(!frustum.intersectsSphere(Vector3(200.0f, 0.0f, -50.0f), 5.0f),
           "Frustum3D: sphere far to the right is culled");
    expect(!frustum.intersectsSphere(Vector3(0.0f, 200.0f, -50.0f), 5.0f),
           "Frustum3D: sphere far above is culled");
    expect(frustum.intersectsSphere(Vector3(0.0f, 0.0f, -0.5f), 2.0f),
           "Frustum3D: sphere straddling near plane is visible");

    // Infinite Reversed-Z frustum: keeps massive distant stars while culling behind/side spheres
    cam.setInfiniteFarPlane(true);
    const Frustum3D infFrustum =
        Frustum3D::fromViewProjectionReversedZ(cam.getCameraRelativeViewProjectionReversedZ());
    expect(infFrustum.intersectsSphere(Vector3(0.0f, 0.0f, -2500000.0f), 750.0f),
           "Frustum3D (Infinite Reversed-Z): distant giant star is never far-plane culled");
    expect(!infFrustum.intersectsSphere(Vector3(0.0f, 0.0f, 50.0f), 5.0f),
           "Frustum3D (Infinite Reversed-Z): sphere behind camera is still culled");
    expect(!infFrustum.intersectsSphere(Vector3(400.0f, 0.0f, -50.0f), 5.0f),
           "Frustum3D (Infinite Reversed-Z): sphere outside side plane is still culled");
}

void validateMeshData(const MeshData3D& mesh, const std::string& name, bool checkOutwardWinding) {
    expect(!mesh.vertices.empty(), name + ": vertices non-empty");
    expect(!mesh.indices.empty(), name + ": indices non-empty");
    expect((mesh.indices.size() % 3) == 0, name + ": index count is multiple of 3");

    bool allFinite = true;
    bool allNormalsUnit = true;
    for (const Vertex3D& v : mesh.vertices) {
        if (!isFiniteVec3(v.position) || !isFiniteVec3(v.normal) || !isFiniteVec3(v.localPos) ||
            !std::isfinite(v.r) || !std::isfinite(v.g) || !std::isfinite(v.b) || !std::isfinite(v.a)) {
            allFinite = false;
            break;
        }
        if (!nearEqual(v.normal.length(), 1.0f, 1.0e-3f)) {
            allNormalsUnit = false;
            break;
        }
    }
    expect(allFinite, name + ": all vertex fields are finite (no NaN/Inf)");
    expect(allNormalsUnit, name + ": all normals are unit length");

    bool allIndicesValid = true;
    for (uint32_t idx : mesh.indices) {
        if (idx >= mesh.vertices.size()) {
            allIndicesValid = false;
            break;
        }
    }
    expect(allIndicesValid, name + ": all indices within bounds");

    if (checkOutwardWinding && allIndicesValid) {
        bool windingOk = true;
        for (size_t i = 0; i < mesh.indices.size(); i += 3) {
            const Vertex3D& v0 = mesh.vertices[mesh.indices[i]];
            const Vertex3D& v1 = mesh.vertices[mesh.indices[i + 1]];
            const Vertex3D& v2 = mesh.vertices[mesh.indices[i + 2]];
            const Vector3 faceN = (v1.position - v0.position).cross(v2.position - v0.position);
            if (faceN.lengthSquared() > 1.0e-10f) {
                const Vector3 avgN = v0.normal + v1.normal + v2.normal;
                if (faceN.dot(avgN) <= 0.0f) {
                    windingOk = false;
                    break;
                }
            }
        }
        expect(windingOk, name + ": CCW triangle winding matches outward normals");
    }
}

void testPrimitivesAndBuilder() {
    const MeshData3D cube = Primitives3D::createCube(2.0f);
    validateMeshData(cube, "createCube", true);
    expect(cube.vertices.size() == 24 && cube.indices.size() == 36,
           "createCube: 24 vertices and 36 indices");

    const MeshData3D ico0 = Primitives3D::createIcosphere(0, 1.0f);
    validateMeshData(ico0, "createIcosphere(0)", true);
    expect(ico0.indices.size() == 60, "createIcosphere(0): 20 triangles (60 indices)");

    const MeshData3D ico3 = Primitives3D::createIcosphere(3, 5.0f);
    validateMeshData(ico3, "createIcosphere(3)", true);
    expect(ico3.indices.size() == 20 * 64 * 3, "createIcosphere(3): 1280 triangles");

    const MeshData3D cyl = Primitives3D::createCylinder(0.5f, 2.0f, 16, true);
    validateMeshData(cyl, "createCylinder(capped)", true);

    const MeshData3D cylUncapped = Primitives3D::createCylinder(0.5f, 2.0f, 16, false);
    validateMeshData(cylUncapped, "createCylinder(uncapped)", true);

    const MeshData3D cone = Primitives3D::createCone(0.8f, 2.5f, 16, true);
    validateMeshData(cone, "createCone(capped)", true);

    const MeshData3D coneUncapped = Primitives3D::createCone(0.8f, 2.5f, 16, false);
    validateMeshData(coneUncapped, "createCone(uncapped)", true);

    // Composite MeshBuilder3D test with non-uniform scale and rotation
    MeshBuilder3D builder;
    builder.append(cube, Vector3(0.0f, 0.0f, 0.0f), Quaternion::identity(), Vector3(4.0f, 0.5f, 1.0f));
    builder.append(cone,
                   Vector3(0.0f, 0.0f, -2.0f),
                   Quaternion::fromAxisAngle(Vector3(1.0f, 0.0f, 0.0f), -math::PI * 0.5f),
                   Vector3(1.0f, 2.0f, 1.0f));
    builder.append(cyl,
                   Vector3(2.0f, 0.0f, 0.0f),
                   Quaternion::fromAxisAngle(Vector3(0.0f, 0.0f, 1.0f), math::PI * 0.5f),
                   Vector3(0.5f, 1.5f, 0.5f));

    const MeshData3D& composite = builder.data();
    validateMeshData(composite, "MeshBuilder3D composite", true);
    expect(composite.vertices.size() == cube.vertices.size() + cone.vertices.size() + cyl.vertices.size(),
           "MeshBuilder3D: combined vertex count matches sum of parts");
    expect(composite.indices.size() == cube.indices.size() + cone.indices.size() + cyl.indices.size(),
           "MeshBuilder3D: combined index count matches sum of parts");

    // Verify non-uniformly scaled cube face normals remain perpendicular to face edges
    bool perpOk = true;
    for (size_t i = 0; i < cube.indices.size(); i += 3) {
        const Vertex3D& v0 = composite.vertices[composite.indices[i]];
        const Vertex3D& v1 = composite.vertices[composite.indices[i + 1]];
        const Vertex3D& v2 = composite.vertices[composite.indices[i + 2]];
        const Vector3 e1 = (v1.position - v0.position).normalized();
        const Vector3 e2 = (v2.position - v0.position).normalized();
        if (!nearEqual(v0.normal.dot(e1), 0.0f, 1.0e-3f) ||
            !nearEqual(v0.normal.dot(e2), 0.0f, 1.0e-3f)) {
            perpOk = false;
            break;
        }
    }
    expect(perpOk, "MeshBuilder3D: transformed normals remain perpendicular after non-uniform scale");
}

Vector3 constForceDown(const void*, const Vector3&) noexcept {
    return Vector3(0.0f, -9.81f, 0.0f);
}

void testParticleSystem3D() {
    ParticleSystem3D system(128);
    ParticleEffect3D* fx = system.acquireEffect();
    expect(fx != nullptr, "ParticleSystem3D: acquireEffect returns a slot");
    fx->setWorldTransform(Vector3(0.0f, 0.0f, 0.0f), Quaternion::identity());
    fx->setWorldVelocity(Vector3(0.0f, 0.0f, 0.0f));
    fx->setEmitting(true);

    ParticleEmitterDesc3D desc;
    desc.localPosition = Vector3(0.0f, 0.0f, 0.0f);
    desc.localDirection = Vector3(0.0f, 0.0f, 1.0f);
    desc.emitRate = 120.0f;
    desc.speedMin = 5.0f;
    desc.speedMax = 5.0f;
    desc.lifeMin = 0.25f;
    desc.lifeMax = 0.25f;
    desc.sizeMin = 0.5f;
    desc.sizeMax = 0.5f;
    desc.directionSpreadRad = 0.0f;
    expect(fx->addEmitter(desc) != nullptr, "ParticleEffect3D: addEmitter succeeds");

    size_t peak = 0u;
    for (int i = 0; i < 30; ++i) {
        system.update(1.0f / 60.0f);
        peak = std::max(peak, system.activeParticleCount());
        expect(system.activeParticleCount() <= system.particleCapacity(),
               "ParticleSystem3D: active count never exceeds capacity");
    }
    expect(peak > 5u, "ParticleSystem3D: emitting effect produces particles");

    fx->setEmitting(false);
    for (int i = 0; i < 60; ++i) {
        system.update(1.0f / 60.0f);
    }
    expect(system.activeParticleCount() == 0u,
           "ParticleSystem3D: particles expire after lifetime");

    // Force sampler (gravity-like) pulls velocity downward
    fx->setEmitting(true);
    system.update(1.0f / 60.0f);
    expect(system.activeParticleCount() > 0u, "ParticleSystem3D: re-emit for force test");
    float vyBefore = 0.0f;
    size_t nBefore = 0u;
    for (const Particle3D& p : system.particles()) {
        if (!p.active) {
            continue;
        }
        vyBefore += p.velocity.y;
        ++nBefore;
    }
    for (int i = 0; i < 20; ++i) {
        system.update(1.0f / 60.0f, &constForceDown, nullptr);
    }
    float vyAfter = 0.0f;
    size_t nAfter = 0u;
    for (const Particle3D& p : system.particles()) {
        if (!p.active) {
            continue;
        }
        vyAfter += p.velocity.y;
        ++nAfter;
    }
    if (nBefore > 0u && nAfter > 0u) {
        expect((vyAfter / static_cast<float>(nAfter)) < (vyBefore / static_cast<float>(nBefore)),
               "ParticleSystem3D: force sampler accelerates particles");
    }

    system.releaseEffect(fx);
    expect(!fx->isActive(), "ParticleSystem3D: releaseEffect deactivates slot");

    // TTL + alpha fade: particles keep simulating after emission stops, alpha drops before death
    ParticleSystem3D trail(64);
    ParticleEffect3D* trailFx = trail.acquireEffect();
    expect(trailFx != nullptr, "ParticleSystem3D TTL: acquire effect");
    trailFx->setEmitting(true);
    ParticleEmitterDesc3D ttlDesc;
    ttlDesc.emitRate = 200.0f;
    ttlDesc.setTtlSeconds(0.50f, 0.50f);
    ttlDesc.speedMin = 0.0f;
    ttlDesc.speedMax = 0.0f;
    ttlDesc.colorStart = Color(255, 255, 255, 255);
    ttlDesc.colorEnd = Color(255, 255, 255, 0);
    ttlDesc.alphaFadeStart = 0.5f;
    ttlDesc.sizeMin = 1.0f;
    ttlDesc.sizeMax = 1.0f;
    ttlDesc.sizeEndScale = 1.0f;
    trailFx->addEmitter(ttlDesc);

    for (int i = 0; i < 10; ++i) {
        trail.update(1.0f / 60.0f);
    }
    expect(trail.activeParticleCount() > 0u, "ParticleSystem3D TTL: particles spawned");
    trailFx->setEmitting(false);

    // Mid-life (just after alphaFadeStart): still alive, alpha below start
    for (int i = 0; i < 20; ++i) {
        trail.update(1.0f / 60.0f); // ~0.33s into 0.50s TTL
    }
    expect(trail.activeParticleCount() > 0u,
           "ParticleSystem3D TTL: particles survive after emission stops");
    bool sawFadedAlpha = false;
    for (const Particle3D& p : trail.particles()) {
        if (!p.active) {
            continue;
        }
        if (p.color.a < 250) {
            sawFadedAlpha = true;
            break;
        }
    }
    expect(sawFadedAlpha, "ParticleSystem3D TTL: alpha fades toward transparent before death");

    for (int i = 0; i < 40; ++i) {
        trail.update(1.0f / 60.0f);
    }
    expect(trail.activeParticleCount() == 0u,
           "ParticleSystem3D TTL: particles recycled after lifetime expires");
}

void testParticleInstancePacking() {
    // Capacity / flush: more live particles than kMaxMeshInstances3D → multiple chunks.
    ParticleSystem3D system(kMaxMeshInstances3D + 64u);
    ParticleEffect3D* fx = system.acquireEffect();
    expect(fx != nullptr, "Particle pack: acquire effect");
    fx->setEmitting(true);
    fx->setOrientMode(ParticleOrientMode3D::BillboardCamera);
    fx->setWorldTransform(Vector3(0.0f, 0.0f, -20.0f), Quaternion::identity());

    ParticleEmitterDesc3D desc;
    desc.emitRate = 5000.0f;
    desc.setTtlSeconds(10.0f, 10.0f);
    desc.speedMin = 0.0f;
    desc.speedMax = 0.0f;
    desc.sizeMin = 1.0f;
    desc.sizeMax = 1.0f;
    desc.sizeEndScale = 1.0f;
    desc.colorStart = Color(200, 220, 255, 255);
    desc.colorEnd = Color(200, 220, 255, 255);
    desc.alphaFadeStart = 1.0f;
    expect(fx->addEmitter(desc) != nullptr, "Particle pack: emitter");

    for (int i = 0; i < 40; ++i) {
        system.update(1.0f / 60.0f);
    }
    expect(system.activeParticleCount() > kMaxMeshInstances3D,
           "Particle pack: pool exceeds one InstanceBatch3D chunk");

    InstanceBatch3D batch;
    uint32_t flushCount = 0;
    uint32_t flushedInstances = 0;
    const uint32_t packed = system.packEffectInstances(
        0, Quaternion::identity(), batch, nullptr, Vector3(0, 0, 0), false, flushCount,
        [](void* ctx, const MeshInstance3D* data, uint32_t count) {
            auto* total = static_cast<uint32_t*>(ctx);
            *total += count;
            expect(count > 0u && count <= static_cast<uint32_t>(kMaxMeshInstances3D),
                   "Particle pack flush respects kMaxMeshInstances3D");
            expect(data != nullptr, "Particle pack flush provides contiguous data");
        },
        &flushedInstances);

    expect(packed == flushedInstances, "Particle pack: packed equals flushed sum");
    expect(packed == static_cast<uint32_t>(system.activeParticleCount()),
           "Particle pack: all active particles packed (no cull)");
    expect(flushCount >= 2u, "Particle pack: capacity forces >= 2 flushes");
    expect(batch.empty(), "Particle pack: batch cleared after final flush");

    // makeParticleInstance: billboard + size scale + color
    Particle3D sample;
    sample.position = Vector3(1.0f, 2.0f, 3.0f);
    sample.size = 0.5f;
    sample.color = Color(10, 20, 30, 40);
    ParticleEffect3D fxVisual;
    fxVisual.setOrientMode(ParticleOrientMode3D::BillboardCamera);
    Material3D mat;
    mat.baseColor = Color(255, 255, 255, 255);
    fxVisual.setVisual(nullptr, nullptr, mat, nullptr);
    const Quaternion cam =
        Quaternion::fromAxisAngle(Vector3(0.0f, 1.0f, 0.0f), math::degToRad(90.0f));
    // Camera far from the particle so near-fade does not zero alpha in this unit check.
    const MeshInstance3D inst =
        makeParticleInstance(sample, fxVisual, cam, Vector3(1.0f, 2.0f, 100.0f));
    expect(nearEqual(inst.model.m[12], 1.0f) && nearEqual(inst.model.m[13], 2.0f) &&
               nearEqual(inst.model.m[14], 3.0f),
           "makeParticleInstance translation");
    expect(inst.color.r == 10 && inst.color.a == 40, "makeParticleInstance color");

    // Frustum cull: emitters behind camera produce zero packed instances.
    ParticleSystem3D behind(64);
    ParticleEffect3D* fxBehind = behind.acquireEffect();
    fxBehind->setEmitting(true);
    fxBehind->setWorldTransform(Vector3(0.0f, 0.0f, 80.0f), Quaternion::identity());
    ParticleEmitterDesc3D dBehind = desc;
    dBehind.emitRate = 400.0f;
    dBehind.setTtlSeconds(5.0f, 5.0f);
    fxBehind->addEmitter(dBehind);
    for (int i = 0; i < 15; ++i) {
        behind.update(1.0f / 60.0f);
    }
    expect(behind.activeParticleCount() > 0u, "Particle pack cull: spawned behind camera");

    Camera3D cam3;
    cam3.position = Vector3(0.0f, 0.0f, 0.0f);
    cam3.orientation = Quaternion::identity();
    cam3.setPerspective(math::degToRad(60.0f), 16.0f / 9.0f, 1.0f, 500.0f);
    const Frustum3D frustum =
        Frustum3D::fromViewProjectionReversedZ(cam3.getCameraRelativeViewProjectionReversedZ());

    InstanceBatch3D batchBehind;
    uint32_t flushBehind = 0;
    const uint32_t packedBehind = behind.packEffectInstances(
        0, Quaternion::identity(), batchBehind, &frustum, cam3.position, true, flushBehind);
    expect(packedBehind == 0u && flushBehind == 0u,
           "Particle pack: frustum cull rejects particles behind camera");

    ParticleSystem3D ahead(64);
    ParticleEffect3D* fxAhead = ahead.acquireEffect();
    fxAhead->setEmitting(true);
    fxAhead->setWorldTransform(Vector3(0.0f, 0.0f, -80.0f), Quaternion::identity());
    ParticleEmitterDesc3D dAhead = desc;
    dAhead.emitRate = 400.0f;
    dAhead.setTtlSeconds(5.0f, 5.0f);
    fxAhead->addEmitter(dAhead);
    for (int i = 0; i < 15; ++i) {
        ahead.update(1.0f / 60.0f);
    }
    InstanceBatch3D batchAhead;
    uint32_t flushAhead = 0;
    const uint32_t packedAhead = ahead.packEffectInstances(
        0, Quaternion::identity(), batchAhead, &frustum, cam3.position, true, flushAhead);
    expect(packedAhead == static_cast<uint32_t>(ahead.activeParticleCount()) && packedAhead > 0u,
           "Particle pack: frustum keeps particles ahead of camera");
}

void testInstanceBatch3D() {
    expect(kMaxMeshInstances3D > 0u, "kMaxMeshInstances3D defined");
    expect(sizeof(MeshInstanceGPU) == 80u, "MeshInstanceGPU layout is 80 bytes");

    InstanceBatch3D batch;
    expect(batch.empty() && batch.size() == 0u, "InstanceBatch3D starts empty");
    expect(batch.capacity() == kMaxMeshInstances3D, "InstanceBatch3D fixed capacity");

    MeshInstance3D inst;
    inst.model = Matrix4x4::createTranslation(1.0f, 2.0f, 3.0f);
    inst.color = Color(10, 20, 30, 40);
    expect(batch.tryPush(inst), "tryPush accepts first instance");
    expect(batch.size() == 1u && !batch.empty(), "size after push");
    expect(nearEqual(batch.data()[0].model.m[12], 1.0f) &&
               nearEqual(batch.data()[0].model.m[13], 2.0f) &&
               nearEqual(batch.data()[0].model.m[14], 3.0f),
           "packed translation preserved");
    expect(batch.data()[0].color.r == 10 && batch.data()[0].color.a == 40,
           "packed color preserved");

    // Fill to capacity without heap growth (fixed array).
    batch.clear();
    uint32_t accepted = 0;
    for (std::size_t i = 0; i < kMaxMeshInstances3D + 16u; ++i) {
        MeshInstance3D fill;
        fill.model = Matrix4x4::createTranslation(static_cast<float>(i), 0.0f, 0.0f);
        if (batch.tryPush(fill)) {
            ++accepted;
        }
    }
    expect(accepted == static_cast<uint32_t>(kMaxMeshInstances3D),
           "tryPush caps at kMaxMeshInstances3D");
    expect(batch.full() && batch.size() == static_cast<uint32_t>(kMaxMeshInstances3D),
           "batch reports full at capacity");
    expect(!batch.tryPush(inst), "overflow rejected without growth");

    // Chunked flush pattern used by Scene3DLayer: full → flush → continue.
    uint32_t flushCount = 0;
    uint32_t totalPacked = 0;
    batch.clear();
    const uint32_t totalWanted =
        static_cast<uint32_t>(kMaxMeshInstances3D) * 2u + 7u;
    for (uint32_t i = 0; i < totalWanted; ++i) {
        MeshInstance3D item;
        item.model = Matrix4x4::createTranslation(static_cast<float>(i), 0.0f, -10.0f);
        if (!batch.tryPush(item)) {
            expect(batch.full(), "flush trigger only when full");
            ++flushCount;
            totalPacked += batch.size();
            batch.clear();
            expect(batch.tryPush(item), "push succeeds after flush");
        }
    }
    if (!batch.empty()) {
        ++flushCount;
        totalPacked += batch.size();
        batch.clear();
    }
    expect(totalPacked == totalWanted, "chunked pack covers all instances");
    expect(flushCount == 3u, "chunked pack issues three capacity-bounded chunks");

    // Camera-relative GPU packing
    MeshInstance3D world;
    world.model = Matrix4x4::createTranslation(100.0f, 50.0f, -20.0f);
    world.color = Color(255, 128, 0, 255);
    const MeshInstanceGPU gpu = toGpuInstance(world, Vector3(100.0f, 0.0f, 0.0f));
    expect(nearEqual(gpu.model[12], 0.0f) && nearEqual(gpu.model[13], 50.0f) &&
               nearEqual(gpu.model[14], -20.0f),
           "toGpuInstance subtracts camera translation");
    expect(nearEqual(gpu.color[0], 1.0f) && nearEqual(gpu.color[1], 128.0f / 255.0f) &&
               nearEqual(gpu.color[2], 0.0f) && nearEqual(gpu.color[3], 1.0f),
           "toGpuInstance packs normalized RGBA");
}

/** View-style: frustum-cull scene centers → pack survivors into InstanceBatch3D. */
void testCullThenPackPipeline() {
    Camera3D cam;
    cam.position = Vector3(0.0f, 0.0f, 0.0f);
    cam.orientation = Quaternion::identity();
    cam.setPerspective(math::degToRad(60.0f), 16.0f / 9.0f, 1.0f, 500.0f);
    const Frustum3D frustum =
        Frustum3D::fromViewProjectionReversedZ(cam.getCameraRelativeViewProjectionReversedZ());

    struct SceneObj {
        Vector3 worldPos;
        float radius;
        Color color;
    };
    const SceneObj objs[] = {
        {Vector3(0.0f, 0.0f, -40.0f), 2.0f, Color(255, 0, 0, 255)},     // visible
        {Vector3(0.0f, 0.0f, 40.0f), 2.0f, Color(0, 255, 0, 255)},      // behind
        {Vector3(0.0f, 0.0f, -80.0f), 3.0f, Color(0, 0, 255, 255)},     // visible
        {Vector3(300.0f, 0.0f, -40.0f), 2.0f, Color(255, 255, 0, 255)}, // side-culled
        {Vector3(0.0f, 0.0f, -900.0f), 5.0f, Color(0, 255, 255, 255)},  // far-culled
    };

    InstanceBatch3D batch;
    uint32_t culled = 0;
    for (const SceneObj& o : objs) {
        const Vector3 rel(o.worldPos.x - cam.position.x, o.worldPos.y - cam.position.y,
                          o.worldPos.z - cam.position.z);
        if (!frustum.intersectsSphere(rel, o.radius)) {
            ++culled;
            continue;
        }
        MeshInstance3D packed;
        packed.model =
            Matrix4x4::createTranslation(o.worldPos.x, o.worldPos.y, o.worldPos.z);
        packed.color = o.color;
        expect(batch.tryPush(packed), "visible object fits in pre-reserved batch");
    }

    expect(culled == 3u, "cullThenPack: three objects culled");
    expect(batch.size() == 2u, "cullThenPack: two survivors packed");
    expect(batch.data()[0].color.r == 255 && batch.data()[0].color.g == 0,
           "cullThenPack: first survivor is red forward object");
    expect(batch.data()[1].color.b == 255 && batch.data()[1].color.r == 0,
           "cullThenPack: second survivor is blue forward object");

    // One logical draw chunk: survivors share a single contiguous buffer.
    expect(batch.data() != nullptr && batch.size() <= batch.capacity(),
           "cullThenPack: single contiguous Zero-Alloc buffer for one draw");
}

void testLight3DModel() {
    const Light3D global =
        makeGlobalLight(Vector3(0.0f, -1.0f, 0.0f), Color(255, 240, 220, 255), 1.25f);
    expect(global.type == LightType3D::Global, "Global light type");
    expect(nearEqual(global.direction.length(), 1.0f), "Global direction unit");
    expect(nearEqual(global.intensity, 1.25f), "Global intensity");

    const Light3D point =
        makePointLight(Vector3(1, 2, 3), Color(255, 40, 40, 255), 2.0f, 12.0f, 1.5f);
    expect(point.type == LightType3D::Point, "Point light type");
    expect(nearEqual(point.range, 12.0f) && nearEqual(point.attenuation, 1.5f),
           "Point range/atten");
    expect(nearEqual(lightDistanceAttenuation(0.0f, 12.0f, 1.0f), 1.0f),
           "Point atten at center");
    expect(nearEqual(lightDistanceAttenuation(12.0f, 12.0f, 1.0f), 0.0f),
           "Point atten at range edge");
    expect(lightDistanceAttenuation(6.0f, 12.0f, 1.0f) > 0.2f, "Point atten mid");

    const Light3D cone =
        makeConeLight(Vector3(0, 0, 0), Vector3(0, 0, -1), Color(255, 245, 220, 255), 5.0f,
                      140.0f, 0.2f, 0.5f, 1.2f);
    expect(cone.type == LightType3D::Cone, "Cone light type");
    expect(cone.outerConeAngleRad > cone.innerConeAngleRad, "Cone outer > inner");
    const float cosOnAxis = 1.0f; // theta = 0
    expect(nearEqual(lightConeFactor(cosOnAxis, 0.2f, 0.5f), 1.0f), "Cone full on axis");
    expect(nearEqual(lightConeFactor(std::cos(0.6f), 0.2f, 0.5f), 0.0f),
           "Cone zero outside outer");
    const float mid = lightConeFactor(std::cos(0.35f), 0.2f, 0.5f);
    expect(mid > 0.0f && mid < 1.0f, "Cone soft falloff between angles");

    LightFrame3D frame;
    expect(frame.add(global) && frame.add(point) && frame.add(cone), "frame accepts 3 lights");
    expect(frame.count == 3u, "frame count");
    for (std::size_t i = 0; i < kMaxLights3D; ++i) {
        (void)frame.add(point);
    }
    expect(frame.count == kMaxLights3D && frame.full(), "frame caps at kMaxLights3D");
    expect(!frame.add(point), "frame rejects overflow without heap growth");
    frame.clear();
    expect(frame.count == 0u, "frame clear");

    Camera3D cam;
    cam.position = Vector3(0.0f, 0.0f, 0.0f);
    cam.orientation = Quaternion::identity();
    cam.setPerspective(math::degToRad(60.0f), 16.0f / 9.0f, 1.0f, 500.0f);
    const Frustum3D frustum =
        Frustum3D::fromViewProjectionReversedZ(cam.getCameraRelativeViewProjectionReversedZ());
    const Vector3 camPos = cam.position;

    const Light3D alwaysOn =
        makeGlobalLight(Vector3(0, -1, 0), Color(255, 255, 255, 255), 1.0f);
    expect(lightVolumeVisible(alwaysOn, camPos, frustum), "Global light always visible");

    const Light3D nearPoint =
        makePointLight(Vector3(0.0f, 0.0f, -40.0f), Color(255, 0, 0, 255), 1.0f, 20.0f);
    expect(lightVolumeVisible(nearPoint, camPos, frustum),
           "Point light ahead with range intersecting frustum");

    const Light3D behindPoint =
        makePointLight(Vector3(0.0f, 0.0f, 80.0f), Color(0, 255, 0, 255), 1.0f, 5.0f);
    expect(!lightVolumeVisible(behindPoint, camPos, frustum),
           "Point light behind camera culled from budget");

    LightFrame3D budget;
    expect(tryAddVisibleLight(budget, nearPoint, camPos, frustum), "tryAddVisible accepts near");
    expect(!tryAddVisibleLight(budget, behindPoint, camPos, frustum),
           "tryAddVisible rejects culled without consuming slot");
    expect(budget.count == 1u, "culled light does not consume capacity");
}

} // namespace

int runPhysics3DTests();

int main() {
    testMatrix4x4();
    testQuaternion();
    testCamera3D();
    testFrustum3D();
    testPrimitivesAndBuilder();
    testParticleSystem3D();
    testParticleInstancePacking();
    testInstanceBatch3D();
    testCullThenPackPipeline();
    testLight3DModel();
    g_failures += runPhysics3DTests();

    if (g_failures > 0) {
        std::cerr << "thengine_3d_tests: " << g_failures << " assertion(s) failed.\n";
        return 1;
    }

    std::cout << "thengine_3d_tests: all tests passed.\n";
    return 0;
}
