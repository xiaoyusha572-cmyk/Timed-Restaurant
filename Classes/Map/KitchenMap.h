#ifndef TIMED_RESTAURANT_CLASSES_MAP_KITCHENMAP_H_
#define TIMED_RESTAURANT_CLASSES_MAP_KITCHENMAP_H_
#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace kitchen {
struct Cell {
  int x, y;
};
inline bool operator==(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }
enum class Facing { Left, Right, Up, Down };
enum class MoveResult { Ok, UnknownStation, Outside, Blocked, PlayerPresent };

// Row zero is the bottom row. -1 denotes a wall, 0 floor, positive values
// stable station IDs.
class KitchenMap {
 public:
  // Returns null for invalid dimensions, tile IDs, or player spawns.
  static std::unique_ptr<KitchenMap> Create(int width, int height,
                                            std::vector<int> tiles,
                                            std::array<Cell, 2> spawns) {
    if (width <= 0 || height <= 0 ||
        tiles.size() / width != static_cast<std::size_t>(height) ||
        tiles.size() % width != 0)
      return nullptr;
    std::vector<int> ids;
    for (int tile : tiles) {
      if (tile < -1) return nullptr;
      if (tile > 0) ids.push_back(tile);
    }
    std::sort(ids.begin(), ids.end());
    if (std::adjacent_find(ids.begin(), ids.end()) != ids.end()) return nullptr;
    std::unique_ptr<KitchenMap> map(
        new KitchenMap(width, height, std::move(tiles), spawns));
    if (!map->Walkable(spawns[0]) || !map->Walkable(spawns[1]) ||
        spawns[0] == spawns[1])
      return nullptr;
    return map;
  }
  int Width() const { return width_; }
  int Height() const { return height_; }
  Cell Spawn(unsigned player_index) const { return spawns_.at(player_index); }
  bool Contains(Cell c) const {
    return c.x >= 0 && c.x < width_ && c.y >= 0 && c.y < height_;
  }
  bool Walkable(Cell c) const { return Contains(c) && tiles_[Index(c)] == 0; }
  int StationAt(Cell c) const {
    return Contains(c) ? std::max(0, tiles_[Index(c)]) : 0;
  }
  int StationInFront(Cell c, Facing facing) const {
    if (!Contains(c)) return 0;
    switch (facing) {
      case Facing::Left:
        --c.x;
        break;
      case Facing::Right:
        ++c.x;
        break;
      case Facing::Up:
        ++c.y;
        break;
      case Facing::Down:
        --c.y;
        break;
    }
    return StationAt(c);
  }
  MoveResult MoveStation(int id, Cell target,
                         const std::vector<Cell>& player_footprint) {
    auto source = std::find(tiles_.begin(), tiles_.end(), id);
    if (id <= 0 || source == tiles_.end()) return MoveResult::UnknownStation;
    if (!Contains(target)) return MoveResult::Outside;
    if (!Walkable(target)) return MoveResult::Blocked;
    if (std::find(player_footprint.begin(), player_footprint.end(), target) !=
        player_footprint.end())
      return MoveResult::PlayerPresent;
    *source = 0;
    tiles_[Index(target)] = id;
    return MoveResult::Ok;
  }

 private:
  KitchenMap(int width, int height, std::vector<int> tiles,
             std::array<Cell, 2> spawns)
      : width_(width),
        height_(height),
        tiles_(std::move(tiles)),
        spawns_(spawns) {}

  std::size_t Index(Cell c) const {
    return static_cast<std::size_t>(c.y) * width_ + c.x;
  }
  int width_, height_;
  std::vector<int> tiles_;
  std::array<Cell, 2> spawns_;
};
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_MAP_KITCHENMAP_H_
