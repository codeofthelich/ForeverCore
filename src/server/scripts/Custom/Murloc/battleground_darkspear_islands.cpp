/*
 * This file is part of the TrinityCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Classic 1.60: Darkspear Islands (BattlemasterList 1157, map 2997), WoW Forever's own battleground.
//
// What the live realm shows of it (sniffed spawns and templates, client tables): four capture points (gameobject type 42:
// Camp, Ruins, Abandoned Tower, Wreck Cove) and one neutral flag in the middle of the channel (type 36), two start gates, the
// Arathi Basin score widget (world states 1776 / 1777 / 1780) and a base widget of its own (world states 30851 - 30858).
// The capture points run themselves in the core (assault, 60 s capture, defend); this script scores them and the flag.
//
// Blizzard's announcement gives the target (first team to 2000 points, also the client's "Earn 2000 resources"), that holding
// more capture points scores faster, and that the flag is brought to a base the team has captured. The rates are not published:
// they are played like Eye of the Storm, the battleground with the same layout (resources every 2 s by bases held, more for
// the flag the more bases are held). Change the numbers in the namespace below once a capture of a live match gives them.

#include "Battleground.h"
#include "BattlegroundMgr.h"
#include "BattlegroundPackets.h"
#include "BattlegroundScript.h"
#include "GameObject.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuras.h"
#include "Timer.h"
#include <algorithm>
#include <array>

namespace DarkspearIslands
{
    static constexpr uint32 MapId = 2997;

    static constexpr uint32 MaxTeamScore = 2000;
    static constexpr uint32 WarningNearVictoryScore = 1600;
    static constexpr Milliseconds TickInterval = 2s;
    // resources per tick and per flag capture for 0..4 bases held (Eye of the Storm)
    static constexpr std::array<uint32, 5> TickPoints = { 0, 1, 2, 5, 10 };
    static constexpr std::array<uint32, 5> FlagPoints = { 0, 75, 85, 100, 500 };
    // resources per bonus honor (Eye of the Storm)
    static constexpr uint32 HonorTicksNormal = 260;
    static constexpr uint32 HonorTicksWeekend = 160;

    // the flag is captured when its carrier comes this close to a capture point his team holds (the live area is not known)
    static constexpr float FlagCaptureRadius = 10.0f;
    static constexpr Milliseconds FlagCheckInterval = 250ms;

    enum GameObjects : uint32
    {
        GO_FLAG                     = 633863,
        GO_ALLIANCE_GATE            = 661004,               // west gate
        GO_HORDE_GATE               = 661005                // east gate
    };

    enum WorldStates : int32
    {
        WS_RESOURCES_ALLIANCE       = 1776,
        WS_RESOURCES_HORDE          = 1777,
        WS_RESOURCES_MAX            = 1780,
        WS_FLAG                     = 31175                 // map icon of the flag (Darkspear Banner), the flag's FlagState
    };

    enum PvpStats : uint32
    {
        PVP_STAT_FLAG_CAPTURES      = 1026,
        PVP_STAT_BASES_ASSAULTED    = 1027,
        PVP_STAT_BASES_DEFENDED     = 1028
    };

    enum Spells : uint32
    {
        SPELL_FLAG                  = 1284560               // the flag's pickup spell (newflag.pickupSpell)
    };

    enum Sounds : uint32
    {
        SOUND_FLAG_PICKED_UP_ALLIANCE   = 8212,
        SOUND_FLAG_PICKED_UP_HORDE      = 8174,
        SOUND_FLAG_CAPTURED_ALLIANCE    = 8173,
        SOUND_FLAG_CAPTURED_HORDE       = 8213,
        SOUND_FLAG_RESET                = 8192,
        SOUND_NEAR_VICTORY_ALLIANCE     = 8457,
        SOUND_NEAR_VICTORY_HORDE        = 8456
    };

    enum Texts : uint32
    {
        // broadcast_text "The Alliance / Horde is near victory!" (not Arathi Basin's 10598 / 10599, which say "over 1200 resources")
        TEXT_ALLIANCE_NEAR_VICTORY  = 63043,
        TEXT_HORDE_NEAR_VICTORY     = 63044,

        // trinity_string (Darkspear Islands world migration)
        STRING_ALLIANCE_TOOK_FLAG   = 29970,
        STRING_HORDE_TOOK_FLAG      = 29971,
        STRING_FLAG_DROPPED         = 29972,
        STRING_FLAG_RESET           = 29973,
        STRING_ALLIANCE_CAPTURED    = 29974,
        STRING_HORDE_CAPTURED       = 29975
    };

    struct BaseInfo
    {
        uint32 CapturePoint;                                // gameobject type 42; its worldState1 is the map icon (AreaPOI)
        int32 WidgetAlliance;                               // base widget (UiWidget 7860): 0 none, 1 contested, 2 held
        int32 WidgetHorde;
    };

    static constexpr std::array<BaseInfo, 4> Bases =
    { {
        { 637673, 30852, 30851 },                           // Camp (world state 30837)
        { 637674, 30854, 30853 },                           // Ruins (30838)
        { 637675, 30855, 30856 },                           // Abandoned Tower (30839)
        { 637677, 30857, 30858 }                            // Wreck Cove (30840)
    } };

    static BaseInfo const* GetBase(uint32 entry)
    {
        for (BaseInfo const& base : Bases)
            if (base.CapturePoint == entry)
                return &base;
        return nullptr;
    }
}

struct battleground_darkspear_islands : BattlegroundScript
{
    explicit battleground_darkspear_islands(BattlegroundMap* map) : BattlegroundScript(map)
    {
        _isWeekend = sBattlegroundMgr->IsBGWeekend(battleground->GetTypeID());
        _honorTicks = _isWeekend ? DarkspearIslands::HonorTicksWeekend : DarkspearIslands::HonorTicksNormal;
        _tickTimer.Reset(DarkspearIslands::TickInterval);
        _flagCheckTimer.Reset(DarkspearIslands::FlagCheckInterval);
    }

    void OnInit() override
    {
        using namespace DarkspearIslands;
        UpdateWorldState(WS_RESOURCES_MAX, MaxTeamScore);
        UpdateWorldState(WS_RESOURCES_ALLIANCE, 0);
        UpdateWorldState(WS_RESOURCES_HORDE, 0);
        UpdateWorldState(WS_FLAG, AsUnderlyingType(FlagState::InBase));
        for (BaseInfo const& base : Bases)
        {
            UpdateWorldState(base.WidgetAlliance, 0);
            UpdateWorldState(base.WidgetHorde, 0);
        }
    }

    void OnGameObjectCreate(GameObject* gameObject) override
    {
        using namespace DarkspearIslands;
        switch (gameObject->GetEntry())
        {
            case GO_ALLIANCE_GATE:
            case GO_HORDE_GATE:
                _doors.insert(gameObject->GetGUID());
                break;
            case GO_FLAG:
                _flagGUID = gameObject->GetGUID();
                break;
            default:
                if (gameObject->GetGoType() == GAMEOBJECT_TYPE_CAPTURE_POINT && GetBase(gameObject->GetEntry()))
                    _capturePoints.insert(gameObject->GetGUID());
                break;
        }
    }

    void OnStart() override
    {
        for (ObjectGuid const& guid : _doors)
        {
            if (GameObject* door = battlegroundMap->GetGameObject(guid))
            {
                door->UseDoorOrButton();
                door->DespawnOrUnsummon(3s);
            }
        }
    }

    void OnUpdate(uint32 diff) override
    {
        using namespace DarkspearIslands;
        if (battleground->GetStatus() != STATUS_IN_PROGRESS)
            return;

        _flagCheckTimer.Update(diff);
        if (_flagCheckTimer.Passed())
        {
            _flagCheckTimer.Reset(FlagCheckInterval);
            CheckFlagCarrier();
        }

        _tickTimer.Update(diff);
        if (!_tickTimer.Passed())
            return;
        _tickTimer.Reset(TickInterval);

        for (TeamId teamId : { TEAM_ALLIANCE, TEAM_HORDE })
            if (uint8 const bases = GetHeldBaseCount(teamId))
                AddPoints(teamId, TickPoints[std::min<std::size_t>(bases, TickPoints.size() - 1)]);
    }

    // the capture points' own events (gameobject data: contested, captured, defended)
    void ProcessEvent(WorldObject* source, uint32 eventId, WorldObject* invoker) override
    {
        using namespace DarkspearIslands;
        BattlegroundScript::ProcessEvent(source, eventId, invoker);

        GameObject const* capturePoint = Object::ToGameObject(source);
        if (!capturePoint || capturePoint->GetGoType() != GAMEOBJECT_TYPE_CAPTURE_POINT)
            return;

        BaseInfo const* base = GetBase(capturePoint->GetEntry());
        if (!base)
            return;

        auto const& data = capturePoint->GetGOInfo()->capturePoint;
        Player* player = Object::ToPlayer(invoker);
        if (eventId == data.ContestedEventAlliance || eventId == data.ContestedEventHorde)
        {
            bool const alliance = eventId == data.ContestedEventAlliance;
            UpdateWorldState(base->WidgetAlliance, alliance ? 1 : 0);
            UpdateWorldState(base->WidgetHorde, alliance ? 0 : 1);
            battleground->PlaySoundToAll(alliance ? SOUND_FLAG_PICKED_UP_ALLIANCE : SOUND_FLAG_PICKED_UP_HORDE);
            if (player)
                battleground->UpdatePvpStat(player, PVP_STAT_BASES_ASSAULTED, 1);
        }
        else if (eventId == data.DefendedEventAlliance || eventId == data.DefendedEventHorde)
        {
            bool const alliance = eventId == data.DefendedEventAlliance;
            UpdateWorldState(base->WidgetAlliance, alliance ? 2 : 0);
            UpdateWorldState(base->WidgetHorde, alliance ? 0 : 2);
            battleground->PlaySoundToAll(alliance ? SOUND_FLAG_CAPTURED_ALLIANCE : SOUND_FLAG_CAPTURED_HORDE);
            if (player)
                battleground->UpdatePvpStat(player, PVP_STAT_BASES_DEFENDED, 1);
        }
        else if (eventId == data.CaptureEventAlliance || eventId == data.CaptureEventHorde)
        {
            bool const alliance = eventId == data.CaptureEventAlliance;
            UpdateWorldState(base->WidgetAlliance, alliance ? 2 : 0);
            UpdateWorldState(base->WidgetHorde, alliance ? 0 : 2);
            battleground->PlaySoundToAll(alliance ? SOUND_FLAG_CAPTURED_ALLIANCE : SOUND_FLAG_CAPTURED_HORDE);
        }
    }

    void OnFlagStateChange(GameObject* flag, FlagState /*oldValue*/, FlagState newValue, Player* player) override
    {
        using namespace DarkspearIslands;
        if (flag->GetGUID() != _flagGUID)
            return;

        UpdateWorldState(WS_FLAG, AsUnderlyingType(newValue));

        switch (newValue)
        {
            case FlagState::Taken:
                if (!player)
                    break;
                if (battleground->GetPlayerTeam(player->GetGUID()) == ALLIANCE)
                {
                    battleground->SendMessageToAll(STRING_ALLIANCE_TOOK_FLAG, CHAT_MSG_BG_SYSTEM_ALLIANCE, player);
                    battleground->PlaySoundToAll(SOUND_FLAG_PICKED_UP_ALLIANCE);
                }
                else
                {
                    battleground->SendMessageToAll(STRING_HORDE_TOOK_FLAG, CHAT_MSG_BG_SYSTEM_HORDE, player);
                    battleground->PlaySoundToAll(SOUND_FLAG_PICKED_UP_HORDE);
                }
                player->RemoveAurasWithInterruptFlags(SpellAuraInterruptFlags::PvPActive);
                break;
            case FlagState::Dropped:
                battleground->SendMessageToAll(STRING_FLAG_DROPPED, CHAT_MSG_BG_SYSTEM_NEUTRAL);
                break;
            case FlagState::InBase:
                // back on its stand: the dropped flag expired, or the flag came back after a capture
                battleground->SendMessageToAll(STRING_FLAG_RESET, CHAT_MSG_BG_SYSTEM_NEUTRAL);
                battleground->PlaySoundToAll(SOUND_FLAG_RESET);
                break;
            default:
                break;
        }
    }

    void OnPlayerLeft(Player* player) override
    {
        // a carrier who leaves takes no flag with him: the aura goes without the drop a death or a dismount makes
        GameObject* flag = battlegroundMap->GetGameObject(_flagGUID);
        if (flag && flag->GetFlagState() == FlagState::Taken && flag->GetFlagCarrierGUID() == player->GetGUID())
        {
            player->RemoveAurasDueToSpell(DarkspearIslands::SPELL_FLAG);
            flag->HandleCustomTypeCommand(GameObjectType::SetNewFlagState(FlagState::InBase, nullptr));
        }
    }

    Team GetPrematureWinner() override
    {
        if (battleground->GetTeamScore(TEAM_ALLIANCE) > battleground->GetTeamScore(TEAM_HORDE))
            return ALLIANCE;
        if (battleground->GetTeamScore(TEAM_HORDE) > battleground->GetTeamScore(TEAM_ALLIANCE))
            return HORDE;
        return BattlegroundScript::GetPrematureWinner();
    }

    void OnEnd(Team winner) override
    {
        BattlegroundScript::OnEnd(winner);
        if (winner == ALLIANCE || winner == HORDE)
            battleground->RewardHonorToTeam(battleground->GetBonusHonorFromKill(_isWeekend ? 2 : 1), winner);
    }

private:
    // The capture point's own state, not its world state: that one only reaches the map when its world_state template lists
    // map 2997 (without the template the core stored it realm wide and no base ever counted as held).
    uint8 GetHeldBaseCount(TeamId teamId) const
    {
        WorldPackets::Battleground::BattlegroundCapturePointState const held = teamId == TEAM_ALLIANCE
            ? WorldPackets::Battleground::BattlegroundCapturePointState::AllianceCaptured
            : WorldPackets::Battleground::BattlegroundCapturePointState::HordeCaptured;

        uint8 count = 0;
        for (ObjectGuid const& guid : _capturePoints)
            if (GameObject const* capturePoint = battlegroundMap->GetGameObject(guid))
                if (capturePoint->GetGOValue()->CapturePoint.State == held)
                    ++count;
        return count;
    }

    GameObject const* GetHeldCapturePointNear(Player const* player, TeamId teamId) const
    {
        WorldPackets::Battleground::BattlegroundCapturePointState const held = teamId == TEAM_ALLIANCE
            ? WorldPackets::Battleground::BattlegroundCapturePointState::AllianceCaptured
            : WorldPackets::Battleground::BattlegroundCapturePointState::HordeCaptured;

        for (ObjectGuid const& guid : _capturePoints)
            if (GameObject const* capturePoint = battlegroundMap->GetGameObject(guid))
                if (capturePoint->GetGOValue()->CapturePoint.State == held
                    && player->IsWithinDistInMap(capturePoint, DarkspearIslands::FlagCaptureRadius))
                    return capturePoint;
        return nullptr;
    }

    void CheckFlagCarrier()
    {
        using namespace DarkspearIslands;
        GameObject* flag = battlegroundMap->GetGameObject(_flagGUID);
        if (!flag || flag->GetFlagState() != FlagState::Taken)
            return;

        Player* carrier = ObjectAccessor::GetPlayer(battlegroundMap, flag->GetFlagCarrierGUID());
        if (!carrier || !carrier->HasAura(SPELL_FLAG))
        {
            // the carrier is gone without a drop (logout, teleport out): the flag goes back to its stand
            flag->HandleCustomTypeCommand(GameObjectType::SetNewFlagState(FlagState::InBase, nullptr));
            return;
        }

        if (!carrier->IsAlive())
            return;

        Team const team = battleground->GetPlayerTeam(carrier->GetGUID());
        if (team != ALLIANCE && team != HORDE)
            return;

        TeamId const teamId = Battleground::GetTeamIndexByTeamId(team);
        if (!GetHeldCapturePointNear(carrier, teamId))
            return;

        CaptureFlag(flag, carrier, teamId);
    }

    void CaptureFlag(GameObject* flag, Player* carrier, TeamId teamId)
    {
        using namespace DarkspearIslands;
        uint8 const bases = GetHeldBaseCount(teamId);

        // Respawning first: the aura removed then is not a drop
        flag->HandleCustomTypeCommand(GameObjectType::SetNewFlagState(FlagState::Respawning, carrier));
        carrier->RemoveAurasDueToSpell(SPELL_FLAG);
        carrier->RemoveAurasWithInterruptFlags(SpellAuraInterruptFlags::PvPActive);

        if (teamId == TEAM_ALLIANCE)
        {
            battleground->SendMessageToAll(STRING_ALLIANCE_CAPTURED, CHAT_MSG_BG_SYSTEM_ALLIANCE, carrier);
            battleground->PlaySoundToAll(SOUND_FLAG_CAPTURED_ALLIANCE);
        }
        else
        {
            battleground->SendMessageToAll(STRING_HORDE_CAPTURED, CHAT_MSG_BG_SYSTEM_HORDE, carrier);
            battleground->PlaySoundToAll(SOUND_FLAG_CAPTURED_HORDE);
        }

        battleground->UpdatePvpStat(carrier, PVP_STAT_FLAG_CAPTURES, 1);
        TC_LOG_DEBUG("bg.battleground", "Darkspear Islands instance {}: {} captures the flag with {} bases",
            battleground->GetInstanceID(), carrier->GetName(), bases);

        if (bases)
            AddPoints(teamId, FlagPoints[std::min<std::size_t>(bases, FlagPoints.size() - 1)]);
    }

    void AddPoints(TeamId teamId, uint32 points)
    {
        using namespace DarkspearIslands;
        if (battleground->GetStatus() != STATUS_IN_PROGRESS)
            return;

        Team const team = teamId == TEAM_ALLIANCE ? ALLIANCE : HORDE;
        battleground->AddPoint(team, points);

        _honorScoreTicks[teamId] += points;
        if (_honorScoreTicks[teamId] >= _honorTicks)
        {
            battleground->RewardHonorToTeam(battleground->GetBonusHonorFromKill(1), team);
            _honorScoreTicks[teamId] -= _honorTicks;
        }

        uint32 score = battleground->GetTeamScore(teamId);
        if (score > MaxTeamScore)
        {
            battleground->SetTeamPoint(team, MaxTeamScore);
            score = MaxTeamScore;
        }

        UpdateWorldState(teamId == TEAM_ALLIANCE ? WS_RESOURCES_ALLIANCE : WS_RESOURCES_HORDE, score);

        if (!_isInformedNearVictory && score >= WarningNearVictoryScore)
        {
            battleground->SendBroadcastText(teamId == TEAM_ALLIANCE ? TEXT_ALLIANCE_NEAR_VICTORY : TEXT_HORDE_NEAR_VICTORY, CHAT_MSG_BG_SYSTEM_NEUTRAL);
            battleground->PlaySoundToAll(teamId == TEAM_ALLIANCE ? SOUND_NEAR_VICTORY_ALLIANCE : SOUND_NEAR_VICTORY_HORDE);
            _isInformedNearVictory = true;
        }

        if (score >= MaxTeamScore)
            battleground->EndBattleground(team);
    }

    GuidSet _doors;
    GuidSet _capturePoints;
    ObjectGuid _flagGUID;
    TimeTracker _tickTimer;
    TimeTracker _flagCheckTimer;
    std::array<uint32, PVP_TEAMS_COUNT> _honorScoreTicks = { };
    uint32 _honorTicks = DarkspearIslands::HonorTicksNormal;
    bool _isWeekend = false;
    bool _isInformedNearVictory = false;
};

void AddSC_battleground_darkspear_islands()
{
    RegisterBattlegroundMapScript(battleground_darkspear_islands, DarkspearIslands::MapId);
}
