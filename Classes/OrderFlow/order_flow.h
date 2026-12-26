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
    std::vector<int> stepPoints;
};

constexpr int kPlatingPoints = 4;
constexpr int kServingPoints = 2;
// 150 秒正式关卡按实测的三、四、五单得分分档。
constexpr int kStarScores[] = {75, 105, 130};
inline int RoundStars(int score) {
    return score >= kStarScores[2] ? 3 : score >= kStarScores[1] ? 2 : score >= kStarScores[0] ? 1 : 0;
}

using PlayerPoints = std::array<int, 2>;

struct Recipe {
    std::string id;
    std::string name;
    std::vector<IngredientRequirement> ingredients;
    int points;
    double minimumSeconds;
};

const std::vector<Recipe>& Recipes();
const Recipe* FindRecipe(const std::string& id);
const Recipe* RecognizeRecipe(const Plate& plate);
// 只用来提示怎么补齐餐盘，能不能交单仍由 SubmitPlate 判断。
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
    double timeLimit; // 从订单出现开始算，单位是秒。
};

struct ScheduledOrder {
    double opensAtSeconds; // 从开局到这张订单出现的秒数。
    OrderSeed order;
};

struct RoundConfig {
    double timeLimit; // 整局时长，单位是秒。
    int targetScore;
    std::vector<OrderSeed> orders;
    std::vector<ScheduledOrder> scheduledOrders; // 按出现时间排列，同一时刻按配置顺序出现。
    std::vector<OrderSeed> refillOrders; // 正式地图按菜谱轮换补单，自定义定时关卡留空。
};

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

struct DeliveryResult {
    DeliveryStatus status;
    OrderId orderId; // 交付失败时为 0。
    int points; // 菜谱的基础分，连单奖励另外显示。
    int bonus;
    PlayerPoints playerPoints;
};

constexpr std::size_t kMaxOrders = 4;
constexpr std::size_t kCounterSlots = 3;
struct HudOrder {
    OrderId id;
    Recipe recipe;
    double remainingSeconds;
    OrderStatus status;
    double timeLimit;
};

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

// 游戏场景在主线程使用它，一局共用一个 OrderFlow。
class OrderFlow {
public:
    // 开局设置有误时，保留当前这一局。
    bool Start(const RoundConfig& config, ScoringMode mode = ScoringMode::Standard);
    bool Pause();
    bool Resume();
    bool Restart();

    // 每帧调一次，把实际经过的秒数传给角色和工位。
    double Advance(double elapsedSeconds);

    // 返回本局内唯一的订单号，添加失败时返回 0。
    OrderId AddOrder(const OrderSeed& seed);

    // 单元测试和控制台演示使用，默认由 P1 交付。
    DeliveryResult SubmitPlate(const Plate& plate);
    // 找到有效订单后执行回调。回调只操作餐盘，返回成功才结算订单和分数。
    DeliveryResult SubmitPlate(const Plate& plate, const std::function<bool()>& consume,
                               unsigned server = 0);

    RoundStatus Status() const { return status_; }
    HudSnapshot GetHud() const;

private:
    struct Order {
        OrderId id;
        const Recipe* recipe;
        double expiresAt;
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
    double clockError_ = 0.0;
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

} // namespace kitchen
