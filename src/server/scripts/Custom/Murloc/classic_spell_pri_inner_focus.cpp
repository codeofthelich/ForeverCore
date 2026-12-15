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

// 14751 - Inner Focus: WoW Forever restarts the 3 min cooldown when the buff is spent or runs out, not when it is cast, though the row
// has no cooldown-on-event bit; a buff held for a minute no longer takes that minute off the next cooldown (wowsims/forever, MIT,
// sim/priest/talents_discipline.go, docs/rulings R-0015; evidence pending).

#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellScript.h"

class classic_spell_pri_inner_focus : public AuraScript
{
    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Player* priest = GetTarget()->ToPlayer();
        if (!priest)
            return;

        priest->GetSpellHistory()->ResetCooldown(GetId(), false);
        priest->GetSpellHistory()->StartCooldown(GetSpellInfo(), 0, nullptr, false);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(classic_spell_pri_inner_focus::HandleRemove, EFFECT_0, SPELL_AURA_ADD_PCT_MODIFIER, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_classic_spell_pri_inner_focus()
{
    RegisterSpellScript(classic_spell_pri_inner_focus);
}
