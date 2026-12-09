-- Accept the WoW Forever client 1.60.1.71346 (Battle.net update of 9 December 2026). Same row as Karrz's earlier builds
-- (71091, 71139, 71309 in sql/custom/auth/): this row lets bnetserver and worldserver accept that client; a realm takes it as its
-- own build or through Realm.AlsoAcceptBuilds in bnetserver.conf and worldserver.conf. 71346 clients get the 70790 message
-- numbering (Classic.Build70790.FirstBuild = 70790 covers every later build) until a 71346 change is known.
-- No auth key is known for 71346: keep Network.SkipBuildAuthKeyCheck = 1 in worldserver.conf.
-- bnetserver and worldserver read build_info only at startup: restart both once after this update.
-- Source: Everlake (buildthehomelab/wow-trinitycore-everlake) 7f3155ec1a adds the same row; written here, not imported.
-- Unverified: that 71346 keeps the 70790 message numbers (no 71346 sniff checked).
-- Safe to run again.
DELETE FROM `build_info` WHERE `build`=71346;
INSERT INTO `build_info` (`build`,`majorVersion`,`minorVersion`,`bugfixVersion`,`hotfixVersion`) VALUES
(71346,1,60,1,NULL);
