#include "FoodStation/food_station.h"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

namespace {

using namespace kitchen;

constexpr StationId kTomatoSupply = 2;
constexpr StationId kLettuceSupply = 3;
constexpr StationId kCuttingBoard = 6;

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
    StationSnapshot stove{};
    Require(kitchen.ReadStation(7, stove) && stove.processing == ProcessingStage::Burned,
        "a burned ingredient is still visible on the stove before cleanup");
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

void CheckSharedCuttingBoard(FoodStations& kitchen) {
    const auto raw = kitchen.TryInteract({0, kTomatoSupply, kNoFoodItem});
    Require(kitchen.TryInteract({0, kCuttingBoard, raw.heldItem}).Accepted(),
        "first player loads the cutting board");
    const auto prepared = kitchen.TryInteract({1, kCuttingBoard, kNoFoodItem});
    Require(prepared.status == InteractionStatus::Chopped && prepared.heldItem == kNoFoodItem,
        "second player can chop what the first player put down");
    const auto taken = kitchen.TryInteract({1, kCuttingBoard, kNoFoodItem});
    Require(taken.status == InteractionStatus::Taken && taken.heldItem == raw.heldItem &&
        kitchen.TryInteract({0, kCuttingBoard, kNoFoodItem}).status ==
            InteractionStatus::StationEmpty,
        "only one player can take the chopped food");
}

void CheckRoastedTomato(FoodStations& kitchen, OrderFlow& orders) {
    const auto tomato = kitchen.TryInteract({0, kTomatoSupply, kNoFoodItem});
    const auto lettuce = kitchen.TryInteract({1, kLettuceSupply, kNoFoodItem});
    const auto* raw = kitchen.GetIngredient(tomato.heldItem);
    Require(tomato.Accepted() && raw && raw->ingredient == Ingredient::Tomato &&
        raw->state == IngredientState::Raw && raw->steps.empty(),
        "supply gives the configured raw ingredient");
    const auto loaded = kitchen.TryInteract({0, kCuttingBoard, tomato.heldItem});
    Require(loaded.Accepted() && loaded.status == InteractionStatus::PlacedForChopping &&
        loaded.heldItem == kNoFoodItem,
        "placing food on the cutting board frees the player's hand");

    StationSnapshot board{};
    Require(kitchen.ReadStation(kCuttingBoard, board) &&
        board.kind == StationKind::CuttingBoard && board.item == tomato.heldItem &&
        board.processing == ProcessingStage::AwaitingChop && board.progress == 0.0,
        "the board reports the raw food awaiting a chopping action");
    const auto blocked = kitchen.TryInteract({1, kCuttingBoard, lettuce.heldItem});
    Require(!blocked.Accepted() && blocked.status == InteractionStatus::StationOccupied &&
        blocked.heldItem == lettuce.heldItem,
        "an occupied board preserves the second player's ingredient");
    const auto chopped = kitchen.TryInteract({0, kCuttingBoard, kNoFoodItem});
    Require(chopped.Accepted() && chopped.status == InteractionStatus::Chopped &&
        chopped.heldItem == kNoFoodItem,
        "chopping changes the ingredient while it stays on the board");
    Require(kitchen.ReadStation(kCuttingBoard, board) &&
        board.processing == ProcessingStage::Ready && board.progress == 1.0 &&
        !kitchen.ReadStation(99, board) && board.item == tomato.heldItem,
        "ready board reports progress and an unknown station leaves the snapshot intact");
    const auto cut = kitchen.TryInteract({0, kCuttingBoard, kNoFoodItem});
    Require(cut.status == InteractionStatus::Taken && cut.heldItem == tomato.heldItem,
        "a chopped ingredient retains its ID");
    Require(kitchen.TryInteract({0, kCuttingBoard, cut.heldItem}).status ==
        InteractionStatus::InvalidItem, "prepared food cannot be chopped again");
    Require(kitchen.TryInteract({0, 7, cut.heldItem}).status == InteractionStatus::StartedHeating,
        "the stove accepts a chopped ingredient");

    kitchen.Advance(orders.Advance(1.5));
    StationSnapshot stove{};
    Require(kitchen.ReadStation(7, stove) && stove.item == tomato.heldItem &&
        stove.processing == ProcessingStage::Heating && stove.progress == 0.5,
        "heat progress uses C's effective round time even after chopping");
    kitchen.Advance(orders.Advance(1.5));
    const auto roasted = kitchen.TryInteract({0, 7, kNoFoodItem});
    Require(roasted.status == InteractionStatus::Taken && roasted.heldItem == tomato.heldItem,
        "roasted tomato retains its ID");
    Require(kitchen.TryInteract({0, 9, roasted.heldItem}).status == InteractionStatus::Plated,
        "roasted tomato can be plated");
    const auto heldPlate = kitchen.TryInteract({0, 9, kNoFoodItem});
    const auto* plate = kitchen.GetPlate(heldPlate.heldItem);
    Require(plate && plate->size() == 1 && plate->front().ingredient == Ingredient::Tomato &&
        plate->front().steps == std::vector<Step>{Step::Chop, Step::Heat} &&
        !kitchen.GetIngredient(tomato.heldItem) && !kitchen.GetIngredient(heldPlate.heldItem),
        "plating preserves the order of processing steps and consumes the ingredient ID");
    const auto delivered = orders.SubmitPlate(*plate);
    Require(delivered.status == DeliveryStatus::Served && delivered.points == 25 &&
        kitchen.ConsumeServedPlate(0, heldPlate.heldItem),
        "C accepts a real sequentially processed dish");
}

ItemId ChopFromSupply(FoodStations& kitchen, unsigned player, StationId supply) {
    const auto raw = kitchen.TryInteract({player, supply, kNoFoodItem});
    Require(raw.status == InteractionStatus::Supplied &&
        kitchen.TryInteract({player, kCuttingBoard, raw.heldItem}).status ==
            InteractionStatus::PlacedForChopping &&
        kitchen.TryInteract({player, kCuttingBoard, kNoFoodItem}).status ==
            InteractionStatus::Chopped,
        "salad ingredient is supplied and chopped");
    const auto taken = kitchen.TryInteract({player, kCuttingBoard, kNoFoodItem});
    Require(taken.status == InteractionStatus::Taken && taken.heldItem == raw.heldItem,
        "salad ingredient can be picked up");
    return taken.heldItem;
}

void CheckSaladAndPlateTransfer(FoodStations& kitchen, OrderFlow& orders) {
    const ItemId tomato = ChopFromSupply(kitchen, 0, kTomatoSupply);
    const ItemId lettuce = ChopFromSupply(kitchen, 1, kLettuceSupply);
    Require(kitchen.TryInteract({0, 9, tomato}).status == InteractionStatus::Plated,
        "the first ingredient creates a plate");
    const auto incomplete = kitchen.TryInteract({0, 9, kNoFoodItem});
    const auto* plate = kitchen.GetPlate(incomplete.heldItem);
    Require(plate && plate->size() == 1 &&
        orders.SubmitPlate(*plate).status == DeliveryStatus::InvalidRecipe,
        "C rejects an incomplete salad");
    const auto returned = kitchen.TryInteract({0, 9, incomplete.heldItem});
    Require(returned.Accepted() && returned.status == InteractionStatus::PlatePlaced &&
        returned.heldItem == kNoFoodItem && kitchen.GetPlate(incomplete.heldItem),
        "a player can return a plate without losing its contents or ID");
    Require(kitchen.TryInteract({1, 9, lettuce}).status == InteractionStatus::Plated,
        "the other player can add an ingredient to the same plate");
    const auto finished = kitchen.TryInteract({1, 9, kNoFoodItem});
    plate = kitchen.GetPlate(finished.heldItem);
    Require(plate && plate->size() == 2 && finished.heldItem == incomplete.heldItem &&
        plate->at(0).ingredient == Ingredient::Tomato &&
        plate->at(0).steps == std::vector<Step>{Step::Chop} &&
        plate->at(1).ingredient == Ingredient::Lettuce &&
        plate->at(1).steps == std::vector<Step>{Step::Chop},
        "each ingredient keeps its own processing record");
    const auto delivered = orders.SubmitPlate(*plate);
    Require(delivered.status == DeliveryStatus::Served && delivered.points == 30 &&
        kitchen.ConsumeServedPlate(1, finished.heldItem),
        "C accepts the completed two-ingredient dish");

    const auto raw = kitchen.TryInteract({0, kTomatoSupply, kNoFoodItem});
    Require(kitchen.TryInteract({0, kCuttingBoard, raw.heldItem}).Accepted(),
        "a loaded cutting board is ready for a reset");
    kitchen.Reset();
    StationSnapshot board{};
    Require(kitchen.ReadStation(kCuttingBoard, board) && board.item == kNoFoodItem &&
        board.processing == ProcessingStage::Idle && !kitchen.GetIngredient(raw.heldItem),
        "reset clears board contents and invalidates the old ingredient");
}

} // namespace

int main() {
    FoodStations kitchen;
    OrderFlow orders;
    Require(kitchen.AddStation(1, StationKind::Supply) &&
        kitchen.AddStation(kTomatoSupply, StationKind::Supply, Ingredient::Tomato) &&
        kitchen.AddStation(kLettuceSupply, StationKind::Supply, Ingredient::Lettuce) &&
        kitchen.AddStation(kCuttingBoard, StationKind::CuttingBoard) &&
        kitchen.AddStation(7, StationKind::Stove) &&
        kitchen.AddStation(9, StationKind::Plating) &&
        !kitchen.AddStation(7, StationKind::Plating) &&
        !kitchen.AddStation(0, StationKind::Stove),
        "station IDs must be positive and unique");
    Require(orders.Start({60.0, 20, {{"grilled-meat", 25.0}}}), "start a grilled-meat order");
    CheckCookingAndDelivery(kitchen, orders);
    CheckBurnAndReset(kitchen, orders);
    kitchen.Reset();
    CheckSharedCuttingBoard(kitchen);
    kitchen.Reset();
    Require(orders.Start({60.0, 55, {{"roasted-tomato", 25.0}, {"garden-salad", 25.0}}}),
        "start chopped and sequentially processed orders");
    CheckRoastedTomato(kitchen, orders);
    kitchen.Reset();
    CheckSaladAndPlateTransfer(kitchen, orders);
    Require(orders.GetHud().score == 55, "C records both correct stage-two dishes");
}
