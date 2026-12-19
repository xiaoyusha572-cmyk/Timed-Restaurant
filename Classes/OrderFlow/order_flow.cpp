#include "order_flow.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace kitchen {

// 每道菜按食材和加工顺序来认，蒸过的番茄和烤过的番茄分开算。
const std::vector<Recipe>& Recipes() {
    static const std::vector<Recipe> recipes = {
        {"grilled-meat", "烤肉", {{Ingredient::Meat, {Step::Heat}}}, 20},
        {"garden-salad", "蔬菜沙拉", {
            {Ingredient::Tomato, {Step::Chop}},
            {Ingredient::Lettuce, {Step::Chop}}
        }, 30},
        {"roasted-tomato", "烤番茄", {
            {Ingredient::Tomato, {Step::Chop, Step::Heat}}
        }, 25},
        {"steamed-tomato", "蒸番茄", {
            {Ingredient::Tomato, {Step::Chop, Step::Steam}}
        }, 25}
    };
    return recipes;
}

const char* IngredientName(Ingredient ingredient) {
    switch (ingredient) {
    case Ingredient::Meat: return "Meat";
    case Ingredient::Tomato: return "Tomato";
    case Ingredient::Lettuce: return "Lettuce";
    case Ingredient::Ribs: return "排骨";
    case Ingredient::Eggplant: return "茄子";
    case Ingredient::Kabocha: return "贝贝南瓜";
    case Ingredient::CenturyEgg: return "皮蛋";
    case Ingredient::Cucumber: return "黄瓜";
    }
    return "Unknown ingredient";
}

const char* StepName(Step step) {
    switch (step) {
    case Step::Chop: return "Chop";
    case Step::Heat: return "Heat";
    case Step::Steam: return "Steam";
    }
    return "Unknown step";
}

const Recipe* FindRecipe(const std::string& id) {
    const auto& recipes = Recipes();
    const auto found = std::find_if(recipes.begin(), recipes.end(),
        [&id](const Recipe& recipe) { return recipe.id == id; });
    return found == recipes.end() ? nullptr : &*found;
}

namespace {

constexpr double kStreakWindowSeconds = 20.0;

bool IsPositiveDuration(double seconds) {
    return std::isfinite(seconds) && seconds > 0.0;
}

// 对照菜谱检查食材、加工状态和步骤顺序。切了再加热和加热后再切是两种做法。
bool MatchesIngredient(const PlateIngredient& item,
                       const IngredientRequirement& requirement) {
    const auto expectedState = requirement.steps.empty()
        ? IngredientState::Raw : IngredientState::Prepared;
    return item.ingredient == requirement.ingredient &&
           item.state == expectedState && item.steps == requirement.steps;
}

bool MatchesRecipe(const Plate& plate, const Recipe& recipe) {
    if (plate.size() != recipe.ingredients.size()) {
        return false;
    }

    // 食材摆放顺序随意，每份食材只拿来匹配一次。
    std::vector<bool> used(plate.size(), false);
    for (const auto& requirement : recipe.ingredients) {
        std::size_t index = 0;
        while (index < plate.size() &&
               (used[index] || !MatchesIngredient(plate[index], requirement))) {
            ++index;
        }
        if (index == plate.size()) {
            return false;
        }
        used[index] = true;
    }
    return true;
}

} // namespace

const Recipe* RecognizeRecipe(const Plate& plate) {
    const auto& recipes = Recipes();
    const auto found = std::find_if(recipes.begin(), recipes.end(),
        [&plate](const Recipe& recipe) { return MatchesRecipe(plate, recipe); });
    return found == recipes.end() ? nullptr : &*found;
}

// 开局前检查设置和整局的订单，全部有效才开始新的一局。
bool OrderFlow::Start(const RoundConfig& config, ScoringMode mode) {
    if (!IsPositiveDuration(config.timeLimit) || config.targetScore < 0) {
        return false;
    }

    std::vector<Order> initialOrders;
    initialOrders.reserve(config.orders.size());
    for (const auto& seed : config.orders) {
        const auto* recipe = FindRecipe(seed.recipeId);
        if (!recipe || !IsPositiveDuration(seed.timeLimit)) {
            return false;
        }
        initialOrders.push_back({initialOrders.size() + 1, recipe, seed.timeLimit,
                                 OrderStatus::Active});
    }

    double previousOpen = 0.0;
    for (const auto& scheduled : config.scheduledOrders) {
        if (!IsPositiveDuration(scheduled.opensAtSeconds) ||
            scheduled.opensAtSeconds < previousOpen ||
            scheduled.opensAtSeconds >= config.timeLimit ||
            !FindRecipe(scheduled.order.recipeId) ||
            !IsPositiveDuration(scheduled.order.timeLimit)) {
            return false;
        }
        previousOpen = scheduled.opensAtSeconds;
    }

    auto nextConfig = config;
    config_ = std::move(nextConfig);
    orders_ = std::move(initialOrders);
    status_ = RoundStatus::Running;
    elapsedSeconds_ = 0.0;
    nextScheduledOrder_ = 0;
    score_ = 0;
    lastDelivery_ = {DeliveryStatus::None, 0, 0, 0};
    scoringMode_ = mode;
    ClearStreak();
    bestStreak_ = 0;
    bonusTotal_ = 0;
    return true;
}

bool OrderFlow::Pause() {
    if (status_ != RoundStatus::Running) {
        return false;
    }
    status_ = RoundStatus::Paused;
    return true;
}

bool OrderFlow::Resume() {
    if (status_ != RoundStatus::Paused) {
        return false;
    }
    status_ = RoundStatus::Running;
    return true;
}

// 用最初的设置重开，计时、分数和订单一起重置。
bool OrderFlow::Restart() {
    return status_ != RoundStatus::Ready && Start(config_, scoringMode_);
}

void OrderFlow::ClearStreak() {
    streak_ = 0;
    streakSeconds_ = 0;
}

// 每帧推进关卡时间和各张订单的时间，暂停时返回 0 秒。
double OrderFlow::Advance(double elapsedSeconds) {
    if (status_ != RoundStatus::Running || !IsPositiveDuration(elapsedSeconds)) {
        return 0.0;
    }

    // 如果这一帧跨过结束时间，只计算到本局结束为止。
    const double appliedSeconds =
        std::min(elapsedSeconds, config_.timeLimit - elapsedSeconds_);
    elapsedSeconds_ = std::min(config_.timeLimit, elapsedSeconds_ + appliedSeconds);
    const bool roundFinished = elapsedSeconds_ == config_.timeLimit;
    // 连单也只看游戏实际走过的时间。暂停多久都不会扣掉奖励时间。
    if (streak_ > 0) {
        streakSeconds_ -= appliedSeconds;
        if (streakSeconds_ <= 0 || roundFinished) ClearStreak();
    }
    for (auto& order : orders_) {
        if (order.status == OrderStatus::Active) {
            AgeOrder(order, appliedSeconds, roundFinished);
        }
    }

    while (nextScheduledOrder_ < config_.scheduledOrders.size()) {
        const auto& scheduled = config_.scheduledOrders[nextScheduledOrder_];
        if (scheduled.opensAtSeconds > elapsedSeconds_) {
            break;
        }
        Order order{orders_.size() + 1, FindRecipe(scheduled.order.recipeId),
                    scheduled.order.timeLimit, OrderStatus::Active};
        // 帧间跨过生成时刻时，新订单只扣掉生成后经过的时间。
        AgeOrder(order, elapsedSeconds_ - scheduled.opensAtSeconds, roundFinished);
        orders_.push_back(order);
        ++nextScheduledOrder_;
    }

    if (roundFinished) {
        status_ = RoundStatus::Finished;
    }
    return appliedSeconds;
}

void OrderFlow::AgeOrder(Order& order, double seconds, bool roundFinished) {
    order.remainingSeconds = std::max(0.0, order.remainingSeconds - seconds);
    // 订单时间先用完算超时，关卡先结束就关闭订单。
    if (order.remainingSeconds == 0.0) {
        order.status = OrderStatus::Expired;
        ClearStreak();
    } else if (roundFinished) {
        order.status = OrderStatus::Closed;
    }
}

// 局中新增的订单，从加入时开始单独倒计时。
OrderId OrderFlow::AddOrder(const OrderSeed& seed) {
    if (status_ != RoundStatus::Running || !IsPositiveDuration(seed.timeLimit)) {
        return 0;
    }
    const auto* recipe = FindRecipe(seed.recipeId);
    if (!recipe) {
        return 0;
    }
    const OrderId id = orders_.size() + 1;
    orders_.push_back({id, recipe, seed.timeLimit, OrderStatus::Active});
    return id;
}

// 出餐时先检查这一盘是什么菜，再找一张还能交付的订单。
DeliveryResult OrderFlow::SubmitPlate(const Plate& plate) {
    return SubmitPlate(plate, [] { return true; });
}

DeliveryResult OrderFlow::SubmitPlate(const Plate& plate, const std::function<bool()>& consume) {
    if (status_ != RoundStatus::Running) {
        return RecordDelivery(DeliveryStatus::RoundInactive);
    }
    const bool burned = std::any_of(plate.begin(), plate.end(),
        [](const PlateIngredient& item) { return item.state == IngredientState::Burned; });
    if (burned) {
        return RecordDelivery(DeliveryStatus::Burned);
    }
    const auto* recipe = RecognizeRecipe(plate);
    if (!recipe) {
        return RecordDelivery(DeliveryStatus::InvalidRecipe);
    }

    Order* matchingOrder = nullptr;
    bool expired = false;
    for (auto& order : orders_) {
        if (order.recipe != recipe) {
            continue;
        }
        if (order.status == OrderStatus::Expired) {
            expired = true;
        }
        // 同一道菜先交最早到期的单，时间相同就选先来的单。
        if (order.status == OrderStatus::Active &&
            (!matchingOrder || order.remainingSeconds < matchingOrder->remainingSeconds)) {
            matchingOrder = &order;
        }
    }

    if (!matchingOrder) {
        return RecordDelivery(expired ? DeliveryStatus::OrderExpired
                                      : DeliveryStatus::NoActiveOrder);
    }
    if (!consume || !consume()) {
        return RecordDelivery(DeliveryStatus::PlateUnavailable);
    }
    matchingOrder->status = OrderStatus::Served;
    int bonus = 0;
    if (scoringMode_ == ScoringMode::Streak) {
        // 两名玩家共用一次连单。第二份多 5 分，第三份起每份多 10 分。
        ++streak_;
        bestStreak_ = std::max(bestStreak_, streak_);
        streakSeconds_ = kStreakWindowSeconds;
        if (streak_ == 2) bonus = 5;
        if (streak_ >= 3) bonus = 10;
        bonusTotal_ += bonus;
    }
    score_ += recipe->points + bonus;
    return RecordDelivery(DeliveryStatus::Served, matchingOrder->id, recipe->points, bonus);
}

// 把界面要显示的时间、分数、订单和出餐提示放在一起。
HudSnapshot OrderFlow::GetHud() const {
    const bool targetReached = status_ != RoundStatus::Ready && score_ >= config_.targetScore;
    HudSnapshot snapshot{status_, config_.timeLimit - elapsedSeconds_, score_, config_.targetScore,
                         targetReached, {}, lastDelivery_, streak_, bestStreak_,
                         streakSeconds_, bonusTotal_};
    snapshot.orders.reserve(orders_.size());
    for (const auto& order : orders_) {
        snapshot.orders.push_back({order.id, *order.recipe, order.remainingSeconds, order.status});
    }
    return snapshot;
}

DeliveryResult OrderFlow::RecordDelivery(DeliveryStatus status, OrderId id, int points, int bonus) {
    if (status == DeliveryStatus::InvalidRecipe || status == DeliveryStatus::Burned ||
        status == DeliveryStatus::OrderExpired || status == DeliveryStatus::NoActiveOrder) {
        ClearStreak();
    }
    lastDelivery_ = {status, id, points, bonus};
    return lastDelivery_;
}

} // namespace kitchen

// 本地控制台演示，开一局并模拟交一盘烤肉。
#if defined(TIMED_RESTAURANT_STAGE1_DEMO)
#include <iostream>

int main() {
    using namespace kitchen;

    OrderFlow flow;
    if (!flow.Start({60.0, 20, {
        {"grilled-meat", 12.0}, {"garden-salad", 20.0}, {"roasted-tomato", 25.0}
    }})) {
        return 1;
    }

    flow.Advance(3.0);
    const auto hud = flow.GetHud();
    std::cout << "Round: " << hud.remainingSeconds << " s left, target "
              << hud.targetScore << " points\n";
    for (const auto& order : hud.orders) {
        std::cout << '#' << order.id << ' ' << order.recipe.name << " ("
                  << order.remainingSeconds << " s left)\n";
        for (const auto& requirement : order.recipe.ingredients) {
            std::cout << "  " << IngredientName(requirement.ingredient);
            for (const auto step : requirement.steps) {
                std::cout << " -> " << StepName(step);
            }
            std::cout << '\n';
        }
    }

    // 接入游戏后，这盘菜的数据由 B 的出餐工位传进来。
    const auto delivery = flow.SubmitPlate({{Ingredient::Meat, IngredientState::Prepared,
                                             {Step::Heat}}});
    if (delivery.status != DeliveryStatus::Served) {
        return 1;
    }
    std::cout << "Served #" << delivery.orderId << " for " << delivery.points
              << " points. Score: " << flow.GetHud().score << '\n';
    return 0;
}
#endif
