#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace kitchen {

enum class Ingredient { Meat, Tomato, Lettuce, Ribs, Eggplant, Kabocha, CenturyEgg, Cucumber };
enum class Step { Chop, Heat, Steam };
enum class IngredientState { Raw, Prepared, Burned };

constexpr int kNoContributor = -1;

// 每完成一步就记下是谁做的
struct StepContribution {
    Step step;
    unsigned playerIndex;
};

// 换人接手后，之前的贡献仍然跟着这份食材
struct IngredientContributions {
    int suppliedBy = kNoContributor;
    std::vector<StepContribution> processing;
    int platedBy = kNoContributor;  // 第一次把这份食材装盘的玩家
};

// 餐盘里的每份食材都保留自己的加工记录
struct PlateIngredient {
    PlateIngredient() = default;
    PlateIngredient(Ingredient type, IngredientState condition, std::vector<Step> processing = {})
        : ingredient(type), state(condition), steps(std::move(processing)) {}

    Ingredient ingredient = Ingredient::Meat;
    IngredientState state = IngredientState::Raw;
    std::vector<Step> steps;  // 实际的加工顺序
    IngredientContributions contributions;
};

using Plate = std::vector<PlateIngredient>;
using OrderId = std::size_t;

// 菜谱的每个步骤都有对应的分值
struct IngredientRequirement {
    Ingredient ingredient;
    std::vector<Step> steps;
    std::vector<int> stepPoints;
};

constexpr int kPlatingPoints = 4;
constexpr int kServingPoints = 2;
// 单人和双人共用这三个星级分数
constexpr int kStarScores[] = {75, 105, 130};
inline int RoundStars(int score) {
    return score >= kStarScores[2] ? 3 : score >= kStarScores[1] ? 2 : score >= kStarScores[0] ? 1 : 0;
}

using PlayerPoints = std::array<int, 2>;

// 一道菜需要哪些食材，做完能得多少分，都由菜谱决定
struct Recipe {
    std::string id;
    std::string name;
    std::vector<IngredientRequirement> ingredients;
    int points;
    double minimumSeconds;  // 补单时参考的预计用时，单位是秒
};

const std::vector<Recipe>& Recipes();
const Recipe* FindRecipe(const std::string& id);
const Recipe* RecipeFor(const Plate& plate);
// 缺料提示只说明还差什么，出餐时仍要核对订单
struct PlateGuide {
    const Recipe* recipe;
    const IngredientRequirement* missing;
};
PlateGuide InspectPlate(const Plate& plate);
const char* IngredientName(Ingredient ingredient);
const char* StepName(Step step);
std::string CookingSteps(const IngredientRequirement& part);
const char* PlatingHint(const Recipe& recipe);

struct OrderSeed {
    std::string recipeId;
    double timeLimit;  // 订单出现后还能做多少秒
};

struct ScheduledOrder {
    double opensAtSeconds;  // 开局多少秒后出现
    OrderSeed order;
};

struct RoundConfig {
    double timeLimit;  // 本局一共能玩多少秒
    int targetScore;
    std::vector<OrderSeed> orders;
    std::vector<ScheduledOrder> scheduledOrders;  // 按预定时间发出的订单
    std::vector<OrderSeed> refillOrders;  // 有空位时轮换补单的菜谱
};

// 已超时和打烊时关闭的订单分开统计
enum class OrderStatus { Active, Served, Expired, Closed };
enum class RoundStatus { Ready, Running, Paused, Finished };
enum class ScoringMode { Standard, Streak };
enum class DeliveryStatus {
    None,
    Served,
    RoundInactive,
    Burned,
    InvalidRecipe,
    OrderExpired,
    NoActiveOrder,
    PlateUnavailable
};

// 记录这一次出餐的结果
struct DeliveryResult {
    DeliveryStatus status;
    OrderId orderId;  // 交付失败时为零
    int points;  // 这道菜的基础分，不含连单奖
    int bonus;
    PlayerPoints playerPoints;
};

// 定时关卡最多同时有四单，正式关卡保持三单
constexpr std::size_t kMaxOrders = 4;
constexpr std::size_t kCounterSlots = 3;
struct HudOrder {
    OrderId id;
    Recipe recipe;
    double remainingSeconds;
    OrderStatus status;
    double timeLimit;
};

// 界面读取这份数据，不直接修改局内订单
struct HudSnapshot {
    RoundStatus status;
    double remainingSeconds;
    long long score;
    int targetScore;
    bool targetReached;
    std::vector<HudOrder> orders;
    DeliveryResult lastDelivery;
    unsigned streak;
    unsigned bestStreak;
    double streakSeconds;
    int bonusTotal;
    PlayerPoints playerPoints;
};

// 一局共用一份订单和得分记录
class OrderFlow {
public:
    // 开局设置有误时保留当前这一局
    bool Start(const RoundConfig& config, ScoringMode mode = ScoringMode::Standard);
    bool Pause();
    bool Resume();
    bool Restart();

    // 返回本帧实际经过的游戏时间
    double Advance(double elapsedSeconds);

    // 新订单会拿到本局唯一的编号，添加失败时返回零
    OrderId AddOrder(const OrderSeed& seed);

    // 测试时默认由一号玩家出餐
    DeliveryResult SubmitPlate(const Plate& plate);
    // 找到有效订单后才尝试收盘
    // 只有收盘成功才记分
    DeliveryResult SubmitPlate(const Plate& plate, const std::function<bool()>& consume,
                               unsigned server = 0);

    RoundStatus Status() const { return status_; }
    HudSnapshot GetHud() const;

private:
    struct Order {
        OrderId id;
        const Recipe* recipe;
        double expiresAt;  // 从开局算起的截止时刻
        OrderStatus status;
        double timeLimit;
        double servedAt = 0;
    };

    void OpenDueOrders();
    std::size_t ActiveCount() const;
    void ClearStreak();
    DeliveryResult RecordDelivery(DeliveryStatus status, OrderId id = 0,
                                  int points = 0, int bonus = 0);

    RoundConfig config_{};
    RoundStatus status_ = RoundStatus::Ready;
    double elapsedSeconds_ = 0.0;
    double clockError_ = 0.0;  // 上一次累加时间时的舍入误差
    std::size_t nextScheduledOrder_ = 0;
    std::size_t nextRefill_ = 0;
    long long score_ = 0;
    std::vector<Order> orders_;
    DeliveryResult lastDelivery_{DeliveryStatus::None, 0, 0, 0};
    ScoringMode scoringMode_ = ScoringMode::Standard;
    unsigned streak_ = 0;
    unsigned bestStreak_ = 0;
    double streakSeconds_ = 0;
    int bonusTotal_ = 0;
    PlayerPoints playerPoints_{};
};

}
