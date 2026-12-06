#pragma once
#include <algorithm>
#include <array>
#include <utility>
#include <stdexcept>
#include <vector>

namespace kitchen {
struct Cell { int x, y; };
inline bool operator==(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }
enum class Facing { Left, Right, Up, Down };
enum class MoveResult { Ok, UnknownStation, Outside, Blocked, PlayerPresent };

// Row zero is the bottom row. -1 denotes a wall, 0 floor, positive values stable station IDs.
class KitchenMap {
public:
    KitchenMap(int width, int height, std::vector<int> tiles, std::array<Cell, 2> spawns)
        : width_(width), height_(height), tiles_(std::move(tiles)), spawns_(spawns) {
        if (width <= 0 || height <= 0 || tiles_.size() / width != static_cast<unsigned>(height)
            || tiles_.size() % width != 0) throw std::invalid_argument("invalid map dimensions");
        std::vector<int> ids;
        for (int tile : tiles_) {
            if (tile < -1) throw std::invalid_argument("invalid tile");
            if (tile > 0) ids.push_back(tile);
        }
        std::sort(ids.begin(), ids.end());
        if (std::adjacent_find(ids.begin(), ids.end()) != ids.end())
            throw std::invalid_argument("duplicate station ID");
        if (!Walkable(spawns[0]) || !Walkable(spawns[1]) || spawns[0] == spawns[1])
            throw std::invalid_argument("invalid spawn");
    }
    Cell Spawn(unsigned playerIndex) const { return spawns_.at(playerIndex); }
    bool Contains(Cell c) const { return c.x >= 0 && c.x < width_ && c.y >= 0 && c.y < height_; }
    bool Walkable(Cell c) const { return Contains(c) && tiles_[Index(c)] == 0; }
    int StationInFront(Cell c, Facing facing) const {
        if (!Contains(c)) return 0;
        switch (facing) {
            case Facing::Left: --c.x; break;
            case Facing::Right: ++c.x; break;
            case Facing::Up: ++c.y; break;
            case Facing::Down: --c.y; break;
        }
        return Contains(c) ? std::max(0, tiles_[Index(c)]) : 0;
    }
    MoveResult MoveStation(int id, Cell target, const std::vector<Cell>& playerFootprint) {
        auto source = std::find(tiles_.begin(), tiles_.end(), id);
        if (id <= 0 || source == tiles_.end()) return MoveResult::UnknownStation;
        if (!Contains(target)) return MoveResult::Outside;
        if (!Walkable(target)) return MoveResult::Blocked;
        if (std::find(playerFootprint.begin(), playerFootprint.end(), target) != playerFootprint.end())
            return MoveResult::PlayerPresent;
        *source = 0;
        tiles_[Index(target)] = id;
        return MoveResult::Ok;
    }
private:
    std::size_t Index(Cell c) const { return static_cast<std::size_t>(c.y) * width_ + c.x; }
    int width_, height_;
    std::vector<int> tiles_;
    std::array<Cell, 2> spawns_;
};
}
