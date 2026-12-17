#include "thengine/math/Math.h"
#include "thengine/math/Matrix4x4.h"
#include "thengine/math/Quaternion.h"
#include "thengine/math/Vector3.h"
#include "thengine/physics3d/Collision3D.h"
#include "thengine/physics3d/PhysicsWorld3D.h"
#include "thengine/physics3d/RigidBody3D.h"

#include <cmath>
#include <iostream>
#include <string>

namespace {

using namespace thengine;
using namespace thengine::p3d;

int g_physFailures = 0;

void expect(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++g_physFailures;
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

void testRigidBody6DOF() {
    // 1. F = ma
    RigidBody3D body;
    body.setMass(4.0f);
    body.addForce(Vector3(12.0f, -8.0f, 0.0f)); // a = (3, -2, 0)
    body.integrate(0.5f);                       // v = (1.5, -1.0, 0), x = (0.75, -0.5, 0)
    expect(vecNear(body.velocity, Vector3(1.5f, -1.0f, 0.0f)),
           "RigidBody3D: F = ma updates velocity accurately");
    expect(vecNear(body.position, Vector3(0.75f, -0.5f, 0.0f)),
           "RigidBody3D: semi-implicit Euler updates position from new velocity");

    // 2. Local thrust follows body orientation (-Z forward)
    RigidBody3D ship;
    ship.setMass(2.0f);
    // Rotate +90 deg around +Y: local -Z (forward) points along world -X
    ship.orientation = Quaternion::fromAxisAngle(Vector3(0.0f, 1.0f, 0.0f), math::PI * 0.5f);
    expect(vecNear(ship.forward(), Vector3(-1.0f, 0.0f, 0.0f)),
           "RigidBody3D::forward() rotates -Z by orientation");
    ship.addLocalForce(Vector3(0.0f, 0.0f, -10.0f)); // forward thrust = 10 N
    ship.integrate(1.0f);                             // a = 5 m/s^2 along -X
    expect(vecNear(ship.velocity, Vector3(-5.0f, 0.0f, 0.0f)),
           "RigidBody3D::addLocalForce thrusts along ship forward axis");

    // 3. Torque & gimbal-lock-free rotation past 90 degrees pitch
    RigidBody3D spinner;
    spinner.setMass(1.0f);
    spinner.setInertia(Vector3(1.0f, 1.0f, 1.0f));
    for (int i = 0; i < 200; ++i) {
        spinner.addLocalTorque(Vector3(2.0f, 0.5f, 1.0f));
        spinner.integrate(0.01f);
    }
    const float qLen = std::sqrt(
        spinner.orientation.w * spinner.orientation.w +
        spinner.orientation.x * spinner.orientation.x +
        spinner.orientation.y * spinner.orientation.y +
        spinner.orientation.z * spinner.orientation.z);
    expect(nearEqual(qLen, 1.0f, 1.0e-4f),
           "RigidBody3D: quaternion stays normalized after sustained 3-axis torque");
    expect(isFiniteVec3(spinner.forward()) && isFiniteVec3(spinner.up()) && isFiniteVec3(spinner.right()),
           "RigidBody3D: basis vectors remain finite without gimbal lock");

    // 4. Flight Assist damps both linear & angular velocity smoothly to zero without NaN
    RigidBody3D assisted;
    assisted.setMass(1.0f);
    assisted.velocity = Vector3(50.0f, -30.0f, 20.0f);
    assisted.angularVelocity = Vector3(3.0f, -2.0f, 4.0f);
    for (int i = 0; i < 300; ++i) {
        assisted.applyFlightAssist(4.0f, 5.0f, 1.0f / 60.0f);
        assisted.integrate(1.0f / 60.0f);
    }
    expect(isFiniteVec3(assisted.velocity) && isFiniteVec3(assisted.angularVelocity),
           "RigidBody3D::applyFlightAssist produces no NaN/Inf");
    expect(assisted.velocity.length() < 1.0e-3f && assisted.angularVelocity.length() < 1.0e-3f,
           "RigidBody3D::applyFlightAssist brings ship cleanly to rest");

    // 5. Static body does not move under force, torque, or impulse
    RigidBody3D planet;
    planet.position = Vector3(100.0f, 0.0f, 0.0f);
    planet.setMass(0.0f);
    expect(planet.isStatic(), "RigidBody3D: setMass(0) marks body static");
    planet.addForce(Vector3(1e6f, 1e6f, 1e6f));
    planet.addTorque(Vector3(1e5f, 0.0f, 0.0f));
    planet.addImpulse(Vector3(500.0f, 0.0f, 0.0f));
    planet.integrate(1.0f);
    expect(vecNear(planet.position, Vector3(100.0f, 0.0f, 0.0f)) &&
           vecNear(planet.velocity, Vector3(0.0f, 0.0f, 0.0f)),
           "RigidBody3D: static body ignores forces, torques, and impulses");

    // 6. Camera-relative model matrix
    const Matrix4x4 relModel = planet.getCameraRelativeModelMatrix(Vector3(90.0f, 5.0f, -10.0f));
    expect(vecNear(Vector3(relModel.m[12], relModel.m[13], relModel.m[14]),
                   Vector3(10.0f, -5.0f, 10.0f)),
           "RigidBody3D::getCameraRelativeModelMatrix offsets position by -cameraPos");
}

void testPointGravity() {
    // 1. Inverse-square acceleration towards planet
    GravitySource3D planet;
    planet.position = Vector3(0.0f, 0.0f, 0.0f);
    planet.mu = 10000.0f;
    planet.softeningRadius = 0.0f;
    planet.maxRange = 0.0f;

    const Vector3 aAt10 = PhysicsWorld3D::computeGravityAcceleration(Vector3(10.0f, 0.0f, 0.0f), planet);
    // |a| = 10000 / 100 = 100 along -X
    expect(vecNear(aAt10, Vector3(-100.0f, 0.0f, 0.0f), 1.0e-3f),
           "GravitySource3D: inverse-square pull at r=10 matches mu/r^2");

    // 2. Softening prevents NaN/Inf at r = 0 and near center
    GravitySource3D softStar;
    softStar.position = Vector3(5.0f, 5.0f, 5.0f);
    softStar.mu = 50000.0f;
    softStar.softeningRadius = 2.0f;

    const Vector3 aCenter = PhysicsWorld3D::computeGravityAcceleration(softStar.position, softStar);
    const Vector3 aNear = PhysicsWorld3D::computeGravityAcceleration(
        softStar.position + Vector3(1.0e-5f, 0.0f, 0.0f), softStar);
    expect(isFiniteVec3(aCenter) && vecNear(aCenter, Vector3(0.0f, 0.0f, 0.0f)),
           "GravitySource3D: exact center r=0 yields zero acceleration (no NaN/Inf)");
    expect(isFiniteVec3(aNear) && aNear.length() <= softStar.mu / (softStar.softeningRadius * softStar.softeningRadius) + 1.0f,
           "GravitySource3D: softeningRadius bounds acceleration near r -> 0");

    // 3. Max range (SOI) cutoff
    GravitySource3D bounded = planet;
    bounded.maxRange = 50.0f;
    expect(vecNear(PhysicsWorld3D::computeGravityAcceleration(Vector3(60.0f, 0.0f, 0.0f), bounded),
                   Vector3(0.0f, 0.0f, 0.0f)),
           "GravitySource3D: maxRange SOI zeroes pull outside range");

    // 4. Circular orbit stability: v = sqrt(mu / r) maintains constant radius over full orbit
    PhysicsWorld3D world;
    GravitySource3D star;
    star.position = Vector3(0.0f, 0.0f, 0.0f);
    star.mu = 10000.0f;
    star.softeningRadius = 0.0f;
    world.addGravitySource(star);

    const float r0 = 100.0f;
    const float vOrbit = std::sqrt(star.mu / r0); // = 10.0
    const float period = math::TWO_PI * r0 / vOrbit;

    RigidBody3D orbiter;
    orbiter.setMass(1.0f);
    orbiter.boundingRadius = 0.0f; // no collisions
    orbiter.position = Vector3(r0, 0.0f, 0.0f);
    orbiter.velocity = Vector3(0.0f, 0.0f, vOrbit);
    world.addBody(&orbiter);

    const int steps = 2000;
    const float dt = period / static_cast<float>(steps);
    float minR = r0, maxR = r0;
    for (int i = 0; i < steps; ++i) {
        world.step(dt);
        const float r = orbiter.position.length();
        minR = std::min(minR, r);
        maxR = std::max(maxR, r);
    }
    expect(std::abs(minR - r0) < 0.5f && std::abs(maxR - r0) < 0.5f,
           "PhysicsWorld3D: circular orbit (v = sqrt(mu/r)) keeps stable radius over full period");
}

void testCollisions3D() {
    // 1. Elastic collision of two dynamic spheres conserves linear momentum & kinetic energy
    PhysicsWorld3D world;
    RigidBody3D a;
    a.setMass(2.0f);
    a.restitution = 1.0f;
    a.boundingRadius = 1.0f;
    a.position = Vector3(-1.5f, 0.0f, 0.0f);
    a.velocity = Vector3(4.0f, 0.0f, 0.0f);

    RigidBody3D b;
    b.setMass(3.0f);
    b.restitution = 1.0f;
    b.boundingRadius = 1.0f;
    b.position = Vector3(1.5f, 0.0f, 0.0f);
    b.velocity = Vector3(-2.0f, 0.0f, 0.0f);

    const Vector3 pBefore = a.velocity * a.mass + b.velocity * b.mass;
    const float keBefore = 0.5f * a.mass * a.velocity.lengthSquared() +
                           0.5f * b.mass * b.velocity.lengthSquared();

    world.addBody(&a);
    world.addBody(&b);

    bool hitDetected = false;
    for (int i = 0; i < 60; ++i) {
        world.step(1.0f / 60.0f);
        if (!world.lastContacts().empty()) {
            hitDetected = true;
        }
    }

    const Vector3 pAfter = a.velocity * a.mass + b.velocity * b.mass;
    const float keAfter = 0.5f * a.mass * a.velocity.lengthSquared() +
                          0.5f * b.mass * b.velocity.lengthSquared();

    expect(hitDetected, "Collision3D: dynamic spheres collision detected");
    expect(vecNear(pBefore, pAfter, 1.0e-3f),
           "Collision3D: elastic sphere collision conserves linear momentum");
    expect(nearEqual(keBefore, keAfter, 1.0e-2f),
           "Collision3D: elastic sphere collision conserves kinetic energy");
    expect(a.velocity.x < 0.0f && b.velocity.x > 0.0f,
           "Collision3D: spheres bounce apart after head-on impact");

    // 2. Dynamic ship vs. static planet: ship bounces off and does not sink into surface
    PhysicsWorld3D planetWorld;
    RigidBody3D planet;
    planet.setMass(0.0f); // static
    planet.restitution = 0.5f;
    planet.boundingRadius = 10.0f;
    planet.position = Vector3(0.0f, 0.0f, 0.0f);

    RigidBody3D ship;
    ship.setMass(1.0f);
    ship.restitution = 0.5f;
    ship.boundingRadius = 1.0f;
    ship.position = Vector3(12.0f, 0.0f, 0.0f);
    ship.velocity = Vector3(-10.0f, 0.0f, 0.0f);

    planetWorld.addBody(&planet);
    planetWorld.addBody(&ship);

    bool impactOccurred = false;
    for (int i = 0; i < 30; ++i) {
        planetWorld.step(1.0f / 60.0f);
        if (!planetWorld.lastContacts().empty()) {
            impactOccurred = true;
        }
        // Ship center must never penetrate inside planetRadius + shipRadius
        expect(ship.position.length() >= (planet.boundingRadius + ship.boundingRadius) - 1.0e-3f,
               "Collision3D: ship never sinks below static planet surface");
    }

    expect(impactOccurred, "Collision3D: ship impact against static planet recorded");
    expect(vecNear(planet.position, Vector3(0.0f, 0.0f, 0.0f)) &&
           vecNear(planet.velocity, Vector3(0.0f, 0.0f, 0.0f)),
           "Collision3D: static planet stays completely immovable");
    expect(ship.velocity.x > 0.0f && nearEqual(ship.velocity.x, 5.0f, 0.2f),
           "Collision3D: ship rebounds with restitution e=0.5 (v ≈ +5)");
}

} // namespace

int runPhysics3DTests() {
    g_physFailures = 0;
    testRigidBody6DOF();
    testPointGravity();
    testCollisions3D();
    return g_physFailures;
}
