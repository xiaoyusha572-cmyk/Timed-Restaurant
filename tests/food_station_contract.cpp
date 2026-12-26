#include "FoodStation/food_station.h"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

namespace {

using namespace kitchen;

constexpr StationId kTomatoSupply = 2;
constexpr StationId kLettuceSupply = 3;
constexpr StationId kSteamer = 4;
constexpr StationId kCuttingBoard = 6;
constexpr StationId kWasteBin = 8;

void Require(bool passed, const char* description) {
    if (!passed) {
        std::cerr << description << '\n';
        std::exit(1);
    }
}

void CheckCookingAndDelivery(FoodStations& kitchen, OrderFlow& orders) {
    // 走取料、加工、装盘、出餐，核对抢取、持盘人校验和收盘后的物品状态。
    const auto raw = kitchen.TryInteract({0, 1, kNoFoodItem});
    Require(raw.status == InteractionStatus::Supplied && raw.heldItem != kNoFoodItem,
        "supply creates a held ingredient");
    Require(kitchen.TryInteract({1, 7, raw.heldItem}).status == InteractionStatus::InvalidHand,
        "second player cannot operate the first player's ingredient");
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
    Require(plate && plate->size() == 1 && plate->front().ingredient == Ingredient::Ribs &&
        plate->front().state == IngredientState::Prepared &&
        plate->front().steps == std::vector<Step>{Step::Heat},
        "plate shares C's exact data contract");
    Require(!kitchen.ConsumeServedPlate(1, plated.heldItem), "wrong player cannot consume");
    const auto delivered = orders.SubmitPlate(*plate, [&] {
        return kitchen.ConsumeServedPlate(0, plated.heldItem);
    });
    Require(delivered.status == DeliveryStatus::Served && delivered.points == 20,
        "C accepts the actual plate and awards 20 points");
    Require(!kitchen.GetPlate(plated.heldItem),
        "serving consumes only the correct player's plate");
}

void CheckBurnAndReset(FoodStations& kitchen, OrderFlow& orders) {
    // 核对订单暂停对烤炉计时的影响，以及焦食、清理和重开的状态。
    const auto first = kitchen.TryInteract({0, 1, kNoFoodItem});
    const auto second = kitchen.TryInteract({1, 1, kNoFoodItem});
    Require(kitchen.TryInteract({0, 7, first.heldItem}).status ==
        InteractionStatus::StartedHeating,
        "start another batch");
    const auto blocked = kitchen.TryInteract({1, 7, second.heldItem});
    Require(blocked.status == InteractionStatus::StationOccupied &&
        blocked.heldItem == second.heldItem,
        "occupied stove rejection preserves the player's held ingredient");
    StationSnapshot stove{};
    kitchen.Advance(orders.Advance(3.0));
    Require(kitchen.ReadStation(7, stove) && stove.processing == ProcessingStage::Ready &&
        !stove.burnWarning, "the oven is ready at three seconds and the warning is off");
    kitchen.Advance(orders.Advance(1.0));
    Require(kitchen.ReadStation(7, stove) && !stove.burnWarning,
        "the warning stays off before five seconds");
    Require(orders.Pause(), "pause before the warning threshold");
    kitchen.Advance(orders.Advance(2.0));
    Require(kitchen.ReadStation(7, stove) && !stove.burnWarning,
        "paused time does not trigger the burn warning");
    Require(orders.Resume(), "resume at the same cooking time");
    kitchen.Advance(orders.Advance(1.0));
    Require(kitchen.ReadStation(7, stove) && stove.processing == ProcessingStage::Ready &&
        stove.burnWarning, "at five seconds the food is still ready, with a warning");
    kitchen.Advance(orders.Advance(1.0));
    Require(kitchen.ReadStation(7, stove) && stove.processing == ProcessingStage::Burned &&
        !stove.burnWarning,
        "a burned ingredient is still visible on the stove before cleanup");
    const auto charred = kitchen.TryInteract({0, 7, kNoFoodItem});
    Require(charred.Accepted() && charred.status == InteractionStatus::TakenBurned &&
        charred.heldItem == first.heldItem &&
        kitchen.GetIngredient(charred.heldItem)->state == IngredientState::Burned,
        "taking burned food clears the stove and keeps the same ingredient in hand");
    Require(kitchen.TryInteract({1, 7, second.heldItem}).status ==
        InteractionStatus::StartedHeating,
        "the cleaned stove is reusable");
    Require(kitchen.TryInteract({0, 9, charred.heldItem}).status == InteractionStatus::InvalidItem &&
        kitchen.TryInteract({0, 1, charred.heldItem}).status == InteractionStatus::HandOccupied &&
        kitchen.TryInteract({0, kWasteBin, charred.heldItem}).status == InteractionStatus::Discarded &&
        !kitchen.GetIngredient(charred.heldItem),
        "burned food cannot be plated or returned and is removed at the waste bin");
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
    Require(tomato.Accepted() && raw && raw->ingredient == Ingredient::Eggplant &&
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
    Require(plate && plate->size() == 1 && plate->front().ingredient == Ingredient::Eggplant &&
        plate->front().steps == std::vector<Step>{Step::Chop, Step::Heat} &&
        !kitchen.GetIngredient(tomato.heldItem) && !kitchen.GetIngredient(heldPlate.heldItem),
        "plating preserves the order of processing steps and consumes the ingredient ID");
    const auto delivered = orders.SubmitPlate(*plate, [&] {
        return kitchen.ConsumeServedPlate(0, heldPlate.heldItem);
    }, 0);
    Require(delivered.status == DeliveryStatus::Served && delivered.points == 25 &&
        !kitchen.GetPlate(heldPlate.heldItem),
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
    const ItemId egg = ChopFromSupply(kitchen, 0, 5);
    const ItemId cucumber = ChopFromSupply(kitchen, 1, 11);
    Require(kitchen.TryInteract({0, 9, egg}).status == InteractionStatus::Plated,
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
    Require(kitchen.TryInteract({1, 9, cucumber}).status == InteractionStatus::Plated,
        "the other player can add an ingredient to the same plate");
    const auto finished = kitchen.TryInteract({1, 9, kNoFoodItem});
    plate = kitchen.GetPlate(finished.heldItem);
    Require(plate && plate->size() == 2 && finished.heldItem == incomplete.heldItem &&
        plate->at(0).ingredient == Ingredient::CenturyEgg &&
        plate->at(0).steps == std::vector<Step>{Step::Chop} &&
        plate->at(1).ingredient == Ingredient::Cucumber &&
        plate->at(1).steps == std::vector<Step>{Step::Chop},
        "each ingredient keeps its own processing record");
    const auto delivered = orders.SubmitPlate(*plate, [&] {
        return kitchen.ConsumeServedPlate(1, finished.heldItem);
    }, 1);
    Require(delivered.status == DeliveryStatus::Served && delivered.points == 30 &&
        !kitchen.GetPlate(finished.heldItem),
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

void CheckSteamingAndMixedPlate(FoodStations& kitchen, OrderFlow& orders) {
    Require(orders.Start({60.0, 20, {{"honey-ribs", 45.0}}}),
        "start a round with the existing menu");
    const auto tomato = ChopFromSupply(kitchen, 0, kTomatoSupply);
    const auto started = kitchen.TryInteract({0, kSteamer, tomato});
    Require(started.Accepted() && started.status == InteractionStatus::StartedSteaming &&
        started.heldItem == kNoFoodItem, "the steamer takes the chopped tomato");
    kitchen.Advance(orders.Advance(2.0));
    Require(orders.Pause(), "pause steaming");
    kitchen.Advance(orders.Advance(10.0));
    StationSnapshot steamer{};
    Require(kitchen.ReadStation(kSteamer, steamer) && steamer.item == tomato &&
        steamer.processing == ProcessingStage::Steaming && steamer.progress == 0.5 &&
        kitchen.TryInteract({1, kSteamer, kNoFoodItem}).status == InteractionStatus::StillSteaming,
        "the paused steamer stays halfway and cannot be emptied early");
    Require(orders.Resume(), "resume steaming");
    kitchen.Advance(orders.Advance(20.0));
    Require(kitchen.ReadStation(kSteamer, steamer) &&
        steamer.processing == ProcessingStage::Ready && steamer.progress == 1.0,
        "steam cooking stops at ready without burning");
    const auto steamed = kitchen.TryInteract({1, kSteamer, kNoFoodItem});
    Require(steamed.status == InteractionStatus::Taken && steamed.heldItem == tomato &&
        kitchen.TryInteract({0, kSteamer, kNoFoodItem}).status == InteractionStatus::StationEmpty &&
        kitchen.TryInteract({1, 7, steamed.heldItem}).status == InteractionStatus::InvalidItem &&
        kitchen.TryInteract({1, kSteamer, steamed.heldItem}).status == InteractionStatus::InvalidItem,
        "only one player takes the food and it cannot be cooked twice");
    Require(kitchen.TryInteract({1, 9, steamed.heldItem}).status == InteractionStatus::Plated,
        "the steamed item can be plated");

    const auto meat = kitchen.TryInteract({0, 1, kNoFoodItem});
    Require(kitchen.TryInteract({0, 7, meat.heldItem}).status == InteractionStatus::StartedHeating,
        "stove is available for another ingredient");
    kitchen.Advance(orders.Advance(3.0));
    const auto grilled = kitchen.TryInteract({0, 7, kNoFoodItem});
    Require(grilled.heldItem == meat.heldItem &&
        kitchen.TryInteract({0, 9, grilled.heldItem}).status == InteractionStatus::Plated,
        "grilled meat joins the same plate");
    const auto lettuce = ChopFromSupply(kitchen, 1, kLettuceSupply);
    Require(kitchen.TryInteract({1, 9, lettuce}).status == InteractionStatus::Plated,
        "lettuce joins the same plate");
    const auto combined = kitchen.TryInteract({1, 9, kNoFoodItem});
    const auto* plate = kitchen.GetPlate(combined.heldItem);
    Require(plate && plate->size() == 3 &&
        plate->at(0).ingredient == Ingredient::Eggplant &&
        plate->at(0).steps == std::vector<Step>{Step::Chop, Step::Steam} &&
        plate->at(1).ingredient == Ingredient::Ribs &&
        plate->at(1).steps == std::vector<Step>{Step::Heat} &&
        plate->at(2).ingredient == Ingredient::Lettuce &&
        plate->at(2).steps == std::vector<Step>{Step::Chop},
        "C receives all three ingredients with their own ordered processing histories");
    Require(orders.SubmitPlate(*plate).status == DeliveryStatus::InvalidRecipe &&
        kitchen.GetPlate(combined.heldItem) && orders.GetHud().score == 0,
        "the existing menu rejects an unknown combination without consuming it");
    const auto discarded = kitchen.TryInteract({1, kWasteBin, combined.heldItem});
    Require(discarded.Accepted() && discarded.status == InteractionStatus::Discarded &&
        discarded.heldItem == kNoFoodItem && !kitchen.GetPlate(combined.heldItem) &&
        kitchen.TryInteract({1, kWasteBin, kNoFoodItem}).status == InteractionStatus::StationEmpty,
        "the waste bin reliably discards a held plate once");
    const auto raw = kitchen.TryInteract({0, 1, kNoFoodItem});
    Require(kitchen.TryInteract({0, kWasteBin, raw.heldItem}).status ==
        InteractionStatus::Discarded && !kitchen.GetIngredient(raw.heldItem),
        "the waste bin can also clear a single ingredient");
}

void CheckRelocation(FoodStations& kitchen, OrderFlow& orders) {
    // 模拟被地图挡住后的重试，同时检查炉内那份食材的进度和归属。
    Require(orders.Start({30.0, 0, {}}) &&
        !kitchen.EnableRelocation(7, std::numeric_limits<double>::infinity()) &&
        !kitchen.EnableRelocation(7, 0.0) && !kitchen.EnableRelocation(99, 2.0) &&
        kitchen.EnableRelocation(7, 2.0) && !kitchen.EnableRelocation(7, 1.0),
        "a station gets a single positive finite relocation interval");
    Require(!kitchen.BeginRelocation(7) && !kitchen.BeginRelocation(9),
        "relocation starts only for an enabled station when due");
    const auto meat = kitchen.TryInteract({0, 1, kNoFoodItem});
    const auto lettuce = kitchen.TryInteract({1, kLettuceSupply, kNoFoodItem});
    Require(kitchen.TryInteract({0, 7, meat.heldItem}).status == InteractionStatus::StartedHeating,
        "moving stove starts with an ingredient");
    kitchen.Advance(orders.Advance(1.0));
    Require(orders.Pause(), "pause a moving-station round");
    kitchen.Advance(orders.Advance(10.0));
    Require(!kitchen.BeginRelocation(7), "paused time does not reach the relocation threshold");
    Require(orders.Resume(), "resume moving-station round");
    kitchen.Advance(orders.Advance(1.0));
    StationSnapshot stove{};
    Require(kitchen.ReadStation(7, stove) && stove.relocation == RelocationStage::Due &&
        stove.item == meat.heldItem && stove.processing == ProcessingStage::Heating &&
        stove.progress == 2.0 / 3.0, "due station retains cooking progress");
    Require(kitchen.BeginRelocation(7) && !kitchen.BeginRelocation(7),
        "only one relocation may be in progress");
    const auto rejected = kitchen.TryInteract({1, 7, lettuce.heldItem});
    Require(!rejected.Accepted() && rejected.status == InteractionStatus::StationMoving &&
        rejected.heldItem == lettuce.heldItem && kitchen.ReadStation(7, stove) &&
        stove.relocation == RelocationStage::Moving, "moving station preserves player hands");
    Require(kitchen.FinishRelocation(7, false) && kitchen.ReadStation(7, stove) &&
        stove.relocation == RelocationStage::Due && stove.item == meat.heldItem &&
        kitchen.BeginRelocation(7) && kitchen.FinishRelocation(7, true) &&
        kitchen.ReadStation(7, stove) && stove.relocation == RelocationStage::Waiting &&
        stove.progress == 2.0 / 3.0, "a failed move stays due and a successful move rearms it");
    kitchen.Advance(orders.Advance(1.0));
    const auto ready = kitchen.TryInteract({0, 7, kNoFoodItem});
    Require(ready.status == InteractionStatus::Taken && ready.heldItem == meat.heldItem,
        "the same food can be taken after its stove moves and finishes cooking");
    const auto* cooked = kitchen.GetIngredient(ready.heldItem);
    Require(cooked && cooked->contributions.processing.size() == 1 &&
        cooked->contributions.processing.front().playerIndex == 0,
        "relocation preserves the original player's heating credit");
    kitchen.Advance(orders.Advance(1.0));
    Require(kitchen.BeginRelocation(7), "the next interval schedules another move");
    kitchen.Reset();
    Require(kitchen.ReadStation(7, stove) && stove.relocation == RelocationStage::Waiting &&
        stove.item == kNoFoodItem && !kitchen.FinishRelocation(7, true) &&
        !kitchen.BeginRelocation(7), "restart clears work in flight and resets its timer");
    kitchen.Advance(2.0);
    Require(kitchen.BeginRelocation(7), "restart retains the configured interval");
}

struct MenuIngredient {
    StationId supply;
    Ingredient ingredient;
    std::vector<Step> steps;
};

ItemId PrepareMenuIngredient(FoodStations& kitchen, unsigned player,
                             const MenuIngredient& ingredient) {
    if (ingredient.steps.front() != Step::Chop) {
        const auto result = kitchen.TryInteract({player, ingredient.supply, kNoFoodItem});
        Require(result.status == InteractionStatus::Supplied, "menu supply has the requested food");
        return result.heldItem;
    }
    return ChopFromSupply(kitchen, player, ingredient.supply);
}

void CheckMenuDish(FoodStations& kitchen, const std::vector<MenuIngredient>& ingredients) {
    // 逐份按菜谱加工，验证合盘后仍能读出各自的加工顺序和归属。
    kitchen.Reset();
    for (std::size_t i = 0; i < ingredients.size(); ++i) {
        const auto player = static_cast<unsigned>(i % 2);
        const auto& ingredient = ingredients[i];
        auto item = PrepareMenuIngredient(kitchen, player, ingredient);
        const auto lastStep = ingredient.steps.back();
        if (lastStep == Step::Heat || lastStep == Step::Steam) {
            const auto station = lastStep == Step::Heat ? 7 : kSteamer;
            const auto started = lastStep == Step::Heat ? InteractionStatus::StartedHeating
                                                       : InteractionStatus::StartedSteaming;
            Require(kitchen.TryInteract({player, station, item}).status == started,
                "menu ingredient starts the specified thermal step");
            kitchen.Advance(lastStep == Step::Heat ? 3.0 : 4.0);
            const auto finished = kitchen.TryInteract({player, station, kNoFoodItem});
            Require(finished.status == InteractionStatus::Taken && finished.heldItem == item,
                "the same ingredient comes out prepared");
        }
        Require(kitchen.TryInteract({player, 9, item}).status == InteractionStatus::Plated,
            "each prepared ingredient enters the shared plate");
        Require(kitchen.TryInteract({player, 9, item}).status == InteractionStatus::InvalidHand,
            "the consumed ingredient cannot be added again");
    }
    const auto picked = kitchen.TryInteract({0, 9, kNoFoodItem});
    const auto* plate = kitchen.GetPlate(picked.heldItem);
    Require(plate && plate->size() == ingredients.size(),
        "each portion is added to the shared plate exactly once");
    for (std::size_t i = 0; i < ingredients.size(); ++i) {
        const auto& food = plate->at(i);
        const auto& expected = ingredients[i];
        const auto player = static_cast<int>(i % 2);
        Require(food.ingredient == expected.ingredient && food.state == IngredientState::Prepared &&
            food.steps == expected.steps && food.contributions.suppliedBy == player &&
            food.contributions.processing.size() == expected.steps.size() &&
            food.contributions.platedBy == player,
            "each portion keeps its own supply, processing and first plating credit");
        for (std::size_t j = 0; j < expected.steps.size(); ++j) {
            Require(food.contributions.processing[j].step == expected.steps[j] &&
                food.contributions.processing[j].playerIndex == i % 2,
                "each completed step belongs to its actual player");
        }
    }
}

void CheckContributionHandoff(FoodStations& kitchen) {
    // P1 取料并装盘，P2 切配并启动蒸制，取熟食和端盘不改变加工归属。
    kitchen.Reset();
    const auto supplied = kitchen.TryInteract({0, 2, kNoFoodItem});
    const auto item = supplied.heldItem;
    Require(supplied.Accepted() &&
        kitchen.GetIngredient(item)->contributions.platedBy == kNoContributor &&
        kitchen.TryInteract({0, kCuttingBoard, item}).status == InteractionStatus::PlacedForChopping &&
        kitchen.TryInteract({1, kCuttingBoard, kNoFoodItem}).status == InteractionStatus::Chopped &&
        kitchen.TryInteract({1, kCuttingBoard, kNoFoodItem}).heldItem == item,
        "P1 supplies and places the eggplant while P2 does the chopping");
    Require(kitchen.TryInteract({1, kSteamer, item}).status == InteractionStatus::StartedSteaming &&
        kitchen.TryInteract({0, kSteamer, kNoFoodItem}).status == InteractionStatus::StillSteaming &&
        kitchen.GetIngredient(item)->contributions.processing.size() == 1,
        "steam credit is pending while an early pickup is rejected");
    kitchen.Advance(4.0);
    Require(kitchen.TryInteract({0, kSteamer, kNoFoodItem}).heldItem == item &&
        kitchen.TryInteract({1, kSteamer, kNoFoodItem}).status == InteractionStatus::StationEmpty &&
        kitchen.TryInteract({0, 9, item}).status == InteractionStatus::Plated,
        "P1 takes the finished item and the second pickup cannot duplicate it");
    const auto picked = kitchen.TryInteract({1, 9, kNoFoodItem});
    const auto plateId = picked.heldItem;
    const auto* plate = kitchen.GetPlate(plateId);
    Require(plate && plate->size() == 1 &&
        plate->front().contributions.suppliedBy == 0 &&
        plate->front().contributions.processing.size() == 2 &&
        plate->front().contributions.processing[0].playerIndex == 1 &&
        plate->front().contributions.processing[1].playerIndex == 1 &&
        plate->front().contributions.platedBy == 0,
        "the supply, actual chop, steam starter and assembler keep separate ownership");
    Require(kitchen.TryInteract({1, 9, plateId}).status == InteractionStatus::PlatePlaced &&
        kitchen.TryInteract({1, 9, kNoFoodItem}).heldItem == plateId &&
        kitchen.GetPlate(plateId)->front().contributions.platedBy == 0,
        "returning and taking the plate does not claim the assembly credit");
    Require(kitchen.TryInteract({1, kWasteBin, plateId}).status == InteractionStatus::Discarded &&
        !kitchen.GetPlate(plateId) &&
        !kitchen.ConsumeServedPlate(1, plateId),
        "discarded plate and contributions are no longer available for delivery");
}

} // namespace

int main() {
    FoodStations kitchen;
    OrderFlow orders;
    Require(kitchen.AddMenuSupplyStation(1) && kitchen.AddMenuSupplyStation(5) &&
        kitchen.AddMenuSupplyStation(11) &&
        kitchen.AddStation(kTomatoSupply, StationKind::Supply, Ingredient::Eggplant) &&
        kitchen.AddStation(kLettuceSupply, StationKind::Supply, Ingredient::Lettuce) &&
        kitchen.AddStation(kCuttingBoard, StationKind::CuttingBoard) &&
        kitchen.AddStation(kSteamer, StationKind::Steamer) &&
        kitchen.AddStation(kWasteBin, StationKind::WasteBin) &&
        kitchen.AddStation(7, StationKind::Stove) &&
        kitchen.AddStation(9, StationKind::Plating) &&
        !kitchen.AddStation(7, StationKind::Plating) &&
        !kitchen.AddStation(0, StationKind::Stove),
        "station IDs must be positive and unique");
    Require(orders.Start({60.0, 20, {{"honey-ribs", 25.0}}}), "start a honey-ribs order");
    CheckCookingAndDelivery(kitchen, orders);
    CheckBurnAndReset(kitchen, orders);
    kitchen.Reset();
    CheckSharedCuttingBoard(kitchen);
    kitchen.Reset();
    Require(orders.Start({60.0, 55, {{"garlic-eggplant", 25.0}, {"century-cucumber", 25.0}}}),
        "start chopped and sequentially processed orders");
    CheckRoastedTomato(kitchen, orders);
    kitchen.Reset();
    CheckSaladAndPlateTransfer(kitchen, orders);
    Require(orders.GetHud().score == 55, "C records both correct stage-two dishes");
    kitchen.Reset();
    CheckSteamingAndMixedPlate(kitchen, orders);
    kitchen.Reset();
    CheckRelocation(kitchen, orders);

    // 使用正式供料编号分别覆盖五道菜和双人接手同一份食材的场景。
    FoodStations menu;
    Require(menu.AddMenuSupplyStation(1) && menu.AddMenuSupplyStation(2) &&
        menu.AddMenuSupplyStation(3) && menu.AddMenuSupplyStation(5) &&
        menu.AddMenuSupplyStation(11) && !menu.AddMenuSupplyStation(4) &&
        !menu.AddMenuSupplyStation(11) && menu.AddStation(kCuttingBoard, StationKind::CuttingBoard) &&
        menu.AddStation(kSteamer, StationKind::Steamer) && menu.AddStation(7, StationKind::Stove) &&
        menu.AddStation(kWasteBin, StationKind::WasteBin) && menu.AddStation(9, StationKind::Plating),
        "register all five menu supplies without claiming another station's ID");
    CheckMenuDish(menu, {{1, Ingredient::Ribs, {Step::Heat}}});
    CheckMenuDish(menu, {{2, Ingredient::Eggplant, {Step::Chop, Step::Heat}}});
    CheckMenuDish(menu, {{3, Ingredient::Kabocha, {Step::Chop, Step::Steam}}});
    CheckMenuDish(menu, {{2, Ingredient::Eggplant, {Step::Chop, Step::Steam}},
                         {1, Ingredient::Ribs, {Step::Steam}}});
    CheckMenuDish(menu, {{5, Ingredient::CenturyEgg, {Step::Chop}},
                         {11, Ingredient::Cucumber, {Step::Chop}}});
    CheckContributionHandoff(menu);
}
