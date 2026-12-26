#include <cassert>
#include <sstream>

#include "FoodStation/food_station.h"
#include "Map/review_level_editor.h"

// 读回保存的地图，逐个检查供料点拿到的食材
int main() {
  using namespace kitchen;
  const Ingredient kinds[] = {Ingredient::Ribs, Ingredient::Eggplant,
                              Ingredient::Kabocha, Ingredient::CenturyEgg,
                              Ingredient::Cucumber};
  for (const auto& level : Levels()) {
    LevelEditor draft(level);
    const Cell cucumber = FindMarker(level.layout, 'C');
    const Cell moved{cucumber.x, cucumber.y + 1};
    assert(draft.MoveMarker(cucumber, moved));
    std::stringstream file;
    assert(draft.Save(file));
    LevelEditor restored(level);
    assert(restored.Load(file));
    auto map = restored.Build();
    assert(map && map->Walkable(cucumber) && map->StationAt(moved) == 11);
    assert(map->StationAt(FindMarker(level.layout, 'S')) == 10);
    FoodStations stations;
    assert(stations.AddStation(8, StationKind::WasteBin));
    int index = 0;
    for (char marker : std::string("1235C")) {
      const int id = map->StationAt(FindMarker(restored.Layout(), marker));
      assert(stations.AddMenuSupply(id));
      for (unsigned player : {0u, 1u}) {
        const auto result = stations.TryInteract({player, id, kNoFoodItem});
        assert(result.Accepted());
        assert(stations.GetIngredient(result.heldItem)->ingredient == kinds[index]);
        assert(stations.TryInteract({player, 8, result.heldItem}).Accepted());
      }
      ++index;
    }
    auto old = level.layout;
    for (auto& row : old) {
      for (char& c : row) {
        if (c == 'C' || c == '5') c = '.';
      }
    }
    assert(LoadLayout(old));
    // 给旧地图补上缺少的供料点
    LevelEditor legacy({level.id, level.name, old});
    assert(!legacy.AddSupply({-1, 0}, 'C'));
    assert(!legacy.AddSupply(FindMarker(old, 'S'), 'C'));
    assert(legacy.AddSupply(cucumber, 'C'));
    assert(!legacy.AddSupply(moved, 'C'));
    assert(legacy.AddSupply(FindMarker(level.layout, '5'), '5'));
    assert(legacy.Layout() == level.layout && legacy.Build());
    for (char bad : std::string("CS?0")) {
      auto invalid = level.layout;
      invalid[kReviewHeight - 1 - moved.y][moved.x] = bad;
      assert(!LoadLayout(invalid));
    }
  }
}
