# disco-murloc changes

What `disco-murloc` has that Karrz's `forever` does not, and a log of everything that came into it. The workflow and
the rules for agents are in [`AGENTS.md`](../AGENTS.md).

Every pull request into `disco-murloc` adds its own line to the log, in the same pull request. The sync and import
scripts (`tools/murloc/`) write theirs automatically.

## Protected changes

Changes of ours that hook into Karrz's code, where a sync could drop them without a build error (a conflict resolved
the wrong way, a file Karrz rewrites). Check each one before pushing a sync.

One section per change:

```
### <Name> (PR #<n>)
What it does, in one sentence.
- Check: <file> still contains <line or function>
```

### No Karrz workflows on the fork
Karrz's build workflows (Ubuntu x64, macOS arm64, Windows x64) and the pull request labeler skip their job on
`codeofthelich/ForeverCore`: one `if:` line per job. They still run on Karrz's repository. `issue-labeler.yml` needs
nothing: it only runs on TrinityCore's repository.
- Check: `.github/workflows/linux-build.yml`, `macos-arm-build.yml`, `win-x64-build.yml` and `pr-labeler.yml` still
  have `if: github.repository != 'codeofthelich/ForeverCore'` on every job, and no new job or workflow of Karrz's
  runs on push or pull request without it.

### City of Dalaran script
Our rewrite of Karrz's City of Dalaran script: tunnel entrance, the barrier mages, Archmage Modera's portal, the Shade
reveal. The SQL in `sql/custom/world/murloc/` names these scripts; if a merge drops them, the server only logs an error.
- Check: `src/server/scripts/Custom/Classic/instances/city_of_dalaran/classic_instance_city_of_dalaran.cpp` still has
  `RegisterCreatureAI(classic_npc_cod_barrier_guard)`, `RegisterCreatureAI(classic_npc_cod_modera)` and
  `CCOD_DATA_SHADE_REVEALED`.

### No account-wide save without a Battle.net account (temporary)
A player whose game account has no Battle.net account (a bot's) skips the collection, battle pet and account player
data saves, which would write rows under Battle.net account id 0 and fail the auth foreign keys. Temporary: TortoiseBots
creates its bot accounts without a Battle.net account and has to fix it in the module; remove this guard then.
- Check: `Player::SaveToDB` in `src/server/game/Entities/Player/Player.cpp` still wraps
  `GetCollectionMgr()->SaveToDB`, `GetBattlePetMgr()->SaveToDB` and `SavePlayerDataAccount` in
  `if (GetSession()->GetBattlenetAccountId())`.

### Murloc script loader
Our scripts under `src/server/scripts/Custom/Murloc/` register through their own loader.
- Check: `src/server/scripts/Custom/custom_script_loader.cpp` declares `AddMurlocScripts()` and calls it from
  `AddCustomScripts()`.

### Renewed Hope once per Penance cast
Penance's heal bolts are separate triggered heals; only the first bolt of each channel shortens Weakened Soul by 5 s
(live behavior), otherwise a full Penance removed the 15 s debuff at once.
- Check: `classic_spell_pri_renewed_hope` in
  `src/server/scripts/Custom/Classic/world/talents/classic_talents_priest_paladin.cpp` still has `PenanceHealChannels`
  and compares the channel's `GetCastId()` with `_lastPenanceCastId` before reducing `Weakened Soul`.

### Nature's Bounty 27784 restores energy
The Feralheart/Wildheart Nature's Bounty periodic energize (27784) restores energy instead of the mana its client row
names (Feralheart 4-piece bonus).
- Check: `SpellMgr::LoadSpellInfoCorrections` in `src/server/game/Spells/SpellMgr.cpp` still has `ApplySpellFix({ 27784 }`
  setting `MiscValue = POWER_ENERGY`.

### Next-melee cancel by the player
An explicit player cancel (Esc) interrupts a queued on-next-swing melee spell (Heroic Strike, Cleave...) instead
of letting it fire at the next swing; combat interruptions still never touch the melee container.
- Check: `WorldSession::HandleCancelCastOpcode` in `src/server/game/Handlers/SpellHandler.cpp` still interrupts
  `CURRENT_MELEE_SPELL` when its spell id matches the cancel packet (or the packet carries no spell id).

## Log

Newest first. One line per pull request; the branch names it (GitHub's merge commit links the branch to its pull
request).

- **Kind:** `sync` (a Karrz version), `import` (commits from Everlake, Karrz or TrinityCore), or the branch prefix of
  our own change (`feat`, `fix`, `refactor`, `chore`, `docs`).
- **Source:** `karrz1 <version>`, `everlake`, `karrz1`, `trinitycore`, or `own`.
- **Commits:** the source commits, short hashes (what `cherry-pick -x` recorded); for a sync, the Karrz version
  commit.

| Date | Branch | Kind | Source | Commits | Summary |
|---|---|---|---|---|---|
| 2026-12-19 | `fix/skyborne-shaman-quest-poi` | fix | own | — | Quests: Skyborne shaman Call of Earth and Call of Fire quests (92466 to 92468, 97243 to 97245, 97257) get quest POI rows in `sql/custom/world/murloc/`: objective areas around the spawns granting the objective items and the braziers, turn in blobs on the givers (97243 is a bring the item quest, turn in blob only), and 97245 now requires 97244 instead of 97243 in `quest_template_addon` so the two are no longer offered together; unverified against a sniff, no POI source in Everlake or in a sniff |
| 2026-12-19 | `fix/next-melee-cancel` | fix | own | — | Spells: Esc cancels a queued on-next-swing melee spell (Heroic Strike, Cleave) instead of letting it fire at the next swing (`HandleCancelCastOpcode` now interrupts `CURRENT_MELEE_SPELL`; combat interruptions still never touch it) |
| 2026-12-16 | `disco-murloc` | fix | own | — | Accept WoW Forever client 1.60.1.71427: `auth.build_info` row in `sql/custom/auth/murloc/` |
| 2026-12-15 | `disco-murloc` | fix | everlake | `6af4c41eac` | Priest: Inner Focus 14751 restarts its 3 min cooldown when the buff is spent or expires instead of at cast (C++ in `src/server/scripts/Custom/Murloc/`, SQL in `sql/custom/world/murloc/`; source confidence medium-low, evidence pending) |
| 2026-12-15 | `disco-murloc` | fix | everlake | `f81978b676` | Priest: Renewed Hope shortens Weakened Soul once per Penance cast (once per channel instead of per heal bolt; crit bonus stays per bolt) |
| 2026-12-15 | `disco-murloc` | fix | everlake | `4edc23d582` | Items: Nature's Bounty 27784 restores energy instead of mana (Feralheart Raiment 4-piece; newer script and measured proc SQL kept) |
| 2026-12-14 | `disco-murloc` | fix | own | — | Temporary: `Player::SaveToDB` skips the account-wide saves (collections, battle pets, account player data) of a session without a Battle.net account; TortoiseBots bot sessions run with id 0 and failed the `battlenet_item_appearances` foreign key (errno 1452) on every save. To remove once TortoiseBots gives its bot accounts a Battle.net account |
| 2026-12-10 | `disco-murloc` | docs | own | — | `AGENTS.md`: a fix proposed to Karrz is a `fix-to-upstream/<topic>` branch (was `fix-<topic>`), created from `upstream/forever` without tracking and in this repository (no separate worktree) |
| 2026-12-10 | `docs/upstream-fix-branches` | docs | own | — | `AGENTS.md`: a fix proposed to Karrz is a `fix-<topic>` branch (hyphen) from `upstream/forever`, in its own worktree, with Karrz's conventions and none of ours |
| 2026-12-09 | `feat/client-71346` | feat | own | — | Accept the WoW Forever client 1.60.1.71346: its `build_info` row in `sql/custom/auth/murloc/` (same row as Everlake `7f3155ec1a`, written here, not imported); 70790 message numbering, unverified for 71346 |
| 2026-12-06 | `fix/dalaran-live-gossip` | fix | own | — | City of Dalaran after Karrz 0.1.41: Archmage Modera and Emeline Fizzlefry could not be talked to (the live menus 41230 and 41277 are rejected at load: their greetings are live texts our data lacks), they keep our menus; the scripts show the option of the menu the NPC has; the options in every client language |
| 2026-12-06 | `sync/forever` | sync | karrz1 0.1.41 | `0b3aaea353` | Karrz 0.1.41 (2 commits) |
| 2026-12-04 | `feat/test-bots` | feat | own | — | Test bots, proof of concept: module `src/modules/MurlocBots/` (off unless built with `-DBUILD_MURLOC_BOTS=1`) to try dungeons and raids alone: `.mbot create` and `.mbot raid` make, on a separate bot account (`MurlocBots.Account`) and with spells and gear for the chosen level, a group of tank, healer and damage bots that follow, come along on teleports, take a raid formation, hold aggro, heal and attack with simple class spells; nothing in Karrz's files |
| 2026-12-04 | `chore/open-pr-log-conflicts` | chore | own | — | `tools/murloc/open-pr.sh` merges `disco-murloc` into a branch whose only conflict is the log rows in `docs/CHANGES.md` (another pull request merged first), keeping both; any other conflict stops it |
| 2026-12-04 | `feat/darkspear-islands` | feat | own | `32bd1b73f1` | Experimental Darkspear Islands battleground (map 2997), with scoring and starting locations pending official match verification |
| 2026-12-04 | `docs/scripts-location` | docs | own | — | Our C++ scripts go in `src/server/scripts/Custom/Murloc/` next to Karrz's `Custom/Classic/`, not in a module of `src/modules/`; agents leave their changes uncommitted for the maintainer to review |
| 2026-12-04 | `fix/dalaran` | fix | own | — | City of Dalaran: tunnel entrance and exit, Fel Ancient's barrier mages and Archmage Modera with gossip, Modera's portal, Shade reveal, landing facings (C++ in Karrz's script, SQL in `sql/custom/world/murloc/`) |
| 2026-12-04 | `chore/update-tools` | chore | own | — | The `tools/murloc/` scripts read a local GitHub token from `.git/murloc-token` when `GH_TOKEN` is not set; every push to GitHub goes with that token after checking it is `codeofthelich`'s; everything that reaches GitHub goes through the local proxy of git's config (`tools/murloc/gh.sh` for `gh`) |
| 2026-12-04 | `chore/open-pr-script` | chore | own | — | `tools/murloc/open-pr.sh`: push a branch and open its pull request into `disco-murloc` on the fork (gh, or the browser), with checks |
| 2026-12-04 | `chore/fork-workflow` | chore | own | — | Fork workflow and agent skills (sync, import, TrinityCore triage, new SQL, lookup, blizzlike check): `AGENTS.md`, `CLAUDE.md`, `docs/CHANGES.md`, `docs/TOOLS.md`, `tools/murloc/`, `.github/workflows/murloc-*.yml`, `.agents/skills/`, `.claude/` |
| 2026-12-03 | `disco-murloc` | sync | karrz1 0.1.40 | `a198d1b76e` | `disco-murloc` created from Karrz `forever` at `a198d1b76e` (0.1.40 and the 28 commits after it) |
