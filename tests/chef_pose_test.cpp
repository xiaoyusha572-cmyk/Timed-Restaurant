#include "Player/chef_pose.h"
#include "Player/movement_cues.h"

#include <cassert>
#include <cmath>
#include <limits>

int main() {
  using namespace kitchen;
  {
    MovementCues cues;
    using Sound = MovementCues::Sound;
    std::array<PlayerPosition, 2> pos{{{10, 20}, {95, 20}}};
    const std::array<Direction, 2> inward{{{1, 0}, {-1, 0}}};
    assert(cues.Advance(pos, pos, inward, 0) == Sound::None);
    auto next = pos;
    next[0].x += 16;
    next[1].x -= 16;
    assert(cues.Advance(pos, next, inward, .2f) == Sound::Step);
    pos = next;
    next[0].x += 16;
    next[1].x -= 16;
    assert(cues.Advance(pos, next, inward, .2f) == Sound::Bump);
    assert(cues.Advance(next, next, inward, .3f) == Sound::None);
    assert(cues.Advance(next, next, {}, .3f) == Sound::None);
    assert(cues.Advance(next, next, inward, .3f) == Sound::None);
    assert(cues.Advance(pos, pos, {}, .3f) == Sound::None);
    assert(cues.Advance(pos, pos, inward, .3f) == Sound::Wall);
    assert(cues.Advance(pos, pos, inward, .3f) == Sound::None);
    assert(cues.Advance(pos, next, inward, .2f) == Sound::Bump);
    cues = MovementCues{};
    pos = {{{80, 126}, {106, 100}}};
    next = {{{80, 126}, {102, 100}}};
    const std::array<Direction, 2> left{{{0, 0}, {-1, 0}}};
    assert(cues.Advance(pos, next, left, .05f) == Sound::None);
    pos = next;
    next[1].x = 80.f + std::sqrt(377.f);
    assert(cues.Advance(pos, next, left, .05f) == Sound::Bump);
    assert(cues.Advance(next, next, left, .05f) == Sound::None);
  }
  auto map = KitchenMap::Create(3, 3, {0, 0, 0, 0, 7, 0, 0, 0, 0},
                                {{{0, 1}, {2, 1}}});
  assert(map);
  for (int fps : {30, 60, 120}) {
    MovementCues cues;
    using Sound = MovementCues::Sound;
    assert(cues.EnteredBlockedStove(true));
    assert(!cues.EnteredBlockedStove(true));
    assert(!cues.EnteredBlockedStove(false));
    assert(cues.EnteredBlockedStove(true));
    for (int row : {0, 1}) {
      cues = MovementCues{};
      const float y = row * kTileSize + kTileSize / 2.f;
      std::array<PlayerPosition, 2> pos{{{20, y}, {100, y}}};
      const std::array<Direction, 2> inward{{{1, 0}, {-1, 0}}};
      int knocks = 0;
      int bumps = 0;
      for (int frame = 0; frame < fps; ++frame) {
        const auto next = MovePair(*map, pos, inward, 1.f / fps);
        const auto sound = cues.Advance(pos, next, inward, 1.f / fps);
        knocks += sound == Sound::Wall;
        bumps += sound == Sound::Bump;
        pos = next;
      }
      assert(knocks == row && bumps == 1 - row);
    }
  }
  for (bool first : {true, false}) {
    for (auto facing : {Facing::Left, Facing::Right, Facing::Up, Facing::Down}) {
      const auto crop = PortraitFor(first, facing);
      assert(crop.top == (first ? 0 : 512));
      assert(crop.center - 150 >= 0 && crop.center + 150 <= 1536);
      assert(crop.seam > 18 && crop.seam < 512);
      assert(crop.top + crop.seam - 18 + (529 - crop.seam) <= 1024);
      assert(crop.mirror == (facing == Facing::Left));
      assert(crop.profile == (facing == Facing::Left || facing == Facing::Right));
      assert(crop.center == (crop.profile ? 766 : facing == Facing::Up ? 1256 : 280));
    }
  }
  const PlayerPosition center{80, 60};
  assert(CarryPosition(center, Facing::Left).x == 69);
  assert(CarryPosition(center, Facing::Right).x == 91);
  assert(CarryPosition(center, Facing::Up).y == 68);
  assert(CarryPosition(center, Facing::Down).y == 52);
  assert(StationCenter({0, 0}).x == 20);
  assert(StationCenter({11, 5}).y == 220);
  const Cell stove{1, 1};
  const Cell none{-1, -1};
  assert(HighlightCell(*map, {30, 60}, Facing::Right) == stove);
  assert(HighlightCell(*map, {90, 60}, Facing::Left) == stove);
  assert(HighlightCell(*map, {60, 30}, Facing::Up) == stove);
  assert(HighlightCell(*map, {60, 90}, Facing::Down) == stove);
  assert(HighlightCell(*map, {30, 60}, Facing::Left) == none);
  assert(HighlightCell(*map, {30, 89}, Facing::Right) == stove);
  assert(HighlightCell(*map, {30, 90}, Facing::Right) == none);
  ChefMotion first, second;
  const PlayerPosition start{24, 60};
  const auto stop = MoveOnMap(*map, start, {1, 0}, 1);
  first.Advance(start, stop, {1, 0}, 0.075f);
  assert(first.step() > 0.99f);
  second.Advance(start, {24, 66}, {0, 1}, 0.075f);
  assert(second.step() > 0.99f);
  second.Advance({24, 66}, {24, 78}, {0, 1}, 0.15f);
  assert(second.step() < -0.99f && first.step() > 0.99f);

  // Holding into a wall produces one short impact. Freeze at its peak.
  first.Advance(stop, MoveOnMap(*map, stop, {1, 0}, 1), {1, 0}, 0.01f);
  assert(first.step() == 0 && first.touching());
  first.Advance(stop, stop, {1, 0}, 0.04f);
  const float peak = first.compression();
  assert(peak > 0.99f && peak <= 1.f);
  for (float dt : {0.f, -1.f, std::numeric_limits<float>::infinity()}) {
    first.Advance(stop, start, {-1, 0}, dt);
    assert(first.compression() == peak && first.step() == 0);
  }
  first.Advance(stop, stop, {1, 0}, 0.13f);
  first.Advance(stop, stop, {1, 0}, 0.02f);
  assert(!first.touching() && first.compression() == 0);
  first.Advance(stop, start, {-1, 0}, 0.075f);
  assert(first.step() > 0.99f && !first.touching());
  first.Advance(stop, stop, {1, 0}, 0.01f);
  assert(first.touching());

  first.Reach();
  first.Advance(stop, stop, {0, 0}, 0.09f);
  assert(first.extension() > 0.99f && second.extension() == 0);
  first.Advance(stop, stop, {0, 0}, 0);
  assert(first.extension() > 0.99f);
  first.Advance(stop, stop, {0, 0}, 0.10f);
  assert(first.extension() == 0);
  first.Reach();
  first.Advance(stop, stop, {1, 0}, 0.04f);
  first = ChefMotion{};
  assert(!first.touching() && first.extension() == 0 && first.step() == 0);
  first.Advance(stop, stop, {0, 0}, 1.5f);
  assert(first.breath() > 0.99f && first.breath() <= 1.f);
  const float frozen = first.breath();
  first.Advance(stop, stop, {0, 0}, 0);
  assert(first.breath() == frozen);
  first.Advance(stop, stop, {1, 0}, 0.15f);
  assert(first.breath() == 0);
  first = ChefMotion{};
  assert(first.breath() == 0);
  assert(map->MoveStation(7, {1, 2}, {}) == MoveResult::Ok);
  assert(HighlightCell(*map, stop, Facing::Right) == none);
  assert((HighlightCell(*map, {30, 100}, Facing::Right) == Cell{1, 2}));
}
