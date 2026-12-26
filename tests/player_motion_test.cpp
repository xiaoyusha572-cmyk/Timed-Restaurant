#include "Player/player_controls.h"

#include <cassert>
#include <cmath>

#include "Player/player_interaction.h"

int main() {
  using namespace kitchen;
  const PlayerPosition start{100, 100}, low{20, 20}, high{460, 300};
  DualInput switching;
  switching.Set(Player::One, Action::Right, true);
  switching.Set(Player::Two, Action::Up, true);
  switching.Set(Player::One, Action::Interact, true);
  switching.Set(Player::Two, Action::Interact, true);
  switching.ClearPlayer(Player::Two);
  assert(switching.Movement(Player::One).x == 1);
  assert(switching.Movement(Player::Two).y == 0);
  assert(switching.TakeRequests() == std::vector<Player>{Player::One});
  switching.Clear();
  assert(switching.Movement(Player::One).x == 0);
  DualInput input;
  input.Set(Player::One, Action::Right, true);
  input.Set(Player::Two, Action::Up, true);
  auto move = [&](Player p) {
    return AdvancePlayer(start, input.Movement(p), 1, low, high);
  };
  assert(move(Player::One).x == 180 && move(Player::Two).y == 180);
  input.Set(Player::One, Action::Right, false);
  assert(move(Player::One).x == 100 && move(Player::Two).y == 180);
  input.Set(Player::Two, Action::Right, true);
  auto diagonal = move(Player::Two);
  assert(std::abs(std::hypot(diagonal.x - 100, diagonal.y - 100) - 80) < 0.001);
  assert(AdvancePlayer(start, {0, -1}, 10, low, high).y == low.y);
  assert(AdvancePlayer(start, {1, 0}, 0, low, high).x == start.x);

  auto map = KitchenMap::Create(
      5, 3, {0, 0, 0, 0, 0, 0, 0, -1, 0, 7, 0, 0, 0, 0, 0}, {{{0, 1}, {3, 1}}});
  assert(map);
  PlayerControls controls;
  controls.Reset(*map);
  assert(controls.positions()[0].x == 20 && controls.positions()[1].x == 140);
  controls.Set(Player::One, Action::Right, true);
  controls.Set(Player::Two, Action::Right, true);
  controls.Advance(*map, 1);
  assert(controls.positions()[0].x == 70 && controls.positions()[1].x == 150);
  const auto aim = controls.Aim(*map, Player::Two);
  assert(map->StationInFront(aim.approach, aim.facing) == 7);
  controls.Set(Player::Two, Action::Interact, true);
  controls.Set(Player::Two, Action::Interact, true);
  controls.Set(Player::One, Action::Interact, true);
  assert((controls.TakeRequests() == std::vector<Player>{Player::Two, Player::One}));
  controls.SetPaused(true);
  controls.Set(Player::Two, Action::Left, true);
  controls.Set(Player::One, Action::Interact, true);
  controls.Advance(*map, 1);
  assert(controls.positions()[1].x == 150 && controls.facing(1) == Facing::Right);
  assert(controls.TakeRequests().empty());
  controls.SetPaused(false);
  assert(controls.Movement(Player::One).x == 0);
  controls.Set(Player::One, Action::Up, true);
  controls.Clear();
  assert(controls.Movement(Player::One).y == 0 && controls.facing(0) == Facing::Up);
  controls.SetPaused(true);
  controls.Reset(*map);
  assert(controls.facing(0) == Facing::Right && controls.facing(1) == Facing::Left);
  controls.Set(Player::Two, Action::Interact, true);
  assert(controls.TakeRequests() == std::vector<Player>{Player::Two});

  assert(MoveOnMap(*map, {20, 60}, {1, 0}, 20).x == 70);
  assert(MoveOnMap(*map, {140, 60}, {-1, 0}, 20).x == 130);
  assert(MoveOnMap(*map, {140, 60}, {1, 0}, 20).x == 150);
  auto slide = MoveOnMap(*map, {70, 60}, {1, 1}, 0.25f);
  assert(slide.x == 70 && slide.y > 60);
  assert(MoveOnMap(*map, {20, 20}, {-1, -1}, 20).x == 10);
  auto cells = PlayerFootprint({40, 40});
  assert(cells.size() == 4);
  assert(map->MoveStation(7, {1, 1}, cells) == MoveResult::PlayerPresent);
  assert(map->MoveStation(7, {3, 0}, cells) == MoveResult::Ok);
  assert(MoveOnMap(*map, {140, 60}, {0, -1}, 20).y == 50);
  assert(MoveOnMap(*map, {140, 60}, {1, 0}, 20).x == 190);

  PlayerHands hands;
  bool available = true;
  auto take = [&](const StationRequest& request) -> StationReply {
    assert(request.station_id == 7 && request.held_item_id == kEmptyHand);
    if (!available) return {false, 99};
    assert(request.player == Player::Two);
    available = false;
    return {true, 42};
  };
  assert(hands.Interact(Player::One, *map, {0, 0}, Facing::Left, take) ==
         InteractionOutcome::kNoStation);
  assert(hands.Interact(Player::Two, *map, {3, 1}, Facing::Down, take) ==
         InteractionOutcome::kAccepted);
  assert(hands.Interact(Player::One, *map, {3, 1}, Facing::Down, take) ==
         InteractionOutcome::kRejected);
  assert(hands.HeldItem(Player::One) == kEmptyHand);
  assert(hands.HeldItem(Player::Two) == 42);
  auto drop = [](const StationRequest& request) -> StationReply {
    assert(request.player == Player::Two && request.held_item_id == 42);
    return {true, kEmptyHand};
  };
  assert(hands.Interact(Player::Two, *map, {3, 1}, Facing::Down, drop) ==
         InteractionOutcome::kAccepted);
  assert(hands.HeldItem(Player::Two) == kEmptyHand);
  auto corner =
      KitchenMap::Create(3, 3, {0, 0, 0, 0, 7, 0, 0, 0, 0}, {{{0, 0}, {2, 2}}});
  assert(corner);
  assert((InteractionCell(*corner, {90, 80}, Facing::Left) == Cell{2, 1}));
  assert((InteractionCell(*corner, {90, 91}, Facing::Left) == Cell{2, 2}));

  auto floor = KitchenMap::Create(6, 6, std::vector<int>(36),
                                  {{{0, 0}, {5, 5}}});
  assert(floor);
  const std::array<PlayerPosition, 2> initial{{{60, 100}, {180, 100}}};
  const std::array<Direction, 2> inward{{{1, 0}, {-1, 0}}};
  auto pair = MovePair(*floor, initial, inward, 2);
  const auto near = [](float a, float b) { return std::abs(a - b) < .001f; };
  assert(near(pair[0].x, 109.5f) && near(pair[1].x, 130.5f));
  for (int i = 0; i < 120; ++i)
    pair = MovePair(*floor, pair, inward, 1.0f / 60);
  pair = MovePair(*floor, pair, {{{1, 0}, {0, 0}}}, 1);
  assert(near(pair[0].x, 109.5f) && near(pair[1].x, 130.5f));
  pair = MovePair(*floor, pair, {{{1, 0}, {1, 0}}}, 0.5f);
  assert(near(pair[0].x, 149.5f) && near(pair[1].x, 170.5f));
  pair = MovePair(*floor, {{{100, 180}, {100, 60}}},
                  {{{0, -1}, {0, 1}}}, 2);
  assert(near(pair[0].y, 139.5f) && near(pair[1].y, 100.5f));
  pair = MovePair(*floor, {{{60, 100}, {180, 139}}}, inward, 1);
  assert(near(pair[0].x, 140) && near(pair[1].x, 100));
  pair = MovePair(*floor, {{{60, 100}, {180, 138}}}, inward, 1);
  assert(near(pair[1].x - pair[0].x, std::sqrt(41.f)));

  // Screenshot regression: the lower chef can close the diagonal gap.
  const std::array<Direction, 2> left{{{0, 0}, {-1, 0}}};
  pair = MovePair(*floor, {{{80, 126}, {106, 100}}}, left, .05f);
  assert(near(pair[1].x, 102));
  pair = MovePair(*floor, pair, left, .2f);
  assert(near(pair[1].x, 80 + std::sqrt(377.f)));
  pair = MovePair(*floor, pair, left, .5f);
  assert(near(pair[1].x, 80 + std::sqrt(377.f)));
  pair = MovePair(*floor, pair, {{{0, 0}, {1, 0}}}, .1f);
  assert(pair[1].x > 106);

  // Cross in all four directions with either chef leading, including a stall.
  for (int fps : {1, 30, 60, 120}) {
    for (int horizontal : {-1, 1}) {
      for (int vertical : {-1, 1}) {
        for (unsigned first : {0u, 1u}) {
          const unsigned second = 1 - first;
          std::array<Direction, 2> moves{};
          moves[first] = {horizontal, 0};
          moves[second] = {0, vertical};
          pair[first] = {120.f - 60 * horizontal, 120.f};
          pair[second] = {120.f, 120.f - 60 * vertical};
          for (int i = 0; i < fps; ++i) {
            pair = MovePair(*floor, pair, moves, 1.f / fps);
            const float offset = std::abs(pair[0].y - pair[1].y);
            assert(std::hypot(pair[0].x - pair[1].x,
                              std::max(0.f, offset - 18.f)) >= 20.999f);
          }
          assert(near(pair[second].x, 120) && near(pair[first].y, 120));
          assert((120.f - pair[first].x) * horizontal > 0);
          assert((120.f - pair[second].y) * vertical > 0);
          moves[first].x *= -1;
          const auto escape = MovePair(*floor, pair, moves, .1f);
          assert((pair[first].x - escape[first].x) * horizontal > 0);
        }
      }
    }
  }

  // Near an island, the old 17-point offset hid the other chef's body.
  std::vector<int> tiles(36);
  tiles[3 * 6 + 2] = -1;
  tiles[5 * 6 + 3] = 9;
  auto lane = KitchenMap::Create(6, 6, tiles, {{{0, 0}, {5, 5}}});
  assert(lane);
  pair = MovePair(*lane, {{{100, 170}, {122, 187}}},
                  {{{1, 0}, {0, 0}}}, .5f);
  assert(near(pair[0].x, 101) && pair[1].x == 122 && pair[1].y == 187);
  pair = MovePair(*lane, {{{100, 170}, {122, 210}}},
                  {{{1, 0}, {0, 0}}}, .5f);
  assert(near(pair[0].x, 140) && pair[1].x == 122);
  pair = MovePair(*floor, {{{80, 170}, {122, 182}}},
                  {{{1, 0}, {0, 0}}}, .5f);
  assert(near(pair[0].x, 101) && pair[1].x == 122);
  pair = MovePair(*floor, pair, {{{-1, 0}, {0, 0}}}, .25f);
  assert(pair[0].x < 92 && pair[1].x == 122);
}
