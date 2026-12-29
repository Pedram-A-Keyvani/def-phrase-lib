#!/bin/sh
# The chapters that changed since their last version, each with its next one: `random/v0.1.4`, a line each.
# `sh .github/chapters.sh patch`, or `minor`, or `major`, says which number goes up; a new chapter starts at v0.1.0.
# All of them get one when the library needs another def-phrase than one of them was tagged with: a version of a chapter uses
# the others as they were tagged by then, and the def-phrase of now may refuse those.
case $1 in patch | minor | major) ;; *) echo "say which number goes up: patch, minor or major" >&2; exit 2 ;; esac
last_of() { git tag --list "$1/v*" | sed "s|^$1/v||" | sort -t. -k1,1n -k2,2n -k3,3n | tail -1; }
needs() { git show "$1:package.txt" | grep "^needs def-phrase"; }
now=$(needs HEAD) all=
for folder in */; do
    chapter=${folder%/} last=$(last_of "${folder%/}")
    [ "$last" ] && [ "$(needs "$chapter/v$last")" != "$now" ] && all=1
done
for folder in */; do
    chapter=${folder%/}
    [ $chapter = tests ] && continue
    last=$(last_of "$chapter")
    [ "$last" ] || { echo "$chapter/v0.1.0"; continue; }
    [ "$all" ] || [ "$(git rev-parse "$chapter/v$last:$chapter")" != "$(git rev-parse "HEAD:$chapter")" ] || continue
    echo "$last" | awk -F. -v chapter="$chapter" -v up="$1" '{
        if (up == "major") print chapter "/v" $1 + 1 ".0.0"
        else if (up == "minor") print chapter "/v" $1 "." $2 + 1 ".0"
        else print chapter "/v" $1 "." $2 "." $3 + 1
    }'
done
