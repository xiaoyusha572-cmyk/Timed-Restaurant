#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace card_adventure::enemy {

// Read-only snapshots supplied by A's battle engine. No Cocos/network dependency.
struct UnitView {
    std::string id;
    int hp;
};

// B displays this intent; A uses the SAME intent to resolve the attack.
// damage is the raw attack value, before block/status effects are resolved.
struct AttackIntent {
    std::string source_id;
    std::string target_id;
    int damage;
};

class FixedAttackBehavior {
public:
    explicit FixedAttackBehavior(int damage = 6) : damage_(damage) {
        if (damage <= 0) {
            throw std::invalid_argument("Fixed attack damage must be positive");
        }
    }

    // Always choose the first living player in the supplied stable player order.
    // Calling this function does not advance a turn or change anyone's HP.
    std::optional<AttackIntent> choose_intent(
        const UnitView& enemy, const std::vector<UnitView>& players) const {
        if (enemy.hp <= 0) return std::nullopt;
        if (enemy.id.empty()) throw std::invalid_argument("Enemy ID must not be empty");
        for (const auto& player : players) {
            if (player.hp <= 0) continue;
            if (player.id.empty()) throw std::invalid_argument("Player ID must not be empty");
            return AttackIntent{enemy.id, player.id, damage_};
        }
        return std::nullopt;
    }

private:
    int damage_;
};
}  // namespace card_adventure::enemy
