---
name: sync-upstream
description: Bring Karrz's latest ForeverCore version into disco-murloc, or finish an open "Sync Karrz" pull request that has conflicts. Use when the maintainer asks to sync with Karrz/upstream or to resolve a sync pull request.
---

# Sync with Karrz

Follow `AGENTS.md` (English everywhere, maintainer's account, no agent attribution, never merge).
Before any GitHub access (fetch, push, `gh`), ask the maintainer in the conversation and wait for a yes.
GitHub access always goes through the local proxy: `gh` only as `tools/murloc/gh.sh` (`AGENTS.md`, Guardrails).

## 1. Run the script

`tools/murloc/sync-upstream.sh` (add `--dry-run` to only see what it would do). It mirrors `forever`, finds Karrz's
newest version commit, and either says there is nothing to do, or pushes `sync/forever` and opens or updates the
"Sync Karrz <version>" pull request. If it ends without conflicts, you are done: report the pull request.

## 2. If the pull request says "conflicts"

`sync/forever` then points at Karrz's version commit. Resolve in a worktree, never in the maintainer's checkout:

1. `git fetch origin` (with the maintainer's OK), then `git worktree add <tmp> origin/disco-murloc` and
   `git -C <tmp> merge --no-ff <version commit>`.
2. Resolve each conflict:
   - prefer Karrz's version of his own code, and re-apply our change on top of it;
   - go through **Protected changes** in `docs/CHANGES.md`: each one must still be there after the merge;
   - do not build; read the result carefully instead.
3. Add the log row at the top of the table in `docs/CHANGES.md`:
   `| <today> | \`sync/forever\` | sync | karrz1 <version> | \`<version commit>\` | Karrz <version> (<n> commits) |`.
4. Commit the merge as `Sync: Karrz <version>`.
5. Push to `sync/forever` with the maintainer's OK: `git -C <tmp> push --force origin HEAD:refs/heads/sync/forever`
   (this branch is rebuilt by design; the only force push allowed).
6. Update the pull request description: list every conflict you resolved and how, under **Look closely at**, C++
   first. Then remove the worktree.

## Grouping

If several Karrz versions are pending, one pull request covers them all (the script targets the newest). Say in the
description which versions it holds.

Never merge the pull request: the maintainer does.
