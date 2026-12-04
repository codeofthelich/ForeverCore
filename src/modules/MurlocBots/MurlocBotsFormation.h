/*
 * disco-murloc: test bots (proof of concept), where they stand in a fight. See MurlocBots.cpp.
 */

#ifndef MURLOC_BOTS_FORMATION_H
#define MURLOC_BOTS_FORMATION_H

#include "MurlocBotsCombat.h"
#include "Position.h"

class Player;
class Unit;

namespace MurlocBots
{
    // tanks, melee damage, ranged damage, healers
    enum class Line : uint8 { Front, Melee, Ranged, Healers };

    Line LineOf(uint8 classId, Role role);

    // the place of a bot among those of its group standing on the same line
    struct Rank { uint32 Index = 0; uint32 Count = 1; };

    // the spot a bot of a back line holds during a fight
    struct Spot
    {
        bool Taken = false;
        float Side = 0.0f;      // the direction from the enemy the group came from
        Position Enemy;         // where the enemy was when the spot was taken
    };

    // moves the bot into the fight and sets what it attacks. owner: the side the group comes from
    void Engage(Player* bot, Role role, Rank rank, Unit* enemy, Player* owner, Spot& spot);

    // out of combat. rank: among all the bots of the owner. The place a bot takes around its owner, where it also appears
    Position PlaceAround(Player* owner, Rank rank);

    // stays around its owner like a player: stands while the owner moves about nearby, sets off when left slack yards
    // behind its place, and stops once there and the owner stands
    void Escort(Player* bot, Player* owner, Rank rank, float slack);

    // true while the bot walks to its spot
    bool IsTakingSpot(Player const* bot);
}

#endif
