-- City of Dalaran (map 2959), the owner's test of 29 Nov. Safe to run again.
--
-- 1. world_safe_locs.Facing is in degrees (the server converts it), the landings were written in radians, so the player came out of
--    the teleport facing the wrong way. Each one now faces along the tunnel: in towards the sewers, out towards the Sewer Grate, and
--    the dungeon finder's sewer landing (1104130) as it was meant to (3.90 rad).
UPDATE `world_safe_locs` SET `Facing` = 250 WHERE `ID` = 1104132;
UPDATE `world_safe_locs` SET `Facing` = 47 WHERE `ID` = 1104133;
UPDATE `world_safe_locs` SET `Facing` = 223.5 WHERE `ID` = 1104130;

-- 2. The four mages at Fel Ancient's barrier and Archmage Modera could not be talked to: an npc with no gossip menu has its gossip
--    flag hidden from the player. Their menus and options (shown by classic_instance_city_of_dalaran.cpp).
DELETE FROM `gossip_menu` WHERE `MenuID` IN (91959000,91959001);
INSERT INTO `gossip_menu` (`MenuID`,`TextID`,`VerifiedBuild`) VALUES
(91959000,16777215,0),
(91959001,16777215,0);

DELETE FROM `creature_template_gossip` WHERE `CreatureID` IN (246694,246704,246708,246736,246748);
INSERT INTO `creature_template_gossip` (`CreatureID`,`MenuID`,`VerifiedBuild`) VALUES
(246694,91959000,0),
(246704,91959000,0),
(246708,91959000,0),
(246736,91959000,0),
(246748,91959001,0);

DELETE FROM `gossip_menu_option` WHERE `MenuID` IN (91959000,91959001);
INSERT INTO `gossip_menu_option` (`MenuID`,`GossipOptionID`,`OptionID`,`OptionNpc`,`OptionText`,`Language`,`VerifiedBuild`) VALUES
(91959000,91959000,0,0,'Lower the barrier.',0,0),
(91959001,91959001,0,0,'Open the way to the Violet Chamber.',0,0);

DELETE FROM `gossip_menu_option_locale` WHERE `MenuID` IN (91959000,91959001);
INSERT INTO `gossip_menu_option_locale` (`MenuID`,`OptionID`,`Locale`,`OptionText`) VALUES
(91959000,0,'frFR','Abaissez la barrière.'),
(91959000,0,'ruRU','Опустите барьер.'),
(91959001,0,'frFR','Ouvrez la voie vers la chambre Pourpre.'),
(91959001,0,'ruRU','Откройте путь в Аметистовые покои.');
