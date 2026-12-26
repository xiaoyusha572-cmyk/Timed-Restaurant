#include "order_flow.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace kitchen {

// 每道菜的做法和分值
// 临近打烊时，用预计耗时判断还来不来得及做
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

// 按菜谱里的步骤生成订单卡上的做法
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

constexpr double kStreakSeconds = 20.0;

// 计时只接受有限的正数
bool ValidDuration(double seconds) {
    return std::isfinite(seconds) && seconds > 0.0;
}

// 同一种食材也要核对加工顺序
bool MatchItem(const PlateIngredient& item,
               const IngredientRequirement& requirement) {
    const auto expectedState = requirement.steps.empty()
        ? IngredientState::Raw : IngredientState::Prepared;
    return item.ingredient == requirement.ingredient &&
           item.state == expectedState && item.steps == requirement.steps;
}

// 盘里的份数要和菜谱一致
bool MatchPlate(const Plate& plate, const Recipe& recipe) {
    if (plate.size() != recipe.ingredients.size()) {
        return false;
    }

    // 装盘顺序可以不同，但一份食材只能用一次
    std::vector<bool> used(plate.size(), false);
    for (const auto& requirement : recipe.ingredients) {
        std::size_t index = 0;
        while (index < plate.size() &&
               (used[index] || !MatchItem(plate[index], requirement))) {
            ++index;
        }
        if (index == plate.size()) {
            return false;
        }
        used[index] = true;
    }
    return true;
}

}

// 在菜谱里找出和整盘食材相符的那道菜
const Recipe* RecipeFor(const Plate& plate) {
    const auto& recipes = Recipes();
    const auto found = std::find_if(recipes.begin(), recipes.end(),
        [&plate](const Recipe& recipe) { return MatchPlate(plate, recipe); });
    return found == recipes.end() ? nullptr : &*found;
}

PlateGuide InspectPlate(const Plate& plate) {
    if (const auto* dish = RecipeFor(plate)) return {dish, nullptr};
    // 如果盘里只有一份食材，就提示还缺什么
    if (plate.size() == 1) {
        for (const auto& dish : Recipes()) {
            if (dish.ingredients.size() != 2) continue;
            for (int i = 0; i < 2; ++i) {
                if (MatchItem(plate.front(), dish.ingredients[i]))
                    return {&dish, &dish.ingredients[1 - i]};
            }
        }
    }
    return {nullptr, nullptr};
}

// 先把开局订单建好，全部检查通过后再换掉上一局
bool OrderFlow::Start(const RoundConfig& config, ScoringMode mode) {
    if (!ValidDuration(config.timeLimit) || config.targetScore < 0 ||
        config.orders.size() > kMaxOrders) {
        return false;
    }

    std::vector<Order> initialOrders;
    // 自动补单和定时发单只能选一种
    if (!config.refillOrders.empty() &&
        (!config.scheduledOrders.empty() || config.orders.size() > kCounterSlots)) return false;
    for (const auto& seed : config.refillOrders) {
        if (!FindRecipe(seed.recipeId) || !ValidDuration(seed.timeLimit)) return false;
    }
    initialOrders.reserve(config.orders.size());
    for (const auto& seed : config.orders) {
        const auto* recipe = FindRecipe(seed.recipeId);
        if (!recipe || !ValidDuration(seed.timeLimit)) {
            return false;
        }
        initialOrders.push_back({initialOrders.size() + 1, recipe, seed.timeLimit,
                                 OrderStatus::Active, seed.timeLimit});
    }

    // 定时订单按出现时间排列，同一时刻可以有多单
    double previousOpen = 0.0;
    for (const auto& scheduled : config.scheduledOrders) {
        if (!ValidDuration(scheduled.opensAtSeconds) ||
            scheduled.opensAtSeconds < previousOpen ||
            scheduled.opensAtSeconds >= config.timeLimit ||
            !FindRecipe(scheduled.order.recipeId) ||
            !ValidDuration(scheduled.order.timeLimit)) {
            return false;
        }
        previousOpen = scheduled.opensAtSeconds;
    }

    // 重置本局的计时和得分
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

// 重开时沿用原来的关卡设置
bool OrderFlow::Restart() {
    return status_ != RoundStatus::Ready && Start(config_, scoringMode_);
}

void OrderFlow::ClearStreak() {
    streak_ = 0;
    streakSeconds_ = 0;
}

// 返回这一帧实际走过的游戏时间
// 暂停时返回零，工位也会跟着停下
double OrderFlow::Advance(double elapsedSeconds) {
    if (status_ != RoundStatus::Running || !ValidDuration(elapsedSeconds)) {
        return 0.0;
    }

    // 这一帧如果跨过打烊时间，就只算到打烊为止
    const double appliedSeconds =
        std::min(elapsedSeconds, config_.timeLimit - elapsedSeconds_);
    // 记下这次相加的舍入误差，下一帧再补回来
    const double step = appliedSeconds - clockError_;
    const double sum = elapsedSeconds_ + step;
    clockError_ = (sum - elapsedSeconds_) - step;
    const double end = appliedSeconds == config_.timeLimit - elapsedSeconds_
        ? config_.timeLimit : std::min(config_.timeLimit, sum);
    // 一帧里可能既有订单到期，又有新订单出现
    // 按发生时间逐个处理，才知道何时能腾出空位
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
            // 刚好到截止时刻也算超时
            if (next >= order.expiresAt) {
                order.status = OrderStatus::Expired;
                ClearStreak();
            } else if (next == config_.timeLimit) {
                // 打烊时还没到期的单只关闭，不算超时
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

// 正式关卡有空位就补单，直到有三张可以做的订单
void OrderFlow::OpenDueOrders() {
    const auto& menu = config_.refillOrders;
    while (!menu.empty() && ActiveCount() < kCounterSlots) {
        // 先避开正在做的菜，再比较剩下的时间够不够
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
    // 定时订单如果遇到满单，就等有空位再发
    while (nextScheduledOrder_ < config_.scheduledOrders.size()) {
        const auto& entry = config_.scheduledOrders[nextScheduledOrder_];
        if (entry.opensAtSeconds > elapsedSeconds_ || ActiveCount() >= kMaxOrders) return;
        ++nextScheduledOrder_;
        const double left = config_.timeLimit - elapsedSeconds_;
        const Recipe* recipe = FindRecipe(entry.order.recipeId);
        // 延后的订单要重新检查剩余时间
        if (left < std::min(recipe->minimumSeconds, entry.order.timeLimit)) continue;
        AddOrder(entry.order);
    }
}

// 新订单从实际出现的那一刻开始计时
OrderId OrderFlow::AddOrder(const OrderSeed& seed) {
    const auto limit = config_.refillOrders.empty() ? kMaxOrders : kCounterSlots;
    if (status_ != RoundStatus::Running || ActiveCount() >= limit ||
        !ValidDuration(seed.timeLimit)) {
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

// 单独测试订单时直接传入餐盘，省去工位收盘这一步
DeliveryResult OrderFlow::SubmitPlate(const Plate& plate) {
    return SubmitPlate(plate, [] { return true; });
}

// 正式出餐先认菜，再找还没到期的订单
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
    const auto* recipe = RecipeFor(plate);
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
        // 同一道菜有多张订单时，先交最早到期的那一单
        // 到期时间相同就按下单顺序交
        if (order.status == OrderStatus::Active && elapsedSeconds_ < order.expiresAt &&
            (!matchingOrder || order.expiresAt < matchingOrder->expiresAt)) {
            matchingOrder = &order;
        }
    }

    if (!matchingOrder) {
        return RecordDelivery(expired ? DeliveryStatus::OrderExpired
                                      : DeliveryStatus::NoActiveOrder);
    }
    // 先算好每个人的分数
    // 收盘后就读不到盘里的记录了
    PlayerPoints credit{};
    if (server >= credit.size()) return RecordDelivery(DeliveryStatus::PlateUnavailable);
    credit[server] = kServingPoints;
    for (const auto& item : plate) {
        const auto& log = item.contributions;
        const auto part = std::find_if(recipe->ingredients.begin(), recipe->ingredients.end(),
            [&](const IngredientRequirement& req) { return MatchItem(item, req); });
        if (log.platedBy < 0 || static_cast<unsigned>(log.platedBy) >= credit.size() ||
            log.processing.size() != item.steps.size() ||
            part->stepPoints.size() != item.steps.size()) {
            return RecordDelivery(DeliveryStatus::InvalidRecipe);
        }
        // 每份食材的装盘分和加工分分开算
        credit[log.platedBy] += kPlatingPoints;
        for (std::size_t i = 0; i < log.processing.size(); ++i) {
            const auto& action = log.processing[i];
            if (action.step != item.steps[i] || action.playerIndex >= credit.size())
                return RecordDelivery(DeliveryStatus::InvalidRecipe);
            credit[action.playerIndex] += part->stepPoints[i];
        }
    }
    // 两个人的贡献加起来应该正好等于这道菜的基础分
    if (credit[0] + credit[1] != recipe->points) return RecordDelivery(DeliveryStatus::InvalidRecipe);
    // 收盘失败就退出，订单和分数都不变
    if (!consume || !consume()) {
        return RecordDelivery(DeliveryStatus::PlateUnavailable);
    }
    matchingOrder->status = OrderStatus::Served;
    matchingOrder->servedAt = elapsedSeconds_;
    int bonus = 0;
    if (scoringMode_ == ScoringMode::Streak) {
        // 两名玩家共用连单次数，奖励只加到团队分里
        ++streak_;
        bestStreak_ = std::max(bestStreak_, streak_);
        streakSeconds_ = kStreakSeconds;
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

// 把这一刻的对局数据交给界面显示
HudSnapshot OrderFlow::GetHud() const {
    const bool targetReached = status_ != RoundStatus::Ready && score_ >= config_.targetScore;
    HudSnapshot snapshot{status_, config_.timeLimit - elapsedSeconds_, score_, config_.targetScore,
                         targetReached, {}, lastDelivery_, streak_, bestStreak_,
                         streakSeconds_, bonusTotal_, playerPoints_};
    snapshot.orders.reserve(orders_.size());
    for (const auto& order : orders_) {
        // 已经出餐的订单按交付时刻计算剩余时间
        const double now = order.status == OrderStatus::Served ? order.servedAt : elapsedSeconds_;
        const double left = std::max(0.0, order.expiresAt - now);
        snapshot.orders.push_back({order.id, *order.recipe, left, order.status, order.timeLimit});
    }
    return snapshot;
}

// 交错菜会中断连单，暂停时误按出餐不会
DeliveryResult OrderFlow::RecordDelivery(DeliveryStatus status, OrderId id, int points, int bonus) {
    if (status == DeliveryStatus::InvalidRecipe || status == DeliveryStatus::Burned ||
        status == DeliveryStatus::OrderExpired || status == DeliveryStatus::NoActiveOrder) {
        ClearStreak();
    }
    lastDelivery_ = {status, id, points, bonus};
    return lastDelivery_;
}

}

// 这段控制台演示只在单独测试订单时启用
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

    // 模拟一份由一号玩家烤好并装盘的排骨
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
