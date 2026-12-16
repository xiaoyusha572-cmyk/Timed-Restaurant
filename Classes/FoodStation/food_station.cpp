#include "food_station.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace kitchen {
namespace {

constexpr double kCookedAfterSeconds = 3.0;
constexpr double kBurnedAfterSeconds = 6.0;

} // namespace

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
        return true;
    default:
        return false;
    }
}

bool FoodStations::AddStation(StationId id, StationKind kind, Ingredient supplied) {
    if (id <= 0) {
        return false;
    }
    return stations_.emplace(id, Station{kind, supplied, kNoFoodItem, 0.0}).second;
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
    switch (station.kind) {
    case StationKind::Supply:
        if (hand != kNoFoodItem) {
            return {InteractionStatus::HandOccupied, hand};
        }
        hand = CreateItem(false, {{station.supplied, IngredientState::Raw, {}}});
        return {InteractionStatus::Supplied, hand};
    case StationKind::Stove:
        return {UseStove(station, hand), hand};
    case StationKind::Plating:
        return {UsePlating(station, hand), hand};
    case StationKind::CuttingBoard:
        return {UseCuttingBoard(station, hand), hand};
    }
    return {InteractionStatus::InvalidItem, hand};
}

InteractionStatus FoodStations::UseCuttingBoard(Station& station, ItemId& hand) {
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
        ingredient.steps.push_back(Step::Chop);
        ingredient.state = IngredientState::Prepared;
        return InteractionStatus::Chopped;
    }
    hand = station.item;
    station.item = kNoFoodItem;
    return InteractionStatus::Taken;
}

InteractionStatus FoodStations::UseStove(Station& station, ItemId& hand) {
    if (hand != kNoFoodItem) {
        if (station.item != kNoFoodItem) {
            return InteractionStatus::StationOccupied;
        }
        const auto& item = items_.at(hand);
        const auto& food = item.contents.front();
        if (item.isPlate || food.state == IngredientState::Burned ||
            std::find(food.steps.begin(), food.steps.end(), Step::Heat) != food.steps.end()) {
            return InteractionStatus::InvalidItem;
        }
        station.item = hand;
        station.elapsed = 0.0;
        hand = kNoFoodItem;
        return InteractionStatus::StartedHeating;
    }
    if (station.item == kNoFoodItem) {
        return InteractionStatus::StationEmpty;
    }
    if (station.elapsed < kCookedAfterSeconds) {
        return InteractionStatus::StillHeating;
    }
    const ItemId item = station.item;
    station.item = kNoFoodItem;
    station.elapsed = 0.0;
    if (items_.at(item).contents.front().state == IngredientState::Burned) {
        items_.erase(item);
        return InteractionStatus::Discarded;
    }
    hand = item;
    return InteractionStatus::Taken;
}

InteractionStatus FoodStations::UsePlating(Station& station, ItemId& hand) {
    if (hand == kNoFoodItem) {
        if (station.item == kNoFoodItem) {
            return InteractionStatus::StationEmpty;
        }
        hand = station.item;
        station.item = kNoFoodItem;
        return InteractionStatus::Taken;
    }
    const auto& item = items_.at(hand);
    if (item.isPlate) {
        if (station.item != kNoFoodItem) {
            return InteractionStatus::StationOccupied;
        }
        station.item = hand;
        hand = kNoFoodItem;
        return InteractionStatus::PlatePlaced;
    }
    if (item.contents.front().state != IngredientState::Prepared) {
        return InteractionStatus::InvalidItem;
    }
    if (station.item == kNoFoodItem) {
        station.item = CreateItem(true, {item.contents.front()});
    } else {
        items_.at(station.item).contents.push_back(item.contents.front());
    }
    items_.erase(hand);
    hand = kNoFoodItem;
    return InteractionStatus::Plated;
}

void FoodStations::Advance(double effectiveSeconds) {
    if (!std::isfinite(effectiveSeconds) || effectiveSeconds <= 0.0) {
        return;
    }
    for (auto& entry : stations_) {
        auto& station = entry.second;
        if (station.kind != StationKind::Stove || station.item == kNoFoodItem ||
            station.elapsed >= kBurnedAfterSeconds) {
            continue;
        }
        const double next = std::min(kBurnedAfterSeconds, station.elapsed + effectiveSeconds);
        auto& food = items_.at(station.item).contents.front();
        // 跨过两个阈值时，仍先记录完成加热，再标记烧焦。
        if (station.elapsed < kCookedAfterSeconds && next >= kCookedAfterSeconds) {
            food.steps.push_back(Step::Heat);
            food.state = IngredientState::Prepared;
        }
        if (next >= kBurnedAfterSeconds) {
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
    }
    // 保留递增编号，避免重开后把旧物品编号认成新物品。
}

bool FoodStations::ReadStation(StationId id, StationSnapshot& snapshot) const {
    const auto found = stations_.find(id);
    if (found == stations_.end()) {
        return false;
    }
    const auto& station = found->second;
    snapshot = {station.kind, station.item, ProcessingStage::Idle, 0.0};
    if (station.item == kNoFoodItem) {
        return true;
    }
    if (station.kind == StationKind::CuttingBoard) {
        const auto& ingredient = items_.at(station.item).contents.front();
        const bool chopped = ingredient.state == IngredientState::Prepared;
        snapshot.processing = chopped ? ProcessingStage::Ready : ProcessingStage::AwaitingChop;
        snapshot.progress = chopped ? 1.0 : 0.0;
    } else if (station.kind == StationKind::Stove) {
        snapshot.progress = std::min(1.0, station.elapsed / kCookedAfterSeconds);
        if (station.elapsed >= kBurnedAfterSeconds) {
            snapshot.processing = ProcessingStage::Burned;
        } else if (station.elapsed >= kCookedAfterSeconds) {
            snapshot.processing = ProcessingStage::Ready;
        } else {
            snapshot.processing = ProcessingStage::Heating;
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
    if (playerIndex >= hands_.size() || hands_[playerIndex] != id || !GetPlate(id)) {
        return false;
    }
    items_.erase(id);
    hands_[playerIndex] = kNoFoodItem;
    return true;
}

} // namespace kitchen
