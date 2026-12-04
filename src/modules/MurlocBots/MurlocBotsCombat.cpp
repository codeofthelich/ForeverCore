/*
 * disco-murloc: test bots (proof of concept), roles and what each class does with them. A very simple AI to simulate a
 * group, not to play well.
 *
 *   tank      warrior, paladin or bear druid: goes for whatever hits someone else, taunts it, and holds aggro. The bots
 *             are test tanks: their threat is set above everyone else's on the creatures next to them.
 *   healer    priest, shaman, druid or paladin: heals the tanks first, then whoever is the most hurt; attacks only when
 *             the group is healthy and there is mana to spare
 *   damage    any class: its attacks, from range for casters and hunters
 *
 * Spells are named by their first rank; a bot casts the highest rank a class trainer teaches at its level. Short
 * priority lists: no talents, long cooldowns, pets or boss mechanics.
 *
 * This program is free software; you can redistribute it and/or modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either version 2 of the License, or (at your option) any
 * later version.
 */

#include "MurlocBotsCombat.h"
#include "CombatManager.h"
#include "Creature.h"
#include "DatabaseEnv.h"
#include "Group.h"
#include "Log.h"
#include "Map.h"
#include "Player.h"
#include "Spell.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "World.h"
#include <algorithm>
#include <cstring>
#include <unordered_map>

using MurlocBots::Role;

namespace
{
constexpr float HEAL_RANGE = 40.0f;
constexpr float REST_HEAL_BELOW = 60.0f;    // out of combat
constexpr float AGGRO_RANGE = 10.0f;    // a tank holds the aggro of the creatures this close to it

enum Spells : uint32
{
    // warrior
    DEFENSIVE_STANCE = 71, TAUNT = 355, BATTLE_SHOUT = 6673, REND = 772, SUNDER_ARMOR = 7386, HEROIC_STRIKE = 78,
    // rogue
    SINISTER_STRIKE = 1752, EVISCERATE = 2098,
    // mage
    ARCANE_INTELLECT = 1459, FIRE_BLAST = 2136, FIREBALL = 133,
    // warlock
    LIFE_TAP = 1454, CORRUPTION = 172, IMMOLATE = 348, SHADOW_BOLT = 686,
    // priest
    POWER_WORD_SHIELD = 17, WEAKENED_SOUL = 6788, RENEW = 139, LESSER_HEAL = 2050, HEAL = 2054, FLASH_HEAL = 2061,
    GREATER_HEAL = 2060, FORTITUDE = 1243, SHADOW_WORD_PAIN = 589, SMITE = 585,
    // shaman
    LESSER_HEALING_WAVE = 8004, HEALING_WAVE = 331, FLAME_SHOCK = 8050, EARTH_SHOCK = 8042, LIGHTNING_BOLT = 403,
    // druid
    MARK_OF_THE_WILD = 1126, REJUVENATION = 774, HEALING_TOUCH = 5185, MOONFIRE = 8921, WRATH = 5176,
    BEAR_FORM = 5487, DIRE_BEAR_FORM = 9634, GROWL = 6795, SWIPE = 779, MAUL = 6807,
    // paladin
    FLASH_OF_LIGHT = 19750, HOLY_LIGHT = 635, SEAL_OF_RIGHTEOUSNESS = 20154, JUDGEMENT = 20271, RIGHTEOUS_FURY = 25780,
    // hunter
    AUTO_SHOT = 75, SERPENT_STING = 1978, ARCANE_SHOT = 3044, RAPTOR_STRIKE = 2973
};

// every spell a trainer teaches: where the higher ranks are found (this client does not chain the ranks of a spell)
std::vector<uint32> const& TrainerSpells()
{
    static std::vector<uint32> const spells = []
    {
        std::vector<uint32> list;
        if (QueryResult result = WorldDatabase.Query("SELECT DISTINCT SpellId FROM trainer_spell"))
            do
                list.push_back(result->Fetch()[0].GetUInt32());
            while (result->NextRow());
        return list;
    }();
    return spells;
}

// the highest rank of a spell at the bot's level, 0 when it is too low for the first one
uint32 BestRank(Player const* bot, uint32 firstRank)
{
    static std::unordered_map<uint64, uint32> cache;   // world thread only
    uint64 const key = (uint64(firstRank) << 8) | bot->GetLevel();
    if (auto itr = cache.find(key); itr != cache.end())
        return itr->second;

    uint32 best = 0;
    if (SpellInfo const* first = sSpellMgr->GetSpellInfo(firstRank, DIFFICULTY_NONE); first && first->SpellLevel <= bot->GetLevel())
    {
        LocaleConstant const locale = sWorld->GetDefaultDbcLocale();
        best = firstRank;
        uint32 bestLevel = first->SpellLevel;
        for (uint32 spellId : TrainerSpells())
        {
            SpellInfo const* rank = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
            if (rank && rank->SpellFamilyName == first->SpellFamilyName && rank->SpellLevel > bestLevel
                && rank->SpellLevel <= bot->GetLevel() && !std::strcmp((*rank->SpellName)[locale], (*first->SpellName)[locale]))
            {
                best = spellId;
                bestLevel = rank->SpellLevel;
            }
        }
    }

    cache[key] = best;
    return best;
}

// what the AI of a class casts, by first rank
std::vector<uint32> ClassSpells(uint8 classId)
{
    switch (classId)
    {
        case CLASS_WARRIOR: return { DEFENSIVE_STANCE, TAUNT, BATTLE_SHOUT, REND, SUNDER_ARMOR, HEROIC_STRIKE };
        case CLASS_ROGUE:   return { SINISTER_STRIKE, EVISCERATE };
        case CLASS_MAGE:    return { ARCANE_INTELLECT, FIRE_BLAST, FIREBALL };
        case CLASS_WARLOCK: return { LIFE_TAP, CORRUPTION, IMMOLATE, SHADOW_BOLT };
        case CLASS_PRIEST:  return { POWER_WORD_SHIELD, RENEW, LESSER_HEAL, HEAL, FLASH_HEAL, GREATER_HEAL, FORTITUDE, SHADOW_WORD_PAIN, SMITE };
        case CLASS_SHAMAN:  return { LESSER_HEALING_WAVE, HEALING_WAVE, FLAME_SHOCK, EARTH_SHOCK, LIGHTNING_BOLT };
        case CLASS_DRUID:   return { MARK_OF_THE_WILD, REJUVENATION, HEALING_TOUCH, MOONFIRE, WRATH, BEAR_FORM, DIRE_BEAR_FORM, GROWL, SWIPE, MAUL };
        case CLASS_PALADIN: return { FLASH_OF_LIGHT, HOLY_LIGHT, SEAL_OF_RIGHTEOUSNESS, JUDGEMENT, RIGHTEOUS_FURY };
        case CLASS_HUNTER:  return { AUTO_SHOT, SERPENT_STING, ARCANE_SHOT, RAPTOR_STRIKE };
        default:            return { };
    }
}

bool TryCast(Player* bot, Unit* target, uint32 firstRank)
{
    uint32 const spellId = BestRank(bot, firstRank);
    if (!spellId)
        return false;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, bot->GetMap()->GetDifficultyID());
    if (!info || bot->GetSpellHistory()->HasGlobalCooldown(info) || !bot->GetSpellHistory()->IsReady(info))
        return false;

    if (info->CalcCastTime() > 0 && bot->isMoving())
        bot->StopMoving();
    if (target != bot)
        bot->SetInFront(target);

    SpellCastResult const result = bot->CastSpell(target, spellId);
    if (result != SPELL_CAST_OK)
        TC_LOG_DEBUG("scripts", "MurlocBots: {} cannot cast {} on {}: result {}", bot->GetName(), spellId, target->GetName(),
            uint32(result));
    return result == SPELL_CAST_OK;
}

bool HasRank(Unit const* unit, Player const* bot, uint32 firstRank)
{
    uint32 const spellId = BestRank(bot, firstRank);
    return spellId && unit->HasAura(spellId);
}

// a damage or healing over time of this bot's own
bool HasOwn(Unit const* unit, Player const* bot, uint32 firstRank)
{
    uint32 const spellId = BestRank(bot, firstRank);
    return spellId && unit->HasAura(spellId, bot->GetGUID());
}

bool IsTank(ObjectGuid guid, std::vector<ObjectGuid> const& tanks)
{
    return std::find(tanks.begin(), tanks.end(), guid) != tanks.end();
}

// the living members of the bot's group or raid around it
std::vector<Player*> Party(Player* bot)
{
    std::vector<Player*> party;
    if (Group* group = bot->GetGroup())
        for (GroupReference const& reference : group->GetMembers())
            if (Player* member = reference.GetSource(); member->IsInWorld() && member->IsAlive() && member->GetMap() == bot->GetMap()
                && bot->IsWithinDist(member, HEAL_RANGE))
                party.push_back(member);
    return party;
}

// every enemy in combat with someone of the group
std::vector<Unit*> Enemies(std::vector<Player*> const& party)
{
    std::vector<Unit*> enemies;
    for (Player* member : party)
        for (auto const& [guid, reference] : member->GetCombatManager().GetPvECombatRefs())
            if (Unit* enemy = reference->GetOther(member); enemy->IsAlive() && std::find(enemies.begin(), enemies.end(), enemy) == enemies.end())
                enemies.push_back(enemy);
    return enemies;
}

// a test tank always keeps the creatures next to it, unless another tank has them
void HoldAggro(Player* tank, std::vector<Player*> const& party, std::vector<ObjectGuid> const& tanks)
{
    for (Unit* enemy : Enemies(party))
    {
        Creature* creature = enemy->ToCreature();
        if (!creature || !creature->IsEngaged() || !creature->GetThreatManager().CanHaveThreatList() || !tank->IsWithinDist(creature, AGGRO_RANGE))
            continue;

        if (Unit* victim = creature->GetVictim(); victim && victim != tank && IsTank(victim->GetGUID(), tanks))
            continue;

        ThreatManager& threat = creature->GetThreatManager();
        float others = 0.0f;
        for (ThreatReference const* reference : threat.GetUnsortedThreatList())
            if (reference->GetVictim() != tank)
                others = std::max(others, reference->GetThreat());

        float const wanted = others * 1.3f + 100.0f;
        if (float const mine = threat.GetThreat(tank); mine < wanted)
            threat.AddThreat(tank, wanted - mine, nullptr, true, true);
    }
}

// the most hurt tank when a tank needs it, otherwise the most hurt of the group
Player* ToHeal(std::vector<Player*> const& party, std::vector<ObjectGuid> const& tanks)
{
    Player* hurt = nullptr;
    Player* hurtTank = nullptr;
    for (Player* member : party)
    {
        if (!hurt || member->GetHealthPct() < hurt->GetHealthPct())
            hurt = member;
        if (IsTank(member->GetGUID(), tanks) && (!hurtTank || member->GetHealthPct() < hurtTank->GetHealthPct()))
            hurtTank = member;
    }
    if (hurtTank && hurtTank->GetHealthPct() < 75.0f && hurt->GetHealthPct() > 30.0f)
        return hurtTank;
    return hurt;
}

bool Heal(Player* bot, Player* target)
{
    float const health = target->GetHealthPct();
    if (health >= 90.0f)
        return false;

    switch (bot->GetClass())
    {
        case CLASS_PRIEST:
            return (health < 40.0f && !target->HasAura(WEAKENED_SOUL) && TryCast(bot, target, POWER_WORD_SHIELD))
                || (health < 50.0f && TryCast(bot, target, FLASH_HEAL))
                || (health < 75.0f && (TryCast(bot, target, GREATER_HEAL) || TryCast(bot, target, HEAL) || TryCast(bot, target, LESSER_HEAL)))
                || (!HasOwn(target, bot, RENEW) && TryCast(bot, target, RENEW));
        case CLASS_SHAMAN:
            return health < 75.0f && (TryCast(bot, target, LESSER_HEALING_WAVE) || TryCast(bot, target, HEALING_WAVE));
        case CLASS_DRUID:
            return (health < 60.0f && TryCast(bot, target, HEALING_TOUCH))
                || (!HasOwn(target, bot, REJUVENATION) && TryCast(bot, target, REJUVENATION));
        case CLASS_PALADIN:
            return health < 75.0f && (TryCast(bot, target, FLASH_OF_LIGHT) || TryCast(bot, target, HOLY_LIGHT));
        default:
            return false;
    }
}

bool BuffParty(Player* bot, std::vector<Player*> const& party, uint32 firstRank)
{
    for (Player* member : party)
    {
        if (HasRank(member, bot, firstRank))
            continue;
        uint64 const before = member->GetMaxHealth();
        if (!TryCast(bot, member, firstRank))
            continue;
        // a stamina buff raises the maximum only: out of combat it would leave the whole group looking hurt
        if (!member->IsInCombat() && member->GetMaxHealth() > before)
            member->ModifyHealth(int64(member->GetMaxHealth() - before));
        return true;
    }
    return false;
}

bool BuffSelf(Player* bot, uint32 firstRank)
{
    return !HasRank(bot, bot, firstRank) && TryCast(bot, bot, firstRank);
}

// stance, form and buffs
bool Prepare(Player* bot, Role role, std::vector<Player*> const& party)
{
    bool const tank = role == Role::Tank;
    if (!tank && bot->GetClass() == CLASS_DRUID && bot->GetShapeshiftForm() != FORM_NONE)
    {
        bot->RemoveAurasByType(SPELL_AURA_MOD_SHAPESHIFT);
        return true;
    }
    switch (bot->GetClass())
    {
        case CLASS_WARRIOR: return tank && BuffSelf(bot, DEFENSIVE_STANCE);
        case CLASS_PALADIN: return (tank && BuffSelf(bot, RIGHTEOUS_FURY)) || BuffSelf(bot, SEAL_OF_RIGHTEOUSNESS);
        case CLASS_MAGE:    return BuffParty(bot, party, ARCANE_INTELLECT);
        case CLASS_PRIEST:  return BuffParty(bot, party, FORTITUDE);
        case CLASS_DRUID:
            if (!tank)
                return BuffParty(bot, party, MARK_OF_THE_WILD);
            return !HasRank(bot, bot, DIRE_BEAR_FORM) && !bot->HasAura(BEAR_FORM)
                && (TryCast(bot, bot, DIRE_BEAR_FORM) || TryCast(bot, bot, BEAR_FORM));
        default: return false;
    }
}

bool Tank(Player* bot, std::vector<ObjectGuid> const& tanks, Unit* enemy)
{
    // never taunt off another tank
    Unit* victim = enemy->GetVictim();
    bool const loose = victim && victim != bot && !IsTank(victim->GetGUID(), tanks);
    switch (bot->GetClass())
    {
        case CLASS_WARRIOR:
            return (loose && TryCast(bot, enemy, TAUNT)) || BuffSelf(bot, BATTLE_SHOUT)
                || (!HasOwn(enemy, bot, REND) && TryCast(bot, enemy, REND))
                || TryCast(bot, enemy, SUNDER_ARMOR)
                || (bot->GetPowerPct(POWER_RAGE) > 40.0f && TryCast(bot, enemy, HEROIC_STRIKE));
        case CLASS_DRUID:
            return (loose && TryCast(bot, enemy, GROWL)) || TryCast(bot, enemy, SWIPE) || TryCast(bot, enemy, MAUL);
        case CLASS_PALADIN:
            return TryCast(bot, enemy, JUDGEMENT);
        default:
            return false;
    }
}

bool Damage(Player* bot, Unit* enemy)
{
    switch (bot->GetClass())
    {
        case CLASS_WARRIOR:
            return BuffSelf(bot, BATTLE_SHOUT) || (!HasOwn(enemy, bot, REND) && TryCast(bot, enemy, REND))
                || TryCast(bot, enemy, HEROIC_STRIKE);
        case CLASS_ROGUE:
            return (bot->GetPower(POWER_COMBO_POINTS) >= 4 && TryCast(bot, enemy, EVISCERATE)) || TryCast(bot, enemy, SINISTER_STRIKE);
        case CLASS_MAGE:
            return TryCast(bot, enemy, FIRE_BLAST) || TryCast(bot, enemy, FIREBALL);
        case CLASS_WARLOCK:
            return (bot->GetPowerPct(POWER_MANA) < 20.0f && bot->GetHealthPct() > 60.0f && TryCast(bot, bot, LIFE_TAP))
                || (!HasOwn(enemy, bot, CORRUPTION) && TryCast(bot, enemy, CORRUPTION))
                || (!HasOwn(enemy, bot, IMMOLATE) && TryCast(bot, enemy, IMMOLATE))
                || TryCast(bot, enemy, SHADOW_BOLT);
        case CLASS_PRIEST:
            return (!HasOwn(enemy, bot, SHADOW_WORD_PAIN) && TryCast(bot, enemy, SHADOW_WORD_PAIN)) || TryCast(bot, enemy, SMITE);
        case CLASS_SHAMAN:
            return (!HasOwn(enemy, bot, FLAME_SHOCK) && TryCast(bot, enemy, FLAME_SHOCK))
                || TryCast(bot, enemy, EARTH_SHOCK) || TryCast(bot, enemy, LIGHTNING_BOLT);
        case CLASS_DRUID:
            return (!HasOwn(enemy, bot, MOONFIRE) && TryCast(bot, enemy, MOONFIRE)) || TryCast(bot, enemy, WRATH);
        case CLASS_PALADIN:
            return TryCast(bot, enemy, JUDGEMENT);
        case CLASS_HUNTER:
            if (bot->IsWithinMeleeRange(enemy))
                return TryCast(bot, enemy, RAPTOR_STRIKE);
            return (!bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL) && TryCast(bot, enemy, AUTO_SHOT))
                || (!HasOwn(enemy, bot, SERPENT_STING) && TryCast(bot, enemy, SERPENT_STING))
                || TryCast(bot, enemy, ARCANE_SHOT);
        default:
            return false;
    }
}
}

namespace MurlocBots
{
void LearnCombatSpells(Player* bot)
{
    for (uint32 firstRank : ClassSpells(bot->GetClass()))
        if (uint32 spellId = BestRank(bot, firstRank); spellId && !bot->HasSpell(spellId))
            bot->LearnSpell(spellId, false);
}

bool CanTank(uint8 classId)
{
    return classId == CLASS_WARRIOR || classId == CLASS_PALADIN || classId == CLASS_DRUID;
}

bool CanHeal(uint8 classId)
{
    return classId == CLASS_PRIEST || classId == CLASS_SHAMAN || classId == CLASS_DRUID || classId == CLASS_PALADIN;
}

Role DefaultRole(uint8 classId)
{
    if (classId == CLASS_WARRIOR)
        return Role::Tank;
    return CanHeal(classId) ? Role::Healer : Role::Damage;
}

Unit* LooseEnemy(Player* tank, std::vector<ObjectGuid> const& tanks)
{
    for (Unit* enemy : Enemies(Party(tank)))
        if (Unit* victim = enemy->GetVictim(); victim && victim->IsPlayer() && !IsTank(victim->GetGUID(), tanks))
            return enemy;
    return nullptr;
}

void UseClassSpells(Player* bot, Role role, std::vector<ObjectGuid> const& tanks, Unit* enemy)
{
    std::vector<Player*> const party = Party(bot);

    // out of combat, health and mana come back fast: no eating or drinking to simulate
    bool const resting = !enemy && !bot->IsInCombat();
    if (resting)
    {
        if (bot->GetHealth() < bot->GetMaxHealth())
            bot->ModifyHealth(int64(bot->GetMaxHealth() / 20 + 1));
        if (bot->GetMaxPower(POWER_MANA) > 0)
            bot->ModifyPower(POWER_MANA, bot->GetMaxPower(POWER_MANA) / 30);
    }

    if (role == Role::Tank)
        HoldAggro(bot, party, tanks);

    Player* hurt = role == Role::Healer ? ToHeal(party, tanks) : nullptr;
    // between fights only a badly hurt member is worth a heal
    if (hurt && resting && !hurt->IsInCombat() && hurt->GetHealthPct() >= REST_HEAL_BELOW)
        hurt = nullptr;
    if (hurt && Heal(bot, hurt))
        return;
    if (Prepare(bot, role, party) || !enemy)
        return;

    switch (role)
    {
        case Role::Tank:
            Tank(bot, tanks, enemy);
            break;
        case Role::Healer:
            // only while the group is healthy and there is mana to spare
            if ((!hurt || hurt->GetHealthPct() >= 90.0f) && bot->GetPowerPct(POWER_MANA) > 60.0f)
                Damage(bot, enemy);
            break;
        case Role::Damage:
            Damage(bot, enemy);
            break;
    }
}
}
