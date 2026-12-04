/*
 * disco-murloc: test bots (proof of concept).
 *
 *   .mbot create [level]   a dungeon group with you: a tank, a healer and two damage dealers, from the bot account
 *                          (MurlocBots.Account), creating the characters it is short of. At that level (yours by
 *                          default), with their spells and gear (MurlocBotsSetup.cpp)
 *   .mbot raid [10|20|40] [level]   the same for a raid of that size, you included (10 by default)
 *   .mbot add [count]      log in other characters of your own account (4 by default)
 *   .mbot pull             your tank goes for the creature you have selected
 *   .mbot role tank|heal|dps   give the selected bot another role
 *   .mbot list             your bots, their class and role
 *   .mbot remove           log them out
 *
 * Bots join your group, follow you, fight what you fight and defend you, in their role
 * (MurlocBotsCombat.cpp).
 *
 * The bots are real characters and their new level is saved: use characters made for testing, on a test server.
 *
 * This program is free software; you can redistribute it and/or modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either version 2 of the License, or (at your option) any
 * later version.
 */

#include "MurlocBotsCombat.h"
#include "MurlocBotsFormation.h"
#include "MurlocBotsSetup.h"
#include "AccountMgr.h"
#include "AsyncCallbackProcessor.h"
#include "BattlenetAccountMgr.h"
#include "CharacterCache.h"
#include "CharacterPackets.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "CombatManager.h"
#include "Config.h"
#include "CryptoRandom.h"
#include "DB2Stores.h"
#include "DatabaseEnv.h"
#include "Group.h"
#include "GroupMgr.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "LoginQueryHolder.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MovementDefines.h"
#include "MovementPackets.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Opcodes.h"
#include "Player.h"
#include "QueryHolder.h"
#include "RBAC.h"
#include "Random.h"
#include "RealmList.h"
#include "ScriptMgr.h"
#include "Transaction.h"
#include "Util.h"
#include "World.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>
#include <array>
#include <memory>
#include <vector>

using namespace Trinity::ChatCommands;
using MurlocBots::Role;

namespace
{
constexpr uint32 PARTY_BOTS = 4;            // a full party with its owner
constexpr uint32 MAX_BOTS = 39;             // a full raid with its owner
constexpr float TELEPORT_DISTANCE = 60.0f;  // farther than this, a bot is brought to its owner
constexpr float JUMP_DISTANCE = 25.0f;     // an owner that moved this far in one world tick has teleported
constexpr uint32 SUMMON_RETRY = 3000;       // ms before trying again to join an owner that is still away
constexpr uint32 THINK_INTERVAL = 300;      // ms between two spell decisions of a bot

// the characters created for a role, taken in turn
struct BotKind
{
    Races Race;
    Classes Class;
};

std::vector<BotKind> KindsFor(Role role, Team team)
{
    bool const horde = team == HORDE;
    switch (role)
    {
        case Role::Tank:
            return horde ? std::vector<BotKind>{ { RACE_TAUREN, CLASS_WARRIOR }, { RACE_ORC, CLASS_WARRIOR } }
                : std::vector<BotKind>{ { RACE_HUMAN, CLASS_WARRIOR }, { RACE_DWARF, CLASS_WARRIOR } };
        case Role::Healer:
            return horde ? std::vector<BotKind>{ { RACE_TROLL, CLASS_PRIEST }, { RACE_ORC, CLASS_SHAMAN }, { RACE_TAUREN, CLASS_DRUID } }
                : std::vector<BotKind>{ { RACE_DWARF, CLASS_PRIEST }, { RACE_HUMAN, CLASS_PALADIN }, { RACE_NIGHTELF, CLASS_DRUID } };
        default:
            return horde ? std::vector<BotKind>{ { RACE_ORC, CLASS_ROGUE }, { RACE_TROLL, CLASS_MAGE }, { RACE_UNDEAD_PLAYER, CLASS_WARLOCK } }
                : std::vector<BotKind>{ { RACE_NIGHTELF, CLASS_ROGUE }, { RACE_GNOME, CLASS_MAGE }, { RACE_HUMAN, CLASS_WARLOCK } };
    }
}

// the roles of the bots of a group of that size: the owner takes one damage place
std::vector<Role> Composition(uint32 size)
{
    uint32 const tanks = size >= 40 ? 4 : size >= 20 ? 3 : size >= 10 ? 2 : 1;
    uint32 const healers = size >= 40 ? 10 : size >= 20 ? 5 : size >= 10 ? 3 : 1;
    std::vector<Role> roles(tanks, Role::Tank);
    roles.insert(roles.end(), healers, Role::Healer);
    roles.insert(roles.end(), size - 1 - tanks - healers, Role::Damage);
    return roles;
}

std::string FreeName(LocaleConstant locale)
{
    static char const* const syllables[] = { "mur", "lok", "gar", "zug", "tho", "ran", "bel", "dor", "ka", "vin", "mi", "rok" };
    for (uint32 attempt = 0; attempt < 100; ++attempt)
    {
        std::string name;
        for (uint32 i = urand(2, 3); i > 0; --i)
            name += syllables[urand(0, std::size(syllables) - 1)];

        if (normalizePlayerName(name) && ObjectMgr::CheckPlayerName(name, locale, true) == CHAR_NAME_SUCCESS
            && !sObjectMgr->IsReservedName(name) && !sCharacterCache->GetCharacterCacheByName(name))
            return name;
    }
    return std::string();
}

// the first choice the race and class can take for each appearance option
void DefaultAppearance(WorldSession const& session, WorldPackets::Character::CharacterCreateInfo& info)
{
    std::vector<ChrCustomizationOptionEntry const*> const* options = sDB2Manager.GetCustomiztionOptions(info.Race, info.Sex);
    if (!options)
        return;

    std::vector<UF::ChrCustomizationChoice> choices;
    auto const allowed = [&](uint32 reqId, bool withDependentChoices)
    {
        ChrCustomizationReqEntry const* req = sChrCustomizationReqStore.LookupEntry(reqId);
        return !req || session.MeetsChrCustomizationReq(req, Races(info.Race), Classes(info.Class), withDependentChoices,
            { choices.data(), choices.data() + choices.size() });
    };

    for (ChrCustomizationOptionEntry const* option : *options)
    {
        std::vector<ChrCustomizationChoiceEntry const*> const* optionChoices = sDB2Manager.GetCustomiztionChoices(option->ID);
        if (!optionChoices || !allowed(option->ChrCustomizationReqID, false))
            continue;

        for (ChrCustomizationChoiceEntry const* choice : *optionChoices)
        {
            if (!allowed(choice->ChrCustomizationReqID, false))
                continue;

            UF::ChrCustomizationChoice& added = choices.emplace_back();
            added.ChrCustomizationOptionID = option->ID;
            added.ChrCustomizationChoiceID = choice->ID;
            break;
        }
    }

    std::sort(choices.begin(), choices.end(), [](UF::ChrCustomizationChoice const& left, UF::ChrCustomizationChoice const& right)
    {
        return left.ChrCustomizationOptionID < right.ChrCustomizationOptionID;
    });
    session.NormalizeDependentChoices(Races(info.Race), Classes(info.Class), choices.data(), choices.size());

    // drop what the other choices still rule out
    for (UF::ChrCustomizationChoice const& choice : choices)
        if (std::vector<ChrCustomizationChoiceEntry const*> const* optionChoices = sDB2Manager.GetCustomiztionChoices(choice.ChrCustomizationOptionID))
            for (ChrCustomizationChoiceEntry const* entry : *optionChoices)
                if (entry->ID == choice.ChrCustomizationChoiceID && allowed(entry->ChrCustomizationReqID, true))
                    info.Customizations.push_back(choice);
}

// A session without a client: nothing is ever sent.
// the account a bot's character is on
struct Account
{
    uint32 Id = 0;
    std::string Name;
    uint32 BattlenetId = 0;
};

class BotSession final : public WorldSession
{
public:
    // the client settings are the owner's
    BotSession(WorldSession const& owner, Account const& account)
        : WorldSession(account.Id, std::string(account.Name), account.BattlenetId, std::string(),
            nullptr, SEC_PLAYER, owner.GetAccountExpansion(), 0, std::string(owner.GetOS()), owner.GetTimezoneOffset(),
            owner.GetClientBuild(), owner.GetClientBuildVariant(), owner.GetSessionDbcLocale(), 0, false, true)
    {
        LoadPermissions();
    }

    void SendPacket(WorldPacket const* /*packet*/, bool /*forced*/ = false) override { }

    bool Login(ObjectGuid guid)
    {
        std::shared_ptr<LoginQueryHolder> holder = std::make_shared<LoginQueryHolder>(GetAccountId(), guid);
        if (!holder->Initialize())
            return false;

        _login.AddCallback(CharacterDatabase.DelayQueryHolder(holder)).AfterComplete([this](SQLQueryHolderBase const& result)
        {
            HandlePlayerLogin(static_cast<LoginQueryHolder const&>(result));
        });
        return true;
    }

    // a new level 1 character on this account, logged in once it is saved (as WorldSession::HandleCharCreateOpcode)
    bool Create(BotKind kind, uint32 charactersOnAccount, ObjectGuid& guid)
    {
        WorldPackets::Character::CharacterCreateInfo info;
        info.Race = kind.Race;
        info.Class = kind.Class;
        info.Sex = GENDER_MALE;
        info.Name = FreeName(GetSessionDbcLocale());
        if (info.Name.empty() || !sObjectMgr->GetPlayerInfo(info.Race, info.Class))
            return false;
        DefaultAppearance(*this, info);

        std::shared_ptr<Player> character(new Player(this), [](Player* player)
        {
            player->CleanupsBeforeDelete();
            delete player;
        });
        character->GetMotionMaster()->Initialize();
        if (!character->Create(sObjectMgr->GetGenerator<HighGuid::Player>().Generate(), &info))
            return false;
        character->setCinematic(1);
        character->SetAtLoginFlag(AT_LOGIN_FIRST);

        CharacterDatabaseTransaction characterData = CharacterDatabase.BeginTransaction();
        LoginDatabaseTransaction accountData = LoginDatabase.BeginTransaction();
        character->SaveToDB(accountData, characterData, true);

        LoginDatabasePreparedStatement* stmt = LoginDatabase.GetPreparedStatement(LOGIN_REP_REALM_CHARACTERS);
        stmt->setUInt32(0, charactersOnAccount + 1);
        stmt->setUInt32(1, GetAccountId());
        stmt->setUInt32(2, sRealmList->GetCurrentRealmId().Realm);
        accountData->Append(stmt);

        guid = character->GetGUID();
        sScriptMgr->OnPlayerCreate(character.get());
        // known at once, so the next bot does not take the same name
        sCharacterCache->AddCharacterCacheEntry(guid, GetAccountId(), info.Name, info.Sex, info.Race, info.Class,
            character->GetLevel(), false);

        _save.AddCallback(CharacterDatabase.AsyncCommitTransaction(characterData))
            .AfterComplete([this, accountData, guid, name = info.Name](bool success)
        {
            if (success)
            {
                LoginDatabase.CommitTransaction(accountData);
                if (Login(guid))
                    return;
            }
            else
                sCharacterCache->DeleteCharacterCacheEntry(guid, name);
            KickPlayer("MurlocBots: the new character could not be saved or loaded");
        });
        return true;
    }

    void ProcessLogin()
    {
        _save.ProcessReadyCallbacks();
        _login.ProcessReadyCallbacks();
    }

private:
    AsyncCallbackProcessor<TransactionCallback> _save;
    AsyncCallbackProcessor<SQLQueryHolderCallback> _login;
};

struct Bot
{
    ObjectGuid Owner;
    ObjectGuid Guid;
    std::unique_ptr<BotSession> Session;
    Role Job = Role::Damage;
    float Slack = 3.0f;     // how far it lets its owner go before setting off
    MurlocBots::Spot Spot;  // back lines: where it stands in the current fight
    ObjectGuid Pull;        // tank: the creature it was told to go for
    uint32 ThinkTimer = 0;
    uint32 SeenMap = 0;     // where the owner was at the last update, to notice its teleports
    uint32 SeenInstance = 0;
    Position SeenAt;
    uint32 SummonTimer = 0;
    bool Called = false;    // the owner teleported: join it
    bool Refused = false;   // its map did not take the bot, and the owner has been told
    uint8 Level = 1;
    bool Outfit = false;    // a character of the bot account: it gets spells and gear
    bool NeedsSetup = true;
    bool Joined = false;
    bool Gone = false;
};

std::vector<Bot> Bots;      // only touched from the world thread: chat commands and OnBeforeMapsUpdate

void Remove(Bot& bot)
{
    if (Player* player = bot.Session->GetPlayer())
    {
        if (player->GetGroup())
            player->RemoveFromGroup();
        bot.Session->LogoutPlayer(true);
    }
    bot.Gone = true;
}

// next to the owner, at the bot's own place: never all on the same point
bool TeleportToOwner(Player* player, Player* owner, Position const& place)
{
    Optional<uint32> instanceId;
    if (owner->GetMap()->Instanceable())
        instanceId = owner->GetInstanceId();
    // a raid takes no party in, and the owner may have got there as a game master
    if (Group* group = player->GetGroup(); group && owner->GetMap()->IsRaid() && !group->isRaidGroup())
        group->ConvertToRaid();
    return player->TeleportTo(owner->GetMapId(), place.GetPositionX(), place.GetPositionY(), place.GetPositionZ(),
        owner->GetOrientation(), TELE_TO_NONE, instanceId);
}

char const* RefusalText(uint32 reason)
{
    switch (reason)
    {
        case TRANSFER_ABORT_MAX_PLAYERS:        return "the instance is full";
        case TRANSFER_ABORT_NEED_GROUP:         return "it needs a raid group";
        case TRANSFER_ABORT_ZONE_IN_COMBAT:     return "an encounter is in progress";
        case TRANSFER_ABORT_DIFFICULTY:         return "it does not meet the level or entry conditions";
        default:                                return "the map refuses it (saved to another instance, or an entry condition)";
    }
}

// There is no client to confirm a teleport: the server does it.
void ConfirmTeleport(BotSession* session, Player* player)
{
    if (player->GetTeleportState() == TeleportState::WaitingForTeleportAck)
    {
        WorldPackets::Movement::MoveTeleportAck ack{ WorldPacket(CMSG_MOVE_TELEPORT_ACK) };
        ack.MoverGUID = player->GetGUID();
        session->HandleMoveTeleportAck(ack);
    }
    else if (player->GetTeleportState() == TeleportState::WaitingForSuspendTokenResponse
        || player->GetTeleportState() == TeleportState::WaitingForWorldPortAck)
        session->HandleMoveWorldportAck();
}

bool JoinOwner(Player* player, Player* owner, Position const& place)
{
    // The core sees nothing for a player until its client has synced time (Player::CanNeverSee). A bot has no client: without this
    // no target is valid for it, so it follows but never fights.
    player->SetPlayerLocalFlag(PLAYER_LOCAL_FLAG_OVERRIDE_TRANSPORT_SERVER_TIME);

    if (player->GetGroup())
        player->RemoveFromGroup();

    Group* group = owner->GetGroup();
    if (!group)
    {
        group = new Group();
        if (!group->Create(owner))
        {
            delete group;
            return false;
        }
        sGroupMgr->AddGroup(group);
    }

    uint32 const bots = std::count_if(Bots.begin(), Bots.end(), [owner](Bot const& bot) { return !bot.Gone && bot.Owner == owner->GetGUID(); });
    if (!group->isRaidGroup() && bots > PARTY_BOTS)
        group->ConvertToRaid();
    if (group->IsFull() || !group->AddMember(player))
        return false;
    group->BroadcastGroupUpdate();

    if (!player->IsAlive())
    {
        player->ResurrectPlayer(1.0f);
        player->SpawnCorpseBones();
    }
    player->SetFullHealth();

    TeleportToOwner(player, owner, place);
    return true;
}

std::vector<ObjectGuid> TanksOf(ObjectGuid owner)
{
    std::vector<ObjectGuid> tanks;
    for (Bot const& bot : Bots)
        if (!bot.Gone && bot.Owner == owner && bot.Job == Role::Tank)
            tanks.push_back(bot.Guid);
    return tanks;
}

// What a bot fights. A tank: the creature it was told to pull, then whatever hits someone else. Then, for everyone: what
// the owner attacks, what the main tank fights, and whoever fights the owner or the bot
Unit* FindTarget(Bot& bot, Player* player, Player* owner, std::vector<ObjectGuid> const& tanks)
{
    auto const canFight = [player](Unit* unit) { return unit && unit->IsAlive() && player->IsValidAttackTarget(unit); };

    if (bot.Job == Role::Tank)
    {
        if (!bot.Pull.IsEmpty())
        {
            Unit* pulled = ObjectAccessor::GetUnit(*player, bot.Pull);
            if (!canFight(pulled) || pulled->IsInCombatWith(player))
                bot.Pull.Clear();    // done: from now on it is a fight like another
            if (canFight(pulled))
                return pulled;
        }
        if (Unit* loose = MurlocBots::LooseEnemy(player, tanks); canFight(loose))
            return loose;
        // a tank stays on what it has
        if (Unit* current = player->GetVictim(); canFight(current) && current->IsInCombatWith(player))
            return current;
    }

    if (Unit* victim = owner->GetVictim(); canFight(victim))
        return victim;
    // casters have no victim: the selected enemy they are fighting
    if (Unit* selected = owner->GetSelectedUnit(); canFight(selected) && selected->IsInCombatWith(owner))
        return selected;
    // assist the main tank
    if (bot.Job != Role::Tank && !tanks.empty())
        if (Player* tank = ObjectAccessor::FindPlayer(tanks.front()))
            if (Unit* victim = tank->GetVictim(); canFight(victim) && victim->IsInCombatWith(tank))
                return victim;
    // keep the current target as long as it is part of the fight
    if (Unit* current = player->GetVictim(); canFight(current) && (current->IsInCombatWith(owner) || current->IsInCombatWith(player)))
        return current;

    // defend: every creature in combat with them (casters and ranged too), then anyone hitting them (players)
    for (Player* defended : { owner, player })
    {
        for (auto const& [guid, reference] : defended->GetCombatManager().GetPvECombatRefs())
            if (Unit* enemy = reference->GetOther(defended); canFight(enemy))
                return enemy;
        for (Unit* attacker : defended->getAttackers())
            if (canFight(attacker))
                return attacker;
    }
    return nullptr;
}

// the place of the bot among those of its owner standing on the same line
MurlocBots::Rank RankOf(Bot const& self, MurlocBots::Line line)
{
    MurlocBots::Rank rank{ 0, 0 };
    for (Bot const& bot : Bots)
    {
        Player const* player = !bot.Gone && bot.Owner == self.Owner ? bot.Session->GetPlayer() : nullptr;
        if (!player || MurlocBots::LineOf(player->GetClass(), bot.Job) != line)
            continue;
        if (&bot == &self)
            rank.Index = rank.Count;
        ++rank.Count;
    }
    return rank;
}

// the place of the bot among all those of its owner
MurlocBots::Rank RankAmongAll(Bot const& self)
{
    MurlocBots::Rank rank{ 0, 0 };
    for (Bot const& bot : Bots)
    {
        if (bot.Gone || bot.Owner != self.Owner)
            continue;
        if (&bot == &self)
            rank.Index = rank.Count;
        ++rank.Count;
    }
    return rank;
}

// moves the bot into the fight or around its owner, then lets its role and class decide
void Act(Bot& bot, Player* player, Player* owner, uint32 diff)
{
    if (player->IsNonMeleeSpellCast(false, false, true))    // let the cast finish
        return;

    std::vector<ObjectGuid> const tanks = TanksOf(bot.Owner);
    Unit* target = FindTarget(bot, player, owner, tanks);
    if (target)
    {
        // healers place themselves around what the main tank fights
        Unit* around = target;
        if (bot.Job == Role::Healer && !tanks.empty())
            if (Player* tank = ObjectAccessor::FindPlayer(tanks.front()))
                if (Unit* victim = tank->GetVictim(); victim && tank->GetMap() == player->GetMap())
                    around = victim;
        MurlocBots::Engage(player, bot.Job, RankOf(bot, MurlocBots::LineOf(player->GetClass(), bot.Job)), around, owner, bot.Spot);
    }
    else
    {
        bot.Spot.Taken = false;
        MurlocBots::Escort(player, owner, RankAmongAll(bot), bot.Slack);
    }

    if (bot.ThinkTimer > diff)
        bot.ThinkTimer -= diff;
    else
    {
        bot.ThinkTimer = THINK_INTERVAL;
        // on the way to its spot a damage dealer only walks; a healer still stops to heal
        bool const walking = target && MurlocBots::IsTakingSpot(player);
        if (!walking || bot.Job == Role::Healer)
            MurlocBots::UseClassSpells(player, bot.Job, tanks, walking ? nullptr : target);
    }
}

void RememberOwner(Bot& bot, Player const* owner)
{
    bot.SeenMap = owner->GetMapId();
    bot.SeenInstance = owner->GetInstanceId();
    bot.SeenAt = owner->GetPosition();
}

// brings the bot to its owner; a map that does not take it is tried again, and the owner told why
void Summon(Bot& bot, Player* player, Player* owner, uint32 diff)
{
    if (bot.SummonTimer > diff)
    {
        bot.SummonTimer -= diff;
        return;
    }
    bot.SummonTimer = SUMMON_RETRY;

    if (player->IsNonMeleeSpellCast(false))
        player->InterruptNonMeleeSpells(false);

    uint32 reason = TRANSFER_ABORT_NONE;
    if (player->GetMap() != owner->GetMap())
        reason = Map::PlayerCannotEnter(owner->GetMapId(), player).Reason;
    if (reason == TRANSFER_ABORT_NONE && TeleportToOwner(player, owner, MurlocBots::PlaceAround(owner, RankAmongAll(bot))))
    {
        bot.Called = false;
        bot.Spot.Taken = false;
        return;
    }

    if (!bot.Refused)
    {
        bool const told = std::any_of(Bots.begin(), Bots.end(), [&bot](Bot const& other) { return other.Owner == bot.Owner && other.Refused; });
        bot.Refused = true;
        if (!told)    // one message, not one per bot of a raid
            ChatHandler(owner->GetSession()).PSendSysMessage("Some bots cannot follow you here, %s for one: %s.", player->GetName().c_str(),
                RefusalText(reason));
    }
}

void Update(Bot& bot, uint32 diff)
{
    Player* owner = ObjectAccessor::FindConnectedPlayer(bot.Owner);
    if (!owner || owner->GetSession()->PlayerLogout() || bot.Session->IsKickRequested())
    {
        Remove(bot);
        return;
    }

    Player* player = bot.Session->GetPlayer();
    if (!player)
    {
        bot.Session->ProcessLogin();
        return;
    }

    if (player->IsBeingTeleported())
    {
        ConfirmTeleport(bot.Session.get(), player);
        return;
    }

    // battlegrounds are not handled yet: bots wait outside
    if (!player->IsInWorld() || !owner->IsInWorld() || owner->IsBeingTeleported() || owner->IsInFlight() || owner->InBattleground())
        return;

    if (bot.NeedsSetup && bot.Joined && player->IsAlive() && !player->IsInCombat())
    {
        bot.NeedsSetup = false;
        MurlocBots::Setup(player, bot.Job, bot.Level, bot.Outfit);
        return;
    }

    if (!bot.Joined)
    {
        bot.Joined = true;
        RememberOwner(bot, owner);
        if (!JoinOwner(player, owner, MurlocBots::PlaceAround(owner, RankAmongAll(bot))))
        {
            ChatHandler(owner->GetSession()).PSendSysMessage("%s cannot join your group.", player->GetName().c_str());
            Remove(bot);
        }
        return;
    }

    // teleport, hearthstone, portal, summon: come at once, however far the owner went
    if (owner->GetMapId() != bot.SeenMap || owner->GetInstanceId() != bot.SeenInstance || owner->GetExactDist(&bot.SeenAt) > JUMP_DISTANCE)
    {
        bot.Called = true;
        bot.SummonTimer = 0;
        bot.Refused = false;
    }
    RememberOwner(bot, owner);

    if (!player->IsAlive())
    {
        if (bot.Called || !owner->IsInCombat())
        {
            player->ResurrectPlayer(1.0f);
            player->SpawnCorpseBones();
        }
        return;
    }

    bool const away = player->GetMap() != owner->GetMap() || !player->IsWithinDist(owner, TELEPORT_DISTANCE);
    if (bot.Called || away)
    {
        Summon(bot, player, owner, diff);
        return;
    }
    bot.Refused = false;

    if (!player->HasUnitState(UNIT_STATE_CONTROLLED))
        Act(bot, player, owner, diff);
}

uint32 CountBots(ObjectGuid owner)
{
    return std::count_if(Bots.begin(), Bots.end(), [owner](Bot const& bot) { return !bot.Gone && bot.Owner == owner; });
}

Bot* FindBot(ObjectGuid guid)
{
    for (Bot& bot : Bots)
        if (!bot.Gone && bot.Guid == guid)
            return &bot;
    return nullptr;
}

Account OwnAccount(Player* owner)
{
    WorldSession const* session = owner->GetSession();
    return { session->GetAccountId(), std::string(session->GetAccountName()), session->GetBattlenetAccountId() };
}

// the account of MurlocBots.Account, created at its first use: the bots do not fill up the players' own
Optional<Account> BotAccount(ChatHandler* handler)
{
    std::string email = sConfigMgr->GetStringDefault("MurlocBots.Account", "bots@murlocbots.example", true);
    Utf8ToUpperOnlyLatin(email);

    uint32 battlenetId = Battlenet::AccountMgr::GetId(email);
    if (!battlenetId)
    {
        std::array<uint8, 8> random;    // a password nobody knows
        Trinity::Crypto::GetRandomBytes(random);
        std::string gameAccount;
        if (Battlenet::AccountMgr::CreateBattlenetAccount(email, ByteArrayToHexStr(random), true, &gameAccount) == AccountOpResult::AOR_OK)
        {
            battlenetId = Battlenet::AccountMgr::GetId(email);
            handler->PSendSysMessage("Bot account %s created.", email.c_str());
        }
    }

    if (battlenetId)
        if (QueryResult result = LoginDatabase.PQuery("SELECT id, username FROM account WHERE battlenet_account = {} ORDER BY battlenet_index LIMIT 1",
            battlenetId))
            return Account{ result->Fetch()[0].GetUInt32(), result->Fetch()[1].GetString(), battlenetId };

    handler->PSendSysMessage("No game account for MurlocBots.Account \"%s\": check it, or remove it to get a new one.", email.c_str());
    return {};
}

// outfit: only for the bot account's characters, as it replaces what they wear
Bot MakeBot(Player* owner, Account const& account, Role role, uint8 level, bool outfit)
{
    Bot bot;
    bot.Owner = owner->GetGUID();
    bot.Session = std::make_unique<BotSession>(*owner->GetSession(), account);
    bot.Job = role;
    bot.Level = level;
    bot.Outfit = outfit;
    bot.Slack = frand(2.0f, 5.0f);    // so they do not all set off together
    return bot;
}

// an offline character that can join
struct Spare
{
    ObjectGuid Guid;
    uint8 Class;
};

// total: how many characters the account has
std::vector<Spare> SpareCharacters(Player* owner, Account const& account, uint32& total)
{
    total = 0;
    std::vector<Spare> spares;
    QueryResult result = CharacterDatabase.PQuery("SELECT guid, race, class, online FROM characters WHERE account = {} ORDER BY guid",
        account.Id);
    if (!result)
        return spares;

    do
    {
        ++total;
        Field* fields = result->Fetch();
        ObjectGuid const guid = ObjectGuid::Create<HighGuid::Player>(fields[0].GetUInt64());
        if (fields[3].GetUInt8() || guid == owner->GetGUID() || ObjectAccessor::FindConnectedPlayer(guid) || FindBot(guid))
            continue;
        if (Player::TeamForRace(fields[1].GetUInt8()) != owner->GetTeam() && !sWorld->getBoolConfig(CONFIG_ALLOW_TWO_SIDE_INTERACTION_GROUP))
            continue;
        spares.push_back({ guid, fields[2].GetUInt8() });
    }
    while (result->NextRow());
    return spares;
}

bool AddExisting(Player* owner, Account const& account, ObjectGuid guid, Role role, uint8 level, bool outfit)
{
    Bot bot = MakeBot(owner, account, role, level, outfit);
    bot.Guid = guid;
    if (!bot.Session->Login(guid))
        return false;
    Bots.push_back(std::move(bot));
    return true;
}

bool AddNew(Player* owner, Account const& account, Role role, uint8 level, uint32 charactersOnAccount)
{
    std::vector<BotKind> const kinds = KindsFor(role, Team(owner->GetTeam()));
    uint32 const sameRole = std::count_if(Bots.begin(), Bots.end(),
        [&](Bot const& bot) { return !bot.Gone && bot.Owner == owner->GetGUID() && bot.Job == role; });
    Bot bot = MakeBot(owner, account, role, level, true);
    if (!bot.Session->Create(kinds[sameRole % kinds.size()], charactersOnAccount, bot.Guid))
        return false;
    Bots.push_back(std::move(bot));
    return true;
}

// completes the owner's bots up to a group of that size, with the bot account's offline characters that fit and new ones
// for the rest
void Gather(ChatHandler* handler, uint32 size, Optional<uint32> wantedLevel)
{
    Player* owner = handler->GetSession()->GetPlayer();
    uint32 const maxLevel = sWorld->getIntConfig(CONFIG_MAX_PLAYER_LEVEL);
    uint32 const asked = wantedLevel.value_or(owner->GetLevel());
    if (!asked || asked > maxLevel)
    {
        handler->PSendSysMessage("A level from 1 to %u.", maxLevel);
        return;
    }
    uint8 const level = uint8(asked);

    // the bots already there take the new level
    for (Bot& bot : Bots)
        if (!bot.Gone && bot.Owner == owner->GetGUID() && bot.Outfit && bot.Level != level)
        {
            bot.Level = level;
            bot.NeedsSetup = true;
        }

    std::vector<Role> missing = Composition(size);
    for (Bot const& bot : Bots)
        if (!bot.Gone && bot.Owner == owner->GetGUID())
            if (auto itr = std::find(missing.begin(), missing.end(), bot.Job); itr != missing.end())
                missing.erase(itr);
    uint32 const have = CountBots(owner->GetGUID());
    uint32 const room = size - 1 > have ? size - 1 - have : 0;
    missing.resize(std::min<std::size_t>(missing.size(), room));

    Optional<Account> const account = BotAccount(handler);
    if (!account)
        return;

    uint32 total = 0;
    std::vector<Spare> spares = SpareCharacters(owner, *account, total);
    uint32 added = 0, created = 0;
    for (Role role : missing)
    {
        // a character made for the role; any character can deal damage
        auto itr = std::find_if(spares.begin(), spares.end(), [role](Spare const& spare) { return MurlocBots::DefaultRole(spare.Class) == role; });
        if (itr == spares.end() && role == Role::Damage)
            itr = spares.begin();

        if (itr != spares.end())
        {
            if (AddExisting(owner, *account, itr->Guid, role, level, true))
                ++added;
            spares.erase(itr);
        }
        else if (total < sWorld->getIntConfig(CONFIG_CHARACTERS_PER_REALM) && AddNew(owner, *account, role, level, total))
        {
            ++total;
            ++created;
        }
    }

    handler->PSendSysMessage("%u bot(s) logging in, %u of them new characters.", added + created, created);
    if (added + created < missing.size())
        handler->PSendSysMessage("Could not make the whole group: see the server log, or the bot account has no free character slot.");
}

class murloc_bots_commands : public CommandScript
{
public:
    murloc_bots_commands() : CommandScript("murloc_bots_commands") { }

    std::span<ChatCommandBuilder const> GetCommands() const override
    {
        static ChatCommandTable roleCommands =
        {
            { "tank", HandleRoleTank, rbac::RBAC_PERM_COMMAND_DEBUG, Console::No },
            { "heal", HandleRoleHeal, rbac::RBAC_PERM_COMMAND_DEBUG, Console::No },
            { "dps",  HandleRoleDamage, rbac::RBAC_PERM_COMMAND_DEBUG, Console::No },
        };
        static ChatCommandTable botCommands =
        {
            { "add",    HandleAdd,    rbac::RBAC_PERM_COMMAND_DEBUG, Console::No },
            { "create", HandleCreate, rbac::RBAC_PERM_COMMAND_DEBUG, Console::No },
            { "raid",   HandleRaid,   rbac::RBAC_PERM_COMMAND_DEBUG, Console::No },
            { "pull",   HandlePull,   rbac::RBAC_PERM_COMMAND_DEBUG, Console::No },
            { "role",   roleCommands },
            { "list",   HandleList,   rbac::RBAC_PERM_COMMAND_DEBUG, Console::No },
            { "remove", HandleRemove, rbac::RBAC_PERM_COMMAND_DEBUG, Console::No },
        };
        static ChatCommandTable commands =
        {
            { "mbot", botCommands },
        };
        return commands;
    }

    static bool HandleAdd(ChatHandler* handler, Optional<uint32> count)
    {
        Player* owner = handler->GetSession()->GetPlayer();
        uint32 const wanted = std::min(count.value_or(PARTY_BOTS), MAX_BOTS - std::min(CountBots(owner->GetGUID()), MAX_BOTS));
        Account const account = OwnAccount(owner);
        uint32 total = 0, added = 0;
        for (Spare const& spare : SpareCharacters(owner, account, total))
            if (added < wanted && AddExisting(owner, account, spare.Guid, MurlocBots::DefaultRole(spare.Class), owner->GetLevel(), false))
                ++added;

        if (added)
            handler->PSendSysMessage("%u bot(s) logging in.", added);
        else
            handler->PSendSysMessage("No bot added: no other offline character of your faction on this account. Try .mbot create.");
        return true;
    }

    static bool HandleCreate(ChatHandler* handler, Optional<uint32> level)
    {
        Gather(handler, PARTY_BOTS + 1, level);
        return true;
    }

    static bool HandleRaid(ChatHandler* handler, Optional<uint32> size, Optional<uint32> level)
    {
        uint32 const raidSize = size.value_or(10);
        if (raidSize != 10 && raidSize != 20 && raidSize != 40)
        {
            handler->PSendSysMessage("A raid of 10, 20 or 40.");
            return true;
        }
        Gather(handler, raidSize, level);
        return true;
    }

    static bool HandlePull(ChatHandler* handler)
    {
        Player* owner = handler->GetSession()->GetPlayer();
        Unit* target = owner->GetSelectedUnit();
        std::vector<ObjectGuid> const tanks = TanksOf(owner->GetGUID());
        if (!target || !owner->IsValidAttackTarget(target) || tanks.empty())
        {
            handler->PSendSysMessage("Select an enemy first; you need a tank bot.");
            return true;
        }
        FindBot(tanks.front())->Pull = target->GetGUID();
        return true;
    }

    static bool SetRole(ChatHandler* handler, Role role)
    {
        Player* selected = handler->getSelectedPlayer();
        Bot* bot = selected ? FindBot(selected->GetGUID()) : nullptr;
        if (!bot || bot->Owner != handler->GetSession()->GetPlayer()->GetGUID())
            handler->PSendSysMessage("Select one of your bots.");
        else if ((role == Role::Tank && !MurlocBots::CanTank(selected->GetClass())) || (role == Role::Healer && !MurlocBots::CanHeal(selected->GetClass())))
            handler->PSendSysMessage("%s's class cannot do that.", selected->GetName().c_str());
        else
        {
            bot->Job = role;
            bot->Pull.Clear();
            bot->NeedsSetup = bot->Outfit;    // gear for the new role
            handler->PSendSysMessage("%s is now %s.", selected->GetName().c_str(), RoleName(role));
        }
        return true;
    }

    static bool HandleRoleTank(ChatHandler* handler) { return SetRole(handler, Role::Tank); }
    static bool HandleRoleHeal(ChatHandler* handler) { return SetRole(handler, Role::Healer); }
    static bool HandleRoleDamage(ChatHandler* handler) { return SetRole(handler, Role::Damage); }

    static char const* RoleName(Role role)
    {
        return role == Role::Tank ? "tank" : role == Role::Healer ? "healer" : "damage";
    }

    static bool HandleList(ChatHandler* handler)
    {
        ObjectGuid const owner = handler->GetSession()->GetPlayer()->GetGUID();
        uint32 count = 0;
        for (Bot const& bot : Bots)
            if (!bot.Gone && bot.Owner == owner)
                if (Player const* player = bot.Session->GetPlayer())
                {
                    ChrClassesEntry const* classEntry = sChrClassesStore.LookupEntry(player->GetClass());
                    handler->PSendSysMessage("%s: %s, %s", player->GetName().c_str(),
                        classEntry ? classEntry->Name[handler->GetSessionDbcLocale()] : "?", RoleName(bot.Job));
                    ++count;
                }
        handler->PSendSysMessage("%u bot(s).", count);
        return true;
    }

    static bool HandleRemove(ChatHandler* handler)
    {
        ObjectGuid const owner = handler->GetSession()->GetPlayer()->GetGUID();
        for (Bot& bot : Bots)
            if (!bot.Gone && bot.Owner == owner)
                Remove(bot);
        handler->PSendSysMessage("Bots removed.");
        return true;
    }
};

class murloc_bots_world : public WorldScript
{
public:
    murloc_bots_world() : WorldScript("murloc_bots_world") { }

    void OnBeforeMapsUpdate(uint32 diff) override
    {
        for (Bot& bot : Bots)
            if (!bot.Gone)
                Update(bot, diff);
        std::erase_if(Bots, [](Bot const& bot) { return bot.Gone; });
    }

    void OnShutdown() override
    {
        for (Bot& bot : Bots)
            if (!bot.Gone)
                Remove(bot);
        Bots.clear();
    }
};
}

void AddSC_murloc_bots()
{
    new murloc_bots_commands();
    new murloc_bots_world();
}
