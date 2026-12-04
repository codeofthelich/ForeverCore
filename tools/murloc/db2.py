#!/usr/bin/env python3
"""Print rows of a client DB2 table, read the way the worldserver reads it. Read only.

    python3 -I tools/murloc/db2.py <Table> <id>... [--dbc <folder>] [--where Field=value]...

<Table> is the file name without .db2 (SpellName, SpellEffect, ItemSparse...). Without ids, prints the rows that match
every --where (Field=value, exact; Field~text, case-insensitive substring), at most 50 unless --all. Rows keyed by
another field (SpellEffect, SpellMisc... by SpellID): use --where SpellID=<id>.

--dbc: the folder of .db2 files of the client build the server uses (after mapextractor), or the MURLOC_DBC
environment variable. Field names and layouts come from src/server/game/DataStores (tools/client_diff/wdc5.py).
Encrypted sections are skipped and counted.
"""
import argparse
import json
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'client_diff'))
import wdc5  # noqa: E402


def matches(row, conds):
    for field, op, value in conds:
        if field not in row:
            sys.exit('error: no field %r (fields: %s)' % (field, ', '.join(row)))
        have = row[field]
        if op == '=':
            if str(have) != value:
                return False
        elif value.lower() not in str(have).lower():
            return False
    return True


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('table')
    ap.add_argument('ids', nargs='*', type=int)
    ap.add_argument('--dbc', default=os.environ.get('MURLOC_DBC'))
    ap.add_argument('--where', action='append', default=[])
    ap.add_argument('--all', action='store_true')
    a = ap.parse_args()
    if not a.dbc:
        sys.exit('error: give --dbc <folder of .db2 files> or set MURLOC_DBC')
    path = os.path.join(a.dbc, a.table + '.db2')
    if not os.path.isfile(path):
        sys.exit('error: %s not found' % path)
    conds = []
    for w in a.where:
        op = '=' if '=' in w else '~' if '~' in w else None
        if not op:
            sys.exit('error: --where takes Field=value or Field~text')
        field, value = w.split(op, 1)
        conds.append((field, op, value))

    rows, info = wdc5.read_db2(path, wdc5.Schemas(REPO), a.table)
    note = {k: info[k] for k in ('table', 'records', 'layout', 'layout_src', 'encrypted_records')}
    if info['layout'] != info['layout_src']:
        note['warning'] = 'layout hash differs from the source: fields may be misread'
    print(json.dumps(note), file=sys.stderr)

    if a.ids:
        out = [dict(rows[i], ID=i) if i in rows else {'ID': i, 'missing': True} for i in a.ids]
        out = [r for r in out if r.get('missing') or matches(r, conds)]
    else:
        out = [dict(r, ID=i) for i, r in sorted(rows.items()) if matches(dict(r, ID=i), conds)]
        if len(out) > 50 and not a.all:
            print('%d rows match; showing 50 (--all for every row)' % len(out), file=sys.stderr)
            out = out[:50]
    for r in out:
        print(json.dumps(r, ensure_ascii=False, default=str))


if __name__ == '__main__':
    main()
