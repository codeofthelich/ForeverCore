#!/usr/bin/env bash
# Run gh for the fork: the only way agents call gh in this repository.
#
#   tools/murloc/gh.sh <gh arguments>...      for example: tools/murloc/gh.sh pr view 4 --repo codeofthelich/ForeverCore
#
# Goes through the local proxy of the repository's git config (stops if there is none), with the codeofthelich token
# (.git/murloc-token or GH_TOKEN), after checking the token is codeofthelich's. Runs in the folder it was called from.

here=$(pwd)
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
[ $# -gt 0 ] || die "usage: tools/murloc/gh.sh <gh arguments>..."
check_github_account
cd "$here"
exec gh "$@"
