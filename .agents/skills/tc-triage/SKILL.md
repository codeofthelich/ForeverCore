---
name: tc-triage
description: Triage TrinityCore master commits for disco-murloc - classify each candidate as take, skip or maintainer decides, with the reason. Use when the maintainer asks what is worth taking from TrinityCore, or to go through the "TrinityCore candidates" issue.
---

# TrinityCore triage

Follow `AGENTS.md`. Before any GitHub access (fetch, `gh`, reading the issue), ask the maintainer in the conversation
and wait for a yes.
GitHub access always goes through the local proxy: `gh` only as `tools/murloc/gh.sh` (`AGENTS.md`, Guardrails).

## 1. Get the list

Run `tools/murloc/tc-candidates.sh` (it fetches TrinityCore `master`), or read the "TrinityCore candidates" issue on
`codeofthelich/ForeverCore`. Look at the **Candidates** table first, then skim **Other**.

## 2. Classify each commit

Read the commit (`git show <hash>`), and the code it touches in `disco-murloc`. Decide:

- **Take:** a targeted engine fix that applies to the WoW Forever client: crash, leak, race condition, deadlock,
  security, database or network code, maps, movement, generic packet code. It must apply cleanly or nearly so.
- **Skip:** retail-only (opcodes, packet structures or build updates for the retail client, `Scripts/*`, `DB/*`),
  large refactors (for example the coroutine rewrite of the threading code), CI, or code Karrz has rewritten.
- **Maintainer decides:** anything you are unsure about. Say what you would need to know.

Give a short table: commit, subject, verdict, one-line reason. Group commits that only make sense together.

## 3. Afterwards

Import nothing yourself. When the maintainer has chosen:
- to take: `/import-fix` or `tools/murloc/import-commits.sh trinitycore <hash>...`;
- to stop listing: add `<hash> <reason>` lines to `tools/murloc/tc-skip.txt`, in a `chore/tc-skip-<topic>` pull
  request (with its log row in `docs/CHANGES.md`).
