#include "fixed_attack.hpp"
#include <iostream>

int main() {
    using namespace card_adventure::enemy;
    const FixedAttackBehavior behavior(6);
    const UnitView enemy{"enemy-1", 20};
    std::vector<UnitView> players{{"player-1", 30}, {"player-2", 30}};
    for (int turn = 1; turn <= 3; ++turn) {
        const auto intent = behavior.choose_intent(enemy, players);
        if (intent) {
            std::cout << "Turn " << turn << ": " << intent->source_id << " -> "
                      << intent->target_id << ", attack " << intent->damage << '\n';
        }
    }
    // A normally updates this snapshot after resolving combat.
    players[0].hp = 0;
    const auto next = behavior.choose_intent(enemy, players);
    if (next) {
        std::cout << "Player 1 defeated: next target = " << next->target_id << '\n';
    }
    std::cout << "Intent demo only. HP/block resolution belongs to BattleEngine.\n";
}
