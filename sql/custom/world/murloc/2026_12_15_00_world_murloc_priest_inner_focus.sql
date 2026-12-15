-- WoW Forever: Inner Focus 14751 restarts its cooldown when the buff is spent or runs out, not when it is cast.
-- Source: wowsims/forever (MIT), sim/priest/talents_discipline.go, docs/rulings R-0015 (evidence pending); code from Everlake 6af4c41eac.
-- Safe to run again.
DELETE FROM `spell_script_names` WHERE `ScriptName` = 'classic_spell_pri_inner_focus';
INSERT INTO `spell_script_names` (`spell_id`, `ScriptName`) VALUES (14751, 'classic_spell_pri_inner_focus');
