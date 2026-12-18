#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace kitchen {

enum class Ingredient { Meat, Tomato, Lettuce, Ribs, Eggplant, Kabocha, CenturyEgg, Cucumber };
enum class Step { Chop, Heat, Steam };
enum class IngredientState { Raw, Prepared, Burned };

constexpr int kNoContributor = -1;

struct StepContribution {
    Step step;
    unsigned playerIndex;
};

struct IngredientContributions {
    int suppliedBy = kNoContributor;
    std::vector<StepContribution> processing;
    int platedBy = kNoContributor; // 该份食材首次成功入盘的玩家。
};

struct PlateIngredient {
    PlateIngredient() = default;
    PlateIngredient(Ingredient type, IngredientState condition, std::vector<Step> processing = {})
        : ingredient(type), state(condition), steps(std::move(processing)) {}

    Ingredient ingredient = Ingredient::Meat;
    IngredientState state = IngredientState::Raw;
    std::vector<Step> steps; // 按实际加工的先后顺序记录。
    IngredientContributions contributions;
};

using Plate = std::vector<PlateIngredient>;
using OrderId = std::size_t;

struct IngredientRequirement {
    Ingredient ingredient;
    std::vector<Step> steps;
};

struct Recipe {
    std::string id;
    std::string name;
    std::vector<IngredientRequirement> ingredients;
    int points;
};

const std::vector<Recipe>& Recipes();
const char* IngredientName(Ingredient ingredient);
const char* StepName(Step step);

struct OrderSeed {
    std::string recipeId;
    double timeLimit; // 从订单出现开始算，单位是秒。
};

struct RoundConfig {
    double timeLimit; // 整局时长，单位是秒。
    int targetScore;
    std::vector<OrderSeed> orders;
};

enum class OrderStatus { Active, Served, Expired, Closed };
enum class RoundStatus { Ready, Running, Paused, Finished };
enum class DeliveryStatus {
    None,
    Served,
    RoundInactive,
    Burned,
    InvalidRecipe,
    OrderExpired,
    NoActiveOrder
};

struct DeliveryResult {
    DeliveryStatus status;
    OrderId orderId; // 交付失败时为 0。
    int points;
};

struct HudOrder {
    OrderId id;
    Recipe recipe;
    double remainingSeconds;
    OrderStatus status;
};

struct HudSnapshot {
    RoundStatus status;
    double remainingSeconds;
    long long score;
    int targetScore;
    bool targetReached;
    std::vector<HudOrder> orders;
    DeliveryResult lastDelivery;
};

// 游戏场景在主线程使用它，一局共用一个 OrderFlow。
class OrderFlow {
public:
    // 开局设置有误时，保留当前这一局。
    bool Start(const RoundConfig& config);
    bool Pause();
    bool Resume();
    bool Restart();

    // 每帧调一次，把实际经过的秒数传给角色和工位。
    double Advance(double elapsedSeconds);

    // 返回本局内唯一的订单号，添加失败时返回 0。
    OrderId AddOrder(const OrderSeed& seed);

    // 工位收到 Served 后，才把交出去的餐盘收走。
    DeliveryResult SubmitPlate(const Plate& plate);

    HudSnapshot GetHud() const;

private:
    struct Order {
        OrderId id;
        const Recipe* recipe;
        double remainingSeconds;
        OrderStatus status;
    };

    DeliveryResult RecordDelivery(DeliveryStatus status, OrderId id = 0,
                                  int points = 0);

    RoundConfig config_{};
    RoundStatus status_ = RoundStatus::Ready;
    double remainingSeconds_ = 0.0;
    long long score_ = 0;
    std::vector<Order> orders_;
    DeliveryResult lastDelivery_{DeliveryStatus::None, 0, 0};
};

} // namespace kitchen
