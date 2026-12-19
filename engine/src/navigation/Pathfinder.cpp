#include "thengine/navigation/Pathfinder.h"
#include "thengine/math/Math.h"
#include <cmath>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include "thengine/DebugLogger.h"
#include <chrono>

namespace thengine {

// Hash structure for using Vector2 in std::unordered_map and std::unordered_set
struct Vector2Hash {
    size_t operator()(const Vector2& v) const noexcept {
        size_t h1 = std::hash<int>()(static_cast<int>(v.x));
        size_t h2 = std::hash<int>()(static_cast<int>(v.y));
        return h1 ^ (h2 << 16);
    }
};

struct Vector2Equal {
    bool operator()(const Vector2& lhs, const Vector2& rhs) const noexcept {
        return static_cast<int>(lhs.x) == static_cast<int>(rhs.x) &&
               static_cast<int>(lhs.y) == static_cast<int>(rhs.y);
    }
};

// Legacy direction tables provided by the user
const uint8_t move_dirpriority_attack[8][8] = {
    { 3, 6, 2, 9, 1, 8, 4, 7 },
    { 7, 8, 4, 9, 1, 6, 2, 3 },
    { 1, 4, 2, 7, 3, 8, 6, 9 },
    { 9, 8, 6, 7, 3, 4, 2, 1 },
    { 8, 7, 9, 4, 6, 1, 3, 2 },
    { 2, 1, 3, 4, 6, 7, 8, 9 },
    { 4, 1, 7, 8, 2, 9, 3, 6 },
    { 6, 3, 9, 8, 2, 7, 1, 4 }
};

const uint8_t move_dirpriority_flee[8][8] = {
    { 7, 8, 4, 9, 1, 3, 6, 2 },
    { 3, 6, 2, 9, 1, 7, 8, 4 },
    { 9, 8, 6, 7, 3, 1, 4, 2 },
    { 1, 4, 2, 7, 3, 9, 8, 6 },
    { 1, 3, 2, 4, 6, 8, 7, 9 },
    { 7, 9, 8, 4, 6, 2, 1, 3 },
    { 9, 3, 6, 8, 2, 4, 7, 1 },
    { 7, 1, 4, 8, 2, 6, 9, 3 }
};

static Vector2 numpadToDir(uint8_t numpad) {
    switch (numpad) {
        case 1: return Vector2(-1.0f, 1.0f);
        case 2: return Vector2(0.0f, 1.0f);
        case 3: return Vector2(1.0f, 1.0f);
        case 4: return Vector2(-1.0f, 0.0f);
        case 6: return Vector2(1.0f, 0.0f);
        case 7: return Vector2(-1.0f, -1.0f);
        case 8: return Vector2(0.0f, -1.0f);
        case 9: return Vector2(1.0f, -1.0f);
        default: return Vector2(0.0f, 0.0f);
    }
}

static int getSectorFromDelta(float dx, float dy) {
    if (std::abs(dx) < 0.0001f && std::abs(dy) < 0.0001f) {
        return 4; // default to Up
    }
    
    float angle = std::atan2(dy, dx);
    if (angle < 0.0f) {
        angle += math::TWO_PI;
    }
    
    angle += math::PI / 8.0f;
    if (angle >= math::TWO_PI) {
        angle -= math::TWO_PI;
    }
    
    int slice = static_cast<int>(angle / (math::PI / 4.0f));
    
    switch (slice) {
        case 0: return 7; // Right
        case 1: return 0; // Down-Right
        case 2: return 5; // Down
        case 3: return 2; // Down-Left
        case 4: return 6; // Left
        case 5: return 1; // Up-Left
        case 6: return 4; // Up
        case 7: return 3; // Up-Right
        default: return 4;
    }
}

static bool canMove(const INavigableMap& map, int fromX, int fromY, int toX, int toY) {
    if (!map.isWalkable(toX, toY)) return false;
    
    int dx = toX - fromX;
    int dy = toY - fromY;
    
    // Diagonal checks to prevent corner cutting through solid walls
    if (dx != 0 && dy != 0) {
        if (!map.isWalkable(fromX + dx, fromY) || !map.isWalkable(fromX, fromY + dy)) {
            return false;
        }
    }
    return true;
}

static float manhattanDistance(const Vector2& a, const Vector2& b) {
    return std::abs(a.x - b.x) + std::abs(a.y - b.y);
}

struct AStarNode {
    Vector2 position;
    float gScore;
    float fScore;

    bool operator>(const AStarNode& other) const {
        return fScore > other.fScore;
    }
};

Pathfinder::Pathfinder(const INavigableMap& map) : m_map(map) {}

std::vector<Vector2> Pathfinder::findPath(const Vector2& start, const Vector2& target, PathfindingMethod method) const {
    auto tStart = std::chrono::high_resolution_clock::now();
    std::vector<Vector2> path = findPath_profiled(start, target, method);
    auto tEnd = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(tEnd - tStart).count();
    if (duration > 200) {
        LOG_INFO() << "[PATH PROFILE] findPath took: " << duration << " us for method " << static_cast<int>(method);
    }
    return path;
}

std::vector<Vector2> Pathfinder::findPath_profiled(const Vector2& start, const Vector2& target, PathfindingMethod method) const {
    if (method == PathfindingMethod::AStar) {
        std::priority_queue<AStarNode, std::vector<AStarNode>, std::greater<AStarNode>> openSet;
        std::unordered_map<Vector2, Vector2, Vector2Hash, Vector2Equal> cameFrom;
        std::unordered_map<Vector2, float, Vector2Hash, Vector2Equal> gScore;

        gScore[start] = 0.0f;
        openSet.push({start, 0.0f, manhattanDistance(start, target)});

        while (!openSet.empty()) {
            auto current = openSet.top().position;
            openSet.pop();

            if (current == target) {
                std::vector<Vector2> path;
                auto curr = current;
                while (curr != start) {
                    path.push_back(curr);
                    curr = cameFrom[curr];
                }
                std::reverse(path.begin(), path.end());
                return path;
            }

            int cx = static_cast<int>(current.x);
            int cy = static_cast<int>(current.y);

            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if (dx == 0 && dy == 0) continue;

                    int nx = cx + dx;
                    int ny = cy + dy;

                    if (nx < 0 || nx >= m_map.getWidth() || ny < 0 || ny >= m_map.getHeight()) continue;

                    if (!canMove(m_map, cx, cy, nx, ny)) continue;

                    Vector2 neighbor(static_cast<float>(nx), static_cast<float>(ny));
                    float weight = (dx != 0 && dy != 0) ? 1.41421356f : 1.0f;
                    float tentative_gScore = gScore[current] + weight;

                    if (gScore.find(neighbor) == gScore.end() || tentative_gScore < gScore[neighbor]) {
                        cameFrom[neighbor] = current;
                        gScore[neighbor] = tentative_gScore;
                        float f = tentative_gScore + manhattanDistance(neighbor, target);
                        openSet.push({neighbor, tentative_gScore, f});
                    }
                }
            }
        }
        return {};
    } else {
        // DirectPriority (Chase) or FleePriority pathfinding
        std::vector<Vector2> path;
        Vector2 current = start;
        std::unordered_set<Vector2, Vector2Hash, Vector2Equal> visited;
        visited.insert(current);

        int maxSteps = m_map.getWidth() * m_map.getHeight();
        for (int step = 0; step < maxSteps; ++step) {
            if (current == target) {
                break;
            }

            float dx = target.x - current.x;
            float dy = target.y - current.y;
            
            float sign_x = (dx > 0.0f) ? 1.0f : ((dx < 0.0f) ? -1.0f : 0.0f);
            float sign_y = (dy > 0.0f) ? 1.0f : ((dy < 0.0f) ? -1.0f : 0.0f);

            int sector = getSectorFromDelta(sign_x, sign_y);
            bool moved = false;

            for (int i = 0; i < 8; ++i) {
                uint8_t numpadDir = (method == PathfindingMethod::FleePriority) ?
                                    move_dirpriority_flee[sector][i] :
                                    move_dirpriority_attack[sector][i];
                Vector2 dir = numpadToDir(numpadDir);
                Vector2 next = current + dir;

                int nx = static_cast<int>(next.x);
                int ny = static_cast<int>(next.y);

                if (nx >= 0 && nx < m_map.getWidth() && ny >= 0 && ny < m_map.getHeight()) {
                    if (m_map.isWalkable(nx, ny) && visited.find(next) == visited.end()) {
                        current = next;
                        path.push_back(current);
                        visited.insert(current);
                        moved = true;
                        break;
                    }
                }
            }

            if (!moved) {
                break;
            }
        }
        return path;
    }
}

std::vector<Vector2> Pathfinder::getBresenhamLine(const Vector2& start, const Vector2& target) const {
    std::vector<Vector2> line;

    int x0 = static_cast<int>(std::round(start.x));
    int y0 = static_cast<int>(std::round(start.y));
    int x1 = static_cast<int>(std::round(target.x));
    int y1 = static_cast<int>(std::round(target.y));

    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);

    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;

    int err = dx - dy;

    int x = x0;
    int y = y0;

    while (true) {
        line.push_back(Vector2(static_cast<float>(x), static_cast<float>(y)));

        if (x == x1 && y == y1) {
            break;
        }

        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x += sx;
        }
        if (e2 < dx) {
            err += dx;
            y += sy;
        }
    }

    return line;
}

bool Pathfinder::hasLineOfSight(const Vector2& start, const Vector2& target) const {
    auto line = getBresenhamLine(start, target);
    if (line.empty()) {
        return true;
    }

    // Check all intermediate and target cells, skipping the start position
    for (size_t i = 1; i < line.size(); ++i) {
        int x = static_cast<int>(line[i].x);
        int y = static_cast<int>(line[i].y);
        if (!m_map.isWalkable(x, y)) {
            return false;
        }
    }
    return true;
}

} // namespace thengine
