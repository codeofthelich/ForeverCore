#!/usr/bin/env bash
# List the TrinityCore `master` commits worth a look for disco-murloc: engine fixes, not retail content.
#
#   tools/murloc/tc-candidates.sh [--issue] [--dry-run]
#
# Takes every commit on TrinityCore/TrinityCore `master` since ForeverCore split from it, leaves out what disco-murloc
# already has (same patch id) and what tools/murloc/tc-skip.txt lists, then sorts the rest with a plain filter:
#   - excluded: Scripts/* and DB/* (retail spells and data), CI, build and protocol updates, opcodes;
#   - candidates: Core/Network, Database, Threading, Maps, Movement, Misc, Utils, PacketIO, and any subject about a
#     crash, leak, race, deadlock, overflow, underflow or security;
#   - other: everything else, listed folded.
# Prints Markdown. With --issue, keeps the one "TrinityCore candidates" issue on the fork up to date with it.
# Imports nothing: pick with /tc-triage, import with import-commits.sh trinitycore <commit>...
# Runs weekly in .github/workflows/murloc-tc-candidates.yml. See lib.sh for MURLOC_DRY_RUN and MURLOC_NO_GITHUB.

source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

ISSUE=0
while [ $# -gt 0 ]; do
    case "$1" in
        --issue) ISSUE=1 ;;
        --dry-run) DRY_RUN=1; NO_GITHUB=1 ;;
        -h|--help) sed -n '2,15p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) die "unknown argument '$1'" ;;
    esac
    shift
done

ISSUE_TITLE="TrinityCore candidates"
SKIP_FILE="tools/murloc/tc-skip.txt"
fetch_origin
fetch_source trinitycore
TC="refs/remotes/$(source_remote trinitycore)/$(source_branch trinitycore)"
BASE="refs/remotes/origin/$BASE_BRANCH"
MB=$(git merge-base "$BASE" "$TC") || die "disco-murloc and TrinityCore master share no history"

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
git log -p --no-merges "$MB..$BASE" | git patch-id --stable | cut -d' ' -f1 | sort -u > "$WORK/base.pid"
git log -p --no-merges "$MB..$TC" | git patch-id --stable > "$WORK/tc.pid"
# skip list: "<hash> <reason>", comments with #
{ grep -vE '^[[:space:]]*(#|$)' "$SKIP_FILE" 2> /dev/null || true; } | awk '{print $1}' > "$WORK/skip"

total=0; here=0; skipped=0
: > "$WORK/candidates"; : > "$WORK/excluded"; : > "$WORK/other"
for c in $(git rev-list --reverse --no-merges "$MB..$TC"); do
    total=$((total + 1))
    pid=$(awk -v c="$c" '$2 == c { print $1; exit }' "$WORK/tc.pid")
    if [ -n "$pid" ] && grep -qxF "$pid" "$WORK/base.pid"; then here=$((here + 1)); continue; fi
    if awk -v c="$c" 'index(c, $1) == 1 { found = 1 } END { exit !found }' "$WORK/skip"; then
        skipped=$((skipped + 1)); continue
    fi
    subj=$(git log -1 --format=%s "$c")
    area=$(printf '%s' "$subj" | sed -nE 's#^([A-Za-z0-9_/]+):.*#\1#p')
    row="| [\`$(short "$c")\`](https://github.com/TrinityCore/TrinityCore/commit/$c) | $(git log -1 --format=%as "$c") | $(printf '%s' "$subj" | sed 's/|/\\|/g') |"
    if printf '%s' "$subj" | grep -qE '^(Scripts|DB)(/|:)'; then
        printf '%s\tretail scripts or data\n' "$row" >> "$WORK/excluded"
    elif printf '%s' "$subj" | grep -qE '^CI(/|:)'; then
        printf '%s\tCI\n' "$row" >> "$WORK/excluded"
    elif printf '%s' "$subj" | grep -qiE 'update to [0-9]|allowed build|opcode'; then
        printf '%s\tretail build or protocol\n' "$row" >> "$WORK/excluded"
    elif printf '%s' "$area" | grep -qE '^Core/(Network|Database|Threading|Maps|Movement|Misc|Utils|PacketIO)$' \
        || printf '%s' "$subj" | grep -qiE 'crash|leak|race|deadlock|overflow|underflow|security|use after free'; then
        printf '%s\n' "$row" >> "$WORK/candidates"
    else
        printf '%s\n' "$row" >> "$WORK/other"
    fi
done

count() { wc -l < "$1" | tr -d ' '; }
{
    echo "# $ISSUE_TITLE"
    echo
    echo "TrinityCore \`master\` at \`$(short "$TC")\` ($(git log -1 --format=%as "$TC")), \`$BASE_BRANCH\` at \`$(short "$BASE")\`," \
        "$(date -u '+%Y-%m-%d %H:%M UTC'). Since the split (\`$(short "$MB")\`, $(git log -1 --format=%as "$MB")):" \
        "$total commits; $here already in \`$BASE_BRANCH\`, $skipped in \`$SKIP_FILE\`," \
        "$(count "$WORK/excluded") excluded, $(count "$WORK/other") other."
    echo
    echo "TrinityCore \`master\` follows the retail client: only targeted engine fixes apply to the WoW Forever client." \
        "Nothing here is imported automatically. Triage with \`/tc-triage\`, import with" \
        "\`tools/murloc/import-commits.sh trinitycore <commit>...\`, or add a commit to \`$SKIP_FILE\` to stop listing it."
    echo
    echo "## Candidates: $(count "$WORK/candidates")"
    echo
    if [ -s "$WORK/candidates" ]; then
        echo "| commit | date | subject |"
        echo "|---|---|---|"
        cat "$WORK/candidates"
    else
        echo "None."
    fi
    echo
    echo "<details><summary>Other: $(count "$WORK/other"), not matched by the filter</summary>"
    echo
    if [ -s "$WORK/other" ]; then
        echo "| commit | date | subject |"
        echo "|---|---|---|"
        cat "$WORK/other"
    fi
    echo
    echo "</details>"
    echo
    echo "<details><summary>Excluded: $(count "$WORK/excluded")</summary>"
    echo
    if [ -s "$WORK/excluded" ]; then
        echo "| commit | date | subject | why |"
        echo "|---|---|---|---|"
        awk -F'\t' '{ print $1 " " $2 " |" }' "$WORK/excluded"
    fi
    echo
    echo "</details>"
} > "$WORK/report.md"

if [ "$ISSUE" = 0 ]; then
    cat "$WORK/report.md"
    exit 0
fi
body="$WORK/report.md"
if [ "$(wc -c < "$body")" -gt 60000 ]; then
    head -c 60000 "$body" > "$WORK/cut.md"
    printf '\n\n(cut: the issue body holds at most 65,536 characters; run the script for the whole list)\n' >> "$WORK/cut.md"
    body="$WORK/cut.md"
fi
if [ "$NO_GITHUB" = 1 ]; then
    log "[no GitHub] would update the issue \"$ISSUE_TITLE\" on $FORK_REPO with:"
    cat "$body"
    exit 0
fi
check_github_account
number=$(gh issue list --repo "$FORK_REPO" --state open --search "in:title \"$ISSUE_TITLE\"" \
    --json number,title --jq "map(select(.title == \"$ISSUE_TITLE\")) | .[0].number // empty")
if [ -n "$number" ]; then
    gh issue edit "$number" --repo "$FORK_REPO" --body-file "$body" > /dev/null
    log "Updated issue #$number."
else
    gh issue create --repo "$FORK_REPO" --title "$ISSUE_TITLE" --body-file "$body"
fi
