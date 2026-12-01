#!/bin/sh
# tools/dev/refresh_testbuild.sh [WORKTREE] — copy a fresh build into the owner's test build at
# ~/Documents/DokuQuest-Smooth/test-build, keeping its user/ folder (his worlds and settings there are a copy; never touch
# ~/.local/share/DokuQuest). Binaries go in under a temporary name and are renamed over the old ones (safe while the game
# runs). WORKTREE defaults to the current directory.
set -e
W=${1:-.}; T=$HOME/Documents/DokuQuest-Smooth/test-build
[ -d "$T/user" ] || { echo "no test build at $T"; exit 1; }
for b in dokuquest dokuquest-launcher dokuquest-server; do
  cp "$W/build/$b" "$T/.$b.new"; mv -f "$T/.$b.new" "$T/$b"
done
rsync -a --delete "$W/build/data/" "$T/data/"
rsync -a --delete "$W/build/assets/" "$T/assets/"
cmp "$W/build/dokuquest" "$T/dokuquest" && echo "test build updated: $T"
