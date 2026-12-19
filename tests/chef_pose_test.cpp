#include "Player/chef_pose.h"

#include <cassert>
#include <cmath>

int main() {
  using namespace kitchen;
  auto map = KitchenMap::Create(3, 3, {0, 0, 0, 0, 7, 0, 0, 0, 0},
                                {{{0, 1}, {2, 1}}});
  assert(map);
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
  WalkCycle first;
  WalkCycle second;
  const PlayerPosition start{24, 60};
  const auto stop = MoveOnMap(*map, start, {1, 0}, 1);
  assert(first.Step(start, stop) > 0.99f);
  assert(second.Step(start, {24, 66}) > 0.99f);
  assert(second.Step({24, 66}, {24, 78}) < -0.99f);
  assert(first.Step(stop, MoveOnMap(*map, stop, {1, 0}, 1)) == 0);
  assert(first.Step(stop, start) > 0.99f);
  assert(map->MoveStation(7, {1, 2}, {}) == MoveResult::Ok);
  assert(HighlightCell(*map, stop, Facing::Right) == none);
  assert((HighlightCell(*map, {30, 100}, Facing::Right) == Cell{1, 2}));
}
