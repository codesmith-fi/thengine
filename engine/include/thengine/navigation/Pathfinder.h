#pragma once

#include "thengine/primitives/Vector2.h"
#include <vector>
#include <cstdint>

namespace thengine {

class INavigableMap {
public:
    virtual ~INavigableMap() = default;
    virtual bool isWalkable(int x, int y) const = 0;
    virtual int getWidth() const = 0;
    virtual int getHeight() const = 0;
};

enum class PathfindingMethod {
    AStar,
    DirectPriority,
    FleePriority
};

// Global operators for Vector2 utility within the navigation system
inline bool operator==(const Vector2& lhs, const Vector2& rhs) noexcept {
    return lhs.x == rhs.x && lhs.y == rhs.y;
}

inline bool operator!=(const Vector2& lhs, const Vector2& rhs) noexcept {
    return !(lhs == rhs);
}

class Pathfinder {
public:
    Pathfinder(const INavigableMap& map);
    ~Pathfinder() = default;

    std::vector<Vector2> findPath(const Vector2& start, const Vector2& target, PathfindingMethod method) const;
    std::vector<Vector2> getBresenhamLine(const Vector2& start, const Vector2& target) const;
    bool hasLineOfSight(const Vector2& start, const Vector2& target) const;

private:
    const INavigableMap& m_map;
    std::vector<Vector2> findPath_profiled(const Vector2& start, const Vector2& target, PathfindingMethod method) const;
};

} // namespace thengine
