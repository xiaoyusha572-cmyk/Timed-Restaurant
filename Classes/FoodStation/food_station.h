#pragma once

#include <array>
#include <unordered_map>

#include "OrderFlow/order_flow.h"

namespace kitchen {

using StationId = int;
using ItemId = int;

// 供料点编号对应的原料
bool MenuSupplyIngredient(StationId id, Ingredient& ingredient);

constexpr ItemId kNoFoodItem = 0;

enum class StationKind { Supply, Stove, Plating, CuttingBoard, Steamer, WasteBin };
// 工位处理一次操作后可能返回的结果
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

// 放料提示和实际操作共用同一套判断
InteractionStatus TimedLoadStatus(StationKind kind, const PlateIngredient& food);

enum class ProcessingStage { Idle, AwaitingChop, Heating, Ready, Burned, Steaming };
enum class RelocationStage { Fixed, Waiting, Due, Moving };

// 界面显示的工位状态
struct StationSnapshot {
    StationKind kind;
    ItemId item;
    ProcessingStage processing;
    double progress;  // 加工进度，范围为 0 到 1
    RelocationStage relocation;
    Ingredient supplied;
    bool burnWarning;
};

struct InteractionRequest {
    unsigned playerIndex;  // 一号玩家对应 0，二号玩家对应 1
    StationId station;
    // 空手时传入 kNoFoodItem
    ItemId heldItem;
};

struct InteractionResult {
    InteractionStatus status;
    ItemId heldItem;

    // 操作成功后才更新玩家手中的物品
    bool Accepted() const noexcept;
};

// 工位保存物品的实际内容，玩家只需记住物品编号
class FoodStations {
public:
    bool AddStation(StationId id, StationKind kind,
                    Ingredient supplied = Ingredient::Meat);
    bool AddMenuSupply(StationId id);

    // 工位负责计时，地图负责判断能不能移动
    bool EnableRelocation(StationId id, double intervalSeconds);
    bool BeginRelocation(StationId id);
    // 移动受阻时保留到期状态，下一帧再试
    bool FinishRelocation(StationId id, bool moved);

    InteractionResult TryInteract(const InteractionRequest& request);
    // 暂停时传入零秒
    void Advance(double effectiveSeconds);
    // 重开时清空食材，保留注册过的工位
    void Reset();

    // 工位不存在时保留原来的查询结果
    bool ReadStation(StationId id, StationSnapshot& snapshot) const;
    // 物品被消耗后，原来的指针就不能再用
    const PlateIngredient* GetIngredient(ItemId id) const;

    // 出餐前先读盘里的贡献记录，匹配成功后再收盘
    const Plate* GetPlate(ItemId id) const;
    bool ConsumePlate(unsigned playerIndex, ItemId id);

private:
    struct Item {
        bool isPlate;
        // 散装食材只有一份，餐盘可以装多份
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
        // 启动这次加工的玩家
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

}
