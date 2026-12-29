#!/bin/sh
# Whether each chapter works by itself as someone gets it: an app that asks for its newest version and nothing else, with what
# that version uses. `sh .github/alone.sh DEF-PHRASE`, with the tags made here; nothing of it is fetched from anywhere else.
compiler=$(realpath "$1") || exit 2
here=$(git rev-parse --show-toplevel) book=github.com/Pedram-A-Keyvani/def-phrase-lib
room=$(mktemp -d) && trap 'rm -rf "$room"' EXIT
export HOME="$room" XDG_CACHE_HOME="$room/cache" GIT_CONFIG_COUNT=2
export GIT_CONFIG_KEY_0="url.file://$here.insteadOf" GIT_CONFIG_VALUE_0="https://$book.git" GIT_CONFIG_KEY_1=safe.directory GIT_CONFIG_VALUE_1='*'
failed=0 tried=0
for folder in "$here"/*/; do
    chapter=$(basename "$folder")
    [ -f "$folder$chapter.def" ] || [ "$chapter" = grammar ] || continue
    version=$(git -C "$here" tag --list "$chapter/v*" | sed "s|^$chapter/||" | sort -V | tail -1)
    app="$room/$chapter-app" tried=$((tried + 1))
    mkdir -p "$app"
    printf 'start app.def\n\nlib from %s\n    %s %s\n' "$book" "$chapter" "$version" > "$app/package.txt"
    printf 'resources\n    lib/%s\n' "$chapter" > "$app/app.def"
    said=$("$compiler" install "$app" 2>&1 && "$compiler" problems "$app/app.def" 2>&1) && continue
    failed=$((failed + 1))
    printf 'FAILED %s %s by itself:\n%s\n' "$chapter" "$version" "$said"
done
echo "$tried chapters by themselves, $failed failed"
[ $failed = 0 ]
