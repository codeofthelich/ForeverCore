/*
 * disco-murloc: test bots (proof of concept), where they stand in a fight, as a raid would:
 *
 *   tanks            on the enemy, which faces them
 *   melee damage     on the enemy, fanned out behind it
 *   healers          15 to 19 yards from it, on the side the group came from
 *   ranged damage    22 to 30 yards from it, spread over a half circle on that side
 *
 * Out of combat they stand loosely around their owner, mostly beside and behind, 3 to 9 yards away.
 *
 * The back lines walk to their spot once and stay there while they can fight from it. Nobody moves out of ground effects.
 *
 * This program is free software; you can redistribute it and/or modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either version 2 of the License, or (at your option) any
 * later version.
 */

#include "MurlocBotsFormation.h"
#include "MotionMaster.h"
#include "MovementDefines.h"
#include "Player.h"

using MurlocBots::Line;
using MurlocBots::Rank;

namespace
{
constexpr uint32 SPOT_POINT = 1;
constexpr float MELEE_ARC = float(M_PI) * 1.2f;
constexpr float RANGED_ARC = float(M_PI);
constexpr float HEALER_ARC = float(M_PI) * 0.8f;
constexpr float HEALER_DISTANCE = 15.0f;
constexpr float RANGED_DISTANCE = 22.0f;
constexpr float ROW_DEPTH = 4.0f;
constexpr float TOO_CLOSE = 8.0f;
constexpr float TOO_FAR = 33.0f;
constexpr float ENEMY_MOVED = 5.0f;
constexpr float ESCORT_ARC = float(M_PI) * 1.6f;    // all around but right in front
constexpr float ESCORT_DISTANCE = 3.5f;
constexpr float ESCORT_ROW_DEPTH = 2.5f;

// the angle of a place in an arc centered on 0
float Fan(Rank rank, float arc)
{
    return ((float(rank.Index) + 0.5f) / float(rank.Count) - 0.5f) * arc;
}

float EscortDistance(Rank rank)
{
    return ESCORT_DISTANCE + float(rank.Index % 3) * ESCORT_ROW_DEPTH;
}

float EscortAngle(Rank rank)
{
    return float(M_PI) + Fan(rank, ESCORT_ARC);
}

void Melee(Player* bot, Line line, Rank rank, Unit* enemy, bool newTarget)
{
    if (!newTarget && bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
        return;

    // the chase ignores the angle while the enemy is after this bot
    Optional<ChaseAngle> angle;
    if (line == Line::Melee)
        angle = ChaseAngle(float(M_PI) + Fan(rank, MELEE_ARC), float(M_PI) / 16.0f);
    bot->GetMotionMaster()->MoveChase(enemy, Optional<ChaseRange>(), angle);
}

void StandBack(Player* bot, Line line, Rank rank, Unit* enemy, Player* owner, MurlocBots::Spot& spot)
{
    if (MurlocBots::IsTakingSpot(bot))
        return;

    MovementGeneratorType const moving = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
    if (spot.Taken && !bot->IsWithinLOSInMap(enemy))
    {
        // behind a wall: closer, until it sees the enemy
        if (moving != CHASE_MOTION_TYPE)
            bot->GetMotionMaster()->MoveChase(enemy, ChaseRange(0.0f, TOO_CLOSE));
        return;
    }

    float const reach = enemy->GetCombatReach();
    float const distance = bot->GetExactDist2d(enemy) - reach;
    bool const overrun = distance < TOO_CLOSE && enemy->GetVictim() != bot && enemy->GetExactDist2d(&spot.Enemy) > ENEMY_MOVED;
    if (spot.Taken && distance <= TOO_FAR && !overrun)
    {
        if (moving == CHASE_MOTION_TYPE || moving == FOLLOW_MOTION_TYPE)
        {
            bot->GetMotionMaster()->Clear();
            bot->StopMoving();
        }
        else if (!bot->isMoving())
            bot->SetInFront(enemy);
        return;
    }

    if (!spot.Taken)
        spot.Side = enemy->GetAbsoluteAngle(owner);
    spot.Taken = true;
    spot.Enemy = enemy->GetPosition();

    bool const healer = line == Line::Healers;
    float const radius = reach + (healer ? HEALER_DISTANCE + float(rank.Index % 2) * ROW_DEPTH : RANGED_DISTANCE + float(rank.Index % 3) * ROW_DEPTH);
    float const angle = spot.Side + Fan(rank, healer ? HEALER_ARC : RANGED_ARC);
    // stops at walls
    Position const position = enemy->GetFirstCollisionPosition(radius, angle - enemy->GetOrientation());
    bot->GetMotionMaster()->Clear();
    bot->GetMotionMaster()->MovePoint(SPOT_POINT, position);
}
}

namespace MurlocBots
{
Line LineOf(uint8 classId, Role role)
{
    if (role == Role::Tank)
        return Line::Front;
    if (role == Role::Healer)
        return Line::Healers;
    switch (classId)
    {
        case CLASS_WARRIOR:
        case CLASS_ROGUE:
        case CLASS_PALADIN:
            return Line::Melee;
        default:
            return Line::Ranged;
    }
}

void Engage(Player* bot, Role role, Rank rank, Unit* enemy, Player* owner, Spot& spot)
{
    Line const line = LineOf(bot->GetClass(), role);
    bool const melee = line == Line::Front || line == Line::Melee;

    bool const newTarget = bot->GetVictim() != enemy || bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING) != melee;
    if (line == Line::Healers)
    {
        if (bot->GetVictim())
            bot->AttackStop();
    }
    else if (newTarget)
        bot->Attack(enemy, melee);

    if (melee)
        Melee(bot, line, rank, enemy, newTarget);
    else
        StandBack(bot, line, rank, enemy, owner, spot);
}

Position PlaceAround(Player* owner, Rank rank)
{
    return owner->GetFirstCollisionPosition(EscortDistance(rank), EscortAngle(rank));
}

void Escort(Player* bot, Player* owner, Rank rank, float slack)
{
    if (bot->GetVictim())
        bot->AttackStop();

    float const distance = EscortDistance(rank);
    float const away = bot->GetDistance2d(owner);
    MovementGeneratorType const moving = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
    if (moving == FOLLOW_MOTION_TYPE)
    {
        // there, and the owner stands: let go, so the bot does not mirror every step and turn
        if (!owner->isMoving() && !bot->isMoving() && away <= distance + slack)
            bot->GetMotionMaster()->Clear();
        return;
    }

    if (away > distance + slack)
    {
        bot->GetMotionMaster()->Clear();
        bot->GetMotionMaster()->MoveFollow(owner, distance, ChaseAngle(EscortAngle(rank), float(M_PI) / 6.0f));
    }
    else if (moving == CHASE_MOTION_TYPE)    // the fight is over
    {
        bot->GetMotionMaster()->Clear();
        bot->StopMoving();
    }
}

bool IsTakingSpot(Player const* bot)
{
    return bot->isMoving() && bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE;
}
}
