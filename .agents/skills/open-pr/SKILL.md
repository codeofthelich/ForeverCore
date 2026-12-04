---
name: open-pr
description: Turn our own change into a pull request into disco-murloc on the fork - right branch prefix, English commit, log row in docs/CHANGES.md, proportionate description. Use when the maintainer wants a change of ours committed and proposed.
---

# Open a pull request for our own change

Follow `AGENTS.md` (Blizzlike first, English everywhere, maintainer's account, no agent attribution, never merge).
Before any GitHub access (push, `gh`), ask the maintainer in the conversation and wait for a yes.
GitHub access always goes through the local proxy: `gh` only as `tools/murloc/gh.sh` (`AGENTS.md`, Guardrails).

1. **Branch** from `disco-murloc` with the prefix that fits: `feat/`, `fix/`, `refactor/`, `chore/` or `docs/`, then a
   short kebab-case English topic. Never `sync/`, `import/`, or another repository's name.
2. **Where the change lives:** C++ scripts in `src/server/scripts/Custom/Murloc/` (registered in
   `murloc_script_loader.cpp`), SQL in `sql/custom/<db>/murloc/`
   (`YYYY_MM_DD_NN_<db>_murloc_<topic>.sql`, a header comment with what it fixes and its source, safe to run twice:
   delete what you insert, no `REPLACE INTO`, no database names). Touch Karrz's files only when there is no other way,
   and then add the change to **Protected changes** in `docs/CHANGES.md` if a merge could drop it silently.
3. **Blizzlike:** game behavior changes need a source (`/blizzlike-check`). Without one, say "unverified". SQL: `/new-sql`.
4. **Log row** at the top of the table in `docs/CHANGES.md`:
   `| <today> | \`<branch>\` | <prefix> | own | — | <summary> |`.
5. **Stop before committing.** Leave everything uncommitted and say what changed: the maintainer reads the diff and
   commits, or asks you to. Then the commit is in English, Karrz's style: `<Area>: <what changed>`. Never stage
   ignored files. No secrets.
6. **Push and open the pull request** (with the maintainer's OK) into `disco-murloc` on the fork:
   `tools/murloc/open-pr.sh --body-file <description.md> <branch>` (checks the branch, pushes it without force, opens
   the pull request with the maintainer's token, through the local proxy). `--dry-run` first. When GitHub later shows
   a conflict on the log rows (another pull request merged first), run it again: it merges `disco-murloc` in and keeps
   both rows.
7. **Description**, proportionate: a quick fix gets a few lines. Sections that apply: **Summary**, **Sources**, **How it
   was checked**, **Look closely at**.

Do not build. Never merge the pull request: the maintainer does.
