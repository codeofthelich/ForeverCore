-- City of Dalaran (map 2959): give the shared barrier menu for Grindle Firespark, Bitty Frostflinger and Magus Fansy
-- Goodbringer a valid npc_text. The loader discards the menu when its default TextID (16777215) is absent from npc_text.
-- Source: https://www.method.gg/wow-forever/dungeons/city-of-dalaran (Grindle lowers Fel Ancient's barrier).
-- The exact greeting is unverified. Use the generic BroadcastText 325030 from the 1.60.1.70124 sniff hotfix
-- (2026_10_01_02_hotfixes_forever_sniff.sql) for our menu 91959000.
-- Safe to run again.

START TRANSACTION;

DELETE FROM `npc_text` WHERE `ID` = 91959000;
INSERT INTO `npc_text` (`ID`,`Probability0`,`BroadcastTextID0`,`VerifiedBuild`) VALUES
(91959000,1,325030,0);

DELETE FROM `gossip_menu` WHERE `MenuID` = 91959000 AND `TextID` IN (16777215,91959000);
INSERT INTO `gossip_menu` (`MenuID`,`TextID`,`VerifiedBuild`) VALUES
(91959000,91959000,0);

COMMIT;
