-- City of Dalaran (map 2959): Archmage Modera and Emeline Fizzlefry keep our gossip menus, and the options of the barrier mages
-- and Modera are translated into every client language.
-- Karrz's 2026_11_30_41_world_forever_live_gossip_menus_1129.sql gives the two of them the menus live sends (Modera 41230, Emeline
-- 41277), but our server cannot load those menus: their greetings are live BroadcastText ids (303369, 303535) our server's data
-- does not have, so the npc_text rows (10041230, 10041277) are rejected, then the menus ("gossip_menu: ID 41230 is using
-- non-existing TextID 10041230" in DBErrors.log), and an NPC without a menu loses its speech bubble: nobody could talk to Modera
-- or Emeline. A database where Karrz's file ran after ours had Emeline on 41277 already. Our menus come back here (Modera 91959001,
-- the four barrier mages 91959000); the scripts show option 0 of whatever menu the NPC has, so the live menus can come back by
-- data alone once the server knows their texts.
-- Source: the DBErrors.log lines above (dev server, 6 December 2026). Option texts are ours (INFERRED), the French and Russian ones
-- as in 2026_12_04_01; the other languages are translations (INFERRED).
-- Safe to run again.

DELETE FROM `creature_template_gossip` WHERE `CreatureID` IN (246694,246704,246708,246736,246748);
INSERT INTO `creature_template_gossip` (`CreatureID`,`MenuID`,`VerifiedBuild`) VALUES
(246694,91959000,0),
(246704,91959000,0),
(246708,91959000,0),
(246736,91959000,0),
(246748,91959001,0);

DELETE FROM `gossip_menu` WHERE `MenuID` IN (91959000,91959001);
INSERT INTO `gossip_menu` (`MenuID`,`TextID`,`VerifiedBuild`) VALUES
(91959000,16777215,0),
(91959001,16777215,0);

DELETE FROM `gossip_menu_option` WHERE `MenuID` IN (91959000,91959001);
INSERT INTO `gossip_menu_option` (`MenuID`,`GossipOptionID`,`OptionID`,`OptionNpc`,`OptionText`,`Language`,`VerifiedBuild`) VALUES
(91959000,91959000,0,0,'Lower the barrier.',0,0),
(91959001,91959001,0,0,'Open the way to the Violet Chamber.',0,0);

DELETE FROM `gossip_menu_option_locale` WHERE `MenuID` IN (91959000,91959001);
INSERT INTO `gossip_menu_option_locale` (`MenuID`,`OptionID`,`Locale`,`OptionText`) VALUES
(91959000,0,'deDE','Senkt die Barriere.'),
(91959000,0,'esES','Bajad la barrera.'),
(91959000,0,'esMX','Bajen la barrera.'),
(91959000,0,'frFR','Abaissez la barrière.'),
(91959000,0,'itIT','Abbassate la barriera.'),
(91959000,0,'koKR','방벽을 내려 주세요.'),
(91959000,0,'ptBR','Abaixem a barreira.'),
(91959000,0,'ruRU','Опустите барьер.'),
(91959000,0,'zhCN','降下屏障。'),
(91959000,0,'zhTW','降下屏障。'),
(91959001,0,'deDE','Öffnet den Weg zur Violetten Kammer.'),
(91959001,0,'esES','Abrid el camino a la Cámara Violeta.'),
(91959001,0,'esMX','Abran el camino a la Cámara Violeta.'),
(91959001,0,'frFR','Ouvrez la voie vers la chambre Pourpre.'),
(91959001,0,'itIT','Aprite la via verso la Camera Viola.'),
(91959001,0,'koKR','보랏빛 방으로 가는 길을 열어 주세요.'),
(91959001,0,'ptBR','Abram o caminho para a Câmara Violeta.'),
(91959001,0,'ruRU','Откройте путь в Аметистовые покои.'),
(91959001,0,'zhCN','打开通往紫罗兰密室的道路。'),
(91959001,0,'zhTW','打開通往紫羅蘭密室的道路。');
