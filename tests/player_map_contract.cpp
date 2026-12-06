#include <cassert>
#include <vector>

#include "Map/KitchenMap.h"
#include "Player/DualInput.h"
#ifdef NDEBUG
#error "Run this assertion-based test with assertions enabled."
#endif
using kitchen::Action;
using kitchen::Cell;
using kitchen::DualInput;
using kitchen::Facing;
using kitchen::KitchenMap;
using kitchen::MoveResult;
using kitchen::Player;
int main() {
  DualInput input;
  const Player a = Player::One, b = Player::Two;
  input.Set(a, Action::Right, true);
  input.Set(b, Action::Up, true);
  input.SetPaused(false);  // Reapplying the current state preserves held keys.
  input.Set(a, Action::Right, false);
  assert(input.Movement(a).x == 0 && input.Movement(b).y == 1);
  input.Set(b, Action::Interact, true);
  input.Set(b, Action::Interact, true);
  input.Set(a, Action::Interact, true);
  assert((input.TakeRequests() == std::vector<Player>{b, a}));
  input.SetPaused(true);
  input.Set(a, Action::Interact, true);
  input.SetPaused(false);
  assert(input.TakeRequests().empty() && input.Movement(b).y == 0);

  auto map = KitchenMap::Create(3, 2, {0, 7, -1, 0, 0, 0}, {{{0, 0}, {0, 1}}});
  assert(map);
  const std::array<Cell, 2> spawns{{{0, 0}, {0, 1}}};
  assert(!KitchenMap::Create(0, 2, {}, spawns));
  assert(!KitchenMap::Create(2, 2, {0, 7, 0, 7}, spawns));
  assert(!KitchenMap::Create(2, 2, {0, 0, -1, 0}, spawns));
  assert(!KitchenMap::Create(2, 2, {0, -2, 0, 0}, spawns));
  assert((map->Spawn(1) == Cell{0, 1}));
  assert(!map->Walkable({-1, 0}) && !map->Walkable({2, 0}));
  assert(map->StationInFront({0, 0}, Facing::Right) == 7);
  assert(map->MoveStation(7, {2, 1}, {{2, 1}}) == MoveResult::PlayerPresent);
  assert(map->StationInFront({0, 0}, Facing::Right) == 7);
  assert(map->MoveStation(7, {2, 1}, {}) == MoveResult::Ok);
  assert(map->Walkable({1, 0}) && !map->Walkable({2, 1}));
  assert(map->StationInFront({1, 1}, Facing::Right) == 7);
}
