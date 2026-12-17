#include "DungeonMap.h"

#include <algorithm>
#include <random>

void DungeonMap::generate(int width, int height, int maxRooms, unsigned seed) {
  m_width = std::max(width, 8);
  m_height = std::max(height, 8);
  m_tiles.assign(static_cast<size_t>(m_width * m_height), TileType::Wall);
  m_rooms.clear();
  m_junctions.clear();
  m_sink = {};

  std::mt19937 rng(seed != 0 ? seed : std::random_device{}());
  std::uniform_int_distribution<int> roomW(4, 8);
  std::uniform_int_distribution<int> roomH(4, 8);

  const int maxAttempts = std::max(80, maxRooms * 20);
  int attempts = 0;

  while (static_cast<int>(m_rooms.size()) < maxRooms && attempts < maxAttempts) {
    ++attempts;

    DungeonRoom room;
    room.w = roomW(rng);
    room.h = roomH(rng);
    std::uniform_int_distribution<int> posX(1, m_width - room.w - 2);
    std::uniform_int_distribution<int> posY(1, m_height - room.h - 2);
    room.x = posX(rng);
    room.y = posY(rng);

    if (!roomFits(room, 1)) {
      continue;
    }

    carveRoom(room);

    if (!m_rooms.empty()) {
      const DungeonRoom &prev = m_rooms.back();
      digCorridor(room.centerX(), room.centerY(), prev.centerX(), prev.centerY());
    }

    m_rooms.push_back(room);
  }

  sealBorder();

  if (!m_rooms.empty()) {
    const DungeonRoom &last = m_rooms.back();
    set(last.centerX(), last.centerY(), TileType::Terminal);
  }

  placeJunctionBoxes(rng);
  placeSink(rng);
}

void DungeonMap::placeJunctionBoxes(std::mt19937 &rng) {
  m_junctions.clear();

  struct Candidate {
    JunctionPlacement place;
    int score = 0;
  };
  std::vector<Candidate> candidates;

  static constexpr int kDx[4] = {0, 1, 0, -1};
  static constexpr int kDy[4] = {-1, 0, 1, 0};
  // Tangents along the wall (left/right when facing the wall from the room).
  static constexpr int kTx[4] = {1, 0, -1, 0};
  static constexpr int kTy[4] = {0, 1, 0, -1};

  for (int y = 1; y < m_height - 1; ++y) {
    for (int x = 1; x < m_width - 1; ++x) {
      if (!isOpen(x, y)) {
        continue;
      }
      // Don't put sparking panels on the terminal tile.
      if (at(x, y) == TileType::Terminal) {
        continue;
      }

      for (int f = 0; f < 4; ++f) {
        const int nx = x + kDx[f];
        const int ny = y + kDy[f];
        if (!isWall(nx, ny)) {
          continue;
        }

        Candidate c;
        c.place.tileX = x;
        c.place.tileY = y;
        c.place.facing = static_cast<WallFacing>(f);
        c.score = 1;

        // Prefer door piers: open cells left/right along the wall face.
        const int lx = x + kTx[f];
        const int ly = y + kTy[f];
        const int rx = x - kTx[f];
        const int ry = y - kTy[f];
        if (isOpen(lx, ly) || isOpen(rx, ry)) {
          c.score += 4;
        }
        // Extra weight if that side is a corridor mouth (open + wall behind).
        if (isOpen(lx, ly) && isWall(lx + kDx[f], ly + kDy[f])) {
          c.score += 2;
        }
        if (isOpen(rx, ry) && isWall(rx + kDx[f], ry + kDy[f])) {
          c.score += 2;
        }

        candidates.push_back(c);
      }
    }
  }

  if (candidates.empty()) {
    return;
  }

  std::sort(candidates.begin(), candidates.end(),
            [](const Candidate &a, const Candidate &b) {
              return a.score > b.score;
            });

  std::uniform_int_distribution<int> countDist(2, 4);
  const int target = std::min(countDist(rng), static_cast<int>(candidates.size()));

  // Mild shuffle among the top tier so maps vary.
  const int topN = std::min(static_cast<int>(candidates.size()), target * 4);
  std::shuffle(candidates.begin(), candidates.begin() + topN, rng);

  std::vector<std::uint8_t> used(
      static_cast<size_t>(m_width * m_height), 0);
  for (const Candidate &c : candidates) {
    if (static_cast<int>(m_junctions.size()) >= target) {
      break;
    }
    const size_t key =
        static_cast<size_t>(c.place.tileY * m_width + c.place.tileX);
    if (used[key]) {
      continue;
    }
    used[key] = 1;
    m_junctions.push_back(c.place);
  }
}

void DungeonMap::placeSink(std::mt19937 &rng) {
  m_sink = {};

  std::vector<std::uint8_t> blocked(
      static_cast<size_t>(m_width * m_height), 0);
  for (const JunctionPlacement &j : m_junctions) {
    if (inBounds(j.tileX, j.tileY)) {
      blocked[static_cast<size_t>(j.tileY * m_width + j.tileX)] = 1;
    }
  }

  struct Candidate {
    SinkPlacement place;
    int score = 0;
  };
  std::vector<Candidate> candidates;

  static constexpr int kDx[4] = {0, 1, 0, -1};
  static constexpr int kDy[4] = {-1, 0, 1, 0};

  auto isCornerOpen = [&](int x, int y) {
    const bool n = isWall(x, y - 1);
    const bool e = isWall(x + 1, y);
    const bool s = isWall(x, y + 1);
    const bool w = isWall(x - 1, y);
    return (n && e) || (e && s) || (s && w) || (w && n);
  };

  for (int y = 1; y < m_height - 1; ++y) {
    for (int x = 1; x < m_width - 1; ++x) {
      if (!isOpen(x, y) || at(x, y) == TileType::Terminal) {
        continue;
      }
      if (blocked[static_cast<size_t>(y * m_width + x)]) {
        continue;
      }
      if (!isCornerOpen(x, y)) {
        continue;
      }

      // Prefer a wall that participates in the corner.
      for (int f = 0; f < 4; ++f) {
        if (!isWall(x + kDx[f], y + kDy[f])) {
          continue;
        }
        // Need an adjacent perpendicular wall for a true corner mount.
        const int left = (f + 3) & 3;
        const int right = (f + 1) & 3;
        if (!isWall(x + kDx[left], y + kDy[left]) &&
            !isWall(x + kDx[right], y + kDy[right])) {
          continue;
        }

        Candidate c;
        c.place.tileX = x;
        c.place.tileY = y;
        c.place.facing = static_cast<WallFacing>(f);
        c.place.valid = true;
        c.score = 4;

        // Prefer non-start rooms / corridor corners away from first room center.
        if (!m_rooms.empty()) {
          const DungeonRoom &first = m_rooms.front();
          const int dx = x - first.centerX();
          const int dy = y - first.centerY();
          c.score += std::min(8, (dx * dx + dy * dy) / 4);
        }
        candidates.push_back(c);
      }
    }
  }

  if (candidates.empty()) {
    // Fallback: any open wall tile not used by a junction.
    for (int y = 1; y < m_height - 1 && !m_sink.valid; ++y) {
      for (int x = 1; x < m_width - 1; ++x) {
        if (!isOpen(x, y) || at(x, y) == TileType::Terminal) {
          continue;
        }
        if (blocked[static_cast<size_t>(y * m_width + x)]) {
          continue;
        }
        for (int f = 0; f < 4; ++f) {
          if (!isWall(x + kDx[f], y + kDy[f])) {
            continue;
          }
          m_sink.tileX = x;
          m_sink.tileY = y;
          m_sink.facing = static_cast<WallFacing>(f);
          m_sink.valid = true;
          return;
        }
      }
    }
    return;
  }

  std::sort(candidates.begin(), candidates.end(),
            [](const Candidate &a, const Candidate &b) {
              return a.score > b.score;
            });
  const int topN = std::min(static_cast<int>(candidates.size()), 8);
  std::shuffle(candidates.begin(), candidates.begin() + topN, rng);
  m_sink = candidates.front().place;
}

bool DungeonMap::inBounds(int x, int y) const {
  return x >= 0 && y >= 0 && x < m_width && y < m_height;
}

TileType DungeonMap::at(int x, int y) const {
  if (!inBounds(x, y)) {
    return TileType::Wall;
  }
  return m_tiles[static_cast<size_t>(y * m_width + x)];
}

void DungeonMap::set(int x, int y, TileType type) {
  if (!inBounds(x, y)) {
    return;
  }
  m_tiles[static_cast<size_t>(y * m_width + x)] = type;
}

bool DungeonMap::isOpen(int x, int y) const {
  const TileType t = at(x, y);
  return t == TileType::Floor || t == TileType::Terminal;
}

bool DungeonMap::isWalkable(int x, int y) const {
  return isOpen(x, y);
}

bool DungeonMap::isWall(int x, int y) const {
  return at(x, y) == TileType::Wall;
}

void DungeonMap::sealBorder() {
  for (int x = 0; x < m_width; ++x) {
    set(x, 0, TileType::Wall);
    set(x, m_height - 1, TileType::Wall);
  }
  for (int y = 0; y < m_height; ++y) {
    set(0, y, TileType::Wall);
    set(m_width - 1, y, TileType::Wall);
  }
}

bool DungeonMap::roomFits(const DungeonRoom &room, int padding) const {
  const int x0 = room.x - padding;
  const int y0 = room.y - padding;
  const int x1 = room.x + room.w + padding;
  const int y1 = room.y + room.h + padding;

  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      if (!inBounds(x, y)) {
        return false;
      }
      if (isOpen(x, y)) {
        return false;
      }
    }
  }
  return true;
}

void DungeonMap::carveRoom(const DungeonRoom &room) {
  for (int y = room.y; y < room.y + room.h; ++y) {
    for (int x = room.x; x < room.x + room.w; ++x) {
      set(x, y, TileType::Floor);
    }
  }
}

void DungeonMap::digCorridor(int x0, int y0, int x1, int y1) {
  // L-shaped dig from the new room toward the previous room.
  // Stop as soon as carving re-enters already-open space.
  auto stepToward = [](int a, int b) {
    if (a < b) {
      return a + 1;
    }
    if (a > b) {
      return a - 1;
    }
    return a;
  };

  const bool horizontalFirst =
      ((static_cast<unsigned>(x0 + y0 + x1 + y1) & 1u) != 0);

  int x = x0;
  int y = y0;
  bool carving = false;

  auto tryCarve = [&](int cx, int cy) -> bool {
    if (!inBounds(cx, cy)) {
      return false;
    }
    if (isOpen(cx, cy)) {
      if (carving) {
        return false; // hit existing open tile — stop
      }
      return true; // still inside the starting room
    }
    carving = true;
    set(cx, cy, TileType::Floor);
    return true;
  };

  if (horizontalFirst) {
    while (x != x1) {
      x = stepToward(x, x1);
      if (!tryCarve(x, y)) {
        return;
      }
    }
    while (y != y1) {
      y = stepToward(y, y1);
      if (!tryCarve(x, y)) {
        return;
      }
    }
  } else {
    while (y != y1) {
      y = stepToward(y, y1);
      if (!tryCarve(x, y)) {
        return;
      }
    }
    while (x != x1) {
      x = stepToward(x, x1);
      if (!tryCarve(x, y)) {
        return;
      }
    }
  }
}
