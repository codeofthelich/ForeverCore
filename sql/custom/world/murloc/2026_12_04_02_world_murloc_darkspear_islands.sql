-- Classic 1.60: Darkspear Islands (BattlemasterList 1157, map 2997, zone 16606), WoW Forever's own battleground.
-- The client and the world already had its map, its four capture points, its flag and its gates (live sniff), but no
-- battleground_template row, so the server never made the battleground and the three battlemasters had nothing to offer.
-- Sources: restored official Forever sniff in 2026_11_05_99_world_forever_restore_forever_quest_data.sql,
-- and Blizzard's announcement: https://news.blizzard.com/en-gb/article/24307308/battle-for-the-darkspear-islands-in-world-of-warcraft-forever
-- Ported from the maintainer's local commit 32bd1b73f1 (GPL-2.0-or-later).
-- Script: battleground_darkspear_islands in src/server/scripts/Custom/Murloc, bound to the map below.
-- Safe to run again.
--
-- Unverified against an official match:
-- * the sides: the Alliance starts behind the west gate (661004), the Horde behind the east gate (661005);
-- * the start points, the graveyards and their spirit guides: placed on the ground next to the gates and the bases.

-- Battleground: the start points must exist first
DELETE FROM `world_safe_locs` WHERE `ID` BETWEEN 2997001 AND 2997008;
INSERT INTO `world_safe_locs` (`ID`, `MapID`, `LocX`, `LocY`, `LocZ`, `Facing`, `TransportSpawnId`, `Comment`) VALUES
(2997001, 2997, -625.0,  1915.0, 53.28,   0, NULL, 'Darkspear Islands - Alliance Start'),
(2997002, 2997,  155.0,  1965.0, 51.94, 180, NULL, 'Darkspear Islands - Horde Start'),
(2997003, 2997, -612.0,  1925.0, 53.30,   0, NULL, 'Darkspear Islands - Graveyard, Alliance Base'),
(2997004, 2997,  145.0,  1975.0, 51.94, 180, NULL, 'Darkspear Islands - Graveyard, Horde Base'),
(2997005, 2997, -353.0,  2156.0, 46.58, 270, NULL, 'Darkspear Islands - Graveyard, Camp'),
(2997006, 2997, -371.2,  1717.8,  4.61,  45, NULL, 'Darkspear Islands - Graveyard, Ruins'),
(2997007, 2997, -113.0,  1711.0, 46.86,  90, NULL, 'Darkspear Islands - Graveyard, Abandoned Tower'),
(2997008, 2997,  -92.9,  2122.9,  5.95, 135, NULL, 'Darkspear Islands - Graveyard, Wreck Cove');

DELETE FROM `battleground_template` WHERE `ID` = 1157;
INSERT INTO `battleground_template` (`ID`, `AllianceStartLoc`, `HordeStartLoc`, `StartMaxDist`, `Weight`, `ScriptName`, `Comment`) VALUES
(1157, 2997001, 2997002, 130, 1, '', 'Darkspear Islands');

-- Battleground map script: without this row the server never attaches the script (gates shut, no score, flag or bases)
DELETE FROM `battleground_scripts` WHERE `MapId` = 2997 AND `BattlemasterListId` = 0;
INSERT INTO `battleground_scripts` (`MapId`, `BattlemasterListId`, `ScriptName`) VALUES
(2997, 0, 'battleground_darkspear_islands');

-- Graveyards: each side's base always, a capture point's while the side holds it (capture point world states 30837 - 30840:
-- 4 Horde, 5 Alliance)
DELETE FROM `graveyard_zone` WHERE `ID` BETWEEN 2997003 AND 2997008;
INSERT INTO `graveyard_zone` (`ID`, `GhostZone`, `Comment`) VALUES
(2997003, 16606, 'Darkspear Islands - Alliance Base'),
(2997004, 16606, 'Darkspear Islands - Horde Base'),
(2997005, 16606, 'Darkspear Islands - Camp'),
(2997006, 16606, 'Darkspear Islands - Ruins'),
(2997007, 16606, 'Darkspear Islands - Abandoned Tower'),
(2997008, 16606, 'Darkspear Islands - Wreck Cove');

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 27 AND `SourceGroup` = 16606 AND `SourceEntry` BETWEEN 2997003 AND 2997008;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`, `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`, `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(27, 16606, 2997003, 0, 0,  6, 0,   469, 0, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Alliance Base - Team Alliance'),
(27, 16606, 2997004, 0, 0,  6, 0,    67, 0, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Horde Base - Team Horde'),
(27, 16606, 2997005, 0, 0,  6, 0,   469, 0, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Camp - Team Alliance'),
(27, 16606, 2997005, 0, 0, 11, 0, 30837, 5, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Camp - Alliance Controlled'),
(27, 16606, 2997005, 0, 1,  6, 0,    67, 0, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Camp - Team Horde'),
(27, 16606, 2997005, 0, 1, 11, 0, 30837, 4, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Camp - Horde Controlled'),
(27, 16606, 2997006, 0, 0,  6, 0,   469, 0, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Ruins - Team Alliance'),
(27, 16606, 2997006, 0, 0, 11, 0, 30838, 5, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Ruins - Alliance Controlled'),
(27, 16606, 2997006, 0, 1,  6, 0,    67, 0, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Ruins - Team Horde'),
(27, 16606, 2997006, 0, 1, 11, 0, 30838, 4, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Ruins - Horde Controlled'),
(27, 16606, 2997007, 0, 0,  6, 0,   469, 0, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Abandoned Tower - Team Alliance'),
(27, 16606, 2997007, 0, 0, 11, 0, 30839, 5, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Abandoned Tower - Alliance Controlled'),
(27, 16606, 2997007, 0, 1,  6, 0,    67, 0, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Abandoned Tower - Team Horde'),
(27, 16606, 2997007, 0, 1, 11, 0, 30839, 4, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Abandoned Tower - Horde Controlled'),
(27, 16606, 2997008, 0, 0,  6, 0,   469, 0, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Wreck Cove - Team Alliance'),
(27, 16606, 2997008, 0, 0, 11, 0, 30840, 5, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Wreck Cove - Alliance Controlled'),
(27, 16606, 2997008, 0, 1,  6, 0,    67, 0, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Wreck Cove - Team Horde'),
(27, 16606, 2997008, 0, 1, 11, 0, 30840, 4, 0, 0, 0, 0, '', 'Graveyard - Darkspear Islands - Wreck Cove - Horde Controlled');

-- Spirit guides at the graveyards (as in Arathi Basin: both at a capture point's, the side's own at its base)
DELETE FROM `creature` WHERE `guid` BETWEEN 29970001 AND 29970010;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnDifficulties`, `phaseUseFlags`, `PhaseId`, `PhaseGroup`, `terrainSwapMap`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`, `curHealthPct`, `MovementType`, `npcflag`, `unit_flags`, `unit_flags2`, `unit_flags3`, `ScriptName`, `StringId`, `VerifiedBuild`) VALUES
(29970001, 13116, 2997, 16606, 16606, '0', 0, 0, 0, -1, 0, 0, -607.00, 1922.50, 52.80, 2.678, 86400, 0, 0, 100, 0, NULL, NULL, NULL, NULL, '', NULL, 0),
(29970002, 13117, 2997, 16606, 16606, '0', 0, 0, 0, -1, 0, 0,  140.00, 1972.50, 51.74, 0.464, 86400, 0, 0, 100, 0, NULL, NULL, NULL, NULL, '', NULL, 0),
(29970003, 13116, 2997, 16606, 16606, '0', 0, 0, 0, -1, 0, 0, -355.50, 2151.00, 46.39, 1.107, 86400, 0, 0, 100, 0, NULL, NULL, NULL, NULL, '', NULL, 0),
(29970004, 13117, 2997, 16606, 16606, '0', 0, 0, 0, -1, 0, 0, -350.50, 2151.00, 46.34, 2.034, 86400, 0, 0, 100, 0, NULL, NULL, NULL, NULL, '', NULL, 0),
(29970005, 13116, 2997, 16606, 16606, '0', 0, 0, 0, -1, 0, 0, -365.90, 1719.57,  4.57, 3.463, 86400, 0, 0, 100, 0, NULL, NULL, NULL, NULL, '', NULL, 0),
(29970006, 13117, 2997, 16606, 16606, '0', 0, 0, 0, -1, 0, 0, -369.43, 1723.10,  5.17, 4.391, 86400, 0, 0, 100, 0, NULL, NULL, NULL, NULL, '', NULL, 0),
(29970007, 13116, 2997, 16606, 16606, '0', 0, 0, 0, -1, 0, 0, -110.50, 1716.00, 46.53, 4.249, 86400, 0, 0, 100, 0, NULL, NULL, NULL, NULL, '', NULL, 0),
(29970008, 13117, 2997, 16606, 16606, '0', 0, 0, 0, -1, 0, 0, -115.50, 1716.00, 46.12, 5.176, 86400, 0, 0, 100, 0, NULL, NULL, NULL, NULL, '', NULL, 0),
(29970009, 13116, 2997, 16606, 16606, '0', 0, 0, 0, -1, 0, 0,  -94.67, 2128.20,  5.12, 5.034, 86400, 0, 0, 100, 0, NULL, NULL, NULL, NULL, '', NULL, 0),
(29970010, 13117, 2997, 16606, 16606, '0', 0, 0, 0, -1, 0, 0,  -98.20, 2124.67,  5.75, 5.961, 86400, 0, 0, 100, 0, NULL, NULL, NULL, NULL, '', NULL, 0);

-- The flag a dead carrier drops (the flag's newflag.FlagDrop, 633862, had no template: the drop made nothing). Like Eye of the
-- Storm's 228508: no lock, anyone picks it up; the flag's own model and faction.
DELETE FROM `gameobject_template` WHERE `entry` = 633862;
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`, `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`, `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`, `Data23`, `Data24`, `Data25`, `Data26`, `Data27`, `Data28`, `Data29`, `Data30`, `Data31`, `Data32`, `Data33`, `Data34`, `ContentTuningId`, `RequiredLevel`, `AIName`, `ScriptName`, `StringId`, `VerifiedBuild`) VALUES
(633862, 37, 122880, 'Darkspear Islands Flag', '', '', '', 2.5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, '', '', NULL, 0);

DELETE FROM `gameobject_template_addon` WHERE `entry` = 633862;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`, `artkit2`, `artkit3`, `artkit4`, `WorldEffectID`, `AIAnimKitID`) VALUES
(633862, 3623, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);

-- Flag messages (no Darkspear Islands broadcast texts are known)
DELETE FROM `trinity_string` WHERE `entry` BETWEEN 29970 AND 29975;
INSERT INTO `trinity_string` (`entry`, `content_default`, `content_loc1`, `content_loc2`, `content_loc3`, `content_loc4`, `content_loc5`, `content_loc6`, `content_loc7`, `content_loc8`) VALUES
(29970, 'The Alliance has taken the flag!', NULL, 'L''Alliance a pris le drapeau !', 'Die Allianz hat die Flagge genommen!', NULL, NULL, '¡La Alianza ha cogido la bandera!', '¡La Alianza ha tomado la bandera!', 'Альянс захватил флаг!'),
(29971, 'The Horde has taken the flag!', NULL, 'La Horde a pris le drapeau !', 'Die Horde hat die Flagge genommen!', NULL, NULL, '¡La Horda ha cogido la bandera!', '¡La Horda ha tomado la bandera!', 'Орда захватила флаг!'),
(29972, 'The flag has been dropped!', NULL, 'Le drapeau est tombé !', 'Die Flagge wurde fallen gelassen!', NULL, NULL, '¡La bandera ha caído!', '¡La bandera ha caído!', 'Флаг уронили!'),
(29973, 'The flag is back in the middle of the islands.', NULL, 'Le drapeau est de retour au milieu des îles.', 'Die Flagge ist wieder in der Mitte der Inseln.', NULL, NULL, 'La bandera ha vuelto al centro de las islas.', 'La bandera regresó al centro de las islas.', 'Флаг вернулся в центр островов.'),
(29974, 'The Alliance has captured the flag!', NULL, 'L''Alliance a capturé le drapeau !', 'Die Allianz hat die Flagge erobert!', NULL, NULL, '¡La Alianza ha capturado la bandera!', '¡La Alianza capturó la bandera!', 'Альянс доставил флаг!'),
(29975, 'The Horde has captured the flag!', NULL, 'La Horde a capturé le drapeau !', 'Die Horde hat die Flagge erobert!', NULL, NULL, '¡La Horda ha capturado la bandera!', '¡La Horda capturó la bandera!', 'Орда доставила флаг!');

-- Battlemasters: Pherry Leftee (Darnassus), Gruga Bloodblade (Orgrimmar), Borook Gallfist (Thunder Bluff)
DELETE FROM `battlemaster_entry` WHERE `entry` IN (263644, 263645, 263647);
INSERT INTO `battlemaster_entry` (`entry`, `bg_template`) VALUES
(263644, 1157),
(263645, 1157),
(263647, 1157);

UPDATE `creature_template` SET `npcflag` = `npcflag` | 0x100000 WHERE `entry` IN (263644, 263645, 263647);

-- Their gossip: Borook's sniffed menu 43603 for all three, the live greeting for a character of level 30 or more (the sniffed
-- one, 312929, is the answer to a lower one), and the battlemaster option (shown by the core only to who may join)
DELETE FROM `creature_template_gossip` WHERE `CreatureID` IN (263644, 263645, 263647);
INSERT INTO `creature_template_gossip` (`CreatureID`, `MenuID`, `VerifiedBuild`) VALUES
(263644, 43603, 0),
(263645, 43603, 0),
(263647, 43603, 70124);

DELETE FROM `npc_text` WHERE `ID` = 20043604;
INSERT INTO `npc_text` (`ID`, `Probability0`, `Probability1`, `Probability2`, `Probability3`, `Probability4`, `Probability5`, `Probability6`, `Probability7`, `BroadcastTextID0`, `BroadcastTextID1`, `BroadcastTextID2`, `BroadcastTextID3`, `BroadcastTextID4`, `BroadcastTextID5`, `BroadcastTextID6`, `BroadcastTextID7`, `VerifiedBuild`) VALUES
(20043604, 1, 0, 0, 0, 0, 0, 0, 0, 317087, 0, 0, 0, 0, 0, 0, 0, 0);

DELETE FROM `gossip_menu` WHERE `MenuID` = 43603 AND `TextID` = 20043604;
INSERT INTO `gossip_menu` (`MenuID`, `TextID`, `VerifiedBuild`) VALUES
(43603, 20043604, 0);

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 14 AND `SourceGroup` = 43603 AND `SourceEntry` IN (20043603, 20043604);
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`, `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`, `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(14, 43603, 20043603, 0, 0, 27, 0, 30, 2, 0, 0, 0, 0, '', 'Darkspear Islands battlemaster - below level 30: not experienced enough'),
(14, 43603, 20043604, 0, 0, 27, 0, 30, 3, 0, 0, 0, 0, '', 'Darkspear Islands battlemaster - level 30 or more: invitation');

DELETE FROM `gossip_menu_option` WHERE `MenuID` = 43603 AND `OptionID` = 0;
INSERT INTO `gossip_menu_option` (`MenuID`, `GossipOptionID`, `OptionID`, `OptionNpc`, `OptionText`, `OptionBroadcastTextID`, `Language`, `Flags`, `ActionMenuID`, `ActionPoiID`, `GossipNpcOptionID`, `BoxCoded`, `BoxMoney`, `BoxText`, `BoxBroadcastTextID`, `SpellID`, `OverrideIconID`, `VerifiedBuild`) VALUES
(43603, 94043603, 0, 9, 'I would like to go to the battleground.', 10355, 0, 0, 0, 0, NULL, 0, 0, '', 0, NULL, NULL, 0);

-- World states. A battleground script sets them through WorldStateMgr::SetValue, which drops a value for a map its template
-- does not list, and keeps one without a template realm wide (shared by every match, sent to every player of the realm).
-- The score widget of map 2997 (UiWidget 7467) reads 1776 / 1777 / 1780: add the map to their templates.
UPDATE `world_state` SET `MapIDs` = CONCAT(`MapIDs`, ',2997') WHERE `ID` IN (1776,1777,1780) AND NOT FIND_IN_SET('2997', `MapIDs`);

-- The capture points (30837 - 30840, the graveyard conditions above read them), the base widget (UiWidget 7860) and the flag
DELETE FROM `world_state` WHERE `ID` IN (30837,30838,30839,30840,30851,30852,30853,30854,30855,30856,30857,30858,31175);
INSERT INTO `world_state` (`ID`, `DefaultValue`, `MapIDs`, `AreaIDs`, `ScriptName`, `Comment`) VALUES
(30837, 1, '2997', NULL, '', 'Darkspear Islands - Camp capture point state'),
(30838, 1, '2997', NULL, '', 'Darkspear Islands - Ruins capture point state'),
(30839, 1, '2997', NULL, '', 'Darkspear Islands - Abandoned Tower capture point state'),
(30840, 1, '2997', NULL, '', 'Darkspear Islands - Wreck Cove capture point state'),
(30851, 0, '2997', NULL, '', 'Darkspear Islands - Camp base widget (Horde)'),
(30852, 0, '2997', NULL, '', 'Darkspear Islands - Camp base widget (Alliance)'),
(30853, 0, '2997', NULL, '', 'Darkspear Islands - Ruins base widget (Horde)'),
(30854, 0, '2997', NULL, '', 'Darkspear Islands - Ruins base widget (Alliance)'),
(30855, 0, '2997', NULL, '', 'Darkspear Islands - Abandoned Tower base widget (Alliance)'),
(30856, 0, '2997', NULL, '', 'Darkspear Islands - Abandoned Tower base widget (Horde)'),
(30857, 0, '2997', NULL, '', 'Darkspear Islands - Wreck Cove base widget (Alliance)'),
(30858, 0, '2997', NULL, '', 'Darkspear Islands - Wreck Cove base widget (Horde)'),
(31175, 1, '2997', NULL, '', 'Darkspear Islands - Flag state');
