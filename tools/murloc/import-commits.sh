#!/usr/bin/env bash
# Import commits from Everlake, Karrz or TrinityCore into disco-murloc through one pull request.
#
#   tools/murloc/import-commits.sh [--topic <topic>] [--dry-run] <source> <commit>...
#
#   <source>   everlake, karrz1 or trinitycore
#   <commit>   a hash, a range A..B, a commit URL (https://github.com/<owner>/<repo>/commit/<hash>) or a pull request
#              URL (https://github.com/<owner>/<repo>/pull/<n>: its commits)
#   --topic    the branch name's topic (short kebab-case English); by default made from the first commit's subject
#
# Creates import/<source>-<topic> from disco-murloc, cherry-picks the commits with -x (their original hash goes into
# the message, their author stays), adds the line in docs/CHANGES.md, pushes the branch and opens the pull request
# into disco-murloc on the fork. Commits already in disco-murloc, even under another hash (same patch id), are left
# out and listed. Stops on a conflict without pushing anything: resolve it with /import-fix.
# Runs by hand or from .github/workflows/murloc-import.yml. See lib.sh for MURLOC_DRY_RUN and MURLOC_NO_GITHUB.

source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

TOPIC=""
SRC=""
REFS=()
while [ $# -gt 0 ]; do
    case "$1" in
        --topic) shift; [ $# -gt 0 ] || die "--topic needs a value"; TOPIC="$1" ;;
        --dry-run) DRY_RUN=1; NO_GITHUB=1 ;;
        -h|--help) sed -n '2,18p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        -*) die "unknown option '$1'" ;;
        *)
            if [ -z "$SRC" ]; then
                SRC="$1"
            else
                # several commits may come in one argument, separated by spaces (the GitHub form does that)
                set -f
                for word in $1; do REFS+=("$word"); done
                set +f
            fi
            ;;
    esac
    shift
done
[ -n "$SRC" ] || die "usage: import-commits.sh [--topic <topic>] [--dry-run] <source> <commit>..."
[ ${#REFS[@]} -gt 0 ] || die "no commit given"
REMOTE=$(source_remote "$SRC")
SRC_BRANCH="refs/remotes/$REMOTE/$(source_branch "$SRC")"
REPO=$(source_repo "$SRC")
BASE="refs/remotes/origin/$BASE_BRANCH"

setup_identity
fetch_origin
fetch_source "$SRC"

have_commit() { git cat-file -e "$1^{commit}" 2> /dev/null; }

# Fetch a commit the source branch does not reach (another branch of the source).
fetch_missing() {
    have_commit "$1" && return 0
    if [ "$SRC" != trinitycore ]; then
        log "Fetching every branch of $REMOTE to find $1..."
        git fetch --quiet --no-tags "$REMOTE" "+refs/heads/*:refs/remotes/$REMOTE/*" || true
    fi
    have_commit "$1" && return 0
    if printf '%s' "$1" | grep -qE '^[0-9a-f]{40}$'; then
        git fetch --quiet --no-tags "$REMOTE" "$1" || true
    fi
    have_commit "$1" || die "commit $1 not found in $REPO"
}

# Expand every argument into commit hashes, oldest first.
COMMITS=()
for ref in "${REFS[@]}"; do
    case "$ref" in
        *github.com/*/pull/*)
            n=$(printf '%s' "$ref" | sed -E 's#.*/pull/([0-9]+).*#\1#')
            log "Fetching pull request #$n of $REPO..."
            git fetch --quiet --no-tags "$(source_url "$SRC")" "+refs/pull/$n/head:refs/murloc/pr/$SRC-$n"
            head="refs/murloc/pr/$SRC-$n"
            for c in $(git rev-list --reverse --no-merges "$(git merge-base "$SRC_BRANCH" "$head")..$head"); do
                COMMITS+=("$c")
            done
            ;;
        *github.com/*/commit/*)
            c=$(printf '%s' "$ref" | sed -E 's#.*/commit/([0-9a-f]+).*#\1#')
            fetch_missing "$c"
            COMMITS+=("$(git rev-parse "$c^{commit}")")
            ;;
        *..*)
            from=${ref%%..*}; to=${ref##*..}
            fetch_missing "$from"; fetch_missing "$to"
            for c in $(git rev-list --reverse --no-merges "$from..$to"); do COMMITS+=("$c"); done
            ;;
        *)
            fetch_missing "$ref"
            COMMITS+=("$(git rev-parse "$ref^{commit}")")
            ;;
    esac
done
[ ${#COMMITS[@]} -gt 0 ] || die "no commit to import"

# Leave out what disco-murloc already has: as an ancestor, or the same patch under another hash.
WORK=$(mktemp -d)
mb=$(git merge-base "$BASE" "$SRC_BRANCH" || true)
if [ -n "$mb" ]; then
    git log -p --no-merges "$mb..$BASE" | git patch-id --stable | cut -d' ' -f1 | sort -u > "$WORK/base.pid"
else
    : > "$WORK/base.pid"
fi
PICK=()
SKIPPED=""
for c in "${COMMITS[@]}"; do
    if [ "$(git rev-list --parents -n 1 "$c" | wc -w)" -gt 2 ]; then
        SKIPPED="$SKIPPED
- \`$(short "$c")\` $(git log -1 --format=%s "$c"): a merge commit (give its commits instead)"
        continue
    fi
    if git merge-base --is-ancestor "$c" "$BASE"; then
        SKIPPED="$SKIPPED
- \`$(short "$c")\` $(git log -1 --format=%s "$c"): already in $BASE_BRANCH"
        continue
    fi
    pid=$(git show -p "$c" | git patch-id --stable | cut -d' ' -f1)
    if [ -n "$pid" ] && grep -qxF "$pid" "$WORK/base.pid"; then
        SKIPPED="$SKIPPED
- \`$(short "$c")\` $(git log -1 --format=%s "$c"): already in $BASE_BRANCH under another hash"
        continue
    fi
    PICK+=("$c")
done
rm -rf "$WORK"
if [ -n "$SKIPPED" ]; then log "Left out:$SKIPPED"; fi
[ ${#PICK[@]} -gt 0 ] || { log "Nothing left to import."; exit 0; }

# The branch: import/<source>-<topic>, made unique.
first_subject=$(git log -1 --format=%s "${PICK[0]}")
if [ -z "$TOPIC" ]; then
    # whole words only, at most 40 characters
    TOPIC=$(printf '%s' "$first_subject" | sed 's/^[^:]*: //' | tr 'A-Z' 'a-z' \
        | sed 's/[^a-z0-9][^a-z0-9]*/-/g; s/^-//; s/-$//' \
        | awk -F- '{ t = $1; for (i = 2; i <= NF && length(t) + 1 + length($i) <= 40; i++) t = t "-" $i; print substr(t, 1, 40) }')
fi
printf '%s' "$TOPIC" | grep -qE '^[a-z0-9]+(-[a-z0-9]+)*$' || die "topic '$TOPIC' must be short kebab-case English"
BRANCH="import/$SRC-$TOPIC"
n=2
while git rev-parse --verify --quiet "refs/heads/$BRANCH" > /dev/null \
    || git rev-parse --verify --quiet "refs/remotes/origin/$BRANCH" > /dev/null; do
    BRANCH="import/$SRC-$TOPIC-$n"; n=$((n + 1))
done

# Cherry-pick in a temporary worktree.
make_worktree "$BASE"
PICKED=()
for c in "${PICK[@]}"; do
    if gitc -C "$WORKTREE" cherry-pick -x "$c" > /dev/null 2>&1; then
        PICKED+=("$c")
        continue
    fi
    files=$(git -C "$WORKTREE" diff --name-only --diff-filter=U)
    if [ -z "$files" ] && [ -z "$(git -C "$WORKTREE" status --porcelain)" ]; then
        git -C "$WORKTREE" cherry-pick --skip > /dev/null 2>&1 || true
        SKIPPED="$SKIPPED
- \`$(short "$c")\` $(git log -1 --format=%s "$c"): nothing left to change (already applied)"
        continue
    fi
    die "$(short "$c") ($(git log -1 --format=%s "$c")) conflicts with $BASE_BRANCH in:
$files
Nothing was pushed. Resolve it with /import-fix."
done
[ ${#PICKED[@]} -gt 0 ] || { log "Nothing left to import."; exit 0; }

# The log line, in the same pull request.
shorts=""
i=0
for c in "${PICKED[@]}"; do
    i=$((i + 1))
    if [ $i -le 5 ]; then shorts="$shorts\`$(short "$c")\` "; fi
done
[ $i -gt 5 ] && shorts="$shorts+$((i - 5)) more"
shorts=$(printf '%s' "$shorts" | sed 's/ $//')
summary="$first_subject"
[ ${#PICKED[@]} -gt 1 ] && summary="$summary, and $(( ${#PICKED[@]} - 1 )) more"
if add_log_row "$WORKTREE" "$BRANCH" import "$SRC" "$shorts" "$summary"; then
    git -C "$WORKTREE" add "$CHANGES_FILE"
    gitc -C "$WORKTREE" commit --quiet -m "Docs: log the $SRC import $TOPIC"
fi

push_branch "$WORKTREE" "$BRANCH"

if [ ${#PICKED[@]} -eq 1 ]; then
    title="Import $SRC: $first_subject"
else
    title="Import $SRC: $TOPIC (${#PICKED[@]} commits)"
fi
list=""
for c in "${PICKED[@]}"; do
    list="$list
- [\`$(short "$c")\`](https://github.com/$REPO/commit/$c) $(git log -1 --format='%s (%an, %as)' "$c")"
done
body="Imported from \`$REPO\` with \`cherry-pick -x\`: the original hash is in each message and the authors are kept.
$list
"
[ -n "$SKIPPED" ] && body="$body
**Left out**$SKIPPED
"
if [ "$SRC" = trinitycore ]; then
    body="$body
**TrinityCore:** \`master\` follows the retail client. Confirm this applies to the WoW Forever client (no opcodes, no
retail protocol or data).
"
fi
body="$body
**Sources (blizzlike):** not reviewed yet. Before merging, check the official behavior and fill in the sources and how
it was checked (\`AGENTS.md\`, Blizzlike first), or run \`/import-fix\` on this pull request."

open_or_update_pr "$BRANCH" "$title" "$body"
log "Branch: $BRANCH"
