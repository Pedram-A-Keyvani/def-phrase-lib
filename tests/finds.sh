#!/bin/sh
# What the compiler answers of a program and its words: find, plan, describe, problems and kinds.
TESTS=$(cd "$(dirname "$0")/../../def-phrase/tests" && pwd) BOOK=$(cd "$(dirname "$0")/.." && pwd)
. "$TESTS/setup.sh"
programs=$book/tests/programs

"$compiler" new finder from "$LIB" >/dev/null 2>&1
# a chapter the app does not list is found too, and named as the app would name it
check find-unlisted "resource lib/random" "$compiler" find "a random number between 1 and 6" finder
{ printf 'start finder.def\n\n'; from_lib $chapters; } | grep -v starter > finder/package.txt
check install-all "$(echo "$chapters" | grep -vc starter) packages" "$compiler" install finder
# `def-phrase find` writes the line for a request, each step of it, and the resource it needs
check find-line "Say the largest of numbers" "$compiler" find "say the largest of the numbers" finder
check find-steps "Add 3 to list" "$compiler" find "add 3 to the list and then say the sum of it" finder
check find-question "    Say \"too big\"" "$compiler" find "if the price is more than 10, show too big" finder
check find-line-before "    It did not work?" "$compiler" find "if it did not work, show too bad" finder
check plan-line-before "It did not work?" "$compiler" plan "say 5 / 0. if it did not work, say sorry" finder
check find-use "resource lib/math" "$compiler" find "round the price to 2 places" finder
check find-number-words "Number rounded to 2 places" "$compiler" find "round a number to two decimal places" finder
check find-not-less ">= 0" "$compiler" find "a number is not less than zero" finder
# a sentence that is still being written stops only who reads it: the finder and the list of words go on
printf 'Total is 0. say the\n\ndef half N\n    N / (2\n\nresources\n    lib/grammar\n    lib/math\n' > finder/typed.def
check find-half-typed "price rounded to 2 places" "$compiler" find "round the price to 2 places" finder/typed.def
check words-half-typed "half N" "$compiler" words finder/typed.def
check problems-half-typed "a \`(\` without its \`)\`" "$compiler" problems finder/typed.def
# a long request: each part's phrases, and none for a word of it alone
check find-parts 'phrases for "ask for a bill amount"' "$compiler" find "ask for a bill amount and tip percentage, and split between people" finder
check find-parts-alone "no split by" sh -c '"$0" find "ask for a bill amount and split between people" finder | grep -q "split by" && echo "split by listed" || echo "no split by"' "$compiler"
# a place no word fills keeps its name, and little words between a phrase's words are passed
check find-blank "Write books to file PATH" "$compiler" find "save the books to a file" finder
check find-moved-not-value "lines of file PATH" "$compiler" find "read the lines of the file" finder
# a command the kernel does not know goes to the language that reads the program's lines
check language-command "lines of file PATH" "$compiler" find "the lines of a file" finder
# a plan's line that reads already is written as it is; a `.` in a text ends no sentence; a line whose brackets are not in pairs is none
check plan-as-written "Say (2 + 3) squared" "$compiler" plan "say (2 + 3) squared" finder
check plan-quoted-dot 'Say "the end.".' "$compiler" plan 'say "the end."' finder
check plan-unpaired "no unpaired line" sh -c '"$0" plan "say square root of ((9 minus 5) squared plus 9)" finder | grep -q "^Say (square" && echo "unpaired line written" || echo "no unpaired line"' "$compiler"
# a line that reads, said in words, is written as a formula too, with the resource it needs
check find-formula "Say √(dx² + dy²)" "$compiler" find "say the square root of (dx squared + dy squared)" finder
check find-formula-use "resource lib/formulas" "$compiler" find "total is (a + b) * c squared" finder
check find-formula-groups "(a + b) × c²" "$compiler" find "total is (a + b) * c squared" finder
check find-formula-none "no write" sh -c '"$0" find "say a / b" finder | grep -q "^write:" && echo "write listed" || echo "no write"' "$compiler"
# find reads what a word does too: its comment, and words that mean the same
check find-meaning "the largest of NUMBERS" "$compiler" find "biggest number in a list" finder
check find-meaning-no-rewrite "no write" sh -c '"$0" find "biggest number in a list" finder | grep -q "^write:" && echo "write listed" || echo "no write"' "$compiler"
check find-how-many "the length of TEXT" "$compiler" find "how many letters" finder
check find-synonym "TEXT in upper case" "$compiler" find "make text uppercase" finder
# a synonym of a phrase's word fits the phrase, in a line, in its phrases, and in a plan
check find-object "Beta is a new table" "$compiler" find "beta is an empty object" finder
check find-object-phrases "a new table" "$compiler" find "an empty object" finder
check find-object-map "Beta is a new table" "$compiler" find "beta is an empty map" finder
check find-object-collection "Beta is an empty list" "$compiler" find "beta is an empty collection" finder
check plan-object-collection "Beta is an empty list" "$compiler" plan "beta is an empty collection" finder
check find-object-string "Beta is an empty text" "$compiler" find "beta is an empty string" finder
check find-object-not-short "no empty rewrite" sh -c '"$0" find "beta is an empty object" finder | grep -q "^    Beta is empty" && echo "empty rewrite offered" || echo "no empty rewrite"' "$compiler"
check plan-object "Beta is a new table" "$compiler" plan "beta is an empty object" finder
check plan-object-json "Beta is a new table" sh -c '"$0" plan --json "beta is an empty object" finder | python3 -c "import json, sys; d = json.load(sys.stdin); print(\" \".join(l[\"line\"] for s in d[\"steps\"] for l in s[\"lines\"]))"' "$compiler"
# for an editor or a program: find and problems as JSON
check find-json "ok" sh -c '"$0" find --json "biggest number in a list" finder | python3 -c "import json, sys; d = json.load(sys.stdin); assert d[\"query\"] == \"biggest number in a list\" and d[\"write\"] == []; assert any(p[\"phrase\"] == \"the largest of NUMBERS\" and p[\"use\"] == \"lib/lists\" for part in d[\"parts\"] for p in part[\"phrases\"]); print(\"ok\")"' "$compiler"
check find-json-none '"parts": []' "$compiler" find --json "zzzz qqqq" finder
# the standard find index of each library package: aliases enrich find, and `index --write` keeps them
check find-index-file "text of file PATH" "$compiler" find "open a file" finder
check index-write "wrote" "$compiler" index --write finder
check find-index-kept "text of file PATH" "$compiler" find "open a file" finder
check plan-index-json "text of file PATH" "$compiler" plan --json "open a file" finder
cp -r "$book" badlib && rm -rf badlib/.git
mkdir -p badapp
{ printf 'start bad.def\n'; from_lib grammar console math; printf 'replace %s => ../badlib\n' "$LIB"; } > badapp/package.txt
printf 'say 1.\n\nresources\n    lib/grammar\n    lib/console\n' > badapp/bad.def
python3 -c 'import os, time; os.utime("badlib/math/math.def", (time.time() + 10,) * 2)'
check find-index-stale "is older than" "$compiler" find "open a file" badapp
touch badlib/math/math.def
check index-rewrite "wrote" "$compiler" index --write badapp
printf '\nphrase not a phrase of lib\n' >> badlib/math/find.index
check find-index-mismatch "is not a phrase" "$compiler" find "open a file" badapp
rm badlib/math/find.index
check find-index-missing "has no find index" "$compiler" find "open a file" badapp
printf 'say larjest of [1, 2].\n\nresources\n    lib/grammar\n    lib/console\n    lib/math\n' > finder/wrong.def
check problems-json "ok" sh -c '"$0" problems --json finder/wrong.def | python3 -c "import json, sys; d = json.load(sys.stdin)[0]; print(\"ok\" if (d[\"line\"], d[\"column\"], d[\"letters\"]) == (1, 5, 7) else d)"' "$compiler"
check problems-json-none "[]" "$compiler" problems --json finder/finder.def
# a def whose places are in small letters: its line and body written with them in capitals, quoted text as it is
printf 'def gap between low and high\n    say "low is " low.\n    high - low.\n\nsay gap between 1 and 4.\n\nresources\n    lib/grammar\n    lib/console\n    lib/math\n' > finder/places.def
check problems-rewrites "ok" sh -c '"$0" problems --json finder/places.def | python3 -c "import json, sys; d = json.load(sys.stdin)[0]; print(\"ok\" if [(r[\"line\"], r[\"text\"]) for r in d[\"rewrites\"]] == [(1, \"def gap between LOW and HIGH\"), (2, \"say \\\"low is \\\" LOW.\"), (3, \"HIGH - LOW.\")] else d)"' "$compiler"
check problems-rewrites-none '"rewrites": []' "$compiler" problems --json finder/wrong.def
# `def-phrase plan` drafts a program from a plan: a step to a sentence or a line, `it` and `them` the last
# value named, a line indented under another a part of it; the lines say what they do, so only a step no
# phrase says is left as a comment
check plan-step "Bmi is weight / height squared" "$compiler" plan "ask for the height and the weight. the bmi is the weight divided by the height squared" finder
check plan-tried-lines "Say total" sh -c '"$0" plan "set total to 0
repeat 3 times, add 5 to the total
say the total" finder | grep "^Say"' "$compiler"
check plan-them "Say the largest of numbers" "$compiler" plan "ask for a list of numbers. say the largest of them" finder
check plan-under "    Say count * 2" "$compiler" plan "for each count in 1 to 10
    say the count times 2" finder
check plan-otherwise "If bmi > 25" "$compiler" plan "ask for bmi. if the bmi is more than 25, say too heavy. otherwise say fine" finder
# what a program's language can do, and where to start
check help-plan "plan [--json] \"PLAN\" [PROGRAM]" "$compiler" help finder
# a program that is not there is said so, and nothing is found or read in its place
check missing-problems "there is no file or folder called /nowhere/none.def" "$compiler" problems /nowhere/none.def
check missing-check "there is no file or folder called none.def" sh -c 'cd finder && "$0" check none.def' "$compiler"
# for a model: the kernel's page, how the language reads, then every phrase with the kinds it takes
check index-kernel "# The kernel" "$compiler" index --kernel finder
check index-no-kernel "0" sh -c '"$0" index --models finder | grep -c "^# The kernel"; :' "$compiler"
check index-models "# Writing def-phrase" "$compiler" index --models finder
# each request the page for models answers is a program that runs
check models-requests "0 failed" sh -c 'n=0 bad=0; for i in 1 2 3 4; do awk -v i="$i" "/^\`\`\`def\$/ { k++; on = (k == i); next } /^\`\`\`\$/ { on = 0 } on" "$1/grammar/def/MODELS.md" > finder/request.def; n=$((n + 1)); [ -s finder/request.def ] && "$0" problems finder/request.def >/dev/null 2>&1 || bad=$((bad + 1)); done; echo "$n requests, $bad failed"' "$compiler" "$book"
# the app the page shows is one that is finished: it runs, `check` finds nothing in it, and all of it is proven
mkdir -p dinner/bill
{ printf 'start dinner.def\n\n'; sed 1,2d finder/package.txt; } > dinner/package.txt
page_block() { awk -v after="$1" 'index($0, after) == 1 { seen = 1 } /^```/ { if (on) exit; if (seen) { on = 1; next } } on' "$book/grammar/def/MODELS.md"; }
page_block 'The story, `dinner.def`' > dinner/dinner.def
page_block 'The chapter, `bill/bill.def`' > dinner/bill/bill.def
"$compiler" install dinner >/dev/null 2>&1
check models-app "Each pays 13.75" sh -c 'printf "50\n4\n" | "$0" run dinner' "$compiler"
check models-app-check "0 findings" "$compiler" check dinner
check models-app-proofs "all proven" "$compiler" proofs dinner
# a word told in the story of an app, with nothing said of it
printf 'say twice 2.\n\ndef twice AMOUNT\n    AMOUNT * 2.\n\nresources\n    lib/grammar\n    lib/console\n    lib/math\n' > dinner/dinner.def
check check-story "told in the story" "$compiler" check dinner
check check-comment "has no comment over it" "$compiler" check dinner
check proofs-none "no word here says what it proves" "$compiler" proofs dinner
check index-kinds "  given value, value, gives bool" "$compiler" index --models finder
check new-next "def-phrase help" "$compiler" new helped from "$LIB"
check plan-hint "\`def-phrase plan \"...\"\` writes it as phrases" sh -c 'printf "x is 3 4 5 6.\n\nresources\n    lib/grammar\n    lib/console\n    lib/forms\n" > finder/hint.def; "$0" run finder/hint.def' "$compiler"
check plan-quiet "no comment" sh -c '"$0" plan "set total to 0. say the total" finder | grep -q "---" && echo commented || echo "no comment"' "$compiler"
check plan-none "def keep NUMBERS that are odd
    describe how you want to keep numbers that are odd" "$compiler" plan "ask for a list of numbers. keep the numbers that are odd" finder
# what no phrase says is a new word, its body what is left to describe: the draft tells so until it is
check plan-reads "has only a comment under it" sh -c '{ printf "resources\n    lib/grammar\n    lib/console\n"; "$0" plan "ask for a number. keep the numbers that are odd. say the number" finder; } > finder/drafted.def && echo 4 | "$0" run finder/drafted.def 2>&1' "$compiler"
check plan-json "ok" sh -c '"$0" plan --json "set total to 0. say the total" finder | python3 -c "import json, sys; d = json.load(sys.stdin); print(\"ok\" if [l[\"line\"] for s in d[\"steps\"] for l in s[\"lines\"]] == [\"Total is 0.\", \"Say total.\"] else d)"' "$compiler"
check plan-reads "reads" sh -c '{ printf "resources\n    lib/grammar\n    lib/console\n"; "$0" plan "ask for the height and the weight. the bmi is the weight divided by the height squared. say the bmi rounded to 1 place. if the bmi is more than 25, say too heavy. otherwise say fine" finder; } > finder/planned.def && "$0" problems finder/planned.def && echo reads' "$compiler"
# a request said as one says it: its clauses are steps, the values it gives are asked for, a remark
# stays a comment, and a step no phrase says gets a new word, its places the names so far, written under
# the program with what is left to describe as its body
check plan-request "Ask for height.
Ask for weight." "$compiler" plan "i give two inputs, one is the height and the other one is the weight, and i want you to calculate the BMI and the numbers are in SI" finder
check plan-new-word "Ask for height.
Ask for weight.
Bmi is BMI of height and weight.
Say \"The BMI is: \" bmi.

def BMI of HEIGHT and WEIGHT
        BMI is a word.
    describe how you want to calculate BMI
    --------------------------------------
" "$compiler" plan "i give two inputs, one is the height and the other one is the weight, and i want you to calculate the BMI" finder
# a value worked out that no step after uses is said: calculating it is asking to see it
check plan-says-result "Bmi is BMI of height and weight.
Say \"The BMI is: \" bmi." "$compiler" plan "i give two inputs, one is the height and the other one is the weight, and i want you to calculate the BMI. the numbers are in SI" finder
check plan-remark "the numbers are in SI
this says how the values are: it stays a comment" "$compiler" plan "ask for a number. the numbers are in SI" finder
check plan-as "Bmi is weight / height squared.
Say bmi." "$compiler" plan "the user enters the height and the weight, then calculate the bmi as the weight divided by the height squared and say it" finder
check plan-list "Say the count of numbers" "$compiler" plan "ask for a list of numbers. say the sum, the count, and the largest of them" finder
# a plan under a def's line is its body: its places are the def's, and its last value is what it gives
check plan-def "def the bmi of HEIGHT and WEIGHT
    WEIGHT / HEIGHT squared" "$compiler" plan "def the bmi of HEIGHT and WEIGHT
    the weight divided by the height squared" finder
# a program with a def whose body is still a plan, only a comment, is read without it
printf 'def the bmi of HEIGHT and WEIGHT\n    the weight divided by the height squared\n    ---\n\nsay 1.\n\nresources\n    lib/grammar\n    lib/console\n' > finder/planned.def
check plan-planned-def "WEIGHT / HEIGHT squared" "$compiler" plan "def the bmi of HEIGHT and WEIGHT
    the weight divided by the height squared" finder/planned.def
# a program is built when all of it is proven, and runs as it is: what is not shown is asked, and how many are left is said
printf 'say half of 4 by 2.\n\ndef half of N by M\n    N / M.\n\nresources\n    lib/grammar\n    lib/console\n    lib/math\n' > finder/open.def
check build-open "line 3: half of N by M
    line 4: \`N / M\` needs \`not (M = 0)\`, and nothing before it shows that
not proven: 1
a program is built when all of it is proven; \`def-phrase run finder/open.def\` runs it as it is" "$compiler" build finder/open.def finder/open
check run-open "not proven: 1, as \`def-phrase proofs finder/open.def\` shows
2" "$compiler" run finder/open.def
sed 's|^def half.*|&\n        M > 0.|' finder/open.def | sed 's|    lib/math|&\n    lib/comparison|' > finder/shut.def
check build-shut "2" sh -c '"$0" build finder/shut.def finder/shut && finder/shut' "$compiler"
# `def-phrase describe LINE`: a draft of the comment over a def, a line for each of its lines; a sign is
# said as its comment says it, the lines under one indented under it, and the last says what it gives
printf 'def twice N\n    N * 2.\n\ndef the size of N\n    if N > 9:\n        say "big".\n    otherwise:\n        say "small".\n    N - 1.\n\nsay twice the size of 3.\n\nresources\n    lib/grammar\n    lib/forms\n    lib/console\n    lib/math\n    lib/comparison\n' > finder/described.def
check describe-sign "gives N times 2
---------------" "$compiler" describe 1 finder/described.def
check describe-blocks "if N is more than 9
    say \"big\"
otherwise
    say \"small\"
gives N minus 1
-------------------" "$compiler" describe 4 finder/described.def
check describe-json "ok" sh -c '"$0" describe --json 4 finder/described.def | python3 -c "import json, sys; d = json.load(sys.stdin); print(\"ok\" if d[\"phrase\"] == \"the size of N\" and [(s[\"depth\"], s[\"line\"]) for s in d[\"steps\"]] == [(0, 5), (1, 6), (0, 5), (1, 8), (0, 9)] else d)"' "$compiler"
check describe-asked "write \`def-phrase describe [--json] LINE [PROGRAM]\`" "$compiler" describe --json finder/described.def
check describe-number "LINE is the number of the def's line" "$compiler" describe twice finder/described.def
# the sentence that `it did not work?` asks about comes before it
printf 'def share N\n    12 / N.\n    It did not work? 0.\n\nsay share 3.\n\nresources\n    lib/grammar\n    lib/forms\n    lib/console\n    lib/errors\n    lib/math\n' > finder/tried.def
check describe-tried "12 divided by N
it did not work?
    0
----------------" "$compiler" describe 1 finder/tried.def
# only the word at the line is read, so a sentence elsewhere that does not read is no matter
printf 'def share N\n    12 / N.\n\nzork the frob.\n\nresources\n    lib/grammar\n    lib/math\n' > finder/wrong.def
check describe-alone "12 divided by N" "$compiler" describe 1 finder/wrong.def
check describe-none "no word is defined at line 2 of" "$compiler" describe 2 finder/described.def
check describe-c "is not written in def-phrase: say what it does yourself" "$compiler" describe "$(grep -n '^machine A / B' "$book/math/math.def" | cut -d: -f1)" "$book/math/math.def"
# a def that gives one of a few values says them, in the order its place reaches them, with an example
printf 'say verdict for 22.\n\ndef verdict for BMI\n    finish with "underweight" when BMI < 18.5.\n    finish with "overweight" when 25 <= BMI.\n    "healthy".\n\nresources\n    lib/grammar\n    lib/forms\n    lib/console\n    lib/comparison\n' > finder/verdict.def
check describe-gives '"underweight", "healthy" or "overweight" for a BMI.
Example: verdict for 22
         → "healthy"
---------------------------------------------------' "$compiler" describe 3 finder/verdict.def
check describe-gives-runs "healthy" "$compiler" run finder/verdict.def
check help-describe "describe [--json] LINE [PROGRAM]" "$compiler" help finder
check no-command "there is no command \`def-phrase hello\`: the language def, which reads this program, has none" "$compiler" hello finder
# a def whose last line calls a def made after it gives what that def gives, not nothing too
check kinds-later "outer (int)  gives bool" "$compiler" kinds "$programs/kinds-later.def"
# a def that surely finishes on a line gives nothing of the lines below it
check kinds-finish "whole (int)  gives int" "$compiler" kinds "$programs/kinds-finish.def"
# a program that uses a chapter of an app beside it, and one that has its packages in its own folder
mkdir -p beside/parts
{ echo 'start beside.def'; from_lib grammar joined; } > beside/package.txt
printf 'def a gizmo\n    "gizmo " 1.\n\nresources\n    lib/grammar\n    lib/joined\n' > beside/parts/parts.def
printf 'say a gizmo.\n\nresources\n    lib/grammar\n    lib/console\n    near/parts\n' > finder/finder.def
printf 'near from ../beside\n' >> finder/package.txt
check beside-find "a gizmo   " "$compiler" find "a gizmo" finder
mkdir own
{ printf 'start app.def\npackages in .packages\n'; from_lib grammar console; } > own/package.txt
printf 'say "own".\n\nresources\n    lib/grammar\n    lib/console\n' > own/app.def
check own-install "fetching $LIB/console v0.1.0" "$compiler" install own
check own-check "0 findings" "$compiler" check own
# an app in folders: a file below its top sees a word there, and is read alone too
check app-below "top" "$compiler" run "$programs/app"
check app-read "from the top" "$compiler" read "$programs/app/parts/part.def"
# what a new app starts with
check new-app "Hello world!" sh -c '"$0" new app from "$1" >/dev/null 2>&1 && "$0" run app' "$compiler" "$LIB"
echo "$total answers, $failed failed"
[ $failed = 0 ]
