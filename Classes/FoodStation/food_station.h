#pragma once

#include <array>
#include <unordered_map>

#include "OrderFlow/order_flow.h"

namespace kitchen {

using StationId = int;
using ItemId = int;

bool MenuSupplyIngredient(StationId id, Ingredient& ingredient);

constexpr ItemId kNoFoodItem = 0;

enum class StationKind { Supply, Stove, Plating, CuttingBoard, Steamer, WasteBin };
enum class InteractionStatus {
    Supplied,
    StartedHeating,
    Taken,
    Plated,
    Discarded,
    UnknownStation,
    InvalidHand,
    HandOccupied,
    StationEmpty,
    StationOccupied,
    StillHeating,
    InvalidItem,
    PlacedForChopping,
    Chopped,
    PlatePlaced,
    StartedSteaming,
    StillSteaming,
    StationMoving,
    NeedsChopping,
    TakenBurned,
    IngredientPlaced,
    ReturnedToSupply
};

// 工位判定和操作提示共用加工前置条件。
InteractionStatus TimedLoadStatus(StationKind kind, const PlateIngredient& food);

enum class ProcessingStage { Idle, AwaitingChop, Heating, Ready, Burned, Steaming };
enum class RelocationStage { Fixed, Waiting, Due, Moving };

struct StationSnapshot {
    StationKind kind;
    ItemId item;
    ProcessingStage processing;
    double progress; // 当前加工进度，范围为 0 到 1。
    RelocationStage relocation;
    Ingredient supplied;
    bool burnWarning;
};

struct InteractionRequest {
    unsigned playerIndex; // A 的 Player::One / Two 分别对应 0 / 1。
    StationId station;
    // 发起操作时的持物，空手传 kNoFoodItem。
    ItemId heldItem;
};

struct InteractionResult {
    InteractionStatus status;
    ItemId heldItem;

    // A 只在操作被接受时更新角色手持槽。
    bool Accepted() const noexcept;
};

// B 管理物品的实际内容。A 用返回的物品编号同步角色手持槽。
class FoodStations {
public:
    bool AddStation(StationId id, StationKind kind,
                    Ingredient supplied = Ingredient::Meat);
    bool AddMenuSupplyStation(StationId id);

    // A 负责地图坐标与碰撞校验。B 按有效局内时间发起移位。
    bool EnableRelocation(StationId id, double intervalSeconds);
    bool BeginRelocation(StationId id);
    // 地图拒绝移位时保留到期状态，等待下次尝试。
    bool FinishRelocation(StationId id, bool moved);

    InteractionResult TryInteract(const InteractionRequest& request);
    // 使用 C 的 Advance 返回值，暂停时传入 0。
    void Advance(double effectiveSeconds);
    // 清空本局物品和工位进度，保留地图注册的工位。
    void Reset();

    // 查询交互和显示所需的状态。工位不存在时保留 snapshot 的原值。
    bool ReadStation(StationId id, StationSnapshot& snapshot) const;
    // 查询当前食材，物品被消耗或重置后返回的指针失效。
    const PlateIngredient* GetIngredient(ItemId id) const;

    // C 从餐盘内每份食材读取加工和入盘归属，只有出餐成功才消耗餐盘。
    const Plate* GetPlate(ItemId id) const;
    bool ConsumeServedPlate(unsigned playerIndex, ItemId id);

private:
    struct Item {
        bool isPlate;
        // 散装食材只有一份，餐盘保存每份食材的独立记录。
        Plate contents;
    };

    struct Station {
        StationKind kind;
        Ingredient supplied;
        ItemId item;
        double elapsed;
        double relocationInterval;
        double relocationRemaining;
        bool moving;
        // 最近一次成功启动当前计时加工的玩家。
        unsigned processingPlayer;
    };

    ItemId CreateItem(bool isPlate, Plate contents);
    InteractionStatus UseCuttingBoard(Station& station, ItemId& hand, unsigned player);
    InteractionStatus UseTimedStation(Station& station, ItemId& hand, unsigned player);
    InteractionStatus UsePlating(Station& station, ItemId& hand, unsigned player);

    std::unordered_map<StationId, Station> stations_;
    std::unordered_map<ItemId, Item> items_;
    std::array<ItemId, 2> hands_{};
    unsigned nextItem_ = 1;
};

} // namespace kitchen
