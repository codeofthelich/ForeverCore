---
name: import-fix
description: Import commits or a pull request from Everlake, Karrz or TrinityCore into disco-murloc as one pull request, check them against official WoW Forever behavior and resolve conflicts. Use when the maintainer gives a commit, range or pull request link from one of those repositories.
---

# Import a fix

Follow `AGENTS.md` (Blizzlike first, English everywhere, maintainer's account, no agent attribution, never merge).
Before any GitHub access (fetch, push, `gh`), ask the maintainer in the conversation and wait for a yes.
GitHub access always goes through the local proxy: `gh` only as `tools/murloc/gh.sh` (`AGENTS.md`, Guardrails).

## 1. Check it is worth taking

- **Blizzlike:** what does the official WoW Forever realm do? Check with `/blizzlike-check`, which walks the sources in `AGENTS.md` (sniffs and caches,
  EG Link, client data for our build, Wowhead Forever pages...). Other forks carry their own choices: do not import
  those. If you cannot confirm the behavior, say "unverified" and ask the maintainer before going on.
- **TrinityCore:** only targeted engine fixes. Never opcodes, retail protocol or build updates, `Scripts/*`, `DB/*` or
  large refactors. Never a TrinityCore commit the maintainer has not chosen.
- Related commits that belong together may go in one pull request; unrelated ones get one each.

## 2. Run the script

`tools/murloc/import-commits.sh [--topic <topic>] <everlake|karrz1|trinitycore> <commit|A..B|commit URL|PR URL>...`

It leaves out what `disco-murloc` already has, creates `import/<source>-<topic>`, cherry-picks with `-x`, writes the
log row in `docs/CHANGES.md`, pushes and opens the pull request. `--dry-run` shows what it would do.

## 3. If it stops on a conflict

Nothing was pushed. Redo it in a worktree:

1. `git worktree add -b import/<source>-<topic> <tmp> origin/disco-murloc`.
2. `git -C <tmp> cherry-pick -x <commit>` for each commit; resolve each conflict keeping our protected changes
   (`docs/CHANGES.md`). If a conflict is more than a few lines, stop and report instead of rewriting the change.
3. Add the log row at the top of the table in `docs/CHANGES.md`:
   `| <today> | \`import/<source>-<topic>\` | import | <source> | \`<hash>\` ... | <summary> |`, committed as
   `Docs: log the <source> import <topic>`.
4. With the maintainer's OK, push the branch and open the pull request into `disco-murloc` on
   `codeofthelich/ForeverCore` (never Karrz1).

## 4. The description

Short and complete, sections that apply only: **Summary**, **Sources** (what each source says, links, ids, client
build; the source repository and commit hashes), **How it was checked**, **Look closely at** (conflicts resolved,
anything unverified). Replace the script's "not reviewed yet" note with this.

Never merge the pull request: the maintainer does.
