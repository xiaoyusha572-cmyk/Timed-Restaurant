#include "FoodStation/station_feedback.h"

#include <algorithm>
#include <cmath>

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

void DrawStation(DrawNode& draw, const StationSnapshot& s,
                 const FoodStations& food, double phase, bool extras,
                 bool chopping, float plate_lift, bool bin_open) {
  draw.clear();
  const Color4F counter = s.kind == StationKind::Supply
      ? Color4F(0.31f, 0.44f, 0.31f, 1) : Color4F(0.28f, 0.33f, 0.34f, 1);
  draw.drawSolidRect({-13, -6}, {13, 14}, kInk);
  draw.drawSolidRect({-12, -5}, {12, 13}, counter);
  draw.drawSegment({-10, 12}, {10, 12}, 0.45f, kSteel);

  if (s.item != kNoFoodItem) {
    ItemIcon(draw, food, s.item, {0, 4 + plate_lift}, 7.1f);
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
  if (processing || s.processing == ProcessingStage::Ready || s.burnWarning) {
    const auto color = s.burnWarning ? kAmber :
                       processing ? kBlue : kGreen;
    draw.drawSolidRect({-11, -6}, {11, -3}, kInk);
    draw.drawSolidRect({-10, -5.5f},
                       {-10 + static_cast<float>(s.progress) * 20, -3.5f}, color);
    StatusMark(draw, {13, 12}, color, s.burnWarning ? '!' : processing ? 't' : '+');
  } else if (s.processing == ProcessingStage::Burned) {
    StatusMark(draw, {13, 12}, kRed, 'x');
  } else if (s.item != kNoFoodItem) {
    StatusMark(draw, {13, 12}, kAmber, s.kind == StationKind::Plating ? '+' : 't');
  }
  if (!extras) return;
  if (s.processing == ProcessingStage::Heating) {
    const float pulse = static_cast<float>(std::sin(phase * 14));
    for (float x : {-4.f, 0.f, 4.f})
      draw.drawSegment({x - 1, -1}, {x + 1, 2 + pulse}, 0.75f, kAmber);
  } else if (s.processing == ProcessingStage::Steaming ||
             s.processing == ProcessingStage::Burned) {
    const float lift = static_cast<float>(std::fmod(phase, 0.55) / 0.55);
    const Color4F vapor = s.processing == ProcessingStage::Burned
        ? Color4F(0.16f, 0.17f, 0.18f, 1 - lift)
        : Color4F(0.95f, 0.97f, 1, 1 - lift);
    for (float x : {-5.f, 3.f})
      draw.drawDot({x + lift * 3, 9 + lift * 5}, 1.5f + lift, vapor);
  }
  if (chopping) {
    const auto slash = static_cast<float>(std::fmod(phase, 0.15) * 15);
    draw.drawSegment({-5, 11 - slash}, {4, 1 - slash}, 0.8f, kIvory);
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
      icon.clear();
      if (hands[i] != kNoFoodItem) {
        Ellipse(icon, {}, 10, 8.5f, kIvory);
        ItemIcon(icon, food, hands[i], {}, 6.8f);
      }
      displayed_hands_[i] = hands[i];
    }
    const auto take_remaining = std::max(0.0, take_until_[i] - time_);
    carry_icons_[i]->setPositionY(effects_
        ? static_cast<float>(-5.0 * take_remaining / kTakeSeconds) : 0);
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
    const bool animated = effects_ && (chopping || station.processing == ProcessingStage::Heating ||
        station.processing == ProcessingStage::Steaming || station.processing == ProcessingStage::Burned ||
        plate_remaining > 0 || bin_open);
    if (first_draw || view.item != station.item || view.stage != station.processing ||
        view.progress != station.progress || view.burn_warning != station.burnWarning ||
        view.animated || animated) {
      DrawStation(*view.drawing, station, food, time_, effects_, chopping,
                  plate_lift, bin_open);
    }
    view.item = station.item;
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
      take_until_.at(player) = time_ + kTakeSeconds;
      audio_.PlayOneShot(kTake, 0.65f);
      break;
    case InteractionStatus::PlacedForChopping:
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
    view.item = kNoFoodItem;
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
