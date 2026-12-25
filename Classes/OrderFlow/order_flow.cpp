#include "order_flow.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace kitchen {

// id 同时作为成品图资源键。minimumSeconds 给收尾阶段预留加工、行走和装盘时间。
const std::vector<Recipe>& Recipes() {
    static const std::vector<Recipe> recipes = {
        {"honey-ribs", "蜜汁烤排骨", {
            {Ingredient::Ribs, {Step::Heat}, {14}}}, 20, 16},
        {"garlic-eggplant", "蒜蓉烤茄子", {
            {Ingredient::Eggplant, {Step::Chop, Step::Heat}, {8, 11}}}, 25, 20},
        {"steamed-kabocha", "清蒸贝贝南瓜", {
            {Ingredient::Kabocha, {Step::Chop, Step::Steam}, {8, 11}}}, 25, 22},
        {"eggplant-ribs", "蒜香茄子蒸排骨", {
            {Ingredient::Eggplant, {Step::Chop, Step::Steam}, {8, 11}},
            {Ingredient::Ribs, {Step::Steam}, {11}}}, 40, 40},
        {"century-cucumber", "皮蛋拌黄瓜", {
            {Ingredient::CenturyEgg, {Step::Chop}, {10}},
            {Ingredient::Cucumber, {Step::Chop}, {10}}}, 30, 25}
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
    case Step::Chop: return "切";
    case Step::Heat: return "烤";
    case Step::Steam: return "蒸";
    }
    return "Unknown step";
}

std::string CookingSteps(const IngredientRequirement& part) {
    std::string text = IngredientName(part.ingredient);
    for (auto step : part.steps) {
        text += " → ";
        text += StepName(step);
        if (step == Step::Heat) text += " 3 秒";
        if (step == Step::Steam) text += " 4 秒";
    }
    return text;
}

const char* PlatingHint(const Recipe& recipe) {
    return recipe.ingredients.size() > 1 ? "组合装盘，出餐" : "装盘 → 出餐";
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

PlateGuide InspectPlate(const Plate& plate) {
    if (const auto* dish = RecognizeRecipe(plate)) return {dish, nullptr};
    // 双食材的菜可以从任意一份开始，烤排骨和蒸排骨要分开认。
    if (plate.size() == 1) {
        for (const auto& dish : Recipes()) {
            if (dish.ingredients.size() != 2) continue;
            for (int i = 0; i < 2; ++i) {
                if (MatchesIngredient(plate.front(), dish.ingredients[i]))
                    return {&dish, &dish.ingredients[1 - i]};
            }
        }
    }
    return {nullptr, nullptr};
}

// 开局前检查设置和整局的订单，全部有效才开始新的一局。
bool OrderFlow::Start(const RoundConfig& config, ScoringMode mode) {
    if (!IsPositiveDuration(config.timeLimit) || config.targetScore < 0 ||
        config.orders.size() > kMaxOrders) {
        return false;
    }

    std::vector<Order> initialOrders;
    if (!config.refillOrders.empty() &&
        (!config.scheduledOrders.empty() || config.orders.size() > kCounterSlots)) return false;
    for (const auto& seed : config.refillOrders) {
        if (!FindRecipe(seed.recipeId) || !IsPositiveDuration(seed.timeLimit)) return false;
    }
    initialOrders.reserve(config.orders.size());
    for (const auto& seed : config.orders) {
        const auto* recipe = FindRecipe(seed.recipeId);
        if (!recipe || !IsPositiveDuration(seed.timeLimit)) {
            return false;
        }
        initialOrders.push_back({initialOrders.size() + 1, recipe, seed.timeLimit,
                                 OrderStatus::Active, seed.timeLimit});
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
    clockError_ = 0.0;
    nextScheduledOrder_ = 0;
    nextRefill_ = orders_.size();
    score_ = 0;
    playerPoints_ = {};
    lastDelivery_ = {DeliveryStatus::None, 0, 0, 0};
    scoringMode_ = mode;
    ClearStreak();
    bestStreak_ = 0;
    bonusTotal_ = 0;
    OpenDueOrders();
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
    // 留下逐帧累加时丢掉的小数，界面和出餐都认同一条截止线。
    const double step = appliedSeconds - clockError_;
    const double sum = elapsedSeconds_ + step;
    clockError_ = (sum - elapsedSeconds_) - step;
    const double end = appliedSeconds == config_.timeLimit - elapsedSeconds_
        ? config_.timeLimit : std::min(config_.timeLimit, sum);
    // 跨过多个事件的长帧按时间顺序处理，空位出现时才启动延后的订单。
    while (elapsedSeconds_ < end) {
        double next = end;
        if (nextScheduledOrder_ < config_.scheduledOrders.size()) {
            const double due = config_.scheduledOrders[nextScheduledOrder_].opensAtSeconds;
            if (due > elapsedSeconds_) next = std::min(next, due);
        }
        for (const auto& order : orders_) {
            if (order.status == OrderStatus::Active)
                next = std::min(next, order.expiresAt);
        }
        const double delta = next - elapsedSeconds_;
        elapsedSeconds_ = next;
        streakSeconds_ -= delta;
        if (streakSeconds_ < 1e-9) ClearStreak();
        for (auto& order : orders_) {
            if (order.status != OrderStatus::Active) continue;
            if (next >= order.expiresAt) {
                order.status = OrderStatus::Expired;
                ClearStreak();
            } else if (next == config_.timeLimit) {
                order.status = OrderStatus::Closed;
            }
        }
        if (next == config_.timeLimit) {
            ClearStreak();
            status_ = RoundStatus::Finished;
        } else {
            OpenDueOrders();
        }
    }
    return appliedSeconds;
}

std::size_t OrderFlow::ActiveCount() const {
    return std::count_if(orders_.begin(), orders_.end(),
        [](const Order& order) { return order.status == OrderStatus::Active; });
}

void OrderFlow::OpenDueOrders() {
    const auto& menu = config_.refillOrders;
    while (!menu.empty() && ActiveCount() < kCounterSlots) {
        // 先找没挂在上面的菜。临近打烊先发快菜，手上有半成品也能继续交。
        const double left = config_.timeLimit - elapsedSeconds_;
        std::size_t choice = 0;
        std::pair<bool, double> best{};
        for (std::size_t i = 0; i < menu.size(); ++i) {
            const auto index = (nextRefill_ + i) % menu.size();
            const auto* recipe = FindRecipe(menu[index].recipeId);
            const bool duplicate = std::any_of(orders_.begin(), orders_.end(), [&](const Order& order) {
                return order.status == OrderStatus::Active && order.recipe == recipe;
            });
            const auto cost = std::make_pair(duplicate,
                recipe->minimumSeconds > left ? recipe->minimumSeconds : 0.0);
            if (i == 0 || cost < best) {
                best = cost;
                choice = index;
            }
            if (!best.first && best.second == 0) break;
        }
        if (!AddOrder(menu[choice])) return;
        nextRefill_ = (choice + 1) % menu.size();
    }
    while (nextScheduledOrder_ < config_.scheduledOrders.size()) {
        const auto& entry = config_.scheduledOrders[nextScheduledOrder_];
        if (entry.opensAtSeconds > elapsedSeconds_ || ActiveCount() >= kMaxOrders) return;
        ++nextScheduledOrder_;
        const double left = config_.timeLimit - elapsedSeconds_;
        const Recipe* recipe = FindRecipe(entry.order.recipeId);
        // 短时自定义订单保留配置的期限，延期后不发已经来不及完成的菜。
        if (left < std::min(recipe->minimumSeconds, entry.order.timeLimit)) continue;
        AddOrder(entry.order);
    }
}

// 局中新增的订单，从加入时开始单独倒计时。
OrderId OrderFlow::AddOrder(const OrderSeed& seed) {
    const auto limit = config_.refillOrders.empty() ? kMaxOrders : kCounterSlots;
    if (status_ != RoundStatus::Running || ActiveCount() >= limit ||
        !IsPositiveDuration(seed.timeLimit)) {
        return 0;
    }
    const auto* recipe = FindRecipe(seed.recipeId);
    if (!recipe) {
        return 0;
    }
    const OrderId id = orders_.size() + 1;
    orders_.push_back({id, recipe, elapsedSeconds_ + seed.timeLimit, OrderStatus::Active, seed.timeLimit});
    return id;
}

// 出餐时先检查这一盘是什么菜，再找一张还能交付的订单。
DeliveryResult OrderFlow::SubmitPlate(const Plate& plate) {
    return SubmitPlate(plate, [] { return true; });
}

DeliveryResult OrderFlow::SubmitPlate(const Plate& plate, const std::function<bool()>& consume,
                                      unsigned server) {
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
        if (order.status == OrderStatus::Active && elapsedSeconds_ < order.expiresAt &&
            (!matchingOrder || order.expiresAt < matchingOrder->expiresAt)) {
            matchingOrder = &order;
        }
    }

    if (!matchingOrder) {
        return RecordDelivery(expired ? DeliveryStatus::OrderExpired
                                      : DeliveryStatus::NoActiveOrder);
    }
    // 收盘会销毁 plate，必须在回调前把每一份贡献复制到局部变量。
    PlayerPoints credit{};
    if (server >= credit.size()) return RecordDelivery(DeliveryStatus::PlateUnavailable);
    credit[server] = kServingPoints;
    for (const auto& item : plate) {
        const auto& log = item.contributions;
        const auto part = std::find_if(recipe->ingredients.begin(), recipe->ingredients.end(),
            [&](const IngredientRequirement& req) { return MatchesIngredient(item, req); });
        if (log.platedBy < 0 || static_cast<unsigned>(log.platedBy) >= credit.size() ||
            log.processing.size() != item.steps.size() ||
            part->stepPoints.size() != item.steps.size()) {
            return RecordDelivery(DeliveryStatus::InvalidRecipe);
        }
        credit[log.platedBy] += kPlatingPoints;
        for (std::size_t i = 0; i < log.processing.size(); ++i) {
            const auto& action = log.processing[i];
            if (action.step != item.steps[i] || action.playerIndex >= credit.size())
                return RecordDelivery(DeliveryStatus::InvalidRecipe);
            credit[action.playerIndex] += part->stepPoints[i];
        }
    }
    if (credit[0] + credit[1] != recipe->points) return RecordDelivery(DeliveryStatus::InvalidRecipe);
    if (!consume || !consume()) {
        return RecordDelivery(DeliveryStatus::PlateUnavailable);
    }
    matchingOrder->status = OrderStatus::Served;
    matchingOrder->servedAt = elapsedSeconds_;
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
    for (unsigned i = 0; i < credit.size(); ++i) playerPoints_[i] += credit[i];
    lastDelivery_ = {DeliveryStatus::Served, matchingOrder->id, recipe->points, bonus, credit};
    OpenDueOrders();
    return lastDelivery_;
}

// 把界面要显示的时间、分数、订单和出餐提示放在一起。
HudSnapshot OrderFlow::GetHud() const {
    const bool targetReached = status_ != RoundStatus::Ready && score_ >= config_.targetScore;
    HudSnapshot snapshot{status_, config_.timeLimit - elapsedSeconds_, score_, config_.targetScore,
                         targetReached, {}, lastDelivery_, streak_, bestStreak_,
                         streakSeconds_, bonusTotal_, playerPoints_};
    snapshot.orders.reserve(orders_.size());
    for (const auto& order : orders_) {
        const double now = order.status == OrderStatus::Served ? order.servedAt : elapsedSeconds_;
        const double left = std::max(0.0, order.expiresAt - now);
        snapshot.orders.push_back({order.id, *order.recipe, left, order.status, order.timeLimit});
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

// 本地控制台演示，开一局并模拟交一盘烤排骨。
#if defined(TIMED_RESTAURANT_STAGE1_DEMO)
#include <iostream>

int main() {
    using namespace kitchen;

    OrderFlow flow;
    if (!flow.Start({60.0, 20, {
        {"honey-ribs", 12.0}, {"century-cucumber", 20.0}, {"garlic-eggplant", 25.0}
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
    Plate plate{{Ingredient::Ribs, IngredientState::Prepared, {Step::Heat}}};
    plate.front().contributions.processing.push_back({Step::Heat, 0});
    plate.front().contributions.platedBy = 0;
    const auto delivery = flow.SubmitPlate(plate);
    if (delivery.status != DeliveryStatus::Served) {
        return 1;
    }
    std::cout << "Served #" << delivery.orderId << " for " << delivery.points
              << " points. Score: " << flow.GetHud().score << '\n';
    return 0;
}
#endif
