#include "Map/stove_route.h"

#include <cassert>
#include <sstream>

#include "Map/review_level_editor.h"

int main() {
  using namespace kitchen;
  for (const auto& level : ReviewLevels()) {
    ReviewLevelEditor editor(level);
    for (char marker : {'4', '8', 'T'}) {
      const Cell from = FindMarker(editor.Layout(), marker);
      assert(editor.MoveMarker(from, {0, 1}));
      std::stringstream saved;
      assert(editor.Save(saved));
      ReviewLevelEditor copy(level);
      assert(copy.Load(saved) && copy.Layout() == editor.Layout());
      assert(editor.MoveMarker({0, 1}, from));
    }
    auto rows = level.layout;
    auto map = LoadReviewLayout(rows);
    assert(map);
    const Cell start = FindMarker(rows, '7');
    const Cell end = FindMarker(rows, 'T');
    FoodStations food;
    assert(food.AddStation(7, StationKind::Stove));
    assert(food.AddStation(1, StationKind::Supply, Ingredient::Meat));
    assert(food.EnableRelocation(7, 12));
    food.Advance(9);
    const auto meat = food.TryInteract({0, 1, kNoFoodItem});
    assert(meat.Accepted());
    assert(food.TryInteract({0, 7, meat.heldItem}).Accepted());
    food.Advance(3);
    const PlayerPosition edge{end.x * 40.0f - 9, end.y * 40.0f + 20};
    const PlayerPosition clear{100, 100};
    assert(!UpdateStove(food, *map, rows, {{edge, clear}}));
    assert(!UpdateStove(food, *map, rows, {{clear, edge}}));
    assert(map->StationAt(start) == 7 && map->Walkable(end));
    assert(UpdateStove(food, *map, rows, {{clear, clear}}));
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
