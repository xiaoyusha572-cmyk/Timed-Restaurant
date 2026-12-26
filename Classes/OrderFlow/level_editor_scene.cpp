#include "OrderFlow/level_scenes.h"

#include <cstdio>
#include <fstream>
#include <sstream>

#include "Map/review_level_editor.h"
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
#include "platform/win32/CCUtils-win32.h"
#endif

namespace kitchen {
namespace {
using namespace cocos2d;
using namespace screen;

constexpr float kCellSize = 72.0f;

#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
std::wstring FileName(const std::string& path) {
  return StringUtf8ToWideChar(path);
}
#else
const std::string& FileName(const std::string& path) { return path; }
#endif

// 先把新地图写到临时文件里
// 写入失败时还能用上一次的存档
bool WriteLayout(const LevelEditor& editor, const std::string& path) {
  const auto temp = FileName(path + ".tmp");
  std::ofstream output(temp.c_str(), std::ios::binary | std::ios::trunc);
  if (!output) return false;
  const bool written = editor.Save(output);
  output.close();
  if (!written || !output) return false;
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
  return MoveFileExW(temp.c_str(), FileName(path).c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
  return std::rename(temp.c_str(), path.c_str()) == 0;
#endif
}

enum class Tool { Move, Wall, Erase, Steamer, Supply };
enum class Pending { None, Back, Load, Reset };

// 编辑时只改草稿，保存后才更新存档
class EditorUI {
 public:
  EditorUI(Scene* scene, const ReviewLevel& level)
      : base_(level), editor_(level),
        path_(FileUtils::getInstance()->getWritablePath() + "kitchen-menu-review-" +
              level.id + ".layout") {
    board_ = Node::create();
    board_->setPosition(48, 138);
    scene->addChild(board_);
    Text(scene, std::string("编辑厨房  /  ") + LevelTitle(level), 23, 58, 670,
         kPaper, 0);
    Text(scene, "方向键移动   回车操作   1–5 工具   T 试玩", 14, 524, 670, kPaper);
    cursor_ = DrawNode::create();
    cursor_->drawRect({1,1}, {71,71}, Color4F::WHITE);
    cursor_->drawRect({3,3}, {69,69}, Color4F(0.09f,0.34f,0.45f,1));
    cursor_->setVisible(false);
    scene->addChild(cursor_, 2);
    status_ = Text(scene, " ", 17, 480, 104, kPaper);
    validation_ = Text(scene, " ", 14, 912, 603, kMint, 1);
    tool_line_ = DrawNode::create();
    scene->addChild(tool_line_);
    Select(Tool::Move);
  }

  void Select(Tool tool) {
    tool_ = tool;
    source_ = {-1, -1};
    pending_ = Pending::None;
    const float x = 48 + 136 * static_cast<int>(tool);
    tool_line_->clear();
    // 用小箭头标出当前工具，颜色相近时也能分清
    tool_line_->drawSegment({x + 8, 580}, {x + 116, 580}, 1.5f, Color4F(kGold));
    tool_line_->drawTriangle({x + 55, 580}, {x + 69, 580}, {x + 62, 573},
                             Color4F(kGold));
    Redraw();
    if (tool == Tool::Move) Hint("点选工位或出生点，再点一个空格放下");
    if (tool == Tool::Wall) Hint("点击空地放置墙体");
    if (tool == Tool::Erase) Hint("点击墙体恢复为空地");
    if (tool == Tool::Supply)
      Hint("旧图补料 · 点击空格，依次补上缺少的皮蛋、黄瓜");
    if (tool == Tool::Steamer)
      Hint("点空格放置蒸锅，点击已有蒸锅可撤掉");
  }

  void Key(EventKeyboard::KeyCode key) {
    using K = EventKeyboard::KeyCode;
    switch (key) {
      case K::KEY_ESCAPE: return Back();
      case K::KEY_1: return Select(Tool::Move);
      case K::KEY_2: return Select(Tool::Wall);
      case K::KEY_3: return Select(Tool::Erase);
      case K::KEY_4: return Select(Tool::Steamer);
      case K::KEY_5: return Select(Tool::Supply);
      case K::KEY_T: return Play();
      case K::KEY_R: return Reset();
      case K::KEY_L: return Load();
      case K::KEY_S: return Save();
      case K::KEY_LEFT_ARROW: --focus_.x; break;
      case K::KEY_RIGHT_ARROW: ++focus_.x; break;
      case K::KEY_UP_ARROW: ++focus_.y; break;
      case K::KEY_DOWN_ARROW: --focus_.y; break;
      case K::KEY_ENTER:
      case K::KEY_SPACE:
        if (cursor_->isVisible())
          Click(board_->convertToWorldSpace({(focus_.x + 0.5f)*kCellSize,
                                             (focus_.y + 0.5f)*kCellSize}));
        break;
      default: return;
    }
    focus_.x = std::max(0, std::min(kReviewWidth - 1, focus_.x));
    focus_.y = std::max(0, std::min(kReviewHeight - 1, focus_.y));
    cursor_->setPosition(board_->getPosition() +
                         Vec2(focus_.x*kCellSize, focus_.y*kCellSize));
    cursor_->setVisible(true);
  }

  // 先把鼠标位置换成地图格子，点到地图外就不处理
  bool Click(const Vec2& world) {
    const auto point = board_->convertToNodeSpace(world);
    if (point.x < 0 || point.y < 0 || point.x >= kCellSize * kReviewWidth ||
        point.y >= kCellSize * kReviewHeight) return false;
    const Cell cell{static_cast<int>(point.x / kCellSize),
                    static_cast<int>(point.y / kCellSize)};
    focus_ = cell;
    cursor_->setVisible(false);
    pending_ = Pending::None;
    // 移动时先选中工位或出生点，再选一格空地
    if (tool_ == Tool::Move) {
      const char tile = editor_.Layout()[kReviewHeight - 1 - cell.y][cell.x];
      if (tile != '.' && tile != '#') {
        source_ = cell;
        Hint("勾表示可通行，叉表示会阻断通路。可临时调整，修复后再保存");
      } else if (source_.x < 0) {
        Hint("请先选中工位或出生点");
      } else if (editor_.MoveMarker(source_, cell)) {
        source_ = {-1, -1};
        Hint(editor_.Build() ? "已移动，可继续编辑"
                             : "该位置会阻断通路，移开工位或擦墙后才能保存");
      } else {
        Hint("目标格需要是空地");
      }
    } else if (tool_ == Tool::Supply) {
      const char missing = FindMarker(editor_.Layout(), '5').x < 0 ? '5' : 'C';
      if (FindMarker(editor_.Layout(), missing).x >= 0)
        Hint("五种原料已齐，可用移动工具调整位置");
      else if (editor_.AddSupply(cell, missing))
        Hint(missing == '5' ? "已补上皮蛋" : "已补上黄瓜");
      else
        Hint("请选择空地");
    } else if (tool_ == Tool::Steamer) {
      if (!editor_.ToggleSteamer(cell)) {
        Hint("请选择空格。已有的工位请用移动工具调整");
      } else {
        const char tile = editor_.Layout()[kReviewHeight - 1 - cell.y][cell.x];
        Hint(tile == '.' ? "已撤掉工位" : "已放好工位，可以点试玩查看效果");
      }
    } else if (!editor_.SetWall(cell, tool_ == Tool::Wall)) {
      Hint("工位和出生点需要用移动工具调整");
    } else {
      Hint(tool_ == Tool::Wall ? "已放置墙体" : "已恢复空地");
    }
    Redraw();
    return true;
  }

  // 保存前检查两名玩家能不能走到各个工位
  void Save() {
    pending_ = Pending::None;
    if (!editor_.Build()) {
      Hint("无法保存，请给两名玩家留出通往所有工位的路线");
      return;
    }
    if (!WriteLayout(editor_, path_)) {
      Hint("保存失败，请检查存档目录的写入权限");
      return;
    }
    saved_ = editor_.Layout();
    Redraw();
    Hint("已保存到本机关卡存档");
  }

  void Load() {
    if (!Confirm(Pending::Load)) return;
    std::ifstream input(FileName(path_).c_str(), std::ios::binary);
    // 找不到新存档时，再试一次旧版的文件名
    if (!input) {
      const auto legacy = FileUtils::getInstance()->getWritablePath() +
                          "kitchen-" + base_.id + ".layout";
      input.open(FileName(legacy).c_str(), std::ios::binary);
    }
    if (!input) {
      Hint("找不到本关存档，请先保存");
      return;
    }
    if (!editor_.Load(input)) {
      Hint("存档格式或布局有误，已保留当前地图");
      return;
    }
    saved_ = editor_.Layout();
    Select(tool_);
    Hint("已读入本关存档");
  }

  void Reset() {
    if (!Confirm(Pending::Reset)) return;
    editor_ = LevelEditor(base_);
    Select(tool_);
    Hint("已恢复初始布局");
  }

  void Back() {
    if (Confirm(Pending::Back)) {
      Director::getInstance()->replaceScene(CreateLevelMenu(base_.solo));
    }
  }

  void Play() {
    pending_ = Pending::None;
    if (!editor_.Build()) {
      Hint("无法试玩，请先连通所有工位");
      return;
    }
    ReviewLevel trial{base_.id, base_.name, editor_.Layout(), base_.solo};
    // 试玩时保留编辑页，返回后还能接着改
    Director::getInstance()->pushScene(CreateKitchenScene(trial, true));
  }

 private:
  void Hint(const std::string& text) { status_->setString(text); }

  // 有改动没保存时，再按一次才放弃草稿
  bool Confirm(Pending action) {
    if (saved_ != editor_.Layout() && pending_ != action) {
      pending_ = action;
      Hint("还有未保存的改动，再按一次确认放弃改动");
      return false;
    }
    pending_ = Pending::None;
    return true;
  }

  // 每次修改后按草稿重画地图，并标出可以移动到的位置
  void Redraw() {
    board_->removeAllChildren();
    DrawLayout(board_, editor_.Layout(), kCellSize, true, std::string(base_.id) == "corridors");
    if (source_.x >= 0) {
      auto* outline = DrawNode::create();
      const Vec2 origin(source_.x * kCellSize, source_.y * kCellSize);
      outline->drawRect(origin, origin + Vec2(kCellSize, kCellSize), Color4F::WHITE);
      for (int inset = 1; inset <= 3; ++inset) {
        outline->drawRect(origin + Vec2(inset, inset),
                          origin + Vec2(kCellSize - inset, kCellSize - inset),
                          Color4F(0.83f, 0.23f, 0.1f, 1));
      }
      const auto destinations = editor_.PreviewMove(source_);
      for (int y = 0; y < kReviewHeight; ++y) {
        for (int x = 0; x < kReviewWidth; ++x) {
          if (editor_.Layout()[kReviewHeight - 1 - y][x] != '.') continue;
          const bool valid = destinations[y][x];
          const Vec2 c((x + 0.5f) * kCellSize, (y + 0.5f) * kCellSize);
          outline->drawSolidCircle(c - Vec2(0, 1), 11, 0, 20,
                                   Color4F(0.17f, 0.09f, 0.12f, 0.45f));
          outline->drawSolidCircle(c, 10, 0, 20, Color4F(1, 0.97f, 0.84f, 0.96f));
          const Color4F color = valid ? Color4F(0.05f, 0.5f, 0.35f, 0.85f)
                                      : Color4F(0.92f, 0.17f, 0.1f, 1);
          if (valid) {
            outline->drawSegment(c + Vec2(-6, 0), c + Vec2(-2, -4), 2, color);
            outline->drawSegment(c + Vec2(-2, -4), c + Vec2(6, 5), 2, color);
          } else {
            outline->drawSegment(c - Vec2(5, 5), c + Vec2(5, 5), 2, color);
            outline->drawSegment(c - Vec2(5, -5), c + Vec2(5, -5), 2, color);
          }
        }
      }
      board_->addChild(outline, 2);
    }
    const bool valid = static_cast<bool>(editor_.Build());
    validation_->setColor(valid ? kMint : kGold);
    if (!valid) validation_->setString("有工位无法到达");
    else if (saved_ != editor_.Layout()) validation_->setString("可通行  ·  尚未保存");
    else validation_->setString("所有工位均可到达");
  }

  ReviewLevel base_;
  LevelEditor editor_;
  ReviewLayout saved_ = base_.layout;
  std::string path_;
  Tool tool_ = Tool::Move;
  Pending pending_ = Pending::None;
  Cell source_{-1, -1};
  Cell focus_{0, kReviewHeight-1};
  DrawNode* cursor_;
  Node* board_;
  Label* status_;
  Label* validation_;
  DrawNode* tool_line_;
};
}

cocos2d::Scene* CreateLevelEditor(const ReviewLevel& level) {
  using namespace cocos2d;
  using namespace screen;
  auto* scene = Background();
  DrawKitchenBg(scene, std::string(level.id) == "corridors", true);
  auto editor = std::make_shared<EditorUI>(scene, level);
  Button(scene, "返回选关", 842, 668, 140, kPaper, [editor]() { editor->Back(); });
  Button(scene, "移动  1", 110, 609, 124, kPaper, [editor]() { editor->Select(Tool::Move); });
  Button(scene, "放墙  2", 246, 609, 124, kPaper, [editor]() { editor->Select(Tool::Wall); });
  Button(scene, "擦墙  3", 382, 609, 124, kPaper, [editor]() { editor->Select(Tool::Erase); });
  Button(scene, "蒸锅  4", 518, 609, 124, kPaper, [editor]() { editor->Select(Tool::Steamer); });
  Button(scene, "补料  5", 654, 609, 124, kPaper,
         [editor]() { editor->Select(Tool::Supply); });
  Button(scene, "恢复初始  R", 125, 49, 154, kPaper, [editor]() { editor->Reset(); });
  Button(scene, "读取存档  L", 459, 49, 142, kPaper, [editor]() { editor->Load(); });
  Button(scene, "保存地图  S", 615, 49, 142, kMint, [editor]() { editor->Save(); });
  Button(scene, "试玩这张图  T", 808, 49, 208, kGold, [editor]() { editor->Play(); });
  auto* touch = EventListenerTouchOneByOne::create();
  touch->onTouchBegan = [editor](Touch* point, Event*) {
    return editor->Click(point->getLocation());
  };
  auto* keys = EventListenerKeyboard::create();
  keys->onKeyReleased = [editor](EventKeyboard::KeyCode key, Event*) {
    editor->Key(key);
  };
  auto* events = scene->getEventDispatcher();
  events->addEventListenerWithSceneGraphPriority(touch, scene);
  events->addEventListenerWithSceneGraphPriority(keys, scene);
  return scene;
}

}
