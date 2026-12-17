#include "thengine/physics/SoftBody2D.h"
#include "thengine/physics/Collision2D.h"

#include <algorithm>
#include <cmath>

namespace thengine {
namespace {

constexpr float kEpsilon = 1.0e-6f;
constexpr float kTau = 6.28318530717958647692f;

float dot(const Vector2 &a, const Vector2 &b) noexcept {
  return a.x * b.x + a.y * b.y;
}

} // namespace

SoftNode::SoftNode(Vector2 pos, float mass_)
    : position(pos), mass(mass_),
      inverseMass(mass_ > 0.0f ? 1.0f / mass_ : 0.0f) {}

void SoftNode::setMass(float mass_) {
  mass = mass_;
  inverseMass = (mass_ > 0.0f) ? (1.0f / mass_) : 0.0f;
}

void SoftNode::integrate(float dt) {
  if (inverseMass <= 0.0f) {
    force.x = 0.0f;
    force.y = 0.0f;
    return;
  }
  velocity += force * (inverseMass * dt);
  position += velocity * dt;
  force.x = 0.0f;
  force.y = 0.0f;
}

void SoftNode::applyImpulse(const Vector2 &impulse) {
  if (inverseMass <= 0.0f) {
    return;
  }
  velocity += impulse * inverseMass;
}

void SoftBody2D::addSpring(int i, int j, float stiffness, float damping,
                           bool edge) {
  SoftSpring s;
  s.i = i;
  s.j = j;
  s.stiffness = stiffness;
  s.damping = damping;
  s.edge = edge;
  const Vector2 d = m_nodes[static_cast<std::size_t>(j)].position -
                    m_nodes[static_cast<std::size_t>(i)].position;
  s.restLength = d.length();
  m_springs.push_back(s);
}

Vector2 SoftBody2D::centerOfMass() const {
  if (m_nodes.empty()) {
    return Vector2(0.0f, 0.0f);
  }
  Vector2 sum(0.0f, 0.0f);
  float massSum = 0.0f;
  for (const auto &n : m_nodes) {
    sum += n.position * n.mass;
    massSum += n.mass;
  }
  if (massSum <= kEpsilon) {
    return m_nodes[0].position;
  }
  return sum / massSum;
}

float SoftBody2D::totalMass() const {
  float massSum = 0.0f;
  for (const auto &n : m_nodes) {
    massSum += n.mass;
  }
  return massSum;
}

void SoftBody2D::applyGravity(const Vector2 &gravity) {
  for (auto &n : m_nodes) {
    n.force += gravity * n.mass;
  }
}

void SoftBody2D::applyImpulseAll(const Vector2 &impulse) {
  for (auto &n : m_nodes) {
    n.applyImpulse(impulse);
  }
}

void SoftBody2D::explodeFrom(const Vector2 &origin, float strength) {
  for (auto &n : m_nodes) {
    Vector2 dir = n.position - origin;
    const float len = dir.length();
    if (len < 1.0f) {
      dir = Vector2(1.0f, 0.0f);
    } else {
      dir = dir / len;
    }
    n.applyImpulse(dir * (strength * n.mass));
  }
}

void SoftBody2D::applySpringForces() {
  for (const auto &s : m_springs) {
    SoftNode &a = m_nodes[static_cast<std::size_t>(s.i)];
    SoftNode &b = m_nodes[static_cast<std::size_t>(s.j)];

    Vector2 delta = b.position - a.position;
    const float currentLen = delta.length();
    if (currentLen < kEpsilon) {
      continue;
    }
    const Vector2 dir = delta / currentLen;

    // Hooke: F = -k * (currentLen - restLen) along spring, on each end.
    const float stretch = currentLen - s.restLength;
    const Vector2 relativeVel = b.velocity - a.velocity;
    const float closing = dot(relativeVel, dir);
    const float forceMag = -s.stiffness * stretch - s.damping * closing;
    const Vector2 force = dir * forceMag;

    a.force -= force;
    b.force += force;
  }
}

void SoftBody2D::update(float dt) {
  applySpringForces();
  for (auto &n : m_nodes) {
    n.integrate(dt);
  }
}

void SoftBody2D::collideNodeWall(SoftNode &node, const Rectangle &wall) {
  Vector2 normal;
  float depth = 0.0f;
  if (!Collision2D::checkCircleAABB(node.position, nodeRadius, wall, normal,
                                    depth)) {
    return;
  }

  PhysicsBody2D wallProxy;
  wallProxy.setMass(0.0f);
  wallProxy.restitution = restitution;
  wallProxy.position = node.position - normal * nodeRadius;
  wallProxy.velocity = Vector2(0.0f, 0.0f);

  PhysicsBody2D nodeProxy(node.position, node.mass);
  nodeProxy.velocity = node.velocity;
  nodeProxy.restitution = restitution;

  Collision2D::resolveCollision(wallProxy, nodeProxy, normal, depth);

  node.position = nodeProxy.position;
  node.velocity = nodeProxy.velocity;
}

void SoftBody2D::collideWalls(const std::vector<Rectangle> &walls) {
  for (auto &node : m_nodes) {
    for (const auto &wall : walls) {
      collideNodeWall(node, wall);
    }
  }
}

void SoftBody2D::collideCircle(PhysicsBody2D &body, float circleRadius) {
  for (auto &node : m_nodes) {
    Vector2 normal;
    float depth = 0.0f;
    if (!Collision2D::checkCircleCircle(node.position, nodeRadius,
                                        body.position, circleRadius, normal,
                                        depth)) {
      continue;
    }

    PhysicsBody2D nodeProxy(node.position, node.mass);
    nodeProxy.velocity = node.velocity;
    nodeProxy.restitution = restitution;

    const float bodyRest = body.restitution;
    body.restitution = std::min(body.restitution, restitution);
    Collision2D::resolveCollision(nodeProxy, body, normal, depth);
    body.restitution = bodyRest;

    node.position = nodeProxy.position;
    node.velocity = nodeProxy.velocity;
  }
}

SoftBody2D SoftBody2D::createBox(Vector2 center, float halfExtent,
                                 float nodeMass, float stiffness,
                                 float damping) {
  SoftBody2D body;
  body.defaultStiffness = stiffness;
  body.defaultDamping = damping;
  body.m_perimeterCount = 4;
  body.m_hasHub = false;

  const float h = halfExtent;
  body.m_nodes = {
      SoftNode(Vector2(center.x - h, center.y - h), nodeMass),
      SoftNode(Vector2(center.x + h, center.y - h), nodeMass),
      SoftNode(Vector2(center.x + h, center.y + h), nodeMass),
      SoftNode(Vector2(center.x - h, center.y + h), nodeMass),
  };

  // Perimeter edges.
  body.addSpring(0, 1, stiffness, damping, true);
  body.addSpring(1, 2, stiffness, damping, true);
  body.addSpring(2, 3, stiffness, damping, true);
  body.addSpring(3, 0, stiffness, damping, true);
  // Cross braces.
  body.addSpring(0, 2, stiffness * 0.85f, damping, false);
  body.addSpring(1, 3, stiffness * 0.85f, damping, false);

  return body;
}

SoftBody2D SoftBody2D::createRegularPolygon(int n, Vector2 center, float radius,
                                            float nodeMass, float stiffness,
                                            float damping) {
  SoftBody2D body;
  if (n < 3) {
    return body;
  }

  body.defaultStiffness = stiffness;
  body.defaultDamping = damping;
  body.hubStiffness = stiffness * 0.75f;
  body.hubDamping = damping;
  body.m_perimeterCount = static_cast<std::size_t>(n);
  body.m_hasHub = true;

  body.m_nodes.reserve(static_cast<std::size_t>(n) + 1);
  for (int i = 0; i < n; ++i) {
    const float t =
        (static_cast<float>(i) / static_cast<float>(n)) * kTau - kTau * 0.25f;
    body.m_nodes.emplace_back(
        Vector2(center.x + std::cos(t) * radius,
                center.y + std::sin(t) * radius),
        nodeMass);
  }
  // Center hub.
  body.m_nodes.emplace_back(center, nodeMass);

  const int hub = n;
  for (int i = 0; i < n; ++i) {
    body.addSpring(i, (i + 1) % n, stiffness, damping, true);
    body.addSpring(i, hub, body.hubStiffness, body.hubDamping, false);
  }

  // Light chords between every second perimeter node for extra structure.
  if (n >= 5) {
    for (int i = 0; i < n; ++i) {
      body.addSpring(i, (i + 2) % n, stiffness * 0.45f, damping * 0.8f, false);
    }
  }

  return body;
}

} // namespace thengine
