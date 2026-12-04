#!/usr/bin/env bash
# Push a branch of ours and open its pull request into disco-murloc on the fork, never on Karrz's repository.
#
#   tools/murloc/open-pr.sh [--title <title>] [--body-file <file>] [--browser] [--dry-run] [<branch>]
#
# <branch>: the current branch by default. It must start with feat/, fix/, refactor/, chore/, docs/, import/ or sync/
# and hold commits that origin/disco-murloc does not have.
#
# Checks first, and warns (or stops) before anything leaves the machine: uncommitted changes, no row in docs/CHANGES.md,
# agent attribution in a commit message, commits under another identity. If the branch conflicts with disco-murloc only
# on the log rows in docs/CHANGES.md (another pull request merged first), merges disco-murloc into it and keeps both
# rows; any other conflict stops it, nothing pushed. Then pushes the branch to origin (never with force) and opens the
# pull request:
#   - with gh, if it is logged in as codeofthelich (an open pull request of the branch is updated instead);
#   - otherwise, or with --browser: opens GitHub's page for a new pull request in your browser, already set to
#     codeofthelich/ForeverCore and disco-murloc, with the title and description filled in. You click "Create".
# Title: --title, else the subject of the branch's first commit. Description: --body-file, else the list of commits and
# the sections AGENTS.md asks for, to fill in.
# --dry-run: push nothing, open nothing, print what would happen.

source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

TITLE=""; BODY_FILE=""; BROWSER=0; BRANCH=""
while [ $# -gt 0 ]; do
    case "$1" in
        --title) [ $# -ge 2 ] || die "--title needs a value"; TITLE="$2"; shift ;;
        --body-file) [ $# -ge 2 ] || die "--body-file needs a file"; BODY_FILE="$2"; shift ;;
        --browser) BROWSER=1 ;;
        --dry-run) DRY_RUN=1; NO_GITHUB=1 ;;
        -h|--help) sed -n '2,20p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        -*) die "unknown option '$1'" ;;
        *) [ -z "$BRANCH" ] || die "one branch at a time"; BRANCH="$1" ;;
    esac
    shift
done

if [ -z "$BRANCH" ]; then
    BRANCH=$(git symbolic-ref --quiet --short HEAD) || die "no branch checked out: give one"
fi
git rev-parse --verify --quiet "refs/heads/$BRANCH" > /dev/null || die "no local branch '$BRANCH'"
case "$BRANCH" in
    "$BASE_BRANCH"|"$MIRROR_BRANCH") die "'$BRANCH' takes no pull request of its own: work on a feat/, fix/... branch" ;;
    feat/*|fix/*|refactor/*|chore/*|docs/*|import/*|sync/*) ;;
    *) die "'$BRANCH' does not start with feat/, fix/, refactor/, chore/, docs/, import/ or sync/ (AGENTS.md, Branches)" ;;
esac
if [ -n "$BODY_FILE" ] && [ ! -f "$BODY_FILE" ]; then die "$BODY_FILE not found"; fi

fetch_origin
BASE="refs/remotes/origin/$BASE_BRANCH"
COUNT=$(git rev-list --count "$BASE..refs/heads/$BRANCH")
[ "$COUNT" -gt 0 ] || die "'$BRANCH' has no commit that $BASE_BRANCH does not have"
BEHIND=$(git rev-list --count "refs/heads/$BRANCH..$BASE")

# --- checks ---------------------------------------------------------------------------------------------------------
STOP=0
warn() { log "warning: $*"; }
if [ "$(git symbolic-ref --quiet --short HEAD || true)" = "$BRANCH" ] && [ -n "$(git status --porcelain --untracked-files=no)" ]; then
    warn "uncommitted changes: they are not in the pull request"
fi
if ! git diff "$BASE...refs/heads/$BRANCH" -- "$CHANGES_FILE" | grep -q "^+.*\`$BRANCH\`"; then
    warn "no row for \`$BRANCH\` in $CHANGES_FILE (AGENTS.md: every pull request adds its line to the log)"
fi
if git log --format=%B "$BASE..refs/heads/$BRANCH" | grep -qiE '^co-authored-by:|generated with'; then
    log "error: a commit message carries agent attribution (Co-Authored-By or \"Generated with\"): reword it first"
    STOP=1
fi
case "$BRANCH" in
    import/*|sync/*) ;;   # imported commits keep their original author
    *)
        others=$(git log --format='%an <%ae>' "$BASE..refs/heads/$BRANCH" | sort -u \
            | grep -vxF "$MAINTAINER_NAME <$MAINTAINER_EMAIL>" || true)
        [ -z "$others" ] || warn "commits not authored as $MAINTAINER_NAME: $(printf '%s' "$others" | tr '\n' ';')"
        ;;
esac
[ "$STOP" = 0 ] || exit 1

# --- a conflict on the log only -------------------------------------------------------------------------------------
# Every pull request adds its row at the top of the log, so an open one conflicts as soon as another is merged, and
# GitHub ignores merge=union. When docs/CHANGES.md is the only file in conflict and only table rows conflict, merge
# disco-murloc into the branch and keep both sides: the branch's rows first (newest), then disco-murloc's.
if [ "$BEHIND" != 0 ]; then
    status=0
    conflicts=$(git merge-tree --write-tree --name-only --no-messages "refs/heads/$BRANCH" "$BASE") || status=$?
    [ "$status" -le 1 ] || die "could not test the merge of $BRANCH with $BASE_BRANCH"
    if [ "$status" = 0 ]; then
        warn "$BASE_BRANCH has $(plural "$BEHIND" commit) the branch lacks; they merge without conflict"
    else
        conflicts=$(printf '%s\n' "$conflicts" | sed 1d | sort -u)
        [ "$conflicts" = "$CHANGES_FILE" ] || die "$BRANCH conflicts with $BASE_BRANCH in:
$conflicts
Nothing pushed: merge $BASE_BRANCH into the branch and resolve it by hand."
        make_worktree "refs/heads/$BRANCH"
        ! gitc -C "$WORKTREE" -c merge.conflictStyle=merge merge --quiet --no-ff --no-commit "$BASE" > /dev/null 2>&1 \
            || die "the merge with $BASE_BRANCH did not conflict as expected: nothing pushed"
        file="$WORKTREE/$CHANGES_FILE"
        awk '
            /^<<<<<<< / { inside = 1; next }
            /^=======$/ && inside { next }
            /^>>>>>>> / { inside = 0; next }
            inside && !/^\| / { bad = 1 }
            { print }
            END { exit bad }
        ' "$file" > "$file.resolved" \
            || die "$CHANGES_FILE conflicts outside the log rows: nothing pushed, resolve it by hand"
        mv "$file.resolved" "$file"
        git -C "$WORKTREE" add "$CHANGES_FILE"
        gitc -C "$WORKTREE" commit --quiet -m "Merge $BASE_BRANCH into $BRANCH: keep both log rows in $CHANGES_FILE"
        merged=$(git -C "$WORKTREE" rev-parse HEAD)
        if [ "$DRY_RUN" = 1 ]; then
            log "[dry run] would merge $BASE_BRANCH into $BRANCH: only the log rows conflict, both kept"
        else
            if [ "$(git symbolic-ref --quiet --short HEAD || true)" = "$BRANCH" ]; then
                git merge --quiet --ff-only "$merged" \
                    || die "could not bring the merge into your checkout (local changes in $CHANGES_FILE?): nothing pushed"
            else
                git update-ref "refs/heads/$BRANCH" "$merged" "$(git rev-parse "refs/heads/$BRANCH")"
            fi
            log "Merged $BASE_BRANCH into $BRANCH: only the log rows conflicted, both kept."
            COUNT=$(git rev-list --count "$BASE..refs/heads/$BRANCH")
        fi
    fi
fi

# --- title and description ------------------------------------------------------------------------------------------
[ -n "$TITLE" ] || TITLE=$(git log --reverse --format=%s "$BASE..refs/heads/$BRANCH" | head -n 1)
if [ -n "$BODY_FILE" ]; then
    BODY=$(cat "$BODY_FILE")
else
    BODY="**Summary**
<what changed and why>

$(git log --reverse --format='- `%h` %s' "$BASE..refs/heads/$BRANCH")

**Sources**
<what each source says: links, ids, client build; or \"unverified\">

**How it was checked**
<what was compared or tested, and what was not>

**Look closely at**
<changes in Karrz's files, anything unverified; or remove this section>"
fi

log "Branch $BRANCH: $(plural "$COUNT" commit) for $FORK_REPO $BASE_BRANCH."
log "Title: $TITLE"

# --- push -----------------------------------------------------------------------------------------------------------
if [ "$DRY_RUN" = 1 ]; then
    log "[dry run] would push $BRANCH ($(short "refs/heads/$BRANCH")) to origin/$BRANCH"
else
    gitp push --quiet -u origin "refs/heads/$BRANCH:refs/heads/$BRANCH" \
        || die "push refused (see above). If origin/$BRANCH has commits you lack, pull them first; never force"
    log "Pushed origin/$BRANCH."
fi

# --- pull request ---------------------------------------------------------------------------------------------------
gh_login=""
if [ "$BROWSER" = 0 ] && [ "$NO_GITHUB" = 0 ] && command -v gh > /dev/null; then
    gh_login=$(gh api user --jq .login 2> /dev/null || true)
fi
if [ "$gh_login" = "$MAINTAINER_LOGIN" ]; then
    open_or_update_pr "$BRANCH" "$TITLE" "$BODY"
    exit 0
fi

url=$(python3 -I -c '
import sys, urllib.parse as u
repo, base, branch, title, body = sys.argv[1:6]
q = {"expand": "1", "title": title}
if len(body) <= 6000:
    q["body"] = body
print("https://github.com/%s/compare/%s...%s?%s" % (repo, u.quote(base, safe="/"), u.quote(branch, safe="/"), u.urlencode(q)))
' "$FORK_REPO" "$BASE_BRANCH" "$BRANCH" "$TITLE" "$BODY")
[ "${#BODY}" -le 6000 ] || warn "description too long for the link: paste it from ${BODY_FILE:-the commit list} by hand"
if [ "$NO_GITHUB" = 1 ]; then
    if [ "$DRY_RUN" = 1 ]; then mode="dry run"; else mode="no GitHub"; fi
    log "[$mode] would open: $url"
    printf '%s\n' "$BODY" >&2
    exit 0
fi
[ -n "$gh_login" ] && warn "gh is logged in as '$gh_login', not '$MAINTAINER_LOGIN': using the browser"
log "Opening the new pull request page (base: $FORK_REPO $BASE_BRANCH). Check it, then click \"Create pull request\"."
if command -v open > /dev/null; then open "$url"
elif command -v xdg-open > /dev/null; then xdg-open "$url" > /dev/null 2>&1
else printf '%s\n' "$url"
fi
