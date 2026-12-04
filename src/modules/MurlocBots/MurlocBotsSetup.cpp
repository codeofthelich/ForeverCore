/*
 * disco-murloc: test bots (proof of concept), making a bot ready to play: level, spells, equipment.
 *
 * Spells: everything the class trainers and weapon masters teach at the level, and what the bot's AI casts (some of it
 * comes from quests).
 *
 * Equipment: the best items for the role among those the world gives out (loot, vendors, quest rewards), by item level
 * and stats: up to rare below level 60, epics too at 60, never above item level MurlocBots.MaxItemLevel. No enchants,
 * trinkets or sets.
 *
 * This program is free software; you can redistribute it and/or modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either version 2 of the License, or (at your option) any
 * later version.
 */

#include "MurlocBotsSetup.h"
#include "Config.h"
#include "DatabaseEnv.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Trainer.h"
#include <algorithm>
#include <functional>
#include <vector>

using MurlocBots::Role;

namespace
{
constexpr uint8 EPIC_LEVEL = 60;
constexpr uint32 ITEM_LEVEL_MARGIN = 6;     // below 60: items this much above the bot's level at most
constexpr uint32 AMMO_COUNT = 1000;

void SetBotLevel(Player* bot, uint8 level)
{
    if (bot->GetLevel() == level)
        return;
    bot->GiveLevel(level);
    bot->InitTalentForLevel();
    bot->SetXP(0);
}

void TeachSpells(Player* bot)
{
    // a rank is taught once the one before is known: several passes
    for (uint32 pass = 0; pass < 20; ++pass)
    {
        uint32 learned = 0;
        for (auto const& [id, trainer] : sObjectMgr->GetTrainers())
            if (trainer.GetType() == Trainer::Type::None)    // class trainers and weapon masters
                learned += trainer.TeachAvailableSpellsFree(bot);
        if (!learned)
            break;
    }
    MurlocBots::LearnCombatSpells(bot);
}

// weapon and defense skills at the level, or the bot misses nearly every swing
void MaxCombatSkills(Player* bot)
{
    uint16 const maxSkill = bot->GetLevel() * 5;
    auto const raise = [bot, maxSkill](uint32 skill)
    {
        if (skill && bot->HasSkill(skill))
            bot->SetSkill(skill, bot->GetSkillStep(skill), maxSkill, maxSkill);
    };

    raise(SKILL_DEFENSE);
    for (uint8 slot : { EQUIPMENT_SLOT_MAINHAND, EQUIPMENT_SLOT_OFFHAND, EQUIPMENT_SLOT_RANGED })
        if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            raise(item->GetTemplate()->GetSkill());
}

// every item players can get in this world: the client data alone also holds test and unused items
std::vector<ItemTemplate const*> const& ObtainableItems()
{
    static std::vector<ItemTemplate const*> const items = []
    {
        std::vector<ItemTemplate const*> list;
        if (QueryResult result = WorldDatabase.Query("SELECT CAST(Item AS UNSIGNED) FROM ("
            "SELECT Item FROM creature_loot_template WHERE ItemType = 0 "
            "UNION SELECT Item FROM reference_loot_template WHERE ItemType = 0 "
            "UNION SELECT Item FROM gameobject_loot_template WHERE ItemType = 0 "
            "UNION SELECT item FROM npc_vendor WHERE type = 1 "
            "UNION SELECT RewardItem1 FROM quest_template UNION SELECT RewardItem2 FROM quest_template "
            "UNION SELECT RewardItem3 FROM quest_template UNION SELECT RewardItem4 FROM quest_template "
            "UNION SELECT RewardChoiceItemID1 FROM quest_template UNION SELECT RewardChoiceItemID2 FROM quest_template "
            "UNION SELECT RewardChoiceItemID3 FROM quest_template UNION SELECT RewardChoiceItemID4 FROM quest_template "
            "UNION SELECT RewardChoiceItemID5 FROM quest_template UNION SELECT RewardChoiceItemID6 FROM quest_template"
            ") AS obtainable"))
            do
                if (ItemTemplate const* item = sObjectMgr->GetItemTemplate(uint32(result->Fetch()[0].GetUInt64())))
                    list.push_back(item);
            while (result->NextRow());
        return list;
    }();
    return items;
}

bool FitsLevel(ItemTemplate const* item, uint8 level, uint32 maxItemLevel)
{
    return item->GetBaseRequiredLevel() <= int32(level) && item->GetBaseItemLevel() <= maxItemLevel
        && item->GetQuality() >= ITEM_QUALITY_NORMAL && item->GetQuality() <= uint32(level >= EPIC_LEVEL ? ITEM_QUALITY_EPIC : ITEM_QUALITY_RARE)
        && !item->GetRequiredSkill() && !item->GetRequiredSpell() && !item->GetRequiredReputationFaction()
        && !item->GetDuration() && !item->GetHolidayID();
}

bool IsCaster(Player const* bot, Role role)
{
    switch (bot->GetClass())
    {
        case CLASS_MAGE:
        case CLASS_PRIEST:
        case CLASS_WARLOCK:
            return true;
        case CLASS_SHAMAN:
        case CLASS_DRUID:
        case CLASS_PALADIN:
            return role == Role::Healer || (role == Role::Damage && bot->GetClass() != CLASS_PALADIN);
        default:
            return false;
    }
}

// item level, raised for the stats the role wants and lowered for the ones it wastes
int32 Score(ItemTemplate const* item, Player const* bot, Role role)
{
    bool const caster = IsCaster(bot, role);
    bool const agile = bot->GetClass() == CLASS_ROGUE || bot->GetClass() == CLASS_HUNTER;
    int32 share = 0;    // in 1/10000 of the item's stat budget
    for (uint32 i = 0; i < MAX_ITEM_PROTO_STATS; ++i)
    {
        int32 const percent = item->GetStatPercentEditor(i);
        switch (item->GetStatModifierBonusStat(i))
        {
            case ITEM_MOD_STAMINA:
                share += role == Role::Tank ? percent * 2 : percent / 2;
                break;
            case ITEM_MOD_INTELLECT:
            case ITEM_MOD_SPIRIT:
            case ITEM_MOD_SPELL_POWER:
            case ITEM_MOD_SPELL_HEALING_DONE:
            case ITEM_MOD_SPELL_DAMAGE_DONE:
                share += caster ? percent : -percent;
                break;
            case ITEM_MOD_STRENGTH:
                share += caster ? -percent : agile ? 0 : percent;
                break;
            case ITEM_MOD_AGILITY:
            case ITEM_MOD_ATTACK_POWER:
                share += caster ? -percent : agile ? percent : percent / 2;
                break;
            default:
                break;
        }
    }
    int32 const itemLevel = int32(item->GetBaseItemLevel());
    return itemLevel * 100 + itemLevel * std::clamp(share, -10000, 20000) / 200;
}

// the heaviest armor the class wears at this level (subclass of cloth, leather, mail or plate)
uint32 BestArmor(Player const* bot)
{
    bool const veteran = bot->GetLevel() >= 40;
    switch (bot->GetClass())
    {
        case CLASS_WARRIOR:
        case CLASS_PALADIN: return veteran ? ITEM_SUBCLASS_ARMOR_PLATE : ITEM_SUBCLASS_ARMOR_MAIL;
        case CLASS_HUNTER:
        case CLASS_SHAMAN:  return veteran ? ITEM_SUBCLASS_ARMOR_MAIL : ITEM_SUBCLASS_ARMOR_LEATHER;
        case CLASS_ROGUE:
        case CLASS_DRUID:   return ITEM_SUBCLASS_ARMOR_LEATHER;
        default:            return ITEM_SUBCLASS_ARMOR_CLOTH;
    }
}

using Filter = std::function<bool(ItemTemplate const*)>;

// puts the best item the filter accepts and the bot can wear in the slot
bool Wear(Player* bot, Role role, std::vector<ItemTemplate const*> const& pool, uint8 slot, Filter const& filter)
{
    uint32 const armor = BestArmor(bot);
    std::vector<std::pair<int32, uint32>> candidates;   // score, entry
    for (ItemTemplate const* item : pool)
        if (filter(item))
        {
            int32 score = Score(item, bot, role);
            if (item->IsArmor() && item->GetSubClass() == armor)
                score += int32(item->GetBaseItemLevel()) * 60;
            candidates.emplace_back(score, item->GetId());
        }
    std::sort(candidates.begin(), candidates.end(), std::greater<>());

    for (auto const& [score, entry] : candidates)
    {
        uint16 position = 0;
        if (bot->CanEquipNewItem(slot, position, entry, false) == EQUIP_ERR_OK)
            return bot->EquipNewItem(position, entry, ItemContext::NONE, true) != nullptr;
    }
    return false;
}

Filter ArmorFor(Player const* bot, std::initializer_list<InventoryType> types)
{
    uint32 const armor = BestArmor(bot);
    return [armor, types = std::vector<InventoryType>(types)](ItemTemplate const* item)
    {
        return item->IsArmor() && item->GetSubClass() >= ITEM_SUBCLASS_ARMOR_CLOTH && item->GetSubClass() <= armor
            && std::find(types.begin(), types.end(), item->GetInventoryType()) != types.end();
    };
}

Filter Jewel(InventoryType type)
{
    return [type](ItemTemplate const* item) { return item->GetInventoryType() == type; };
}

Filter Weapon(std::initializer_list<InventoryType> types, std::initializer_list<uint32> subclasses)
{
    return [types = std::vector<InventoryType>(types), subclasses = std::vector<uint32>(subclasses)](ItemTemplate const* item)
    {
        return item->IsWeapon() && std::find(types.begin(), types.end(), item->GetInventoryType()) != types.end()
            && std::find(subclasses.begin(), subclasses.end(), item->GetSubClass()) != subclasses.end();
    };
}

void WearWeapons(Player* bot, Role role, std::vector<ItemTemplate const*> const& pool)
{
    Filter const oneHand = Weapon({ INVTYPE_WEAPON, INVTYPE_WEAPONMAINHAND },
        { ITEM_SUBCLASS_WEAPON_AXE, ITEM_SUBCLASS_WEAPON_MACE, ITEM_SUBCLASS_WEAPON_SWORD, ITEM_SUBCLASS_WEAPON_DAGGER });
    Filter const twoHand = Weapon({ INVTYPE_2HWEAPON }, { ITEM_SUBCLASS_WEAPON_AXE2, ITEM_SUBCLASS_WEAPON_MACE2,
        ITEM_SUBCLASS_WEAPON_SWORD2, ITEM_SUBCLASS_WEAPON_POLEARM });
    Filter const staff = Weapon({ INVTYPE_2HWEAPON }, { ITEM_SUBCLASS_WEAPON_STAFF });
    Filter const shield = Jewel(INVTYPE_SHIELD);

    auto const wear = [&](uint8 slot, Filter const& filter) { return Wear(bot, role, pool, slot, filter); };
    auto const oneHandAndShield = [&]
    {
        wear(EQUIPMENT_SLOT_MAINHAND, oneHand);
        wear(EQUIPMENT_SLOT_OFFHAND, shield);
    };

    switch (bot->GetClass())
    {
        case CLASS_WARRIOR:
        case CLASS_PALADIN:
            if (role == Role::Damage && wear(EQUIPMENT_SLOT_MAINHAND, twoHand))
                break;
            oneHandAndShield();
            break;
        case CLASS_SHAMAN:
            oneHandAndShield();
            break;
        case CLASS_ROGUE:
        {
            Filter const light = Weapon({ INVTYPE_WEAPON, INVTYPE_WEAPONMAINHAND },
                { ITEM_SUBCLASS_WEAPON_DAGGER, ITEM_SUBCLASS_WEAPON_SWORD, ITEM_SUBCLASS_WEAPON_MACE });
            wear(EQUIPMENT_SLOT_MAINHAND, light);
            wear(EQUIPMENT_SLOT_OFFHAND, Weapon({ INVTYPE_WEAPON, INVTYPE_WEAPONOFFHAND },
                { ITEM_SUBCLASS_WEAPON_DAGGER, ITEM_SUBCLASS_WEAPON_SWORD, ITEM_SUBCLASS_WEAPON_MACE }));
            break;
        }
        case CLASS_HUNTER:
            if (!wear(EQUIPMENT_SLOT_MAINHAND, twoHand) && !wear(EQUIPMENT_SLOT_MAINHAND, staff))
                wear(EQUIPMENT_SLOT_MAINHAND, oneHand);
            wear(EQUIPMENT_SLOT_RANGED, Weapon({ INVTYPE_RANGED, INVTYPE_RANGEDRIGHT },
                { ITEM_SUBCLASS_WEAPON_BOW, ITEM_SUBCLASS_WEAPON_GUN, ITEM_SUBCLASS_WEAPON_CROSSBOW }));
            break;
        default:    // mage, priest, warlock, druid
            if (!wear(EQUIPMENT_SLOT_MAINHAND, staff))
                wear(EQUIPMENT_SLOT_MAINHAND, oneHand);
            if (bot->GetClass() != CLASS_DRUID)
                wear(EQUIPMENT_SLOT_RANGED, Weapon({ INVTYPE_RANGEDRIGHT }, { ITEM_SUBCLASS_WEAPON_WAND }));
            break;
    }
}

void StockAmmo(Player* bot, std::vector<ItemTemplate const*> const& pool)
{
    if (!bot->NeedsAmmo())
        return;
    uint32 const weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED)->GetTemplate()->GetSubClass();
    uint32 const kind = weapon == ITEM_SUBCLASS_WEAPON_GUN ? ITEM_SUBCLASS_BULLET : ITEM_SUBCLASS_ARROW;
    ItemTemplate const* best = nullptr;
    for (ItemTemplate const* item : pool)
        if (item->GetClass() == ITEM_CLASS_PROJECTILE && item->GetSubClass() == kind
            && (!best || item->GetBaseItemLevel() > best->GetBaseItemLevel()))
            best = item;
    if (!best)
        return;
    if (uint32 const have = bot->GetItemCount(best->GetId()); have < AMMO_COUNT / 2)
        bot->AddItem(best->GetId(), AMMO_COUNT - have);
    bot->SetPreferDrawableAmmo(true);
    bot->AutoSelectAmmo();
}

void Dress(Player* bot, Role role)
{
    uint32 const cap = uint32(sConfigMgr->GetIntDefault("MurlocBots.MaxItemLevel", 60, true));
    uint32 const maxItemLevel = bot->GetLevel() >= EPIC_LEVEL ? cap : std::min(bot->GetLevel() + ITEM_LEVEL_MARGIN, cap);
    std::vector<ItemTemplate const*> pool;
    for (ItemTemplate const* item : ObtainableItems())
        if (FitsLevel(item, bot->GetLevel(), maxItemLevel))
            pool.push_back(item);

    for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
        if (slot != EQUIPMENT_SLOT_BODY && slot != EQUIPMENT_SLOT_TABARD && bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            bot->DestroyItem(INVENTORY_SLOT_BAG_0, slot, true);

    std::pair<uint8, Filter> const slots[] =
    {
        { EQUIPMENT_SLOT_HEAD,      ArmorFor(bot, { INVTYPE_HEAD }) },
        { EQUIPMENT_SLOT_NECK,      Jewel(INVTYPE_NECK) },
        { EQUIPMENT_SLOT_SHOULDERS, ArmorFor(bot, { INVTYPE_SHOULDERS }) },
        { EQUIPMENT_SLOT_CHEST,     ArmorFor(bot, { INVTYPE_CHEST, INVTYPE_ROBE }) },
        { EQUIPMENT_SLOT_WAIST,     ArmorFor(bot, { INVTYPE_WAIST }) },
        { EQUIPMENT_SLOT_LEGS,      ArmorFor(bot, { INVTYPE_LEGS }) },
        { EQUIPMENT_SLOT_FEET,      ArmorFor(bot, { INVTYPE_FEET }) },
        { EQUIPMENT_SLOT_WRISTS,    ArmorFor(bot, { INVTYPE_WRISTS }) },
        { EQUIPMENT_SLOT_HANDS,     ArmorFor(bot, { INVTYPE_HANDS }) },
        { EQUIPMENT_SLOT_FINGER1,   Jewel(INVTYPE_FINGER) },
        { EQUIPMENT_SLOT_FINGER2,   Jewel(INVTYPE_FINGER) },
        { EQUIPMENT_SLOT_BACK,      Jewel(INVTYPE_CLOAK) }
    };
    for (auto const& [slot, filter] : slots)
        Wear(bot, role, pool, slot, filter);

    WearWeapons(bot, role, pool);
    StockAmmo(bot, pool);
}
}

namespace MurlocBots
{
void Setup(Player* bot, Role role, uint8 level, bool outfit)
{
    SetBotLevel(bot, level);
    if (outfit)
    {
        TeachSpells(bot);
        Dress(bot, role);
    }
    MaxCombatSkills(bot);
    bot->SetFullHealth();
    if (bot->GetMaxPower(POWER_MANA) > 0)
        bot->SetFullPower(POWER_MANA);
}
}
