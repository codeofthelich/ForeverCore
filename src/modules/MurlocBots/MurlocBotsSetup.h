/*
 * disco-murloc: test bots (proof of concept), making a bot ready to play. See MurlocBots.cpp.
 */

#ifndef MURLOC_BOTS_SETUP_H
#define MURLOC_BOTS_SETUP_H

#include "MurlocBotsCombat.h"

class Player;

namespace MurlocBots
{
    // brings the bot to that level; with outfit, also teaches it its class's spells and replaces its equipment with gear
    // for its level and role. Call it on a living bot out of combat. outfit destroys what the bot wears
    void Setup(Player* bot, Role role, uint8 level, bool outfit);
}

#endif
