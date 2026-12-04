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
| 2026-12-04 | `chore/update-tools` | chore | own | — | The `tools/murloc/` scripts read a local GitHub token from `.git/murloc-token` when `GH_TOKEN` is not set; every push to GitHub goes with that token after checking it is `codeofthelich`'s; everything that reaches GitHub goes through the local proxy of git's config (`tools/murloc/gh.sh` for `gh`) |
| 2026-12-04 | `chore/open-pr-script` | chore | own | — | `tools/murloc/open-pr.sh`: push a branch and open its pull request into `disco-murloc` on the fork (gh, or the browser), with checks |
| 2026-12-04 | `chore/fork-workflow` | chore | own | — | Fork workflow and agent skills (sync, import, TrinityCore triage, new SQL, lookup, blizzlike check): `AGENTS.md`, `CLAUDE.md`, `docs/CHANGES.md`, `docs/TOOLS.md`, `tools/murloc/`, `.github/workflows/murloc-*.yml`, `.agents/skills/`, `.claude/` |
| 2026-12-03 | `disco-murloc` | sync | karrz1 0.1.40 | `a198d1b76e` | `disco-murloc` created from Karrz `forever` at `a198d1b76e` (0.1.40 and the 28 commits after it) |
