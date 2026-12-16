-- Accept the WoW Forever client 1.60.1.71427 (Battle.net build seen 16 December 2026): this row lets bnetserver and
-- worldserver accept that client; a realm takes it as its own build or through Realm.AlsoAcceptBuilds in bnetserver.conf and
-- worldserver.conf. 71427 clients get the 70790 message numbering (Classic.Build70790.FirstBuild = 70790 covers every later
-- build) until a 71427 change is known.
-- No auth key is known for 71427: keep Network.SkipBuildAuthKeyCheck = 1 in worldserver.conf.
-- bnetserver and worldserver read build_info only at startup: restart both once after this update.
-- Unverified: that 71427 keeps the 70790 message numbers (no 71427 sniff checked).
-- Safe to run again.
DELETE FROM `build_info` WHERE `build`=71427;
INSERT INTO `build_info` (`build`,`majorVersion`,`minorVersion`,`bugfixVersion`,`hotfixVersion`) VALUES
(71427,1,60,1,NULL);
