# Workflow tools: local manual

How to run the `disco-murloc` workflow tools on your own machine. The rules behind them are in
[`AGENTS.md`](../AGENTS.md); the log they write is [`CHANGES.md`](CHANGES.md).

| Tool | What it does |
|---|---|
| `tools/murloc/sync-upstream.sh` | Brings Karrz's latest version into `disco-murloc` through one pull request |
| `tools/murloc/import-commits.sh` | Imports commits from Everlake, Karrz or TrinityCore through one pull request |
| `tools/murloc/tc-candidates.sh` | Lists the TrinityCore `master` commits worth a look |
| `tools/murloc/gh.sh` | Runs `gh` for the fork through the local proxy, with the maintainer's token |
| `tools/murloc/open-pr.sh` | Pushes a branch of ours and opens its pull request into `disco-murloc` on the fork ([Pull requests](#pull-requests-open-prsh)) |
| `tools/murloc/new-sql.sh` | Creates our next SQL file, with the right folder, name and header ([SQL files](#sql-files-new-sqlsh)) |
| `tools/murloc/db2.py` | Prints client DB2 rows, read as the worldserver reads them ([Client data](#client-data-db2py)) |
| `tools/murloc/sandbox.sh` | Builds an offline sandbox to try the scripts without GitHub ([Testing](#testing)) |
| `/sync-upstream`, `/import-fix`, `/tc-triage`, `/open-pr`, `/new-sql`, `/lookup`, `/blizzlike-check` | Agent skills on top of the scripts |

The same scripts run on GitHub (`.github/workflows/murloc-*.yml`): what works locally works there.

## Before the first run

- **git and bash.** The system bash on macOS (3.2) is enough.
- **GitHub CLI and a token of the `codeofthelich` account**, for every step that talks to GitHub (pushes, pull
  requests, the issue): in `.git/murloc-token` (`chmod 600`; git never tracks anything inside `.git/`) or in
  `GH_TOKEN`. Only these scripts use it. They check the token is `codeofthelich`'s before anything leaves the machine
  and push with it, never with the machine's own git credentials, which may belong to another account. Without a
  token nothing is pushed: use `--dry-run` or `MURLOC_NO_GITHUB=1` (below).
- **Proxy, always:** locally, the scripts reach GitHub only through the proxy in this repository's git config
  (`http.proxy`). `git` uses it by itself; `gh` reads only the proxy variables, so the scripts set them to it, over any
  other value. With no proxy configured (and `origin` on GitHub) they stop before anything leaves the machine. For a
  `gh` command of your own: `tools/murloc/gh.sh <arguments>` (proxy, token and account check). On GitHub Actions
  there is no proxy.
- **Remotes.** `origin` is the fork (`codeofthelich/ForeverCore`). The scripts add the sources they need the first
  time, read only (push URL `no_push`):

  | Source | Remote | Repository | Branch read |
  |---|---|---|---|
  | `karrz1` | `upstream` | `Karrz1/ForeverCore` | `forever` |
  | `everlake` | `everlake` | `buildthehomelab/wow-trinitycore-everlake` | `everlake` (all branches when a commit is elsewhere) |
  | `trinitycore` | `trinitycore` | `TrinityCore/TrinityCore` | `master` |

- **Your checkout is never touched.** The scripts work in a temporary worktree, from `origin/disco-murloc`, and remove
  it when they end. You can run them from any branch, with uncommitted changes, from any folder of the repository.
- **One identity for everything:** the scripts commit as `Codeofthelich <360220724+codeofthelich@users.noreply.github.com>`
  (passed to git for each command, never written to your config), and open pull requests and issues only if `gh` is
  logged in as `codeofthelich`. Cherry-picked commits keep their original author.

## Three ways to run a script

| Mode | Fetches | Pushes to `origin` | Calls GitHub (`gh`) |
|---|---|---|---|
| normal | yes | yes | yes: opens or updates the pull request or issue |
| `MURLOC_NO_GITHUB=1 <script>` | yes | yes | no: prints the pull request or issue instead |
| `<script> --dry-run` | yes | no | no: prints what it would do |

Start with `--dry-run` whenever you are unsure. `<script> --help` prints the script's usage.

## Sync with Karrz: `sync-upstream.sh`

```sh
tools/murloc/sync-upstream.sh            # do it
tools/murloc/sync-upstream.sh --dry-run  # see what it would do
```

What it does, in order:
1. Fast-forwards `forever` on the fork to Karrz's `forever`. If Karrz rewrote history it stops with an error and
   changes nothing: look at it by hand.
2. Finds Karrz's newest version commit: the newest commit on `forever` (first parent) whose subject starts with a
   version number, such as `0.1.41: ...`.
3. Stops with "Nothing to do" if `disco-murloc` already has it, or if `sync/forever` already holds it (a conflict
   resolution may be pushed there: it is left alone).
4. Otherwise merges the version into a fresh `sync/forever` made from `disco-murloc`, with its row in `CHANGES.md`,
   pushes it and opens or updates the one "Sync Karrz <version>" pull request.
   - On conflicts, `sync/forever` points at Karrz's version commit, the title ends with "(conflicts)" and the
     description lists the files. Resolve them with `/sync-upstream`.

Merge the pull request with **Create a merge commit** to preserve Karrz's original commits in
`disco-murloc`. After pulling `disco-murloc`, verify the sync with
`git merge-base --is-ancestor <synced-upstream-commit> disco-murloc`, then build and restart the worldserver.
GitHub Desktop shows **Behind 0** when compared with the upstream commit included in that sync. Commits
added to `upstream/forever` after that point count as behind.

## Import commits: `import-commits.sh`

```sh
tools/murloc/import-commits.sh <source> <commit>...
tools/murloc/import-commits.sh [--topic <topic>] [--dry-run] <source> <commit>...
```

`<source>` is `everlake`, `karrz1` or `trinitycore`. A `<commit>` can be:

| Form | Example |
|---|---|
| a hash (short or full) | `ad6a947e94` |
| several hashes | `ad6a947e94 56060d5986`, or `"ad6a947e94 56060d5986"` in one argument |
| a range | `56060d5986^..ad6a947e94` |
| a commit URL | `https://github.com/buildthehomelab/wow-trinitycore-everlake/commit/ad6a947e94...` |
| a pull request URL (its commits) | `https://github.com/buildthehomelab/wow-trinitycore-everlake/pull/123` |

Examples:

```sh
# one fix from Everlake
tools/murloc/import-commits.sh everlake ad6a947e94

# two related TrinityCore fixes in one pull request, with a chosen branch topic
tools/murloc/import-commits.sh --topic packet-size trinitycore 15f2f25502 5d07da58b9

# a Karrz commit before his next version
tools/murloc/import-commits.sh karrz1 https://github.com/Karrz1/ForeverCore/commit/<hash>
```

What it does:
1. Leaves out commits `disco-murloc` already has, even under another hash (same patch), and merge commits; it lists
   them.
2. Creates `import/<source>-<topic>` from `disco-murloc`. The topic is `--topic`, or whole words from the first
   commit's subject (at most 40 characters). An existing name gets `-2`, `-3`...
3. Cherry-picks with `-x`: the original hash goes into each message, and each commit keeps its author.
4. Adds the row in `CHANGES.md`, pushes the branch, opens the pull request into `disco-murloc` on the fork.

The pull request says "Sources (blizzlike): not reviewed yet". Fill in the sources before merging, or run
`/import-fix` on it.

**On a conflict** the script stops, lists the files and pushes nothing. Resolve it with `/import-fix`, which redoes
the import by hand. If the conflict is large (TrinityCore and ForeverCore have drifted apart), drop that commit.

## TrinityCore candidates: `tc-candidates.sh`

```sh
tools/murloc/tc-candidates.sh > tc.md   # the report, in Markdown
tools/murloc/tc-candidates.sh --issue   # update the "TrinityCore candidates" issue on the fork
```

It takes the TrinityCore `master` commits since ForeverCore split from it (2026-09-25), leaves out those
`disco-murloc` already has and those in `tools/murloc/tc-skip.txt`, then sorts the rest:

| Group | Filter |
|---|---|
| **Candidates** | `Core/Network`, `Database`, `Threading`, `Maps`, `Movement`, `Misc`, `Utils`, `PacketIO`, or a subject about a crash, leak, race, deadlock, overflow, underflow or security |
| **Other** (folded) | everything the filter does not match |
| **Excluded** (folded) | `Scripts/*` and `DB/*` (retail content), `CI/*`, build and protocol updates, opcodes |

It imports nothing. Pick with `/tc-triage`, import with `import-commits.sh trinitycore <hash>...`. To stop listing a
commit you have decided against, add a line `<hash> <reason>` to `tools/murloc/tc-skip.txt` (in a pull request).

The first run fetches TrinityCore `master`, which takes a while; later runs only fetch what is new.

## Pull requests: `open-pr.sh`

GitHub's **New pull request** button on a fork always offers Karrz's repository. This script never does:

```sh
tools/murloc/open-pr.sh                                   # the current branch
tools/murloc/open-pr.sh --body-file pr.md fix/dalaran     # a branch, with a description written beforehand
tools/murloc/open-pr.sh --dry-run                         # see what it would do
```

1. **Checks** the branch: a prefix from `AGENTS.md` (`feat/`, `fix/`, `refactor/`, `chore/`, `docs/`, `import/`,
   `sync/`), commits `disco-murloc` does not have. It warns about uncommitted changes, a missing row in
   `docs/CHANGES.md` or commits under another identity, and stops on agent attribution in a commit message.
2. **Log conflict:** when another pull request was merged first, both added their row at the top of the log and GitHub
   shows a conflict. If that is the only conflict, it merges `disco-murloc` into the branch and keeps both rows; any
   other conflict stops it, nothing pushed. Run it again on an open pull request when GitHub shows that conflict.
3. **Pushes** the branch to `origin`, never with force.
4. **Opens the pull request** into `disco-murloc` on `codeofthelich/ForeverCore`:
   - with `gh`, when it is logged in as `codeofthelich` (an open pull request of the branch is updated);
   - otherwise, or with `--browser`: in your browser, on GitHub's page for a new pull request, already set to the fork
     and `disco-murloc`, title and description filled in. Check it and click **Create pull request**.

Title: `--title`, else the first commit's subject. Description: `--body-file`, else the commit list and the sections
to fill in (Summary, Sources, How it was checked, Look closely at).

## SQL files: `new-sql.sh`

```sh
tools/murloc/new-sql.sh world hogger_loot             # today
tools/murloc/new-sql.sh hotfixes stack_size --date 2026_12_05
```

Creates `sql/custom/<db>/murloc/YYYY_MM_DD_NN_<db>_murloc_<topic>.sql` and prints its path. `NN` is one more than
the highest number of that date in `sql/updates` and `sql/custom`, so the name is unique and runs after the files of
the day. The file starts with a header to fill in (what it fixes, its source) and the delete-then-insert pattern.
Talks to no database.

## Client data: `db2.py`

```sh
export MURLOC_DBC=/path/to/dbc/<locale>                      # the .db2 folder of the server's client build
python3 -I tools/murloc/db2.py SpellName 133 116             # rows by id
python3 -I tools/murloc/db2.py SpellEffect --where SpellID=133
python3 -I tools/murloc/db2.py ItemSparse --where 'Display~thunder' --all
```

One JSON line per row; a note on stderr gives the record count, encrypted records and whether the table layout matches
our source (`src/server/game/DataStores`). Read only. Names are in the client's locale.

## Test bots

A proof of concept to try dungeons and raids alone (`src/modules/MurlocBots/`). For a test server only: configure
CMake with `-DBUILD_MURLOC_BOTS=1` and build; without it the code is not in the binary.

Log in with a GM account, with `.gm off` if creatures should attack you, then:

| Command | What it does |
|---|---|
| `.mbot create [level]` | A dungeon group with you: a tank, a healer, two damage dealers, at that level (yours by default). Uses the characters of the bot account that fit, creates the others |
| `.mbot raid [10\|20\|40] [level]` | A raid of that size, you included (10 by default): 2, 3 or 4 tanks and 3, 5 or 10 healers, the rest damage |
| `.mbot add [count]` | Logs in other characters of your own account (4 by default) |
| `.mbot pull` | Your first tank goes for the enemy you have selected |
| `.mbot role tank\|heal\|dps` | Gives the selected bot another role, if its class can take it |
| `.mbot list` | Your bots, their class and role |
| `.mbot remove` | Logs them out (so does logging out yourself) |

The characters `.mbot create` and `.mbot raid` make live on a separate Battle.net account, `MurlocBots.Account`
(`bots@murlocbots.example` by default; `conf/murloc_bots.conf.dist`, or a line in `worldserver.conf`). It is created at the first
use, with a password nobody knows; `.bnetaccount set password` if you want to log in on it.

The bots of that account are ready to play at their level: they learn what class trainers and weapon masters teach, and
their equipment is replaced with the best items for their role among those the world gives out (loot, vendors, quest
rewards): up to rare below 60, epics too at 60, never above item level `MurlocBots.MaxItemLevel` (60 by default). No
talents, enchants or trinkets. Your own characters (`.mbot add`) only take your level: their spells and gear are left
alone.

Bots join your group (turned into a raid above five), stand loosely around you and follow like players, defend you, come
to you when you teleport or get far, including into a dungeon or a raid (the chat says why when a map refuses them), and
stand up again after the fight.

| Role | Classes | What it does |
|---|---|---|
| Tank | warrior (default), paladin, druid | Goes for whatever hits someone else, taunts, and keeps aggro: the creatures next to it get their threat raised above everyone else's (a test shortcut, not real threat play) |
| Healer | priest, shaman, druid, paladin | Stands 15 to 19 yards from the enemy, heals the tanks first, then the most hurt; attacks only when the group is healthy |
| Damage | any | Assists you and the first tank; melee fans out behind the enemy, casters and hunters spread over a half circle 22 to 30 yards from it |

The healers and the ranged damage dealers stand on the side the group came from; they walk to their spot once and stay
while they can fight from it.

A very simple AI, to simulate a group: class spells at the highest rank for the level, no talents, long cooldowns, pets,
resurrection or boss mechanics (they do not move out of anything, and tanks do not swap). Health and mana come back fast
out of combat, without eating or drinking, and healers only step in then below 60%. Battlegrounds are not handled. Their
new level is saved on the character: use characters made for testing.

## Agent skills

The skills live in `.agents/skills/`. Codex and OpenCode read them there, and Claude Code through the links in
`.claude/skills/`. In Claude Code, type `/<name>`; in Codex, `$<name>` (or `/skills`); OpenCode loads a skill when the
task matches it, or when you ask for it by name. The agent asks
before anything that reaches GitHub, and never merges.

| Command | When |
|---|---|
| `/sync-upstream` | A "Sync Karrz" pull request has conflicts, or you want to sync now |
| `/import-fix <link>` | You want a commit, range or pull request from Everlake, Karrz or TrinityCore; it checks the official behavior first and resolves conflicts |
| `/tc-triage` | You want an opinion on each TrinityCore candidate: take, skip or your call |
| `/open-pr` | A change of ours is ready: branch name, commit, log row and pull request into `disco-murloc` |
| `/new-sql` | A change needs SQL: file, header with the source, safe to run again |
| `/lookup <id or name>` | What the client, hotfixes, world data, SQL files and scripts hold for a spell, item, quest, NPC... (read only) |
| `/blizzlike-check` | What the official Forever realms do, source by source, written for the pull request |

## The same tools on GitHub

In the fork's **Actions** tab:

| Workflow | When it runs | By hand |
|---|---|---|
| murloc sync | every day at 06:30 UTC | **Run workflow** |
| murloc import | only by hand | **Run workflow**, then pick the source, paste the commits, optionally a topic |
| murloc TrinityCore candidates | every Monday at 07:00 UTC | **Run workflow** |

## When something goes wrong

| Message | What to do |
|---|---|
| `origin has no 'disco-murloc' branch` | Push `disco-murloc` to the fork first |
| `Karrz rewrote history` | Karrz force-pushed `forever`. Nothing was changed; compare by hand before doing anything |
| `no version commit ("0.1.x: ...")` | Karrz changed how he names his versions: the version rule in `sync-upstream.sh` needs updating |
| `... conflicts with disco-murloc in: ...` (import) | `/import-fix`, or drop the commit |
| `commit <hash> not found` | Check the hash and the source. For TrinityCore only `master` is read |
| `... conflicts with disco-murloc in: ...` (open-pr) | More than the log rows conflict: `git merge origin/disco-murloc` on the branch, resolve, commit, run `open-pr.sh` again |
| `CHANGES.md is missing on this branch` | `disco-murloc` does not have the log yet: the row was skipped, add it by hand |
| `no GitHub token` / `no working GitHub token` / `Bad credentials` | Put the `codeofthelich` token in `.git/murloc-token` (or renew it); on GitHub, the `MURLOC_TOKEN` secret |
| `no local proxy` | This repository's git config has no `http.proxy`: set it again (nothing went to GitHub) |
| `GitHub not reachable as codeofthelich` | The token is missing or expired, or the proxy is down |
| `gh is logged in as '<someone>', not 'codeofthelich'` | The token is another account's: replace it with a `codeofthelich` token |
| `The MURLOC_TOKEN secret is missing` (GitHub Actions) | Add the secret: the workflows never run as `github-actions[bot]` |
| **New pull request** on GitHub offers `Karrz1/ForeverCore` | GitHub always does on a fork (it is too large to detach). Open `https://github.com/codeofthelich/ForeverCore/compare/disco-murloc...<branch>`, or pick the base repository by hand, or use `gh pr create --repo codeofthelich/ForeverCore --base disco-murloc` |
| A script was interrupted | `git worktree prune` removes the leftover temporary worktree |

Pull request heads the import script fetched are kept under `refs/murloc/pr/`. To remove them:
`git for-each-ref --format='%(refname)' refs/murloc/ | xargs -n 1 git update-ref -d`.

## Testing

Three levels, from no risk at all to the real thing.

### 1. Offline sandbox: nothing reaches GitHub

```sh
tools/murloc/sandbox.sh            # or: tools/murloc/sandbox.sh /some/empty/folder
```

It builds, in a temporary folder, local repositories standing in for the fork, Karrz, Everlake and TrinityCore. They
borrow this repository's objects, so it takes seconds and downloads nothing. The fake fork's `disco-murloc` is one
Karrz version behind, with the workflow files of your working tree committed on it: you test your current version of
the scripts, even before committing them. It prints the commands to try:

```sh
cd <sandbox>/work && source ../env.sh
tools/murloc/sync-upstream.sh --dry-run
tools/murloc/sync-upstream.sh                       # "pushes" sync/forever to the fake fork
tools/murloc/sync-upstream.sh                       # again: nothing to do
tools/murloc/import-commits.sh everlake <hash>
tools/murloc/tc-candidates.sh | less
git --git-dir=../fork.git log --oneline --all -8    # what was "pushed"
```

`env.sh` points every source at the local repositories and sets `MURLOC_NO_GITHUB=1`: pull requests and issues are
printed instead of created. Delete the folder when done. It needs `upstream/forever` fetched in this repository
(`git fetch upstream forever`); TrinityCore is optional.

### 2. Dry run on the real repositories

```sh
tools/murloc/sync-upstream.sh --dry-run
tools/murloc/import-commits.sh --dry-run everlake <hash>
tools/murloc/tc-candidates.sh > tc.md
```

These fetch from GitHub (read only) but push nothing and open nothing. They need `disco-murloc` on the fork.

### 3. On GitHub

In the fork's **Actions** tab, **Run workflow** on "murloc sync" or "murloc TrinityCore candidates". These do the real
thing: a pull request or the issue on the fork, never a merge.
