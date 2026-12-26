#include "Map/review_levels.h"

#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>

#include "Map/review_level_editor.h"
#include "Player/player_motion.h"

// 检查两张内置地图的布局和通行情况
int main(int argc, char** argv) {
  const auto island = kitchen::LoadLevel("island");
  const auto corridors = kitchen::LoadLevel("corridors");
  assert(island && corridors);
  std::cout << "Level island loaded: Central Island (12 x 6)\n"
            << "Level corridors loaded: Offset Passage (12 x 6)\n";
  assert(island->StationAt({1, 3}) == 6);
  assert(island->StationAt({10, 2}) == 7);
  assert(island->Walkable({5, 1}) && island->Walkable({5, 4}));
  int crossings = 0;
  for (int y = 0; y < corridors->Height(); ++y) {
    if (corridors->Walkable({5, y})) ++crossings;
  }
  assert(crossings == 1 && corridors->Walkable({5, 2}));
  assert(corridors->StationAt({1, 3}) == 6);
  assert(corridors->StationAt({10, 3}) == 7);
  // 和游戏里用同一套移动和朝向判断
  const auto through = kitchen::MoveOnMap(*corridors, {100, 100}, {1, 0}, 3);
  const auto blocked = kitchen::MoveOnMap(*corridors, {100, 140}, {1, 0}, 3);
  assert(through.x == 340 && blocked.x == 190);

  const auto edge =
      kitchen::InteractionCell(*corridors, {450, 160}, kitchen::Facing::Left);
  const auto clear =
      kitchen::InteractionCell(*corridors, {450, 171}, kitchen::Facing::Left);
  assert(corridors->StationInFront(edge, kitchen::Facing::Left) == 7);
  assert(corridors->StationInFront(clear, kitchen::Facing::Left) == 0);
  assert(!kitchen::LoadLevel("unknown"));
  const kitchen::ReviewLayout isolated{{"############", "#3..6...9.S#",
                                        "############", "#A..7...B..#",
                                        "#1........2#", "############"}};
  assert(!kitchen::LoadLayout(isolated));
  auto invalid = isolated;
  invalid[0] = "short";
  assert(!kitchen::LoadLayout(invalid));

  const auto& levels = kitchen::Levels();
  for (const auto& level : levels) {
    auto old = level.layout;
    for (auto& row : old) {
      for (char& tile : row) {
        if (tile == '8' || tile == '4' || tile == 'T') tile = '.';
      }
    }
    std::stringstream legacy;
    legacy << "KITCHEN_LAYOUT 1\n";
    for (const auto& row : old) legacy << row << '\n';
    // 读入旧版地图，核对转换后的工位位置
    kitchen::LevelEditor migrated(level);
    assert(migrated.Load(legacy));
    const auto bin = kitchen::FindMarker(migrated.Layout(), '8');
    assert(bin.x >= 0 && migrated.Build()->StationAt(bin) == 8);
    old[kitchen::kReviewHeight - 1 - bin.y][bin.x] = '8';
    assert(old == migrated.Layout());
  }
  kitchen::LevelEditor editor(levels[1]);
  assert(!editor.SetWall({1, 3}, true));
  assert(!editor.MoveMarker({1, 3}, {5, 3}));
  assert(editor.MoveMarker({1, 3}, {1, 4}));
  assert(editor.Build()->StationAt({1, 4}) == 6);
  std::stringstream saved;
  assert(editor.Save(saved));
  kitchen::LevelEditor destination(levels[0]);
  assert(destination.Load(saved));
  assert(destination.Layout() == editor.Layout());
  // 文件内容有误时保留原来的布局
  std::istringstream bad("KITCHEN_LAYOUT 2");
  assert(!destination.Load(bad) && destination.Layout() == editor.Layout());
  std::istringstream trailing(saved.str() + "trailing");
  assert(!destination.Load(trailing) &&
         destination.Layout() == editor.Layout());
  // 指定文件名后，再把地图存到磁盘上读回来
  if (argc == 2) {
    std::ofstream file(argv[1]);
    assert(editor.Save(file));
    file.close();
    assert(file);
    std::ifstream saved_file(argv[1]);
    kitchen::LevelEditor from_file(levels[0]);
    assert(from_file.Load(saved_file));
    assert(from_file.Layout() == editor.Layout());
    const auto reloaded = from_file.Build();
    assert(reloaded && reloaded->StationAt({1, 4}) == 6);
    assert(reloaded->Walkable({1, 3}));
    std::cout << "Station 6 moved: (1, 3) -> (1, 4)\n"
              << "File reload: station 6 at (1, 4), old cell walkable\n";
  }
  assert(editor.SetWall({5, 2}, true));
  assert(!editor.Build());
  std::ostringstream rejected;
  assert(!editor.Save(rejected) && rejected.str().empty());
  std::cout << "Invalid import: previous draft preserved\n"
            << "Blocked passage: save rejected\n";
}
