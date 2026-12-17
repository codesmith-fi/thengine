#pragma once

#include <cstdint>
#include <random>
#include <vector>

enum class TileType : uint8_t {
  Wall = 0,
  Floor = 1,
  Terminal = 2,
};

/** Wall the junction box is mounted on (normal points into the open tile). */
enum class WallFacing : uint8_t {
  North = 0,
  East = 1,
  South = 2,
  West = 3,
};

struct DungeonRoom {
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;

  [[nodiscard]] int centerX() const { return x + w / 2; }
  [[nodiscard]] int centerY() const { return y + h / 2; }
};

/** Junction / fusebox mount: open tile + wall side. */
struct JunctionPlacement {
  int tileX = 0;
  int tileY = 0;
  WallFacing facing = WallFacing::North;
};

/** Leaking sink mount: open tile + wall the basin sits against. */
struct SinkPlacement {
  int tileX = 0;
  int tileY = 0;
  WallFacing facing = WallFacing::North;
  bool valid = false;
};

/**
 * Pure dungeon tilemap + room/corridor generator.
 * No input, SDL, or rendering dependencies.
 */
class DungeonMap {
public:
  static constexpr int kDefaultWidth = 32;
  static constexpr int kDefaultHeight = 32;

  DungeonMap() = default;

  void generate(int width = kDefaultWidth, int height = kDefaultHeight,
                int maxRooms = 14, unsigned seed = 0);

  [[nodiscard]] int width() const { return m_width; }
  [[nodiscard]] int height() const { return m_height; }

  [[nodiscard]] bool inBounds(int x, int y) const;
  [[nodiscard]] TileType at(int x, int y) const;
  void set(int x, int y, TileType type);

  [[nodiscard]] bool isOpen(int x, int y) const;
  [[nodiscard]] bool isWalkable(int x, int y) const;
  [[nodiscard]] bool isWall(int x, int y) const;

  [[nodiscard]] const std::vector<DungeonRoom> &rooms() const { return m_rooms; }
  [[nodiscard]] const std::vector<JunctionPlacement> &junctions() const {
    return m_junctions;
  }
  [[nodiscard]] const SinkPlacement &sink() const { return m_sink; }

private:
  void sealBorder();
  void placeJunctionBoxes(std::mt19937 &rng);
  void placeSink(std::mt19937 &rng);
  [[nodiscard]] bool roomFits(const DungeonRoom &room, int padding) const;
  void carveRoom(const DungeonRoom &room);
  void digCorridor(int x0, int y0, int x1, int y1);

  int m_width = 0;
  int m_height = 0;
  std::vector<TileType> m_tiles;
  std::vector<DungeonRoom> m_rooms;
  std::vector<JunctionPlacement> m_junctions;
  SinkPlacement m_sink;
};
