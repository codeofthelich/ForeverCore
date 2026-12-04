#!/usr/bin/env bash
# Bring Karrz's latest version into disco-murloc through one pull request.
#
#   tools/murloc/sync-upstream.sh [--dry-run]
#
# 1. Fast-forwards the fork's `forever` to Karrz's `forever` (Karrz1/ForeverCore). Stops if Karrz rewrote history.
# 2. Finds the newest version commit on Karrz's `forever`: first-parent commits whose subject starts with a version
#    number ("0.1.41: ..."). Commits Karrz merges after a version wait for the next one.
# 3. If disco-murloc already has it, or `sync/forever` already holds it (with any conflict resolution pushed there),
#    stops: nothing to do.
# 4. Otherwise merges that version into a fresh `sync/forever` made from disco-murloc, with its line in
#    docs/CHANGES.md, and opens or updates the one sync pull request. On conflicts, `sync/forever` points at Karrz's
#    version commit and the pull request says "conflicts": resolve them with /sync-upstream.
# Never merges the pull request. Runs daily in .github/workflows/murloc-sync.yml, or by hand.
# See lib.sh for MURLOC_DRY_RUN and MURLOC_NO_GITHUB.

source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

while [ $# -gt 0 ]; do
    case "$1" in
        --dry-run) DRY_RUN=1; NO_GITHUB=1 ;;
        -h|--help) sed -n '2,16p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) die "unknown argument '$1'" ;;
    esac
    shift
done

setup_identity
fetch_origin
fetch_source karrz1
KARRZ="refs/remotes/$(source_remote karrz1)/$(source_branch karrz1)"
BASE="refs/remotes/origin/$BASE_BRANCH"

# 1. Mirror Karrz's forever on the fork.
MIRROR="refs/remotes/origin/$MIRROR_BRANCH"
if git rev-parse --verify --quiet "$MIRROR" > /dev/null; then
    if [ "$(git rev-parse "$MIRROR")" = "$(git rev-parse "$KARRZ")" ]; then
        log "origin/$MIRROR_BRANCH is level with Karrz."
    elif git merge-base --is-ancestor "$MIRROR" "$KARRZ"; then
        if [ "$DRY_RUN" = 1 ]; then
            log "[dry run] would fast-forward origin/$MIRROR_BRANCH to $(short "$KARRZ")"
        else
            git push --quiet origin "$KARRZ:refs/heads/$MIRROR_BRANCH"
            log "origin/$MIRROR_BRANCH fast-forwarded to $(short "$KARRZ")."
        fi
    else
        die "Karrz's $MIRROR_BRANCH is not a fast-forward of origin/$MIRROR_BRANCH: Karrz rewrote history. Nothing changed; look at it by hand."
    fi
fi

# 2. The newest version commit.
line=$(git log --first-parent --format='%H %s' "$KARRZ" | grep -m 1 -E '^[0-9a-f]+ [0-9]+(\.[0-9]+)+: ' || true)
[ -n "$line" ] || die "no version commit (\"0.1.x: ...\") on Karrz's $MIRROR_BRANCH"
VCOMMIT=${line%% *}
subject=${line#* }
VERSION=${subject%%:*}

# 3. Anything to do?
if git merge-base --is-ancestor "$VCOMMIT" "$BASE"; then
    log "$BASE_BRANCH already has Karrz $VERSION ($(short "$VCOMMIT")). Nothing to do."
    exit 0
fi
SYNC_REF="refs/remotes/origin/$SYNC_BRANCH"
if git rev-parse --verify --quiet "$SYNC_REF" > /dev/null && git merge-base --is-ancestor "$VCOMMIT" "$SYNC_REF"; then
    log "origin/$SYNC_BRANCH already holds Karrz $VERSION: left as it is (a conflict resolution may be on it)."
    exit 0
fi

# 4. Merge the version into a fresh sync branch.
versions=$(git log --first-parent --format='- `%h` %s' "$BASE..$VCOMMIT" | grep -E '^- `[0-9a-f]+` [0-9]+(\.[0-9]+)+: ' || true)
count=$(git rev-list --count --no-merges "$BASE..$VCOMMIT")
make_worktree "$BASE"

conflicts=""
if gitc -C "$WORKTREE" merge --quiet --no-ff --no-commit "$VCOMMIT" > /dev/null 2>&1; then
    if add_log_row "$WORKTREE" "$SYNC_BRANCH" sync "karrz1 $VERSION" "\`$(short "$VCOMMIT")\`" \
        "Karrz $VERSION ($(plural "$count" commit))"; then
        git -C "$WORKTREE" add "$CHANGES_FILE"
    fi
    gitc -C "$WORKTREE" commit --quiet -m "Sync: Karrz $VERSION" -m "Merge Karrz1/ForeverCore forever at $(short "$VCOMMIT") ($subject)."
    log "Merged Karrz $VERSION without conflicts."
else
    conflicts=$(git -C "$WORKTREE" diff --name-only --diff-filter=U)
    git -C "$WORKTREE" merge --abort
    git -C "$WORKTREE" checkout --quiet --detach "$VCOMMIT"
    log "Karrz $VERSION conflicts with $BASE_BRANCH in:"
    log "$conflicts"
fi

push_branch "$WORKTREE" "$SYNC_BRANCH" force

title="Sync Karrz $VERSION"
[ -n "$conflicts" ] && title="$title (conflicts)"
body="Karrz version **$VERSION** (\`$(short "$VCOMMIT")\`) from \`Karrz1/ForeverCore\` \`forever\`: $(plural "$count" commit).

**Versions in this sync**
$versions
"
if [ -n "$conflicts" ]; then
    body="$body
**Conflicts** with \`$BASE_BRANCH\`, to resolve with \`/sync-upstream\` (this pull request then updates):
$(printf '%s\n' "$conflicts" | sed 's/^/- `/; s/$/`/')
"
else
    body="$body
**Conflicts:** none. The log line is in \`$CHANGES_FILE\`.
"
fi
body="$body
**Before merging:** check the protected changes in \`$CHANGES_FILE\`. Merge with **Merge pull request** (merge commit), then pull \`$BASE_BRANCH\`, build and restart the worldserver."

open_or_update_pr "$SYNC_BRANCH" "$title" "$body"
