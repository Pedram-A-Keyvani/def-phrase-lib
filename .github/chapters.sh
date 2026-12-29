#!/bin/sh
# The chapters that changed since their last version, each with its next one: `random/v0.1.4`, a line each.
# `sh .github/chapters.sh patch`, or `minor`, or `major`, says which number goes up; a new chapter starts at v0.1.0.
case $1 in patch | minor | major) ;; *) echo "say which number goes up: patch, minor or major" >&2; exit 2 ;; esac
for folder in */; do
    chapter=${folder%/}
    [ $chapter = tests ] && continue
    last=$(git tag --list "$chapter/v*" | sed "s|^$chapter/v||" | sort -t. -k1,1n -k2,2n -k3,3n | tail -1)
    [ "$last" ] || { echo "$chapter/v0.1.0"; continue; }
    [ "$(git rev-parse "$chapter/v$last:$chapter")" != "$(git rev-parse "HEAD:$chapter")" ] || continue
    echo "$last" | awk -F. -v chapter="$chapter" -v up="$1" '{
        if (up == "major") print chapter "/v" $1 + 1 ".0.0"
        else if (up == "minor") print chapter "/v" $1 "." $2 + 1 ".0"
        else print chapter "/v" $1 "." $2 "." $3 + 1
    }'
done
