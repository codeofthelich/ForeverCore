#!/usr/bin/env bash
# Create an SQL file of ours with the next free name and a header to fill in.
#
#   tools/murloc/new-sql.sh <world|characters|auth|hotfixes> <topic> [--date YYYY_MM_DD]
#
# Writes sql/custom/<db>/murloc/YYYY_MM_DD_NN_<db>_murloc_<topic>.sql (today by default) and prints its path.
# NN is one more than the highest number of that date in any update folder (sql/updates, sql/custom): the worldserver
# runs every file in name order and stops on a duplicate name. The header and the delete-then-insert pattern follow
# AGENTS.md (SQL) and Karrz's CONTRIBUTING.md. Talks to no database and no remote.

set -euo pipefail

die() { printf 'error: %s\n' "$*" >&2; exit 1; }
usage() { sed -n '2,9p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; }

DB=""; TOPIC=""; DATE=$(date +%Y_%m_%d)
while [ $# -gt 0 ]; do
    case "$1" in
        --date) [ $# -ge 2 ] || die "--date needs YYYY_MM_DD"; DATE="$2"; shift ;;
        -h|--help) usage; exit 0 ;;
        -*) die "unknown option '$1'" ;;
        *) if [ -z "$DB" ]; then DB="$1"; elif [ -z "$TOPIC" ]; then TOPIC="$1"; else die "too many arguments"; fi ;;
    esac
    shift
done
[ -n "$DB" ] && [ -n "$TOPIC" ] || { usage >&2; exit 1; }
case "$DB" in world|characters|auth|hotfixes) ;; *) die "database must be world, characters, auth or hotfixes" ;; esac
printf '%s' "$DATE" | grep -qE '^[0-9]{4}_[0-9]{2}_[0-9]{2}$' || die "date must be YYYY_MM_DD"
TOPIC=$(printf '%s' "$TOPIC" | tr 'A-Z -' 'a-z__' | tr -cd 'a-z0-9_')
[ -n "$TOPIC" ] || die "topic must be English words, letters and digits"

cd "$(git rev-parse --show-toplevel)"
last=$(find sql/updates sql/custom -type f -name "${DATE}_[0-9][0-9]_*.sql" 2> /dev/null \
    | sed -E "s#.*/${DATE}_([0-9]{2})_.*#\1#" | sort -n | tail -n 1)
if [ -z "$last" ]; then nn=00; else nn=$(printf '%02d' $((10#$last + 1))); fi
[ "$nn" != 100 ] || die "no number left for $DATE"

dir="sql/custom/$DB/murloc"
file="$dir/${DATE}_${nn}_${DB}_murloc_${TOPIC}.sql"
[ ! -e "$file" ] || die "$file already exists"
find sql -type f -name "$(basename "$file")" | grep -q . && die "$(basename "$file") already exists elsewhere in sql/"
mkdir -p "$dir"
cat > "$file" <<'EOF'
-- <What this fixes, in one or two sentences.>
-- Source: <the strongest source: sniff, client cache, EG Link, client DB2 (build), hotfix, Wowhead Forever page...>,
-- or "unverified" (AGENTS.md, Blizzlike first). Code or data from another project: name it and its license.
-- Safe to run again.

-- Delete what this file inserts, then insert it (no REPLACE INTO, no database names):
-- DELETE FROM `table` WHERE `id` IN (...);
-- INSERT INTO `table` (`id`, ...) VALUES
-- (...);
EOF
echo "$file"
