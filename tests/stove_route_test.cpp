#include "Map/stove_route.h"

#include <cassert>
#include <sstream>

#include "Map/review_level_editor.h"

// 检查烤炉往返后地图和工位的位置是否一致
int main() {
  using namespace kitchen;
  for (const auto& level : Levels()) {
    LevelEditor editor(level);
    for (char marker : {'4', '8', 'T'}) {
      const Cell from = FindMarker(editor.Layout(), marker);
      assert(editor.MoveMarker(from, {0, 1}));
      std::stringstream saved;
      assert(editor.Save(saved));
      LevelEditor copy(level);
      assert(copy.Load(saved) && copy.Layout() == editor.Layout());
      assert(editor.MoveMarker({0, 1}, from));
    }
    auto rows = level.layout;
    auto map = LoadLayout(rows);
    assert(map);
    const Cell start = FindMarker(rows, '7');
    const Cell end = FindMarker(rows, 'T');
    FoodStations food;
    assert(food.AddStation(7, StationKind::Stove));
    assert(food.AddStation(1, StationKind::Supply, Ingredient::Meat));
    assert(food.EnableRelocation(7, 12));
    StoveCue cue;
    using State = StoveCue::State;
    food.Advance(9);
    // 到移炉前再显示提示，暂停时不推进倒计时
    assert(cue.Advance(9, false, RelocationStage::Waiting) == State::Hidden);
    assert(cue.Advance(1, false, RelocationStage::Waiting) == State::Soon);
    assert(cue.Advance(0, false, RelocationStage::Waiting) == State::Soon);
    const auto meat = food.TryInteract({0, 1, kNoFoodItem});
    assert(meat.Accepted());
    assert(food.TryInteract({0, 7, meat.heldItem}).Accepted());
    food.Advance(3);
    const PlayerPosition edge{end.x * 40.0f - 9, end.y * 40.0f + 20};
    const PlayerPosition clear{100, 100};
    // 有人站在目标格边上时先等一等，等人走开再移炉
    assert(!UpdateStove(food, *map, rows, {{edge, clear}}));
    assert(!UpdateStove(food, *map, rows, {{clear, edge}}));
    StationSnapshot snapshot{};
    assert(food.ReadStation(7, snapshot));
    assert(cue.Advance(2, false, snapshot.relocation) == State::Blocked);
    assert(map->StationAt(start) == 7 && map->Walkable(end));
    assert(UpdateStove(food, *map, rows, {{clear, clear}}));
    assert(food.ReadStation(7, snapshot));
    assert(cue.Advance(0, true, snapshot.relocation) == State::Hidden);
    assert(map->StationAt(end) == 7 && map->Walkable(start));
    const auto taken = food.TryInteract({1, 7, kNoFoodItem});
    assert(taken.Accepted() && taken.heldItem == meat.heldItem);
    food.Advance(0);
    assert(!UpdateStove(food, *map, rows, {{clear, clear}}));
    food.Advance(12);
    assert(UpdateStove(food, *map, rows, {{clear, clear}}));
    assert(rows == level.layout);
  }
}
