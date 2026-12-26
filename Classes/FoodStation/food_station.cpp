#include "food_station.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace kitchen {
namespace {

// 烤炉和蒸锅共用计时流程。readyAfter 到点可取，stopAfter 到点停止推进。
struct TimedProcess {
    Step step;
    double readyAfter;
    double stopAfter;
    InteractionStatus started;
    InteractionStatus waiting;
    ProcessingStage active;
};

constexpr TimedProcess kStoveProcess{
    Step::Heat, 3.0, 6.0, InteractionStatus::StartedHeating,
    InteractionStatus::StillHeating, ProcessingStage::Heating
};
constexpr TimedProcess kSteamerProcess{
    Step::Steam, 4.0, 4.0, InteractionStatus::StartedSteaming,
    InteractionStatus::StillSteaming, ProcessingStage::Steaming
};
constexpr double kStoveWarningAfter = 5.0;

const TimedProcess* TimedProcessFor(StationKind kind) {
    switch (kind) {
    case StationKind::Stove: return &kStoveProcess;
    case StationKind::Steamer: return &kSteamerProcess;
    default: return nullptr;
    }
}

void RecordStep(PlateIngredient& ingredient, Step step, unsigned player) {
    auto& processing = ingredient.contributions.processing;
    // 两份记录都预留空间，成功后同步写入当前步骤与玩家。
    ingredient.steps.reserve(ingredient.steps.size() + 1);
    processing.reserve(processing.size() + 1);
    ingredient.steps.push_back(step);
    processing.push_back({step, player});
}

} // namespace

InteractionStatus TimedLoadStatus(StationKind kind, const PlateIngredient& food) {
    // 热加工每份只允许一次。再按食材检查加工方式和切配前置条件。
    const auto* process = TimedProcessFor(kind);
    if (!process || food.state == IngredientState::Burned ||
        std::any_of(food.steps.begin(), food.steps.end(), [](Step step) {
            return step == Step::Heat || step == Step::Steam;
        })) {
        return InteractionStatus::InvalidItem;
    }
    switch (food.ingredient) {
    case Ingredient::Eggplant:
    case Ingredient::Kabocha:
        if (food.ingredient == Ingredient::Kabocha && process->step != Step::Steam) {
            return InteractionStatus::InvalidItem;
        }
        if (std::find(food.steps.begin(), food.steps.end(), Step::Chop) == food.steps.end()) {
            return InteractionStatus::NeedsChopping;
        }
        break;
    case Ingredient::CenturyEgg:
    case Ingredient::Cucumber:
        return InteractionStatus::InvalidItem;
    default:
        break;
    }
    return process->started;
}

bool InteractionResult::Accepted() const noexcept {
    switch (status) {
    case InteractionStatus::Supplied:
    case InteractionStatus::StartedHeating:
    case InteractionStatus::Taken:
    case InteractionStatus::Plated:
    case InteractionStatus::Discarded:
    case InteractionStatus::PlacedForChopping:
    case InteractionStatus::Chopped:
    case InteractionStatus::PlatePlaced:
    case InteractionStatus::StartedSteaming:
    case InteractionStatus::TakenBurned:
    case InteractionStatus::IngredientPlaced:
    case InteractionStatus::ReturnedToSupply:
        return true;
    default:
        return false;
    }
}

bool FoodStations::AddStation(StationId id, StationKind kind, Ingredient supplied) {
    if (id <= 0) {
        return false;
    }
    return stations_.emplace(id, Station{kind, supplied, kNoFoodItem, 0.0,
                                        0.0, 0.0, false, 0}).second;
}

bool MenuSupplyIngredient(StationId id, Ingredient& ingredient) {
    // 供料、地图和图标共用这组固定工位编号。
    struct Supply {
        StationId id;
        Ingredient ingredient;
    };
    constexpr Supply supplies[] = {
        {1, Ingredient::Ribs}, {2, Ingredient::Eggplant}, {3, Ingredient::Kabocha},
        {5, Ingredient::CenturyEgg}, {11, Ingredient::Cucumber}
    };
    for (const auto& supply : supplies) {
        if (supply.id == id) {
            ingredient = supply.ingredient;
            return true;
        }
    }
    return false;
}

bool FoodStations::AddMenuSupplyStation(StationId id) {
    Ingredient ingredient{};
    return MenuSupplyIngredient(id, ingredient) && AddStation(id, StationKind::Supply, ingredient);
}

bool FoodStations::EnableRelocation(StationId id, double intervalSeconds) {
    const auto found = stations_.find(id);
    if (found == stations_.end() || found->second.relocationInterval > 0.0 ||
        !std::isfinite(intervalSeconds) || intervalSeconds <= 0.0) {
        return false;
    }
    found->second.relocationInterval = intervalSeconds;
    found->second.relocationRemaining = intervalSeconds;
    return true;
}

bool FoodStations::BeginRelocation(StationId id) {
    const auto found = stations_.find(id);
    if (found == stations_.end()) {
        return false;
    }
    auto& station = found->second;
    if (station.relocationInterval == 0.0 || station.relocationRemaining > 0.0 ||
        station.moving) {
        return false;
    }
    // 只锁定当前工位的交互。地图移动时仍使用同一编号和内部状态。
    station.moving = true;
    return true;
}

bool FoodStations::FinishRelocation(StationId id, bool moved) {
    const auto found = stations_.find(id);
    if (found == stations_.end() || !found->second.moving) {
        return false;
    }
    auto& station = found->second;
    station.moving = false;
    if (moved) {
        station.relocationRemaining = station.relocationInterval;
    }
    return true;
}

ItemId FoodStations::CreateItem(bool isPlate, Plate contents) {
    if (nextItem_ > static_cast<unsigned>(std::numeric_limits<ItemId>::max())) {
        throw std::overflow_error("Food item IDs exhausted");
    }
    const ItemId id = static_cast<ItemId>(nextItem_);
    items_.emplace(id, Item{isPlate, std::move(contents)});
    ++nextItem_;
    return id;
}

InteractionResult FoodStations::TryInteract(const InteractionRequest& request) {
    // 核对请求携带的物品编号，防止双人交互后旧请求重复操作同一物品。
    if (request.playerIndex >= hands_.size()) {
        return {InteractionStatus::InvalidHand, kNoFoodItem};
    }
    auto& hand = hands_[request.playerIndex];
    if (request.heldItem != hand) {
        return {InteractionStatus::InvalidHand, hand};
    }
    const auto found = stations_.find(request.station);
    if (found == stations_.end()) {
        return {InteractionStatus::UnknownStation, hand};
    }
    auto& station = found->second;
    if (station.moving) {
        return {InteractionStatus::StationMoving, hand};
    }
    switch (station.kind) {
    case StationKind::Supply: {
        if (hand != kNoFoodItem) {
            // 只有同种生料能放回供料点，放回后销毁这份物品及其记录。
            const auto* ingredient = GetIngredient(hand);
            if (!ingredient || ingredient->state != IngredientState::Raw ||
                ingredient->ingredient != station.supplied) {
                return {InteractionStatus::HandOccupied, hand};
            }
            items_.erase(hand);
            hand = kNoFoodItem;
            return {InteractionStatus::ReturnedToSupply, hand};
        }
        Plate contents{{station.supplied, IngredientState::Raw, {}}};
        contents.front().contributions.suppliedBy = static_cast<int>(request.playerIndex);
        hand = CreateItem(false, std::move(contents));
        return {InteractionStatus::Supplied, hand};
    }
    case StationKind::Stove:
    case StationKind::Steamer:
        return {UseTimedStation(station, hand, request.playerIndex), hand};
    case StationKind::Plating:
        return {UsePlating(station, hand, request.playerIndex), hand};
    case StationKind::CuttingBoard:
        return {UseCuttingBoard(station, hand, request.playerIndex), hand};
    case StationKind::WasteBin:
        if (hand == kNoFoodItem) {
            return {InteractionStatus::StationEmpty, hand};
        }
        items_.erase(hand);
        hand = kNoFoodItem;
        return {InteractionStatus::Discarded, hand};
    }
    return {InteractionStatus::InvalidItem, hand};
}

InteractionStatus FoodStations::UseCuttingBoard(Station& station, ItemId& hand, unsigned player) {
    // 有持物时先放生料。空手可以切配，切完后再空手取回。
    if (hand != kNoFoodItem) {
        if (station.item != kNoFoodItem) {
            return InteractionStatus::StationOccupied;
        }
        const auto* ingredient = GetIngredient(hand);
        if (!ingredient || ingredient->state != IngredientState::Raw) {
            return InteractionStatus::InvalidItem;
        }
        station.item = hand;
        hand = kNoFoodItem;
        return InteractionStatus::PlacedForChopping;
    }
    if (station.item == kNoFoodItem) {
        return InteractionStatus::StationEmpty;
    }
    auto& ingredient = items_.at(station.item).contents.front();
    if (ingredient.state == IngredientState::Raw) {
        // 第二次操作完成切配，留在砧板上的成品可以由任一玩家取走。
        RecordStep(ingredient, Step::Chop, player);
        ingredient.state = IngredientState::Prepared;
        return InteractionStatus::Chopped;
    }
    hand = station.item;
    station.item = kNoFoodItem;
    return InteractionStatus::Taken;
}

InteractionStatus FoodStations::UseTimedStation(Station& station, ItemId& hand, unsigned player) {
    const auto& process = *TimedProcessFor(station.kind);
    if (hand != kNoFoodItem) {
        if (station.item != kNoFoodItem) {
            return InteractionStatus::StationOccupied;
        }
        const auto* food = GetIngredient(hand);
        if (!food) {
            return InteractionStatus::InvalidItem;
        }
        const auto status = TimedLoadStatus(station.kind, *food);
        if (status != process.started) {
            return status;
        }
        station.item = hand;
        station.elapsed = 0.0;
        // 完成时把加工贡献记给成功启动的人，熟后允许另一名玩家取走。
        station.processingPlayer = player;
        hand = kNoFoodItem;
        return status;
    }
    if (station.item == kNoFoodItem) {
        return InteractionStatus::StationEmpty;
    }
    if (station.elapsed < process.readyAfter) {
        return process.waiting;
    }
    // 焦食仍留在工位，可取回后交给垃圾桶处理。
    hand = station.item;
    station.item = kNoFoodItem;
    station.elapsed = 0.0;
    return GetIngredient(hand)->state == IngredientState::Burned
        ? InteractionStatus::TakenBurned : InteractionStatus::Taken;
}

InteractionStatus FoodStations::UsePlating(Station& station, ItemId& hand, unsigned player) {
    if (hand == kNoFoodItem) {
        if (station.item == kNoFoodItem) {
            return InteractionStatus::StationEmpty;
        }
        hand = station.item;
        station.item = kNoFoodItem;
        return InteractionStatus::Taken;
    }
    const auto& item = items_.at(hand);
    const auto state = item.contents.front().state;
    if (state == IngredientState::Burned) {
        return InteractionStatus::InvalidItem;
    }
    if (item.isPlate || state == IngredientState::Raw) {
        // 空台可以暂放整盘或生料。暂放与取回都保留原编号及贡献记录。
        if (station.item != kNoFoodItem) {
            return InteractionStatus::StationOccupied;
        }
        station.item = hand;
        hand = kNoFoodItem;
        return item.isPlate ? InteractionStatus::PlatePlaced : InteractionStatus::IngredientPlaced;
    }
    if (station.item == kNoFoodItem) {
        station.item = CreateItem(true, {item.contents.front()});
    } else {
        auto& occupant = items_.at(station.item);
        if (!occupant.isPlate) {
            return InteractionStatus::StationOccupied;
        }
        occupant.contents.push_back(item.contents.front());
    }
    // 加工好的食材首次入盘时记录装盘人，并消耗原先的单份物品编号。
    items_.at(station.item).contents.back().contributions.platedBy = static_cast<int>(player);
    items_.erase(hand);
    hand = kNoFoodItem;
    return InteractionStatus::Plated;
}

void FoodStations::Advance(double effectiveSeconds) {
    // 加工和移位共用订单模块给出的有效时间，暂停时两者都停止计时。
    if (!std::isfinite(effectiveSeconds) || effectiveSeconds <= 0.0) {
        return;
    }
    for (auto& entry : stations_) {
        auto& station = entry.second;
        station.relocationRemaining = std::max(0.0, station.relocationRemaining - effectiveSeconds);
        const auto* process = TimedProcessFor(station.kind);
        if (!process || station.item == kNoFoodItem || station.elapsed >= process->stopAfter) {
            continue;
        }
        const double next = std::min(process->stopAfter, station.elapsed + effectiveSeconds);
        auto& food = items_.at(station.item).contents.front();
        // 跨过两个阈值时，仍先记录完成加热，再标记烧焦。
        if (station.elapsed < process->readyAfter && next >= process->readyAfter) {
            RecordStep(food, process->step, station.processingPlayer);
            food.state = IngredientState::Prepared;
        }
        if (process->stopAfter > process->readyAfter && next >= process->stopAfter) {
            food.state = IngredientState::Burned;
        }
        station.elapsed = next;
    }
}

void FoodStations::Reset() {
    items_.clear();
    hands_.fill(kNoFoodItem);
    for (auto& entry : stations_) {
        entry.second.item = kNoFoodItem;
        entry.second.elapsed = 0.0;
        entry.second.relocationRemaining = entry.second.relocationInterval;
        entry.second.moving = false;
        entry.second.processingPlayer = 0;
    }
    // 保留递增编号，避免重开后把旧物品编号认成新物品。
}

bool FoodStations::ReadStation(StationId id, StationSnapshot& snapshot) const {
    const auto found = stations_.find(id);
    if (found == stations_.end()) {
        return false;
    }
    const auto& station = found->second;
    // 加工和移位是独立状态，同一座炉可以一边加工一边等待移位。
    snapshot = {station.kind, station.item, ProcessingStage::Idle, 0.0,
                RelocationStage::Fixed, station.supplied, false};
    if (station.relocationInterval > 0.0) {
        snapshot.relocation = RelocationStage::Waiting;
        if (station.moving) {
            snapshot.relocation = RelocationStage::Moving;
        } else if (station.relocationRemaining == 0.0) {
            snapshot.relocation = RelocationStage::Due;
        }
    }
    if (station.item == kNoFoodItem) {
        return true;
    }
    if (station.kind == StationKind::CuttingBoard) {
        const auto& ingredient = items_.at(station.item).contents.front();
        const bool chopped = ingredient.state == IngredientState::Prepared;
        snapshot.processing = chopped ? ProcessingStage::Ready : ProcessingStage::AwaitingChop;
        snapshot.progress = chopped ? 1.0 : 0.0;
    } else if (const auto* process = TimedProcessFor(station.kind)) {
        snapshot.progress = std::min(1.0, station.elapsed / process->readyAfter);
        const auto& ingredient = items_.at(station.item).contents.front();
        if (ingredient.state == IngredientState::Burned) {
            snapshot.processing = ProcessingStage::Burned;
        } else if (station.elapsed >= process->readyAfter) {
            snapshot.processing = ProcessingStage::Ready;
            snapshot.burnWarning =
                station.kind == StationKind::Stove && station.elapsed >= kStoveWarningAfter;
        } else {
            snapshot.processing = process->active;
        }
    }
    return true;
}

const PlateIngredient* FoodStations::GetIngredient(ItemId id) const {
    const auto found = items_.find(id);
    if (found == items_.end() || found->second.isPlate) {
        return nullptr;
    }
    return &found->second.contents.front();
}

const Plate* FoodStations::GetPlate(ItemId id) const {
    const auto found = items_.find(id);
    return found != items_.end() && found->second.isPlate ? &found->second.contents : nullptr;
}

bool FoodStations::ConsumeServedPlate(unsigned playerIndex, ItemId id) {
    // 菜谱和订单由 C 判定。这里再次确认持盘人，只收走仍在其手上的有效餐盘。
    if (playerIndex >= hands_.size() || hands_[playerIndex] != id || !GetPlate(id)) {
        return false;
    }
    items_.erase(id);
    hands_[playerIndex] = kNoFoodItem;
    return true;
}

} // namespace kitchen
