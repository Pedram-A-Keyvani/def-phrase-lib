#!/bin/sh
# Every test of the library, side by side, with the compiler in `def-phrase` beside this folder: each says what it found when it is
# done, and one that fails stops no other. `all.sh programs finds` runs those alone, for more computers than one.
cd "$(dirname "$0")/.." || exit 1
chosen=${*:-programs finds examples trusted pages fetch}
said=$(mktemp -d) && trap 'rm -rf "$said"' EXIT || exit 1
(cd tests/programs && ../../../def-phrase/def-phrase run always.def) || exit 1 # makes what all of them use, once
. ../def-phrase/tests/start.sh
start programs sh ../def-phrase/tests/run.sh tests/programs
start finds sh tests/finds.sh
start examples python3 tests/examples.py
start trusted python3 tests/trusted.py
start fetch python3 tests/fetch.py
start pages python3 ../def-phrase/tests/pages.py MAKING.md grammar/machine/MACHINE.md
# not among those run without a name: every program again, stopped at a read or write outside its memory
start memory sh ../def-phrase/tests/memory.sh tests/programs
wait
! ls "$said"/*.failed >/dev/null 2>&1
