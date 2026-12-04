---
name: blizzlike-check
description: Find out how the official WoW Forever realms behave for a change, walking the sources of AGENTS.md from strongest to weakest, and write the Sources and How it was checked parts of the pull request. Use before changing game behavior or data, when reviewing an import, or when the maintainer asks whether something is blizzlike.
---

# Check it is blizzlike

The reference is WoW Forever (Classic 1.60) on the client build we support. Not retail, not Classic Era, not Season of
Discovery: use their data only where Forever is known to match, and say so.

## 1. Ask the exact question

Write it down before searching: which ids (spell, item, quest, NPC), which field or behavior, which client build
(the server's build: `docs/CHANGES.md`, the auth `build_info` rows). "Is the cooldown of spell 12345 10 s on build
71139?" can be answered; "is this spell right?" cannot.

## 2. Walk the sources, strongest first

Stop when a strong source settles it; go further down when it does not, or to confirm.

1. **Sniffs and client caches** from the official realms: `tools/forever_cache/` (quests, creatures, gameobjects,
   items).
2. **EG Link** data from the live realm (vendors, trainers, quest givers, loot, flight paths): `tools/eg_link/`.
   CC BY 4.0: keep the credit.
3. **Client data for our build:** `/lookup` (`tools/murloc/db2.py`), wago.tools with the build picked,
   `tools/client_diff/`. It shows what the client holds, not the server's logic.
4. **Blizzard's live hotfixes:** `tools/full_forever/live_hotfix_sql.py`.
5. **Wowhead, WoW Forever pages** (`wowhead.com/forever/...`): the page must be about Forever; a "May not be in WoW:
   Forever" warning means it is not evidence. Comments help, with their date.
6. **WoWDB**, to cross-check Wowhead.
7. **Warcraft Wiki, guides, videos and screenshots** of the official realms: how a mechanic works.
8. **BlizzTrack:** which build changed which files, and when.
9. **QuestieDB:** quest givers, objectives, spawns. GPL-3.0: name it before copying anything.

- Anything hosted on GitHub (EG Link, QuestieDB, another fork) counts as GitHub access: ask the maintainer first.
- A page you cannot read (Wowhead often refuses automated requests): say so. Never quote a number you did not read.
- Sources disagree: name them and follow the stronger one.
- Other forks (Everlake, TrinityCore, Karrz) are not sources of truth: they show what someone chose.

## 3. Conclude

One of: **matches the official behavior**, **differs** (say how), or **unverified** (nothing settles it: the
maintainer decides). Never round "probably" up to "matches".

## 4. Write it for the pull request

```markdown
**Sources**
- <source>: <what it says> (<link, id, client build, file>)
- <source>: could not be read / says nothing about it

**How it was checked**
<what was compared with what, and what was not checked>
```

For an SQL file, the header gets the strongest source in one line (`/new-sql`).
