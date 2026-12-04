#!/usr/bin/env bash
# Build an offline sandbox to try the workflow scripts without GitHub.
#
#   tools/murloc/sandbox.sh [<folder>]     (default: a new temporary folder)
#
# Creates local bare repositories standing in for the fork, Karrz, Everlake and TrinityCore. They borrow this
# repository's objects: nothing is copied or downloaded. The fake fork's disco-murloc is set one Karrz version behind,
# with the workflow files of your working tree committed on it, so a sync has something to do. Then prints the
# commands to try. Nothing in the sandbox talks to GitHub. Delete the folder when you are done.
#
# Needs, in this repository: the `upstream` remote fetched (Karrz's forever). TrinityCore's master is optional
# (`trinitycore/master`, or the fork's old copy in `origin/master`).

set -euo pipefail

die() { printf 'error: %s\n' "$*" >&2; exit 1; }

SRC=$(git rev-parse --show-toplevel)
OBJECTS="$(git -C "$SRC" rev-parse --path-format=absolute --git-common-dir)/objects"
DIR="${1:-}"
if [ -z "$DIR" ]; then
    DIR=$(mktemp -d "${TMPDIR:-/tmp}/murloc-sandbox.XXXXXX")
elif [ -e "$DIR" ] && [ -n "$(ls -A "$DIR" 2> /dev/null)" ]; then
    die "$DIR is not empty"
fi
mkdir -p "$DIR"
DIR=$(cd "$DIR" && pwd)

KARRZ_TIP=$(git -C "$SRC" rev-parse --verify --quiet refs/remotes/upstream/forever) \
    || die "no upstream/forever here: run 'git fetch upstream forever' first"
# The two newest Karrz versions: the fake fork starts at the older one.
versions=$(git -C "$SRC" log --first-parent --format='%H %s' "$KARRZ_TIP" | grep -E '^[0-9a-f]+ [0-9]+(\.[0-9]+)+: ' | head -n 2 || true)
[ "$(printf '%s\n' "$versions" | grep -c .)" -ge 2 ] || die "fewer than two Karrz versions on upstream/forever"
NEWEST=$(printf '%s\n' "$versions" | sed -n 1p)
OLDER=$(printf '%s\n' "$versions" | sed -n 2p)
START=${OLDER%% *}
TC_TIP=$(git -C "$SRC" rev-parse --verify --quiet refs/remotes/trinitycore/master \
    || git -C "$SRC" rev-parse --verify --quiet refs/remotes/origin/master || true)

bare() {
    git init --bare --quiet "$DIR/$1.git"
    echo "$OBJECTS" > "$DIR/$1.git/objects/info/alternates"
}
bare fork; bare karrz; bare everlake
git --git-dir="$DIR/karrz.git" update-ref refs/heads/forever "$KARRZ_TIP"
git --git-dir="$DIR/everlake.git" update-ref refs/heads/everlake "$KARRZ_TIP"
git --git-dir="$DIR/fork.git" update-ref refs/heads/disco-murloc "$START"
git --git-dir="$DIR/fork.git" update-ref refs/heads/forever "$START"
git --git-dir="$DIR/fork.git" symbolic-ref HEAD refs/heads/disco-murloc
if [ -n "$TC_TIP" ]; then
    bare trinitycore
    git --git-dir="$DIR/trinitycore.git" update-ref refs/heads/master "$TC_TIP"
fi

# A clone of the fake fork, with the workflow files of the working tree committed on disco-murloc.
git clone --quiet --shared "$DIR/fork.git" "$DIR/work"
for path in AGENTS.md CLAUDE.md docs/CHANGES.md docs/TOOLS.md tools/murloc .agents .claude \
    .github/workflows/murloc-sync.yml .github/workflows/murloc-import.yml .github/workflows/murloc-tc-candidates.yml; do
    if [ -e "$SRC/$path" ]; then
        mkdir -p "$DIR/work/$(dirname "$path")"
        cp -R "$SRC/$path" "$DIR/work/$(dirname "$path")/"
    fi
done
git -C "$DIR/work" add -A
git -c user.name=Codeofthelich -c user.email=360220724+codeofthelich@users.noreply.github.com \
    -C "$DIR/work" commit --quiet -m "Chore: workflow files (sandbox)"
git -C "$DIR/work" push --quiet origin HEAD:disco-murloc

# Environment for the scripts: local sources, no GitHub.
{
    echo "export MURLOC_NO_GITHUB=1"
    echo "export MURLOC_URL_KARRZ1='$DIR/karrz.git'"
    echo "export MURLOC_URL_EVERLAKE='$DIR/everlake.git'"
    if [ -n "$TC_TIP" ]; then echo "export MURLOC_URL_TRINITYCORE='$DIR/trinitycore.git'"; fi
} > "$DIR/env.sh"

example=$(git -C "$SRC" rev-list --no-merges --reverse "${NEWEST%% *}..$KARRZ_TIP" | head -n 1)
[ -n "$example" ] || example=$(git -C "$SRC" rev-list --no-merges --reverse "$START..${NEWEST%% *}" | head -n 1)

older_version=${OLDER#* }; older_version=${older_version%%:*}
newest_version=${NEWEST#* }; newest_version=${newest_version%%:*}
if [ -n "$TC_TIP" ]; then tc_line="master at ${TC_TIP:0:10}"; else tc_line="none (tc-candidates.sh cannot be tried)"; fi

cat <<EOF
Sandbox ready in $DIR
  fake fork:   disco-murloc at Karrz $older_version (${START:0:10}) + your workflow files
  fake Karrz:  forever at ${KARRZ_TIP:0:10}, newest version $newest_version
  TrinityCore: $tc_line

Try, in bash or zsh:
  cd $DIR/work && source ../env.sh
  tools/murloc/sync-upstream.sh --dry-run          # what a sync would do
  tools/murloc/sync-upstream.sh                    # merge into sync/forever, "push" it to the fake fork
  tools/murloc/sync-upstream.sh                    # again: nothing to do
  tools/murloc/import-commits.sh everlake ${example:0:10}   # import one commit
  tools/murloc/tc-candidates.sh | less             # the TrinityCore report

See what was "pushed":
  git --git-dir=../fork.git log --oneline --all -8

When done:
  rm -rf $DIR
EOF
