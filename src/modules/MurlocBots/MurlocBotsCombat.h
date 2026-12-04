/*
 * disco-murloc: test bots (proof of concept), roles and what each class does with them. See MurlocBots.cpp.
 */

#ifndef MURLOC_BOTS_COMBAT_H
#define MURLOC_BOTS_COMBAT_H

#include "Define.h"
#include "ObjectGuid.h"
#include <vector>

class Player;
class Unit;

namespace MurlocBots
{
    enum class Role : uint8 { Tank, Healer, Damage };

    bool CanTank(uint8 classId);
    bool CanHeal(uint8 classId);
    Role DefaultRole(uint8 classId);

    // teaches the bot what its class's AI casts, at the rank for its level
    void LearnCombatSpells(Player* bot);

    // an enemy of the group that is hitting someone who is not a tank, or null
    Unit* LooseEnemy(Player* tank, std::vector<ObjectGuid> const& tanks);

    // one decision of the bot: its role first (a heal, aggro), then buffs and its class's attacks. enemy is null out of combat
    void UseClassSpells(Player* bot, Role role, std::vector<ObjectGuid> const& tanks, Unit* enemy);
}

#endif
