#include "Map/KitchenMap.h"
#include "Player/DualInput.h"
#include <cassert>
using namespace kitchen;
int main() {
    DualInput input;
    const Player a = Player::One, b = Player::Two;
    input.Set(a, Action::Right, true);
    input.Set(b, Action::Up, true);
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

    KitchenMap map(3, 2, {0, 7, -1, 0, 0, 0}, {{{0,0}, {0,1}}});
    assert((map.Spawn(1) == Cell{0,1}));
    assert(!map.Walkable({-1,0}) && !map.Walkable({2,0}));
    assert(map.StationInFront({0,0}, Facing::Right) == 7);
    assert(map.MoveStation(7,{2,1},{{2,1}}) == MoveResult::PlayerPresent);
    assert(map.StationInFront({0,0}, Facing::Right) == 7);
    assert(map.MoveStation(7,{2,1},{}) == MoveResult::Ok);
    assert(map.Walkable({1,0}) && !map.Walkable({2,1}));
    assert(map.StationInFront({1,1},Facing::Right) == 7);
}
