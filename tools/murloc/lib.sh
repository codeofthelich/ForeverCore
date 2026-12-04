#!/usr/bin/env bash
# Shared helpers for the disco-murloc workflow scripts (sync-upstream.sh, import-commits.sh, tc-candidates.sh).
# Sourced, not run. Works with bash 3.2 (macOS) and bash 5 (GitHub runners).
#
# Environment:
#   MURLOC_DRY_RUN=1     change nothing anywhere: no push, no GitHub call; print what would happen
#   MURLOC_NO_GITHUB=1   push to `origin` (which may be a local test repository) but make no GitHub call
#   MURLOC_URL_<SOURCE>  override a source's URL (KARRZ1, EVERLAKE, TRINITYCORE), for tests
#   GH_TOKEN             token for gh (GitHub Actions: secrets.MURLOC_TOKEN, else github.token)

set -euo pipefail

MURLOC_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
FORK_REPO="codeofthelich/ForeverCore"
BASE_BRANCH="disco-murloc"
MIRROR_BRANCH="forever"
SYNC_BRANCH="sync/forever"
CHANGES_FILE="docs/CHANGES.md"
# The one identity for everything in this fork: commits, pull requests, issues, locally and on GitHub.
MAINTAINER_NAME="Codeofthelich"
MAINTAINER_EMAIL="360220724+codeofthelich@users.noreply.github.com"
MAINTAINER_LOGIN="codeofthelich"

DRY_RUN="${MURLOC_DRY_RUN:-0}"
NO_GITHUB="${MURLOC_NO_GITHUB:-0}"
[ "$DRY_RUN" = 1 ] && NO_GITHUB=1

cd "$MURLOC_ROOT"

log() { printf '%s\n' "$*" >&2; }
die() { log "error: $*"; exit 1; }

# --- sources --------------------------------------------------------------------------------------------------------

# The git remote each source is read from. Karrz is the existing `upstream` remote.
source_remote() {
    case "$1" in
        karrz1) echo upstream ;;
        everlake) echo everlake ;;
        trinitycore) echo trinitycore ;;
        *) die "unknown source '$1' (karrz1, everlake or trinitycore)" ;;
    esac
}

source_branch() {
    case "$1" in
        karrz1) echo forever ;;
        everlake) echo everlake ;;
        trinitycore) echo master ;;
        *) die "unknown source '$1'" ;;
    esac
}

source_repo() {
    case "$1" in
        karrz1) echo Karrz1/ForeverCore ;;
        everlake) echo buildthehomelab/wow-trinitycore-everlake ;;
        trinitycore) echo TrinityCore/TrinityCore ;;
        *) die "unknown source '$1'" ;;
    esac
}

source_url() {
    local override
    case "$1" in
        karrz1) override="${MURLOC_URL_KARRZ1:-}" ;;
        everlake) override="${MURLOC_URL_EVERLAKE:-}" ;;
        trinitycore) override="${MURLOC_URL_TRINITYCORE:-}" ;;
    esac
    if [ -n "$override" ]; then echo "$override"; else echo "https://github.com/$(source_repo "$1").git"; fi
}

# Add the source's remote if it is missing, read only (push URL `no_push`), fetching only the branch we use.
ensure_source_remote() {
    local src="$1" remote branch url
    remote=$(source_remote "$src")
    branch=$(source_branch "$src")
    url=$(source_url "$src")
    if ! git remote get-url "$remote" > /dev/null 2>&1; then
        log "Adding remote '$remote' ($url), read only."
        git remote add "$remote" "$url"
        if [ "$src" = trinitycore ]; then
            git config "remote.$remote.fetch" "+refs/heads/$branch:refs/remotes/$remote/$branch"
        fi
    fi
    if [ -z "$(git config --get "remote.$remote.pushurl" || true)" ]; then
        git remote set-url --push "$remote" no_push
    fi
}

fetch_source() {
    local src="$1" remote branch
    remote=$(source_remote "$src")
    branch=$(source_branch "$src")
    ensure_source_remote "$src"
    log "Fetching $remote/$branch..."
    git fetch --quiet --no-tags "$remote" "+refs/heads/$branch:refs/remotes/$remote/$branch"
}

fetch_origin() {
    log "Fetching origin..."
    git fetch --quiet --no-tags origin
    git rev-parse --verify --quiet "refs/remotes/origin/$BASE_BRANCH" > /dev/null \
        || die "origin has no '$BASE_BRANCH' branch"
}

# --- identity -------------------------------------------------------------------------------------------------------

# Every commit the scripts make (merges, cherry-picks, log rows) is committed as the maintainer, locally and on GitHub
# Actions. Passed with -c, never written to a config file. Cherry-picked commits keep their original author.
GIT_ID_ARGS=(-c "user.name=$MAINTAINER_NAME" -c "user.email=$MAINTAINER_EMAIL")
setup_identity() { :; }

# Pull requests and issues are opened by the account gh is logged in with: it must be the maintainer's.
check_github_account() {
    local login
    login=$(gh api user --jq .login 2> /dev/null || true)
    [ -n "$login" ] || die "gh is not logged in (gh auth login; on GitHub Actions, set the MURLOC_TOKEN secret)"
    [ "$login" = "$MAINTAINER_LOGIN" ] || die "gh is logged in as '$login', not '$MAINTAINER_LOGIN': nothing opened"
}

# git with the identity above (bash 3.2 fails on an empty "${array[@]}" under set -u, hence the + form)
gitc() { git ${GIT_ID_ARGS[@]+"${GIT_ID_ARGS[@]}"} "$@"; }

# --- worktrees ------------------------------------------------------------------------------------------------------

# A temporary worktree, so the scripts never touch the checkout they are run from.
WORKTREE=""
make_worktree() {
    WORKTREE=$(mktemp -d "${TMPDIR:-/tmp}/murloc-wt.XXXXXX")
    rmdir "$WORKTREE"
    git worktree add --quiet --detach "$WORKTREE" "$1"
    trap cleanup_worktree EXIT
}

cleanup_worktree() {
    if [ -n "$WORKTREE" ] && [ -d "$WORKTREE" ]; then
        git -C "$WORKTREE" merge --abort > /dev/null 2>&1 || true
        git -C "$WORKTREE" cherry-pick --abort > /dev/null 2>&1 || true
        git worktree remove --force "$WORKTREE" > /dev/null 2>&1 || true
    fi
    git worktree prune > /dev/null 2>&1 || true
}

# --- the log in docs/CHANGES.md -------------------------------------------------------------------------------------

# Add one row at the top of the log table, in the given worktree. Returns 1 when the file or the table is missing.
add_log_row() {
    local dir="$1" branch="$2" kind="$3" src="$4" commits="$5" summary="$6" file row tmp
    file="$dir/$CHANGES_FILE"
    if [ ! -f "$file" ]; then
        log "warning: $CHANGES_FILE is missing on this branch: no log row written."
        return 1
    fi
    summary=$(printf '%s' "$summary" | sed 's/|/\\|/g')
    row="| $(date -u +%Y-%m-%d) | \`$branch\` | $kind | $src | $commits | $summary |"
    tmp=$(mktemp)
    awk -v row="$row" '
        /^## Log/ { inlog = 1 }
        { print }
        inlog && !done && /^\|---/ { print row; done = 1 }
        END { if (!done) exit 3 }
    ' "$file" > "$tmp" || { rm -f "$tmp"; log "warning: no log table in $CHANGES_FILE: no log row written."; return 1; }
    mv "$tmp" "$file"
}

# --- GitHub ---------------------------------------------------------------------------------------------------------

push_branch() {
    # push_branch <worktree> <branch> [force]
    local dir="$1" branch="$2" force="${3:-}"
    if [ "$DRY_RUN" = 1 ]; then
        log "[dry run] would push $(git -C "$dir" rev-parse --short HEAD) to origin/$branch${force:+ (force)}"
        return 0
    fi
    if [ "$force" = force ]; then
        git -C "$dir" push --quiet --force origin "HEAD:refs/heads/$branch"
    else
        git -C "$dir" push --quiet origin "HEAD:refs/heads/$branch"
    fi
    log "Pushed origin/$branch."
}

# Open the pull request from <branch> into disco-murloc on the fork, or update the open one.
open_or_update_pr() {
    local branch="$1" title="$2" body="$3" number
    if [ "$NO_GITHUB" = 1 ]; then
        log "[no GitHub] pull request $branch -> $BASE_BRANCH: $title"
        printf '%s\n' "$body" >&2
        return 0
    fi
    check_github_account
    number=$(gh pr list --repo "$FORK_REPO" --head "$branch" --base "$BASE_BRANCH" --state open \
        --json number --jq '.[0].number // empty')
    if [ -n "$number" ]; then
        gh pr edit "$number" --repo "$FORK_REPO" --title "$title" --body "$body" > /dev/null
        log "Updated pull request #$number."
    else
        gh pr create --repo "$FORK_REPO" --base "$BASE_BRANCH" --head "$branch" --title "$title" --body "$body"
    fi
}

short() { git rev-parse --short=10 "$1"; }

# "1 commit", "2 commits"
plural() { if [ "$1" = 1 ]; then echo "1 $2"; else echo "$1 ${2}s"; fi; }
