#include "FoodStation/station_feedback.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "Player/kitchen_view.h"
#include "Player/station_actions.h"
#include "cocos2d.h"
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
#include <mmsystem.h>
#else
#include "audio/include/AudioEngine.h"
#endif

namespace kitchen {
namespace {
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
// Match the order cues on Windows: bundled OpenAL requires VC110.
struct AudioEngine {
  static bool Send(const std::wstring& command) {
    return mciSendStringW(command.c_str(), nullptr, 0, nullptr) == 0;
  }
  static std::wstring Alias(int id) { return L"station_" + std::to_wstring(id); }
  static void stop(int id) { Send(L"close " + Alias(id)); }
  static void pause(int id) { Send(L"pause " + Alias(id)); }
  static void resume(int id) { Send(L"resume " + Alias(id)); }
  static void setVolume(int id, float v) {
    Send(L"setaudio " + Alias(id) + L" volume to " + std::to_wstring(int(v * 1000)));
  }
};
#else
using cocos2d::AudioEngine;
#endif
using cocos2d::Color4F;
using cocos2d::DrawNode;
using cocos2d::Node;
using cocos2d::Sprite;
using cocos2d::Vec2;

const Color4F kInk{0.13f, 0.17f, 0.19f, 1};
const Color4F kIvory{1, 0.96f, 0.82f, 1};
const Color4F kGreen{0.22f, 0.64f, 0.39f, 1};
const Color4F kAmber{1, 0.70f, 0.24f, 1};
const Color4F kRed{0.79f, 0.23f, 0.17f, 1};
const Color4F kBlue{0.37f, 0.73f, 0.86f, 1};
const Color4F kSteel{0.39f, 0.51f, 0.54f, 1};
constexpr float kLoopVolume = 0.34f;
constexpr double kTakeSeconds = 0.16;
constexpr double kPlateSeconds = 0.15;

// The Cocos2d-x 4.0 Windows back end decodes Vorbis and MP3.
constexpr char kTake[] = "workstation/take.ogg";
constexpr char kChop[] = "workstation/chop.ogg";
constexpr char kPlate[] = "workstation/plate.ogg";
constexpr char kReject[] = "workstation/reject.ogg";
constexpr char kDiscard[] = "workstation/discard.ogg";
constexpr char kReady[] = "workstation/ready.ogg";
constexpr char kAlert[] = "workstation/alert.ogg";
constexpr char kBurn[] = "workstation/burn.ogg";
constexpr char kMove[] = "workstation/move.ogg";
constexpr char kHeatLoop[] = "workstation/heat.ogg";
constexpr char kSteamLoop[] = "workstation/steam.ogg";

void Ellipse(DrawNode& draw, Vec2 center, float x, float y,
             const Color4F& color) {
  draw.drawSolidCircle(center, 1, 0, 24, x, y, color);
}

void FoodIcon(DrawNode& draw, Ingredient ingredient, Vec2 p, float r) {
  const Color4F leaf{0.27f, 0.48f, 0.20f, 1};
  switch (ingredient) {
    case Ingredient::Ribs:
    case Ingredient::Meat:
      for (float x : {-0.48f, 0.f, 0.48f}) {
        const Vec2 a = p + Vec2(x * r, -0.42f * r);
        const Vec2 b = a + Vec2(0.45f * r, r);
        draw.drawSegment(a, b, 0.25f * r, kInk);
        draw.drawSegment(a, b, 0.19f * r, kRed);
        draw.drawDot(a, 0.15f * r, kIvory);
      }
      break;
    case Ingredient::Eggplant:
      Ellipse(draw, p - Vec2(0.12f, 0.12f) * r, 0.71f * r, 0.75f * r, kInk);
      Ellipse(draw, p - Vec2(0.12f, 0.10f) * r, 0.61f * r, 0.65f * r,
              {0.49f, 0.30f, 0.65f, 1});
      draw.drawSegment(p + Vec2(0.09f, 0.45f) * r,
                       p + Vec2(0.47f, 0.83f) * r, 0.21f * r, leaf);
      break;
    case Ingredient::Kabocha:
    case Ingredient::Tomato:
      Ellipse(draw, p, 0.98f * r, 0.69f * r, kInk);
      for (float x : {-0.52f, 0.52f}) {
        Ellipse(draw, p + Vec2(x * r, 0), 0.41f * r, 0.60f * r,
                ingredient == Ingredient::Kabocha ? leaf : kRed);
      }
      Ellipse(draw, p, 0.42f * r, 0.64f * r,
              ingredient == Ingredient::Kabocha ? kAmber : kRed);
      draw.drawSegment(p + Vec2(0, 0.59f * r), p + Vec2(0, 0.84f * r),
                       0.13f * r, leaf);
      break;
    case Ingredient::CenturyEgg:
      Ellipse(draw, p, 0.69f * r, 0.87f * r, kInk);
      Ellipse(draw, p, 0.60f * r, 0.76f * r, {0.46f, 0.29f, 0.20f, 1});
      Ellipse(draw, p - Vec2(0, 0.15f * r), 0.35f * r, 0.43f * r,
              {0.52f, 0.60f, 0.34f, 1});
      break;
    case Ingredient::Cucumber:
    case Ingredient::Lettuce:
      draw.drawSegment(p - Vec2(0.61f, 0.48f) * r,
                       p + Vec2(0.61f, 0.48f) * r, 0.42f * r, kInk);
      draw.drawSegment(p - Vec2(0.61f, 0.48f) * r,
                       p + Vec2(0.61f, 0.48f) * r, 0.33f * r, kGreen);
      draw.drawDot(p + Vec2(0.59f, 0.47f) * r, 0.26f * r, kIvory);
      break;
  }
}

void StatusMark(DrawNode& draw, Vec2 p, const Color4F& color, char mark) {
  draw.drawDot(p, 4.1f, kInk);
  draw.drawDot(p, 3.5f, color);
  if (mark == '+') {
    draw.drawSegment(p + Vec2(-1.8f, 0), p + Vec2(-0.5f, -1.3f), 0.45f, kInk);
    draw.drawSegment(p + Vec2(-0.5f, -1.3f), p + Vec2(2, 1.65f), 0.45f, kInk);
  } else if (mark == '!' || mark == 'x') {
    draw.drawSegment(p + Vec2(0, 1.6f), p + Vec2(0, 0), 0.48f, kInk);
    draw.drawDot(p + Vec2(0, -1.55f), 0.52f, kInk);
    if (mark == 'x')
      draw.drawSegment(p + Vec2(-2, -2), p + Vec2(2, 2), 0.42f, kIvory);
  } else {
    draw.drawSegment(p + Vec2(0, 1.7f), p, 0.48f, kInk);
    draw.drawSegment(p, p + Vec2(1.4f, -0.65f), 0.48f, kInk);
  }
}

void IngredientIcon(DrawNode& draw, const PlateIngredient& item, Vec2 p, float r) {
  if (item.state == IngredientState::Burned) {
    Ellipse(draw, p, 0.91f * r, 0.65f * r, kInk);
    draw.drawDot(p + Vec2(-0.30f, 0.22f) * r, 0.20f * r, kSteel);
    return;
  }
  if (!item.steps.empty() && item.steps.back() == Step::Chop) {
    for (const Vec2 offset : {Vec2(-0.50f, -0.21f), Vec2(0.45f, -0.25f),
                              Vec2(0, 0.43f)})
      FoodIcon(draw, item.ingredient, p + offset * r, r * 0.49f);
    return;
  }
  FoodIcon(draw, item.ingredient, p, r);
  if (item.steps.empty()) return;
  if (item.steps.back() == Step::Heat) {
    for (float x : {-0.36f, 0.15f})
      draw.drawSegment(p + Vec2(x, -0.48f) * r,
                       p + Vec2(x + 0.38f, 0.39f) * r, 0.10f * r, kInk);
  } else {
    for (float x : {-0.36f, 0.32f})
      draw.drawSegment(p + Vec2(x, 0.50f) * r,
                       p + Vec2(x + 0.15f, 0.95f) * r, 0.09f * r, kIvory);
  }
}

void ItemIcon(DrawNode& draw, const FoodStations& food, ItemId item, Vec2 p, float r) {
  if (const auto* ingredient = food.GetIngredient(item)) {
    IngredientIcon(draw, *ingredient, p, r);
    return;
  }
  const auto* plate = food.GetPlate(item);
  if (!plate || plate->empty()) return;
  Ellipse(draw, p, r * 1.27f, r * 0.89f, kInk);
  Ellipse(draw, p, r * 1.16f, r * 0.78f, kIvory);
  if (plate->size() == 1) {
    IngredientIcon(draw, plate->front(), p, r * 0.65f);
  } else {
    IngredientIcon(draw, (*plate)[0], p - Vec2(r * 0.49f, 0), r * 0.49f);
    IngredientIcon(draw, (*plate)[1], p + Vec2(r * 0.49f, 0), r * 0.49f);
  }
  if (plate->size() > 2) draw.drawDot(p + Vec2(0, -r * 0.55f), 1, kInk);
}

enum class FoodSheet { Raw, Prepared, Hot, Plate };

Sprite* FoodTile(Node& parent, FoodSheet sheet, int cell, Vec2 position,
                 float size) {
  if (cell < 0) return nullptr;
  // 图集每格 256×256 像素，坐标裁掉透明边缘，保证缩小后依然清楚。
  static const char* files[] = {"food_art/raw.png", "food_art/prepared.png",
                                "food_art/hot.png", "food_art/plated.png"};
  auto* cache = cocos2d::Director::getInstance()->getTextureCache();
  const auto* file = files[static_cast<unsigned>(sheet)];
  auto* texture = cache->addImage(file);
  if (!texture) return nullptr;
  cocos2d::Rect bounds(15, 20, 226, 220);
  if (sheet == FoodSheet::Prepared) bounds = {5, 18, 244, 226};
  if (sheet == FoodSheet::Hot) {
    bounds = cell == 5 ? cocos2d::Rect(59, 33, 127, 184)
                       : cocos2d::Rect(26, 43, 205, 175);
  }
  if (sheet == FoodSheet::Plate) bounds = {5, cell < 3 ? 41.f : 26.f, 246, 195};
  const auto scale = texture->getContentSize().width / 768.f;
  bounds.origin.x = (bounds.origin.x + 256 * (cell % 3)) * scale;
  bounds.origin.y = (bounds.origin.y + 256 * (cell / 3)) * scale;
  bounds.size.width *= scale;
  bounds.size.height *= scale;
  auto* sprite = Sprite::createWithTexture(texture, bounds);
  if (!sprite) return nullptr;
  sprite->setPosition(position);
  sprite->setScale(size / std::max(bounds.size.width, bounds.size.height));
  parent.addChild(sprite);
  return sprite;
}

int RawTile(Ingredient ingredient) {
  switch (ingredient) {
    case Ingredient::Ribs: return 0;
    case Ingredient::Eggplant: return 1;
    case Ingredient::Kabocha: return 2;
    case Ingredient::CenturyEgg: return 3;
    case Ingredient::Cucumber: return 4;
    default: return -1;
  }
}

bool ShowIngredient(Node& parent, const PlateIngredient& item, Vec2 position,
                    float size) {
  const int raw = RawTile(item.ingredient);
  if (raw < 0) return false;
  FoodSheet sheet = FoodSheet::Raw;
  int cell = raw;
  if (!item.steps.empty() && item.steps.front() == Step::Chop && raw > 0) {
    sheet = FoodSheet::Prepared;
    cell = raw - 1;
  }
  if (item.state == IngredientState::Burned) {
    if (raw <= 1) {
      sheet = FoodSheet::Hot;
      cell = 3 + raw;
    }
  } else if (!item.steps.empty()) {
    switch (item.steps.back()) {
      case Step::Chop: break;
      case Step::Heat:
        if (raw == 0 || raw == 1) {
          sheet = FoodSheet::Prepared;
          cell = 4 + raw;
        }
        break;
      case Step::Steam:
        if (raw <= 2) {
          sheet = FoodSheet::Hot;
          cell = raw;
        }
        break;
    }
  }
  auto* sprite = FoodTile(parent, sheet, cell, position, size);
  if (sprite && item.state == IngredientState::Burned &&
      item.ingredient != Ingredient::Eggplant && item.ingredient != Ingredient::Ribs) {
    sprite->setColor({145, 128, 115});
  }
  return sprite != nullptr;
}

// 成品图只对应画面，不改变订单识别或分账。当前 A 分支仍可先验素材。
int PlateTile(const Plate& plate) {
  const auto has = [&plate](Ingredient ingredient, std::initializer_list<Step> steps) {
    return std::any_of(plate.begin(), plate.end(), [&](const PlateIngredient& part) {
      return part.ingredient == ingredient && part.state == IngredientState::Prepared &&
             part.steps.size() == steps.size() &&
             std::equal(part.steps.begin(), part.steps.end(), steps.begin());
    });
  };
  if (plate.size() == 1) {
    if (has(Ingredient::Ribs, {Step::Heat})) return 0;
    if (has(Ingredient::Eggplant, {Step::Chop, Step::Heat})) return 1;
    if (has(Ingredient::Kabocha, {Step::Chop, Step::Steam})) return 2;
  }
  if (plate.size() == 2) {
    if (has(Ingredient::Eggplant, {Step::Chop, Step::Steam}) &&
        has(Ingredient::Ribs, {Step::Steam})) return 3;
    if (has(Ingredient::CenturyEgg, {Step::Chop}) &&
        has(Ingredient::Cucumber, {Step::Chop})) return 4;
  }
  return 5;
}

bool ShowItem(Node& art, const FoodStations& food, ItemId item, float size) {
  if (const auto* ingredient = food.GetIngredient(item))
    return ShowIngredient(art, *ingredient, {}, size);
  const auto* plate = food.GetPlate(item);
  if (!plate) return false;
  const int cell = PlateTile(*plate);
  if (!FoodTile(art, FoodSheet::Plate, cell, {}, size)) return false;
  if (cell != 5) return true;
  for (std::size_t i = 0; i < plate->size() && i < 3; ++i) {
    const Vec2 p = plate->size() == 1 ? Vec2::ZERO
        : Vec2((i == 0 ? -.21f : i == 1 ? .21f : 0.f) * size,
               (i < 2 ? .045f : -.16f) * size);
    if (!ShowIngredient(art, (*plate)[i], p,
                        size * (plate->size() == 1 ? .57f : .38f))) {
      art.removeAllChildren();
      return false;
    }
  }
  return true;
}

void DrawStation(DrawNode& draw, DrawNode& overlay, const StationSnapshot& s,
                 const FoodStations& food, bool has_art, bool idle_sign,
                 double phase, bool extras, bool chopping, float plate_lift,
                 bool bin_open, float plate_progress) {
  draw.clear();
  overlay.clear();
  if (has_art) {
    Ellipse(draw, {0, 2}, 12, 6.3f, {0.27f, 0.14f, 0.10f, .29f});
  } else if (s.item != kNoFoodItem) {
    ItemIcon(draw, food, s.item, {0, 4 + plate_lift}, 7.1f);
  } else if (idle_sign) {
    // 保留 A 的空闲器具标识。
  } else if (s.kind == StationKind::Supply) {
    FoodIcon(draw, s.supplied, {0, 4}, 7.8f);
  } else if (s.kind == StationKind::CuttingBoard) {
    draw.drawSolidRect({-7, -2}, {7, 9}, {0.73f, 0.46f, 0.23f, 1});
    draw.drawSegment({-4, 0}, {5, 9}, 1.1f, kIvory);
    draw.drawSegment({-5, -1}, {-2, 2}, 1.2f, kInk);
  } else if (s.kind == StationKind::WasteBin) {
    draw.drawSolidRect({-5, -3}, {5, 8}, kSteel);
    draw.drawSegment({-7, 8}, {7, bin_open ? 13.f : 8.f}, 1.1f, kIvory);
    if (!bin_open) draw.drawSegment({-2, 10}, {2, 10}, 0.7f, kIvory);
  } else {
    const bool plating = s.kind == StationKind::Plating;
    Ellipse(draw, {0, 4}, 8, 6, plating ? kIvory : kSteel);
    Ellipse(draw, {0, 4}, 6, 4, plating ? kBlue : kInk);
    if (s.kind == StationKind::Steamer) {
      draw.drawDot({0, 6}, 2, kIvory);
    } else if (s.kind == StationKind::Stove) {
      for (float x : {-3.f, 0.f, 3.f})
        draw.drawSegment({x, 1}, {x, 7}, 0.5f, kSteel);
    }
  }

  const bool processing = s.processing == ProcessingStage::Heating ||
                          s.processing == ProcessingStage::Steaming;
  if (s.kind == StationKind::Plating && s.item != kNoFoodItem) {
    // 暂放的生料不算装盘。半盘右上角显示还要补的那份食材。
    if (const auto* plate = food.GetPlate(s.item)) {
      const auto guide = InspectPlate(*plate);
      if (guide.missing) {
        overlay.drawDot({12, 11}, 6.7f, kInk);
        overlay.drawDot({12, 11}, 6.0f, kIvory);
        FoodIcon(overlay, guide.missing->ingredient, {12, 11}, 4.7f);
        overlay.drawSegment({0, 11}, {4, 11}, .8f, kInk);
        overlay.drawSegment({2, 9}, {2, 13}, .8f, kInk);
      } else if (guide.recipe) {
        StatusMark(overlay, {14, 13}, kGreen, '+');
      } else {
        StatusMark(overlay, {14, 13}, kRed, '!');
      }
    } else {
      StatusMark(overlay, {14, 13}, kAmber, 't');
    }
  } else if (processing || s.processing == ProcessingStage::Ready || s.burnWarning) {
    const auto color = s.burnWarning ? kAmber :
                       processing ? kBlue : kGreen;
    overlay.drawSolidRect({-12, -9}, {12, -5}, kInk);
    overlay.drawSolidRect({-11, -8.3f},
                          {-11 + static_cast<float>(s.progress) * 22, -5.7f}, color);
    StatusMark(overlay, {14, 13}, color, s.burnWarning ? '!' : processing ? 't' : '+');
  } else if (s.processing == ProcessingStage::Burned) {
    StatusMark(overlay, {14, 13}, kRed, 'x');
  } else if (s.item != kNoFoodItem) {
    StatusMark(overlay, {14, 13}, kAmber, 't');
  }
  if (!extras) return;
  if (s.processing == ProcessingStage::Heating) {
    for (int i = 0; i < 4; ++i) {
      const float lift = static_cast<float>(std::fmod(phase * 2.2 + .23 * i, 1.0));
      overlay.drawDot({-8.f + 5 * i + 2 * lift, 4 + 12 * lift},
          0.5f + .45f * lift, {1.f, .70f, .22f, .84f * (1 - lift)});
    }
  } else if (s.processing == ProcessingStage::Steaming ||
             s.processing == ProcessingStage::Burned ||
             (s.kind == StationKind::Steamer && s.processing == ProcessingStage::Ready)) {
    const bool smoke = s.processing == ProcessingStage::Burned;
    for (int i = 0; i < 5; ++i) {
      const float lift = static_cast<float>(std::fmod(phase * (smoke ? 1.3 : 1.7) + .17 * i, 1.0));
      const float sway = static_cast<float>(std::sin(lift * 5 + i));
      const Vec2 p = {-6.f + (i % 3) * 5.f + sway * (1 + 2 * lift), 8 + 11 * lift};
      const float strength = (1 - lift) * (s.processing == ProcessingStage::Ready ? .56f : .85f);
      auto vapor = smoke ? Color4F(.18f, .14f, .19f, strength)
                         : Color4F(.97f, .98f, 1.f, strength);
      const float radius = .65f + 1.7f * lift;
      overlay.drawDot(p, radius, vapor);
      vapor.a *= .32f;
      overlay.drawDot(p + Vec2(.55f, .8f), radius * 1.45f, vapor);
    }
  }
  if (chopping) {
    const auto slash = static_cast<float>(std::fmod(phase, 0.15) * 15);
    overlay.drawSegment({-5, 12 - slash}, {4, 2 - slash}, 0.85f, kIvory);
    for (float side : {-1.f, 1.f})
      overlay.drawDot({side * (6 + slash), 8 + slash}, .72f, kIvory);
  }
  if (plate_progress > 0) {
    const float fade = 1 - plate_progress;
    for (float side : {-1.f, 1.f}) {
      const Vec2 p = {side * (9 + 3 * plate_progress), 9 + 4 * plate_progress};
      const Color4F shine(1.f, .90f, .57f, fade);
      overlay.drawSegment(p + Vec2(-2.2f, 0), p + Vec2(2.2f, 0), .48f, shine);
      overlay.drawSegment(p + Vec2(0, -2.2f), p + Vec2(0, 2.2f), .48f, shine);
    }
  }
}

int Play(const std::string& file, float volume, bool loop) {
  if (!cocos2d::FileUtils::getInstance()->isFileExist(file)) return -1;
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
  static int serial = 0;
  const int id = ++serial;
  const auto alias = AudioEngine::Alias(id);
  const auto path = cocos2d::FileUtils::getInstance()->fullPathForFilename(file + ".mp3");
  const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.c_str(), -1, nullptr, 0);
  if (length < 2 || path.find('"') != std::string::npos) return -1;
  std::wstring wide(length, 0);
  if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.c_str(), -1, &wide[0], length)) return -1;
  wide.pop_back();
  if (!AudioEngine::Send(L"open \"" + wide + L"\" type mpegvideo alias " + alias)) return -1;
  AudioEngine::setVolume(id, volume);
  if (AudioEngine::Send(L"play " + alias + (loop ? L" repeat" : L""))) return id;
  AudioEngine::stop(id);
  return -1;
#else
  static cocos2d::AudioProfile profile;
  profile.name = "kitchen-feedback";
  profile.maxInstances = 6;
  return AudioEngine::play2d(file, loop, volume, &profile);
#endif
}

void Stop(int& handle) {
  if (handle >= 0) AudioEngine::stop(handle);
  handle = -1;
}
}  // namespace

StationFeedbackView::StationFeedbackView(
    cocos2d::Node* station_layer, const std::array<cocos2d::Node*, 2>& carries,
    const std::array<cocos2d::Node*, 2>& players)
    : station_layer_(station_layer) {
  for (std::size_t i = 0; i < carries.size(); ++i) {
    carry_icons_[i] = DrawNode::create();
    carries[i]->addChild(carry_icons_[i]);
    carry_art_[i] = Node::create();
    carries[i]->addChild(carry_art_[i], 1);
    reject_icons_[i] = DrawNode::create();
    players[i]->addChild(reject_icons_[i], 3);
    StatusMark(*reject_icons_[i], {12, 12}, kRed, '!');
    reject_icons_[i]->setVisible(false);
  }
}

void StationFeedbackView::Refresh(const FoodStations& food,
                                  const std::array<ItemId, 2>& hands) {
  for (std::size_t i = 0; i < hands.size(); ++i) {
    if (hands[i] != displayed_hands_[i]) {
      auto& icon = *carry_icons_[i];
      auto& art = *carry_art_[i];
      icon.clear();
      art.removeAllChildren();
      if (hands[i] != kNoFoodItem) {
        if (ShowItem(art, food, hands[i], 23.f)) {
          Ellipse(icon, {0, -2}, 9, 4.1f, {.23f, .12f, .09f, .32f});
        } else {
          Ellipse(icon, {}, 10, 8.5f, kIvory);
          ItemIcon(icon, food, hands[i], {}, 6.8f);
        }
      }
      displayed_hands_[i] = hands[i];
    }
    const auto take_remaining = std::max(0.0, take_until_[i] - time_);
    const float lift = effects_ ? static_cast<float>(-5.0 * take_remaining / kTakeSeconds) : 0;
    carry_icons_[i]->setPositionY(lift);
    carry_art_[i]->setPositionY(lift);
    reject_icons_[i]->setVisible(time_ < reject_until_[i]);
  }

  for (auto* anchor : station_layer_->getChildren()) {
    StationSnapshot station{};
    const int id = anchor->getTag();
    if (!anchor->isVisible() || !food.ReadStation(id, station)) continue;
    auto& view = stations_[id];
    const bool first_draw = !view.drawing;
    if (first_draw) {
      view.drawing = DrawNode::create();
      view.drawing->setPositionY(2);
      anchor->addChild(view.drawing);
      view.food = Node::create();
      anchor->addChild(view.food, 2);
      view.effects = DrawNode::create();
      view.effects->setPositionY(2);
      anchor->addChild(view.effects, 3);
      if (station.kind == StationKind::Stove)
        view.flame = FoodTile(*view.effects, FoodSheet::Hot, 5, {-9.f, .8f}, 13.f);
    }
    if (station.kind == StationKind::Stove || station.kind == StationKind::Steamer) {
      const char* loop = station.processing == ProcessingStage::Heating ? kHeatLoop
          : station.processing == ProcessingStage::Steaming ? kSteamLoop : nullptr;
      audio_.SyncLoop(id, loop);
      if (station.processing == ProcessingStage::Burned &&
          view.stage != ProcessingStage::Burned) {
        audio_.PlayOneShot(kBurn);
      } else if (station.burnWarning && !view.burn_warning) {
        audio_.PlayOneShot(kAlert, 0.95f);
      } else if (station.processing == ProcessingStage::Ready &&
                 view.stage != ProcessingStage::Ready) {
        audio_.PlayOneShot(kReady, 0.85f);
      }
    }
    const bool chopping = time_ < view.chop_until;
    const auto plate_remaining = std::max(0.0, view.plate_until - time_);
    const bool bin_open = effects_ && time_ < view.bin_until;
    const auto plate_lift = effects_ ? static_cast<float>(
        3.0 * std::sin(3.14159 * plate_remaining / kPlateSeconds)) : 0.f;
    const float plate_progress = effects_ && plate_remaining > 0
        ? static_cast<float>(1 - plate_remaining / kPlateSeconds) : 0.f;
    const auto* plate = food.GetPlate(station.item);
    const auto portions = plate ? plate->size() : 0u;
    const bool changed_food = first_draw || view.item != station.item ||
                              view.portions != portions || view.stage != station.processing;
    if (changed_food) {
      view.food->removeAllChildren();
      if (station.item != kNoFoodItem) {
        view.uses_food_art = ShowItem(*view.food, food, station.item, 27.f);
      } else if (station.kind == StationKind::Supply) {
        view.uses_food_art = ShowIngredient(*view.food, {station.supplied, IngredientState::Raw},
                                           {}, 25.f);
      } else if (station.kind == StationKind::Plating) {
        view.uses_food_art = FoodTile(*view.food, FoodSheet::Plate, 5, {}, 25.f) != nullptr;
      } else {
        view.uses_food_art = false;
      }
    }
    view.food->setPositionY(5.0f + plate_lift);
    auto* sign = anchor->getChildByName("idle-sign");
    const bool idle_sign = sign && !view.uses_food_art && station.item == kNoFoodItem;
    if (sign) sign->setVisible(idle_sign);
    if (view.flame) {
      const bool lit = effects_ && station.processing == ProcessingStage::Heating;
      view.flame->setVisible(lit);
      if (lit) {
        const float flicker = static_cast<float>(std::sin(time_ * 20));
        view.flame->setOpacity(static_cast<unsigned char>(194 + flicker * 34));
        view.flame->setPositionY(.8f + flicker);
      }
    }
    const bool animated = effects_ && (chopping || station.processing == ProcessingStage::Heating ||
        station.processing == ProcessingStage::Steaming || station.processing == ProcessingStage::Burned ||
        (station.kind == StationKind::Steamer && station.processing == ProcessingStage::Ready) ||
        plate_remaining > 0 || bin_open);
    if (changed_food ||
        view.progress != station.progress || view.burn_warning != station.burnWarning ||
        view.animated || animated) {
      DrawStation(*view.drawing, *view.effects, station, food, view.uses_food_art, idle_sign,
                  time_, effects_, chopping, plate_lift, bin_open, plate_progress);
    }
    view.item = station.item;
    view.portions = portions;
    view.stage = station.processing;
    view.progress = station.progress;
    view.burn_warning = station.burnWarning;
    view.animated = animated;
  }
}

void StationFeedbackView::Interact(unsigned player, const StationActionFeedback& event) {
  if (!event.accepted) {
    reject_until_.at(player) = time_ + 0.9;
    if (event.station != 10) audio_.PlayOneShot(kReject, 0.46f);
    return;
  }
  reject_until_.at(player) = 0;
  if (event.station == 10) return;  // 订单结果声由 C 接入。
  switch (event.status) {
    case InteractionStatus::Chopped:
      stations_[event.station].chop_until = time_ + 0.3;
      audio_.PlayOneShot(kChop);
      break;
    case InteractionStatus::Plated:
      stations_[event.station].plate_until = time_ + kPlateSeconds;
      audio_.PlayOneShot(kPlate);
      break;
    case InteractionStatus::Discarded:
      if (event.station == 8) stations_[event.station].bin_until = time_ + 0.4;
      audio_.PlayOneShot(kDiscard);
      break;
    case InteractionStatus::Supplied:
    case InteractionStatus::Taken:
    case InteractionStatus::TakenBurned:
      take_until_.at(player) = time_ + kTakeSeconds;
      audio_.PlayOneShot(kTake, 0.65f);
      break;
    case InteractionStatus::PlacedForChopping:
    case InteractionStatus::IngredientPlaced:
    case InteractionStatus::ReturnedToSupply:
    case InteractionStatus::PlatePlaced: audio_.PlayOneShot(kTake, 0.65f); break;
    default: break;
  }
}

void StationFeedbackView::Advance(double effective_seconds, bool stove_moved,
                                 bool move_warning) {
  time_ += effective_seconds;
  if (stove_moved) audio_.PlayOneShot(kMove, 0.8f);
  if (move_warning && !move_warning_) audio_.PlayOneShot(kAlert, 0.65f);
  move_warning_ = move_warning;
}

void StationFeedbackView::Reset() {
  audio_.StopAll();
  time_ = 0;
  move_warning_ = false;
  reject_until_.fill(0);
  take_until_.fill(0);
  for (auto& entry : stations_) {
    auto& view = entry.second;
    view.item = -1;  // 即使重开前后工位都是空的，也同步一次显示。
    view.portions = 0;
    view.stage = ProcessingStage::Idle;
    view.progress = -1;
    view.burn_warning = false;
    view.chop_until = 0;
    view.plate_until = 0;
    view.bin_until = 0;
  }
}

KitchenAudio::~KitchenAudio() { StopAll(); }

void KitchenAudio::SyncLoop(StationId channel, const char* resource) {
  auto found = loops_.find(channel);
  if (!resource) {
    if (found == loops_.end()) return;
    Stop(found->second);
    loops_.erase(found);
  } else if (found == loops_.end() && !muted_ && status_ == RoundStatus::Running) {
    loops_.emplace(channel, Play(resource, volume_ * kLoopVolume, true));
  }
}

void KitchenAudio::SetRoundStatus(RoundStatus status) {
  if (status_ == status) return;
  status_ = status;
  if (status == RoundStatus::Paused) {
    for (auto& entry : voices_) Stop(entry.second.id);
    for (const auto& entry : loops_) {
      if (entry.second >= 0) AudioEngine::pause(entry.second);
    }
  } else if (status == RoundStatus::Running) {
    for (const auto& entry : loops_) {
      if (entry.second >= 0) AudioEngine::resume(entry.second);
    }
  } else {
    StopAll();
  }
}

void KitchenAudio::StopAll() {
  for (auto& entry : voices_) Stop(entry.second.id);
  voices_.clear();
  for (auto& entry : loops_) Stop(entry.second);
  loops_.clear();
}

void KitchenAudio::PlayOneShot(const std::string& resource, float volume, Scope scope) {
  if (muted_ || volume_ <= 0 ||
      (scope == Scope::Gameplay && status_ != RoundStatus::Running)) return;
  const auto now = std::chrono::steady_clock::now();
  auto& voice = voices_[resource];
  const auto minimum_gap = std::chrono::milliseconds(resource == kReject ? 500 : 120);
  if (now - voice.last_played < minimum_gap) return;
  Stop(voice.id);
  voice.last_played = now;
  voice.volume = std::max(0.0f, std::min(1.0f, volume));
  voice.id = Play(resource, volume_ * voice.volume, false);
}

void KitchenAudio::PlaySoundCheck() {
  PlayOneShot(kReady, 1.0f, Scope::Interface);
}

void KitchenAudio::SetVolume(float volume) {
  volume_ = std::max(0.0f, std::min(1.0f, volume));
  for (const auto& entry : voices_) {
    const auto& voice = entry.second;
    if (voice.id >= 0) AudioEngine::setVolume(voice.id, volume_ * voice.volume);
  }
  for (const auto& entry : loops_) {
    if (entry.second >= 0) AudioEngine::setVolume(entry.second, volume_ * kLoopVolume);
  }
}

void KitchenAudio::SetMuted(bool muted) {
  if (muted_ == muted) return;
  muted_ = muted;
  if (muted_) StopAll();
}
}  // namespace kitchen
