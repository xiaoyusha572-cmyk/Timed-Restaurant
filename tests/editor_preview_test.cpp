#include "Map/review_level_editor.h"

#include <cassert>
#include <sstream>

namespace {
using namespace kitchen;

// Compare the UI preview with a real move followed by the save validator.
void CheckMoves(ReviewLevelEditor& editor, Cell from) {
  const auto original = editor.Layout();
  const auto preview = editor.PreviewMove(from);
  assert(preview == editor.PreviewMove(from));
  for (int y = 0; y < kReviewHeight; ++y) {
    for (int x = 0; x < kReviewWidth; ++x) {
      ReviewLevelEditor copy({"test", "test", original});
      const bool legal = copy.MoveMarker(from, {x, y}) && copy.Build();
      assert(legal == preview[y][x]);
    }
  }
  assert(original == editor.Layout());
}
}  // namespace

int main() {
  using namespace kitchen;
  for (const auto& level : ReviewLevels()) {
    ReviewLevelEditor editor(level);
    std::stringstream file;
    assert(editor.Save(file));
    // A draft can come directly from a level, bypassing the file loader.
    for (int width : {13, 0, 3}) {
      auto rows = level.layout;
      rows[1] = std::string(width, '.');
      ReviewLevelEditor bad({"bad", "bad", rows});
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
    assert(!LoadReviewLayout(missing_stove));
    assert(SpawnDestinations(missing_stove, 'A').none());
    auto duplicate = level.layout;
    duplicate[1][1] = 'P';
    assert(!LoadReviewLayout(duplicate));
    ReviewLevelEditor moved(level);
    assert(moved.MoveMarker(pad, {1, 4}));
    std::stringstream saved;
    assert(moved.Save(saved) && moved.Load(saved));
    assert(moved.Build()->StationAt({1, 4}) == 12);
    assert(moved.Build()->Walkable(pad));
    auto legacy = level.layout;
    legacy[kReviewHeight - 1 - pad.y][pad.x] = '.';
    assert(LoadReviewLayout(legacy));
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
  ReviewLevelEditor corridor(ReviewLevels()[1]);
  const auto from = FindMarker(corridor.Layout(), 'C');
  assert(!corridor.PreviewMove(from)[2][5]);
  // Open a second crossing without changing the selected supply.
  assert(corridor.SetWall({5, 3}, false));
  assert(corridor.PreviewMove(from)[2][5]);
  assert(corridor.SetWall({5, 3}, true));
  assert(!corridor.PreviewMove(from)[2][5]);
  // Only P1 can reach all stations. Never infer reachability for isolated P2.
  const ReviewLayout split{{"123679S.....", "............", "A...........",
                            "############", "B...........", "............"}};
  assert(!LoadReviewLayout(split));
  ReviewLevelEditor isolated({"split", "split", split});
  const auto trapped = FindMarker(split, 'B');
  CheckMoves(isolated, trapped);
  CheckMoves(isolated, FindMarker(split, 'A'));
  assert(isolated.PreviewMove(trapped)[3][1]);
  assert(!isolated.PreviewMove(trapped)[0][1]);

  // A doorway may close only when the stove reaches its other endpoint.
  // Check the optimized preview against a complete move/build for each cell.
  for (const auto& level : ReviewLevels()) {
    for (int y = 0; y < kReviewHeight; ++y) {
      for (int x = 0; x < kReviewWidth; ++x) {
        ReviewLevelEditor draft(level);
        if (!draft.SetWall({x, y}, true)) continue;
        CheckMoves(draft, FindMarker(level.layout, 'A'));
        CheckMoves(draft, FindMarker(level.layout, 'B'));
      }
    }
  }
}
