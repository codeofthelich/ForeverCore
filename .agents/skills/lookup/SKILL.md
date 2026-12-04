---
name: lookup
description: Look up a spell, item, quest, creature, gameobject or any id across the client DB2 data, our hotfixes and world databases, our SQL files and the C++ scripts, read only, and show what each layer says. Use when the maintainer asks what the server or the client holds for something, or before changing it.
---

# Look something up

Read only: `SELECT` and file reads, never a write, never a remote. Answer with the facts you read, never from memory.

## What the server ends up using, layer by layer

Go through the layers that apply, in this order. Later layers override earlier ones.

| Layer | Where | How |
|---|---|---|
| Client data | DB2 files of the client build the server uses | `python3 -I tools/murloc/db2.py <Table> <id>...` or `--where Field=value` / `Field~text` |
| Hotfixes | `hotfixes` database: hotfix tables (`spell_effect`, `item_sparse`, `spell_name`...) and `hotfix_data` | `SELECT`; a hotfix row counts only with a `hotfix_data` row for its table and record |
| World data | `world` database: `creature_template`, `quest_template`, `npc_vendor`, `creature_loot_template`, `spell_proc`, `classic_spell_info`, `classic_spell_value`, `smart_scripts`... | `SELECT` |
| Who sets it | `sql/` (Karrz's files and ours, `sql/custom/<db>/murloc/`) | `grep -rn "<id>" sql/`; the newest file by name wins |
| Scripts | `src/server/scripts/`, `src/modules/` (`spell_script_names`, `ScriptName` in the world tables) | `grep -rn` for the id and the script name |

- **DB2 files:** `tools/murloc/db2.py` reads the folder in `--dbc` or `MURLOC_DBC`; ask the maintainer where it is if
  neither is set. Names come in the client's locale: compare by id. Rows keyed by another field (SpellEffect,
  SpellMisc... by `SpellID`) are found with `--where SpellID=<id>`. The note on stderr shows encrypted records and
  whether the layout matches the source.
- **Databases:** use the access the maintainer set up for you; if you have none, ask. Never print passwords.
- **Live realm data** when the question is "what does Blizzard have": Blizzard's live hotfixes
  (`tools/full_forever/`), player caches (`tools/forever_cache/`), EG Link (`tools/eg_link/`). Their READMEs say how.
  Anything hosted on GitHub counts as GitHub access: ask first.

## Answer

A short table: the id and its name, then what each layer holds for the fields in question, and which one wins on the
server. Point out where layers disagree (a hotfix over the client value, a world row over Karrz's file) and anything
you could not read (encrypted record, no database access).
