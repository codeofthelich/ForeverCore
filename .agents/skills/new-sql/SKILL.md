---
name: new-sql
description: Write an SQL file of ours for disco-murloc - right folder and name, source header, safe to run again. Use when a fix or feature changes world, hotfixes, characters or auth data (creatures, quests, loot, vendors, spells, items, hotfixes...).
---

# Write an SQL file

Follow `AGENTS.md` (Blizzlike first, SQL). Talk to no remote; run nothing against a database unless the maintainer
asks.

## 1. Know what you are changing

- **The official behavior first.** Every value needs a source (`/blizzlike-check`). Without one, write "unverified" in
  the header and say so to the maintainer.
- **What the server has now.** Look up the rows you change (`/lookup`): the current values, and whether one of Karrz's
  files or ours already sets them (`grep -rn "<id>" sql/`). Never edit an existing SQL file, Karrz's or a merged one of
  ours: change its rows from a new file, which runs after it.

## 2. Create the file

`tools/murloc/new-sql.sh <world|hotfixes|characters|auth> <topic>`

It writes `sql/custom/<db>/murloc/YYYY_MM_DD_NN_<db>_murloc_<topic>.sql` with the next free number of the day (names
must be unique across every SQL folder: a duplicate stops the worldserver) and a header to fill in. The topic is short
English: `stack_size`, `hogger_loot`.

## 3. Write it

- **Header:** what it fixes and the source, specific enough to check again (Wowhead Forever page, client build and
  DB2 table, EG Link build folder, sniff). Data or code from another project: name it and its license. End with
  "Safe to run again."
- **Safe to run again.** When one of Karrz's custom files changes, the worldserver runs it again and every custom file
  named after it, ours included:
  - rows you add: `DELETE` exactly those rows (by key), then `INSERT`;
  - values you change on existing rows: `UPDATE ... SET col = <value> WHERE <key>`, with fixed values, never
    `col = col + 1`;
  - no `REPLACE INTO`, no `INSERT IGNORE` to hide a duplicate, no database names (`world.`), no `DROP` or `TRUNCATE`.
- **Keys you invent** (new `spell_group` ids, `hotfix_data` ids, new creature or gameobject spawns): take a block that
  nothing in `sql/` uses (`grep -rn`) and, if you can query it, nothing in the database. For `hotfix_data` ids, stay
  clear of Karrz's ranges (he uses blocks around 2,000,000 to 2,200,000): prefer 9,000,000 and up. Write the block in
  the header.
- **Hotfixes:** a row in a hotfix table (`spell_effect`, `item_sparse`...) needs its `hotfix_data` row (table hash,
  record id, status), or the client never gets it. Copy the pattern of an existing file in `sql/custom/hotfixes/`.
- Comment groups of rows with what they are (names, not only ids), as Karrz does.
- Several unrelated changes: several files.

## 4. Check it

- Read it again as the worldserver would, twice in a row: the second run must change nothing and fail on nothing.
- If the maintainer asks you to apply it on their local database: run it twice, then show the rows with `/lookup`.
- Do not build. The pull request goes through `/open-pr` (log row in `docs/CHANGES.md`).
