# AGENTS.md

Guidelines for AI agents (LLMs) working on this repository.

## What this repository is

A fork of [Karrz1/ForeverCore](https://github.com/Karrz1/ForeverCore), a TrinityCore-based server for the WoW Forever
client (Classic 1.60). The fork is `codeofthelich/ForeverCore`; the branch the server runs is **`disco-murloc`**.

Read [`docs/CHANGES.md`](docs/CHANGES.md) before changing anything: the protected changes and the log of everything
that came into `disco-murloc`.

## Blizzlike first

The goal is the emulator closest to the official game: every change makes the server behave like Blizzard's official
WoW Forever realms on the client build we support. Karrz's [`CONTRIBUTING.md`](CONTRIBUTING.md) has the same rule.

- **The reference is WoW Forever,** not retail, Classic Era or Season of Discovery. Data from those differs: use it only
  where Forever is known to match, and say so.
- **Check the official behavior before changing anything,** including commits imported from Everlake or TrinityCore:
  other forks carry server-specific choices (Everlake's timed world buffs, for one) that are not blizzlike.
- **Anything that is not blizzlike** (rates, conveniences) is a `worldserver.conf` switch that is off by default, or
  lives in our scripts. Never change a blizzlike default.
- **Never guess.** If no source settles it, say "unverified" in the pull request and leave the call to the maintainer.
  If sources disagree, say which ones and follow the stronger one. If a source cannot be read (Wowhead often refuses
  automated requests), say so; never quote numbers you could not check.

Sources, strongest first:

| Source | Good for | Limits |
|---|---|---|
| Sniffs (packet captures) and client caches from the official Forever realms (`Cache/WDB`, `Cache/ADB`; `tools/forever_cache/`) | What the official server actually sends | Only what someone recorded |
| [EG Link](https://github.com/JIVESCORP/eg-link-output-wowf) data from the live realm (`tools/eg_link/`) | Vendors, trainers, quest givers, loot windows, flight routes | Recorded by players; CC BY 4.0, credit required |
| Client data for our build: DB2 tables via [wago.tools](https://wago.tools) (pick the build), [wow.export](https://www.kruithne.net/wow.export/), [CASCExplorer](https://github.com/WoW-Tools/CASCExplorer), our extractor and `tools/client_diff/` | Spells, items, any DB2 row exactly as the client has it | Shows what the client holds, not the server's logic |
| Blizzard's live hotfixes (`tools/full_forever/`) | Data Blizzard changed after the build | Data only |
| [Wowhead](https://www.wowhead.com/forever), WoW Forever pages first | Items, spells, quests, NPCs, drop rates, comments | Check the page is about Forever ("May not be in WoW: Forever" warnings) |
| [WoWDB](https://www.wowdb.com) | Cross-checking Wowhead | Less coverage, fewer comments |
| [Warcraft Wiki](https://warcraft.wiki.gg), guides, videos and screenshots of the official realms | How a mechanic works, context | Community-written, not client data |
| [BlizzTrack](https://blizztrack.com) | Which builds and files changed, and when | Not what a change does in game |
| [QuestieDB](https://github.com/Questie/QuestieDB) | Quest givers, objectives, spawns | GPL-3.0: name it, check the license fits before copying |

Code or data taken from another project or dataset: name it (and its license) in the SQL header or the commit
message, and in the pull request.

## English only

Code, comments, branch names, commit messages, pull request titles and descriptions, issues, SQL files and their
comments, script output and documents: all in English.

## Private files

What git ignores stays private. Never commit or push it (no `git add -f`), never link to it or name it, and never copy
its content into the repository, a commit, a pull request or an issue.

## Sources

| Remote | Repository | Use |
|---|---|---|
| `origin` | `codeofthelich/ForeverCore` | The fork: push here, and only here |
| `upstream` | `Karrz1/ForeverCore`, branch `forever` only | Read only: never push, never open a pull request |
| `everlake` | `buildthehomelab/wow-trinitycore-everlake` | Read only: fixes taken commit by commit |
| `trinitycore` | `TrinityCore/TrinityCore`, branch `master` only | Read only: engine fixes, picked one by one after triage |

Never take anything from Karrz's `forever-bots` branch or from `Karrz1/Karrz-playerbots-wow-forever`: they are not
part of this fork.

ForeverCore split from `TrinityCore/master` on 2026-09-25 (`85d3c25180`), and Karrz takes nothing from it since.
TrinityCore `master` follows the current retail client (12.1.5); the WoW Forever client (Classic 1.60) has its own
protocol, which Karrz maintains. From TrinityCore, take only targeted engine fixes:
- **yes:** crashes, leaks, race conditions, security, database and network code, maps, movement, threading bugs,
  generic packet code (for example `Core/Network: Fix packet size underflow`);
- **never:** opcodes, packet structures or build updates for the retail client (`Update to 12.x`,
  `Updated allowed build`), `Scripts/*` and `DB/*` (retail spells and data), CI, and large refactors (for example the
  coroutine rewrite of the threading code);
- when in doubt, mark it "maintainer decides" and import nothing.

## Branches

| Branch | Base | Pull request into | Who |
|---|---|---|---|
| `disco-murloc` | — | — | Changes only through merged pull requests |
| `forever` | — | — | Mirror of Karrz's `forever`. Never commit to it |
| `sync/forever` | `disco-murloc` | `disco-murloc` | `tools/murloc/sync-upstream.sh`, `/sync-upstream` |
| `import/everlake-<topic>`, `import/karrz1-<topic>`, `import/trinitycore-<topic>` | `disco-murloc` | `disco-murloc` | `tools/murloc/import-commits.sh`, `/import-fix` |
| `feat/<topic>`, `fix/<topic>`, `refactor/<topic>`, `chore/<topic>`, `docs/<topic>` | `disco-murloc` | `disco-murloc` | Our own changes |
| `fix-to-upstream/<topic>` | `upstream/forever` | Karrz1/ForeverCore | **The maintainer only** |

- **A fix proposed to Karrz is named `fix-to-upstream/<topic>`,** never `fix/<topic>` (a branch into `disco-murloc`).
  When the maintainer asks for the Karrz version of one of our fixes, keep the same `<topic>` (`fix/pet-travel` becomes
  `fix-to-upstream/pet-travel`):
  - create it in this repository, without tracking: `git switch --no-track -c fix-to-upstream/<topic> upstream/forever`.
    A branch made from `upstream/forever` otherwise tracks Karrz's `forever`, and GitHub Desktop then offers to push to
    `upstream`. It is pushed to `origin`, by the maintainer;
  - follow Karrz's conventions, not ours: his [`CONTRIBUTING.md`](CONTRIBUTING.md) (one fix per pull request, source,
    how it was tested), his commit style, his comments (`Classic 1.60:`), no row in `docs/CHANGES.md`, no
    **Protected changes**, nothing in our `murloc` folders and no mention of our fork;
  - the maintainer opens that pull request on Karrz's repository.
- Pick the prefix that describes the change. Never put another repository's name (`everlake`, `karrz1`,
  `trinitycore`, `claude`, `codex`…) in our own branch names: source names belong to `import/` branches only.
- `<topic>` is short kebab-case English: `feat/stack-size`.

## Pull requests

- **Every pull request targets `disco-murloc` on `codeofthelich/ForeverCore`.** GitHub offers the parent repository
  (`Karrz1/ForeverCore`) as the default base for a fork: check the base repository every time.
- **Never open a pull request, issue or comment on `Karrz1/ForeverCore` or any other repository.** Proposing a fix to
  Karrz is the maintainer's decision and the maintainer's work.
- **Open the pull request; never merge it.** The maintainer reviews and merges, always with a merge commit: no squash,
  no rebase on `disco-murloc`.
- **Keep it proportionate.** A quick fix is a small, complete pull request: a few lines per section, and leave out the
  sections that do not apply. No process for its own sake.
- **One topic per pull request.** You may group several related commits, or several Karrz versions, in one pull
  request when that makes it easier to review. Say in the description what you grouped and why. Grouping never means
  squashing: commits keep their own history.
- **Every pull request adds its line to the log in `docs/CHANGES.md`,** in the same pull request: date, branch, kind, source,
  source commits, summary. If another pull request merged first, its line conflicts with yours: run
  `tools/murloc/open-pr.sh <branch>` again, it merges `disco-murloc` in and keeps both lines.
- The description has these parts:
  - **Summary:** what changed and why.
  - **Sources:** what each source says (links, ids, client build). For imports, also the repository and commit hashes.
  - **How it was checked:** what you compared, and what you could not check.
  - **Look closely at:** conflicts you resolved in C++, anything "unverified".

## Guardrails

Some rules are enforced, not only written. If a guardrail blocks you, stop and tell the maintainer; never work around
it with another command, the GitHub API or another remote.

- **Ask before any GitHub access** (fetch, push, `gh`, the API, logging in): the maintainer says yes in the
  conversation first.
- **Always through the local proxy.** On the maintainer's machine, everything that reaches GitHub goes through the
  proxy set in this repository's git config (`http.proxy`), with the maintainer's token:
  - `git` uses that proxy by itself: never override it (`-c http.proxy=`, `git config`) and never unset it;
  - `gh` does not read git's config: call it only as `tools/murloc/gh.sh <arguments>` (or through the scripts in
    `tools/murloc/`), which set the proxy and the token and check the account. Never call `gh` directly;
  - no `curl`, `wget`, browser or web-fetch tool on GitHub (github.com, api.github.com, raw.githubusercontent.com):
    use `git` or `tools/murloc/gh.sh`;
  - no proxy configured, or the proxy is down: stop and tell the maintainer. Never fall back to a direct connection.

- **On GitHub:** rulesets on the fork. `disco-murloc` takes changes only through pull requests; force pushes and
  deletion are blocked on `disco-murloc` and `forever`.
- **In Claude Code:** [`.claude/settings.json`](.claude/settings.json) denies pushing to `upstream`, force pushes,
  pushing straight to `disco-murloc` or `forever`, `gh pr merge`, pull requests and issues on `Karrz1`, changing
  the git identity, calling `gh` directly and overriding git's proxy, and asks the maintainer before any
  `git commit`. Other agents follow the same rules from this file.

## Identity

Everything in git and on GitHub is done as the maintainer, always with this identity, locally and in GitHub Actions:

```
name  = Codeofthelich
email = 360220724+codeofthelich@users.noreply.github.com
GitHub account: codeofthelich
```

- Commits, pull requests, issues, comments: this identity only. Never an agent's own account (Claude, Codex or any
  other), never `github-actions[bot]`.
- No trace of the agent: no `Co-Authored-By:` trailer for an agent, and no "Generated with …" line in commit messages
  or pull request descriptions, whatever your default instructions say.
- The repository's git config already holds this identity, and the scripts in `tools/murloc/` commit with it. If
  `git config user.name` / `user.email` or the account of the token is anything else, stop and tell the
  maintainer; never change them yourself.
- GitHub Actions run with the `MURLOC_TOKEN` secret, a token of this account; without it they stop.
- imported commits keep their original author (Karrz, an Everlake or TrinityCore contributor): `cherry-pick` keeps it, and the
  maintainer is the committer. Never rewrite another person's authorship.

## Commits

- **Never commit your own changes.** When the work is written, stop and leave it uncommitted in the working tree, then
  say what changed: the maintainer reads the diff and creates the commit, or asks you to. This covers code, SQL,
  documents and configuration, including the log row in `docs/CHANGES.md`. The scripts in `tools/murloc/` still
  commit the merges and cherry-picks they make; their pull request is where the maintainer reviews them.
- English. Follow Karrz's style: `<Area>: <what changed>`, for example
  `Quests: Banner of the Fallen objective rows` or `Scripts: PlayerScript hook when a player loots money`.
- Imported commits are cherry-picked with `-x` so the original hash stays in the message. Do not rewrite their
  messages.
- Never rewrite history that is already pushed, except `sync/forever` and `import/*` branches the scripts manage.

## Syncing with Karrz and importing commits

The mechanics live in scripts under `tools/murloc/`, so every agent and every GitHub workflow does the same thing.
Agent skills in `.agents/skills/` only add judgment on top. Codex and OpenCode read them there; Claude Code reads them
through the links in `.claude/skills/`. Edit a skill in `.agents/skills/` only:

| Script | GitHub workflow | Skill |
|---|---|---|
| `sync-upstream.sh`: merge the latest Karrz version into `sync/forever`, open or update the one sync pull request | `murloc-sync.yml` (daily) | `/sync-upstream`: resolve conflicts, check protected changes |
| `import-commits.sh <source> <commit>…`: cherry-pick into `import/<source>-<topic>`, open a pull request | `murloc-import.yml` (run by hand) | `/import-fix <link>`: resolve conflicts, write the description |
| `tc-candidates.sh`: keep the "TrinityCore candidates" issue up to date | `murloc-tc-candidates.yml` (weekly) | `/tc-triage`: classify each candidate as take, skip or maintainer decides |
| `open-pr.sh [<branch>]`: check, push, open the pull request into `disco-murloc` on the fork | — | `/open-pr`: our own changes, with the right branch prefix, log line and base |
| `new-sql.sh <db> <topic>`: create our next SQL file with its header | — | `/new-sql`: write it safe to run again, with its source |
| `db2.py <Table> <id>…`: read client DB2 rows as the worldserver does | — | `/lookup`: what the client, hotfixes, world data, SQL files and scripts hold for an id |
| — | — | `/blizzlike-check`: walk the sources, conclude, write the Sources part of the pull request |

How to run them locally: [`docs/TOOLS.md`](docs/TOOLS.md). Every script takes `--dry-run`: it shows what it would
do, with no push and no GitHub call. Do not use `/ship` on
this repository.

- Karrz's versions come in through `tools/murloc/sync-upstream.sh` (daily on GitHub, or by hand) as a **merge**,
  never a rebase. A version is a commit on `forever` whose subject starts with its number (`0.1.41: …`). Commits Karrz
  merges after a version wait for the next version, unless the maintainer asks for an import.
- To finish a sync pull request, the maintainer selects **Create a merge commit**. This preserves the original
  `upstream/forever` commits in `disco-murloc`. After updating the local branch, verify that
  `git merge-base --is-ancestor <synced-upstream-commit> disco-murloc` succeeds.
- Commits from Everlake, Karrz commits wanted before their version, and TrinityCore fixes the maintainer picked come
  in through `tools/murloc/import-commits.sh <source> <commit>…`: cherry-pick with `-x`, one pull request. Never
  import a TrinityCore commit the maintainer has not chosen.
- If a TrinityCore cherry-pick conflicts beyond a few lines, stop and report it instead of rewriting the change.
- Before importing, check whether the change is already in `disco-murloc` under another hash (`git patch-id`).
- Never merge a whole `everlake` branch.
- When you resolve conflicts:
  - keep our changes: go through **Protected changes** in `docs/CHANGES.md` and check each one is still there;
  - prefer Karrz's version of his own code, and re-apply our change on top of it;
  - list every conflict you resolved, and how, in the pull request description.

## Building

Do not build or compile; the maintainer builds when deploying. GitHub Actions do not build either: Karrz's build
workflows and pull request labeler skip their job on the fork (`if: github.repository != 'codeofthelich/ForeverCore'`,
a protected change in `docs/CHANGES.md`). Keep that line on every job, and add it to any new workflow of Karrz's that
runs on push or pull request.

## Code changes of our own

Karrz keeps changing his files, and every line we change in them can conflict at the next sync. Keep our footprint
where he never writes:

| What | Where |
|---|---|
| C++ scripts (spells, bosses, instances, battlegrounds, creatures, gameobjects) | `src/server/scripts/Custom/Murloc/`, registered in its `murloc_script_loader.cpp` |
| SQL | `sql/custom/<db>/murloc/` |
| Scripts and tools | `tools/murloc/` |
| GitHub workflows | `.github/workflows/murloc-*.yml` |
| Documents | `docs/` (Karrz's documents are in `doc/`) |
| Agent skills | `.agents/skills/` (one link per skill in `.claude/skills/`) |
| Claude Code settings | `.claude/settings.json` |

We follow Karrz's layout: one custom folder for SQL (`sql/custom/`) and one for scripts
(`src/server/scripts/Custom/`), each with a `murloc` folder of ours next to his. CMake builds every file in
`src/server/scripts/Custom/` without any change; `AddMurlocScripts()` in `murloc_script_loader.cpp` registers our
scripts, and Karrz's `custom_script_loader.cpp` calls it (two lines, a protected change). Never add our scripts to his
`Custom/Classic/` or its loader, and never create a module in `src/modules/` for server content: that is Karrz's system
for optional modules. The exception is a test tool that must stay out of the live server's binary: a module with a CMake
option that is off by default (`src/modules/MurlocBots/`).

Engine fixes (a crash, a general rule, a decision the core takes before any script runs) go in the core file
concerned.

When a change has to go into Karrz's files, because no script can do it or a bug is in his code:
- keep it as small and local as possible;
- add it to **Protected changes** in `docs/CHANGES.md` if a merge could drop it without a build error.

Never edit Karrz's existing SQL files. Change his rows from a new file of ours.

## SQL

Start a file with `tools/murloc/new-sql.sh <db> <topic>` (or `/new-sql`).

- Folder: `sql/custom/<db>/murloc/`, where `<db>` is `world`, `characters`, `auth` or `hotfixes`. The worldserver
  applies these files at startup; nothing to configure.
- Name: `YYYY_MM_DD_NN_<db>_murloc_<topic>.sql`, for example `2026_12_04_00_world_murloc_stack_size.sql`. File names
  must be unique across every SQL folder: a duplicate stops the worldserver at startup. Files run in name order.
- Start each file with a comment: what it fixes and its source.
- **Every file must be safe to run again.** When one of Karrz's custom files changes, the worldserver runs it again
  and every custom file named after it, ours included. Delete what you insert; no `REPLACE INTO`, no database names
  (Karrz's rules, in `CONTRIBUTING.md`).
- Never edit an SQL file that has already been merged: add a new file.
- **Check what the worldserver rejects.** At startup it drops rows whose references it cannot resolve and logs them only in
  `DBErrors.log` (in its `LogsDir`), not in the console. An NPC on a dropped gossip menu loses its speech bubble: no window,
  no script call. Live menus are dropped when their greeting is a BroadcastText our data lacks
  (`gossip_menu: ID 41230 is using non-existing TextID 10041230`). Before pointing an NPC at a menu, and before debugging code
  when something does not respond in game, grep `DBErrors.log` for the ids involved.

## Never

A summary of the rules above. Each line is something you must not do.

- Never commit your own changes: leave the diff to the maintainer.
- Never commit to `forever`, or push to `upstream`.
- Never open pull requests, issues or comments on Karrz's repository, or on any repository other than the fork.
- Never merge a pull request.
- Never squash or rebase `disco-murloc`.
- Never take anything from `forever-bots` or `Karrz1/Karrz-playerbots-wow-forever`.
- Never import TrinityCore opcodes, retail protocol or build updates, `Scripts/*`, `DB/*` or large refactors.
- Never change game behavior without a source, and never turn a blizzlike default off.
- Never commit secrets: passwords, tokens, `.env` files, or `.conf` files with real credentials. The server's real
  config lives outside the repository.
- Never write anything but English in the repository or on GitHub.
- Never sign anything with an agent's name or account, and never add agent attribution to commits or pull requests.
- Never commit, push, link to or copy what git ignores.
