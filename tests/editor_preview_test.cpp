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
    for (char marker : std::string("AB123456789SCT"))
      CheckMoves(editor, FindMarker(level.layout, marker));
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
}
