#include "FoodStation/food_station.h"

#include <cstdlib>
#include <iostream>
#include <limits>

namespace {

using namespace kitchen;

void Require(bool passed, const char* description) {
    if (!passed) {
        std::cerr << description << '\n';
        std::exit(1);
    }
}

void CheckCookingAndDelivery(FoodStations& kitchen, OrderFlow& orders) {
    const auto raw = kitchen.TryInteract({0, 1, kNoFoodItem});
    Require(raw.status == InteractionStatus::Supplied && raw.heldItem != kNoFoodItem,
        "supply creates a held ingredient");
    Require(kitchen.TryInteract({1, 7, raw.heldItem}).status == InteractionStatus::InvalidHand,
        "second player cannot operate the first player's ingredient");
    Require(kitchen.TryInteract({0, 9, raw.heldItem}).status == InteractionStatus::InvalidItem,
        "raw food cannot be plated");
    const auto loaded = kitchen.TryInteract({0, 7, raw.heldItem});
    Require(loaded.status == InteractionStatus::StartedHeating &&
        loaded.heldItem == kNoFoodItem,
        "stove takes custody and frees the player's hand");
    Require(kitchen.TryInteract({1, 7, kNoFoodItem}).status == InteractionStatus::StillHeating,
        "taking too early leaves the food on the stove");

    kitchen.Advance(orders.Advance(2.0));
    Require(orders.Pause(), "pause an active round");
    kitchen.Advance(orders.Advance(10.0));
    Require(kitchen.TryInteract({1, 7, kNoFoodItem}).status == InteractionStatus::StillHeating,
        "paused round time cannot cook the food");
    Require(orders.Resume(), "resume a paused round");
    kitchen.Advance(std::numeric_limits<double>::quiet_NaN());
    kitchen.Advance(-1.0);
    kitchen.Advance(orders.Advance(1.0));

    const auto cooked = kitchen.TryInteract({1, 7, kNoFoodItem});
    Require(cooked.status == InteractionStatus::Taken && cooked.heldItem == raw.heldItem,
        "first successful request takes the same cooked ingredient");
    Require(kitchen.TryInteract({0, 7, kNoFoodItem}).status == InteractionStatus::StationEmpty,
        "second request cannot take the same ingredient again");
    Require(kitchen.TryInteract({1, 7, cooked.heldItem}).status == InteractionStatus::InvalidItem,
        "already heated food cannot be cooked a second time");
    Require(kitchen.TryInteract({1, 9, cooked.heldItem}).status == InteractionStatus::Plated,
        "cooked food goes onto a plate");
    const auto plated = kitchen.TryInteract({0, 9, kNoFoodItem});
    Require(plated.status == InteractionStatus::Taken, "plate can be picked up");
    const auto* plate = kitchen.GetPlate(plated.heldItem);
    Require(plate && plate->size() == 1 && plate->front().ingredient == Ingredient::Meat &&
        plate->front().state == IngredientState::Prepared &&
        plate->front().steps == std::vector<Step>{Step::Heat},
        "plate shares C's exact data contract");
    const auto delivered = orders.SubmitPlate(*plate);
    Require(delivered.status == DeliveryStatus::Served && delivered.points == 20,
        "C accepts the actual plate and awards 20 points");
    Require(!kitchen.ConsumeServedPlate(1, plated.heldItem) &&
        kitchen.ConsumeServedPlate(0, plated.heldItem) &&
        !kitchen.GetPlate(plated.heldItem),
        "serving consumes only the correct player's plate");
}

void CheckBurnAndReset(FoodStations& kitchen, OrderFlow& orders) {
    const auto first = kitchen.TryInteract({0, 1, kNoFoodItem});
    const auto second = kitchen.TryInteract({1, 1, kNoFoodItem});
    Require(kitchen.TryInteract({0, 7, first.heldItem}).status ==
        InteractionStatus::StartedHeating,
        "start another batch");
    const auto blocked = kitchen.TryInteract({1, 7, second.heldItem});
    Require(blocked.status == InteractionStatus::StationOccupied &&
        blocked.heldItem == second.heldItem,
        "occupied stove rejection preserves the player's held ingredient");
    kitchen.Advance(orders.Advance(6.0));
    Require(kitchen.TryInteract({0, 7, kNoFoodItem}).status == InteractionStatus::Discarded,
        "six seconds burns the food and the next empty-hand action discards it");
    Require(kitchen.TryInteract({1, 7, second.heldItem}).status ==
        InteractionStatus::StartedHeating,
        "the cleaned stove is reusable");
    Require(orders.Restart(), "restart an existing round");
    kitchen.Reset();
    Require(kitchen.TryInteract({0, 7, kNoFoodItem}).status == InteractionStatus::StationEmpty,
        "restart clears the stove");
    Require(kitchen.TryInteract({1, 7, second.heldItem}).status == InteractionStatus::InvalidHand,
        "restart invalidates old item handles");
    Require(kitchen.TryInteract({1, 1, kNoFoodItem}).heldItem != second.heldItem,
        "new food cannot alias an old item");
}

} // namespace

int main() {
    FoodStations kitchen;
    OrderFlow orders;
    Require(kitchen.AddStation(1, StationKind::Supply) &&
        kitchen.AddStation(7, StationKind::Stove) &&
        kitchen.AddStation(9, StationKind::Plating) &&
        !kitchen.AddStation(7, StationKind::Plating) &&
        !kitchen.AddStation(0, StationKind::Stove),
        "station IDs must be positive and unique");
    Require(orders.Start({60.0, 20, {{"grilled-meat", 25.0}}}), "start a grilled-meat order");
    CheckCookingAndDelivery(kitchen, orders);
    CheckBurnAndReset(kitchen, orders);
}
