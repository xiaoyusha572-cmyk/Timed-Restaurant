#include "Map/review_level_editor.h"

#include <cassert>
#include <sstream>

namespace {
using namespace kitchen;

// 把预览结果和实际移动后的保存结果逐格对比
void CheckMoves(LevelEditor& editor, Cell from) {
  const auto original = editor.Layout();
  const auto preview = editor.PreviewMove(from);
  assert(preview == editor.PreviewMove(from));
  for (int y = 0; y < kReviewHeight; ++y) {
    for (int x = 0; x < kReviewWidth; ++x) {
      LevelEditor copy({"test", "test", original});
      const bool legal = copy.MoveMarker(from, {x, y}) && copy.Build();
      assert(legal == preview[y][x]);
    }
  }
  assert(original == editor.Layout());
}
}

int main() {
  using namespace kitchen;
  for (const auto& level : Levels()) {
    LevelEditor editor(level);
    std::stringstream file;
    assert(editor.Save(file));
    // 直接从关卡建草稿时也要检查布局
    for (int width : {13, 0, 3}) {
      auto rows = level.layout;
      rows[1] = std::string(width, '.');
      LevelEditor bad({"bad", "bad", rows});
      const Cell end{11, 4};
      assert(!bad.SetWall(end, true));
      assert(!bad.ToggleSteamer(end));
      assert(!bad.AddSupply(end, 'C'));
      assert(!bad.MoveMarker(FindMarker(rows, 'A'), end));
      assert(!bad.MoveMarker(end, {1, 4}));
      assert(!bad.PreviewMove(end)[4][1]);
      assert(!bad.Build() && bad.Layout() == rows);
      std::stringstream input;
      input << "KITCHEN_LAYOUT 1\n";
      for (const auto& row : rows) input << row << '\n';
      assert(!editor.Load(input) && editor.Layout() == level.layout);
    }
    for (char marker : std::string("AB123456789SCTP"))
      CheckMoves(editor, FindMarker(level.layout, marker));
    const Cell pad = FindMarker(level.layout, 'P');
    assert(editor.Build()->StationAt(pad) == 12);
    auto missing_stove = level.layout;
    const auto oven = FindMarker(missing_stove, '7');
    missing_stove[kReviewHeight - 1 - oven.y][oven.x] = '.';
    assert(!LoadLayout(missing_stove));
    assert(SpawnSpots(missing_stove, 'A').none());
    auto duplicate = level.layout;
    duplicate[1][1] = 'P';
    assert(!LoadLayout(duplicate));
    LevelEditor moved(level);
    assert(moved.MoveMarker(pad, {1, 4}));
    std::stringstream saved;
    assert(moved.Save(saved) && moved.Load(saved));
    assert(moved.Build()->StationAt({1, 4}) == 12);
    assert(moved.Build()->Walkable(pad));
    auto legacy = level.layout;
    legacy[kReviewHeight - 1 - pad.y][pad.x] = '.';
    assert(LoadLayout(legacy));
    CheckMoves(editor, {-1, 0});
    const Cell board = FindMarker(level.layout, '6');
    CheckMoves(editor, board);
    assert(editor.SetWall({1, 4}, true));
    CheckMoves(editor, board);
    assert(editor.ToggleSteamer(FindMarker(level.layout, '4')));
    CheckMoves(editor, board);
    assert(editor.Load(file));
    CheckMoves(editor, board);
    assert(editor.MoveMarker(board, {1, 4}));
    CheckMoves(editor, board);
    CheckMoves(editor, {1, 4});
  }
  LevelEditor corridor(Levels()[1]);
  const auto from = FindMarker(corridor.Layout(), 'C');
  assert(!corridor.PreviewMove(from)[2][5]);
  // 打开第二条通道，保留原来选中的供料点
  assert(corridor.SetWall({5, 3}, false));
  assert(corridor.PreviewMove(from)[2][5]);
  assert(corridor.SetWall({5, 3}, true));
  assert(!corridor.PreviewMove(from)[2][5]);
  // 单独检查 P2 能不能到达工位，防止漏掉被困住的玩家
  const ReviewLayout split{{"123679S.....", "............", "A...........",
                            "############", "B...........", "............"}};
  assert(!LoadLayout(split));
  LevelEditor isolated({"split", "split", split});
  const auto trapped = FindMarker(split, 'B');
  CheckMoves(isolated, trapped);
  CheckMoves(isolated, FindMarker(split, 'A'));
  assert(isolated.PreviewMove(trapped)[3][1]);
  assert(!isolated.PreviewMove(trapped)[0][1]);

  // 烤炉换到另一头时可能堵住门口，两个位置都要试
  for (const auto& level : Levels()) {
    for (int y = 0; y < kReviewHeight; ++y) {
      for (int x = 0; x < kReviewWidth; ++x) {
        LevelEditor draft(level);
        if (!draft.SetWall({x, y}, true)) continue;
        CheckMoves(draft, FindMarker(level.layout, 'A'));
        CheckMoves(draft, FindMarker(level.layout, 'B'));
      }
    }
  }
}
