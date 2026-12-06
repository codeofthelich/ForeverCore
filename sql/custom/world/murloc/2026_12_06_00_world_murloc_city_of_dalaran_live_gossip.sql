-- City of Dalaran (map 2959): Archmage Modera and Emeline Fizzlefry use their live gossip menus again, and the barrier
-- options are translated into every client language. Karrz's 2026_11_30_41_world_forever_live_gossip_menus_1129.sql gives
-- the two of them the menus live sends (Modera 41230, "Open the portal to the upper level"; Emeline 41277, "Take down the
-- barrier"), but our 2026_12_04_01 runs after it and put our own menus back. The scripts (classic_npc_cod_modera,
-- classic_npc_cod_barrier_guard) now show the option of whatever menu the NPC has, so the live menus work with them. The
-- three other barrier mages keep our menu 91959000 (no live capture of them).
-- Source: Karrz's live captures of 29 November 2026 (client 1.60.1.71139, ruRU), in the file above: the Russian texts of
-- 41230 and 41277 are live's and stay as Karrz has them. Every other language is a translation (INFERRED), as Karrz's English
-- is; Ancient as the game names it in each language (Urtum, Ancien, Anciano, Antico, Anciã, 고대정령, 古树 / 古樹).
-- Safe to run again.

DELETE FROM `creature_template_gossip` WHERE `CreatureID` IN (246736,246748);
INSERT INTO `creature_template_gossip` (`CreatureID`,`MenuID`,`VerifiedBuild`) VALUES
(246736,41277,71139),
(246748,41230,71139);

-- our menu for Modera is no longer used
DELETE FROM `gossip_menu` WHERE `MenuID` = 91959001;
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 91959001;
DELETE FROM `gossip_menu_option_locale` WHERE `MenuID` = 91959001;

-- the live options in the other languages (ruRU is live's, in Karrz's file)
DELETE FROM `gossip_menu_option_locale` WHERE `MenuID` IN (41230,41277) AND `Locale` <> 'ruRU';
INSERT INTO `gossip_menu_option_locale` (`MenuID`,`OptionID`,`Locale`,`OptionText`) VALUES
(41230,0,'deDE','Ja. Öffnet das Portal zur oberen Ebene.'),
(41230,0,'esES','Sí. Abre el portal al nivel superior.'),
(41230,0,'esMX','Sí. Abre el portal al nivel superior.'),
(41230,0,'frFR','Oui. Ouvrez le portail vers le niveau supérieur.'),
(41230,0,'itIT','Sì. Apri il portale per il livello superiore.'),
(41230,0,'koKR','네. 위층으로 가는 차원문을 열어 주세요.'),
(41230,0,'ptBR','Sim. Abra o portal para o nível superior.'),
(41230,0,'zhCN','是的。打开通往上层的传送门。'),
(41230,0,'zhTW','是的。打開通往上層的傳送門。'),
(41277,0,'deDE','Ich fürchte, wir sind gekommen, um uns um das Urtum zu kümmern. Senkt die Barriere.'),
(41277,0,'esES','Me temo que hemos venido a ocuparnos del Anciano. Retira la barrera.'),
(41277,0,'esMX','Me temo que venimos a encargarnos del Anciano. Retira la barrera.'),
(41277,0,'frFR','Je crains que nous ne soyons venus nous occuper de l''Ancien. Abaissez la barrière.'),
(41277,0,'itIT','Temo che siamo venuti a occuparci dell''Antico. Abbassa la barriera.'),
(41277,0,'koKR','유감이지만 우리는 고대정령을 처리하러 왔습니다. 방벽을 걷어 주세요.'),
(41277,0,'ptBR','Receio que viemos dar um jeito na Anciã. Remova a barreira.'),
(41277,0,'zhCN','恐怕我们是来对付古树的。撤下屏障吧。'),
(41277,0,'zhTW','恐怕我們是來對付古樹的。撤下屏障吧。');

-- our option for the three other mages, in every language (it had frFR and ruRU only)
DELETE FROM `gossip_menu_option_locale` WHERE `MenuID` = 91959000;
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
(91959000,0,'zhTW','降下屏障。');
