#include "fixed_attack.hpp"
#include <iostream>

namespace {
int failures = 0;
void check(bool condition, const char* label) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << label << '\n';
    if (!condition) ++failures;
}
}

int main() {
    using namespace card_adventure::enemy;
    const FixedAttackBehavior behavior(6);
    const UnitView enemy{"enemy-1", 20};
    const std::vector<UnitView> players{{"player-1", 30}, {"player-2", 10}};
    const auto first = behavior.choose_intent(enemy, players);
    check(first && first->source_id == "enemy-1" && first->target_id == "player-1"
          && first->damage == 6, "fixed intent has correct source, target and damage");
    const auto again = behavior.choose_intent(enemy, players);
    check(first && again && first->target_id == again->target_id && first->damage == again->damage,
          "preview and execution can use a deterministic intent");
    check(enemy.hp == 20 && players[0].hp == 30 && players[1].hp == 10,
          "intent generation does not mutate battle state");
    const auto fallback = behavior.choose_intent(enemy, {{"player-1", 0}, {"player-2", 10}});
    check(fallback && fallback->target_id == "player-2", "dead player is skipped");
    check(!behavior.choose_intent(enemy, {{"player-1", 0}, {"player-2", 0}}),
          "no intent when all players are defeated");
    check(!behavior.choose_intent(enemy, {}), "no intent when no players exist");
    check(!behavior.choose_intent({"enemy-1", 0}, players), "dead enemy cannot attack");
    const auto custom = FixedAttackBehavior(9).choose_intent(enemy, players);
    check(custom && custom->damage == 9, "attack value can be configured");
    bool rejected = false;
    try { const FixedAttackBehavior invalid(0); }
    catch (const std::invalid_argument&) { rejected = true; }
    check(rejected, "nonpositive damage rejected");
    rejected = false;
    try { behavior.choose_intent(enemy, {{"", 30}}); }
    catch (const std::invalid_argument&) { rejected = true; }
    check(rejected, "missing target ID rejected");
    rejected = false;
    try { behavior.choose_intent({"", 20}, players); }
    catch (const std::invalid_argument&) { rejected = true; }
    check(rejected, "missing enemy ID rejected");
    return failures == 0 ? 0 : 1;
}
