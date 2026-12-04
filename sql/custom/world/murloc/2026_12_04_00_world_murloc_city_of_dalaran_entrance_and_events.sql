-- City of Dalaran (map 2959), the owner's report of 29 Nov: the way in, the mages at Fel Ancient's barrier, Archmage Modera and the
-- purple circle at Atrexis. The script side is in classic_instance_city_of_dalaran.cpp. Safe to run again.
--
-- 1. The way in. The Sewer Grate only opens now (a door); behind it, in the tunnel, is the instance portal: walking into it enters,
--    walking back into it inside leaves. Server-side area triggers, as for the Ruins of Lordaeron, whose official entrance works the
--    same way. Map 2959 holds the same tunnel at the same coordinates. Every spot is INFERRED (no live data): on the tunnel's
--    navmesh, the portal just short of the tunnel's Invisible Wall (696131).
DELETE FROM `world_safe_locs` WHERE `ID` IN (1104132,1104133);
INSERT INTO `world_safe_locs` (`ID`,`MapID`,`LocX`,`LocY`,`LocZ`,`Facing`,`Comment`) VALUES
(1104132,2959,367.0,507.0,43.9,4.21,'City of Dalaran (dungeon) - entrance inside, in the sewer tunnel'),
(1104133,0,379.1,527.0,43.6,0.86,'City of Dalaran (dungeon) - exit outside, the tunnel behind the Sewer Grate');

-- custom area triggers: sphere, radius 4.5 (the tunnel is about 6 yd wide; each landing is clear of the trigger beside it). The way in
-- lets ghosts through (ActionSetFlags 8).
DELETE FROM `areatrigger_template` WHERE `IsCustom` = 1 AND `Id` IN (340,341);
INSERT INTO `areatrigger_template` (`Id`,`IsCustom`,`Flags`,`ActionSetId`,`ActionSetFlags`,`VerifiedBuild`) VALUES
(340,1,0,0,8,0),
(341,1,0,0,0,0);
DELETE FROM `areatrigger_template_actions` WHERE `IsCustom` = 1 AND `AreaTriggerId` IN (340,341);
INSERT INTO `areatrigger_template_actions` (`AreaTriggerId`,`IsCustom`,`ActionType`,`ActionParam`,`TargetType`) VALUES
(340,1,2,1104132,5),
(341,1,2,1104133,5);
DELETE FROM `areatrigger_create_properties` WHERE `IsCustom` = 1 AND `Id` IN (340,341);
INSERT INTO `areatrigger_create_properties` (`Id`,`IsCustom`,`AreaTriggerId`,`IsAreatriggerCustom`,`Flags`,`MoveCurveId`,`ScaleCurveId`,`MorphCurveId`,`FacingCurveId`,`AnimId`,`AnimKitId`,`DecalPropertiesId`,`SpellForVisuals`,`PositionalSoundKitId`,`TimeToTargetScale`,`Speed`,`SpeedIsTime`,`Shape`,`ShapeData0`,`ShapeData1`,`ShapeData2`,`ShapeData3`,`ShapeData4`,`ShapeData5`,`ShapeData6`,`ShapeData7`,`Roll`,`Pitch`,`Yaw`,`TargetRoll`,`TargetPitch`,`TargetYaw`,`ScriptName`,`VerifiedBuild`) VALUES
(340,1,340,1,0,0,0,0,0,-1,0,0,NULL,0,0,0,0,0,4.5,4.5,0,0,0,0,0,0,0,0,0,NULL,NULL,NULL,'',0),
(341,1,341,1,0,0,0,0,0,-1,0,0,NULL,0,0,0,0,0,4.5,4.5,0,0,0,0,0,0,0,0,0,NULL,NULL,NULL,'',0);
DELETE FROM `areatrigger` WHERE `SpawnId` IN (40,41);
INSERT INTO `areatrigger` (`SpawnId`,`AreaTriggerCreatePropertiesId`,`IsCustom`,`MapId`,`SpawnDifficulties`,`PosX`,`PosY`,`PosZ`,`Orientation`,`PhaseUseFlags`,`PhaseId`,`PhaseGroup`,`ScriptName`,`Comment`,`VerifiedBuild`) VALUES
(40,340,1,0,'0',374.5,520.8,43.8,0,1,0,0,'','City of Dalaran - dungeon entrance (the tunnel behind the Sewer Grate, INFERRED spot)',0),
(41,341,1,2959,'1,201',372.3,516.8,43.8,0,1,0,0,'','City of Dalaran (dungeon) - exit (the same tunnel, INFERRED spot)',0);

-- 2. The four mages at Fel Ancient's barrier lower it when asked (guides: talk to Magus Fansy Goodbringer / Grindle Firespark).
UPDATE `creature_template` SET `ScriptName` = 'classic_npc_cod_barrier_guard' WHERE `entry` IN (246694,246704,246708,246736);

-- 3. Archmage Modera climbs the citadel stairs and makes the Portal To the Violet Chamber; before that there is no portal.
UPDATE `creature_template` SET `ScriptName` = 'classic_npc_cod_modera' WHERE `entry` = 246748;
DELETE FROM `gameobject` WHERE `guid` = 65624300;

-- 4. The purple rune circle on Atrexis' platform: the client's circle model 6679 (about 10 yd across each way), centred on the dead
--    lying there (271904). The generic object without a tooltip that uses it (616375) is spawned here; spot INFERRED.
DELETE FROM `gameobject` WHERE `guid` = 61637500;
INSERT INTO `gameobject` (`guid`,`id`,`map`,`zoneId`,`areaId`,`spawnDifficulties`,`phaseUseFlags`,`PhaseId`,`PhaseGroup`,`terrainSwapMap`,`position_x`,`position_y`,`position_z`,`orientation`,`rotation0`,`rotation1`,`rotation2`,`rotation3`,`spawntimesecs`,`animprogress`,`state`,`ScriptName`,`VerifiedBuild`) VALUES
(61637500,616375,2959,0,0,'1,201',0,0,0,-1,241.5,311.5,58.67,0,0,0,0,1,180,255,1,'',0);
