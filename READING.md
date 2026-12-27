# How def-phrase is read

def-phrase is a language of [def-phrase-lib](README.md): `language def`, in
[language/def.def](language/def.def), with its reader in [language/def/](language/def). This
page is the long form: how a line of def-phrase is read, and what the kernel,
[def-phrase](https://github.com/Pedram-A-Keyvani/def-phrase), does with what is read. What the words
are, and how to write them, is in def-phrase-sample's [GUIDE.md](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/GUIDE.md) and [CARD.md](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/CARD.md).

## Lines and blocks

A line is under the line above it when its indentation starts with that line's and goes on: any
number of spaces, or tabs, or a tab and then spaces. The lines under one line are indented alike:
tabs in one of them and spaces in the next is an error that names both lines.

## What a file can see

A file's lines are read with the words it defines and the words of its `resources`, the files it uses, **not**
with what those use in turn. If `shapes.def` uses `lib/math`, a program that uses `shapes` gets its
words, and still has to name `lib/math` among its own resources to write `2 * 3`. A library's lines are likewise read
with its own words, whatever the program loads. A line that wants a word from elsewhere says
which: ``cannot read this line without the resource `lib/math` ``.

The same goes for the words a file is *written* with: a file that defines words names
`lib/language`, which has `def`, `machine`, and all there is of statements and flags, like `cshared` or `[inside ...]`.

## How a line is grouped

A word says nothing about how it groups. A line is read every way its words could group it, and the
reading is the one way where each word gets what it takes, in the shape its words have:

1. A truth goes where a question is asked (`both`, `if`, `when`, a `given bool` place) or to a step,
   unless it is one word or in brackets. `+ - * /` take numbers.
2. `VALUE if QUESTION otherwise OTHER` takes whole sides, and `both`, `either` and `not` whole
   questions: `say both total > 2 and total < 9` is `say (both (total > 2) and (total < 9))`.
3. Signs and comparisons join whole phrases, `* /` before `+ -`, from the left:
   `say the count of names + 1 > 2` is `say (((the count of names) + 1) > 2)`, and `2 + 3 * 4 - 1` is `(2 + (3 * 4)) - 1`.
4. A phrase that starts with a word takes all that follows it (`say "total: " total` is
   `say ("total: " total)`, `twice 1 plus 2` is `twice (1 plus 2)`); one with places at both ends reads
   from the left (`1 plus 2 minus 3` is `(1 plus 2) minus 3`).
5. Where the kinds cannot tell, a word says what it goes inside: number-words has
   `COUNT hundred [inside thousand million billion]`, so `two thousand three hundred` is `two thousand (three hundred)`.
6. A comma closes all that came before it, as far as it can: `total / 3 rounded to 1 place` is
   `total / (3 rounded to 1 place)`, and `total / 3, rounded to 1 place` is `(total / 3), rounded to 1 place`.

Brackets and commas group a line, so no phrase has `(`, `)`, `[`, `]` or `,`. A `:` is a word
like any other. A line that still reads two ways is an error
that shows both, to be said with brackets, a comma, or a name for a part. `def-phrase read` shows each
line grouped. When a word is given what it does not take, the error shows the grouping too:

```
shop.def, line 6: `the count of ITEMS` does not take a whole number
    say the count of 2 + 1
    read as: say ((the count of 2) + 1)
```

## A question about the line before it

`it did not work?` says nothing of what `it` is: it is the line before, as far in, with all the lines under
that line. After a loop it is the loop, and after a question, the question and what ran under it.
The word (`STEP it did not work`, in [errors.def](errors/errors.def)) is a question whose one place is
`later` and comes first in its phrase, and the reader puts the line before in that place. A
library can add another such question the same way, with the kernel's `TRY` (see
[KERNEL.md](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md)). No line says it with the step in it: `say 1 / 0 it did not work?` does not read.

The line before still belongs to the word it is in: what it gives is what the word gives, when it is the
last line that has a value; a rule, `VALUE when QUESTION.`, or `finish with` ends the word. When it did not work, the lines under
the question can give the value instead:

```
def the price of THING
    the share of 12 for THING
    it did not work?
        0
```

A name that it was to set may not be set after it: set it under the question, or finish there.

## When a line cannot be read

The compiler says what is wrong with the line, and marks where. What it knows itself is how any
line is read, whatever the library:

```
total is 1
say totl + 1         totl is not set here: did you mean total?
say lenght of "a"    no word here has `lenght`: did you mean `the length of TEXT`?
say count + 1        ... set it on a line before (`count is ...`), or for `the count of ITEMS`, the resource `lib/lists`
repeat 3 times       `repeat COUNT times` runs the lines under it: indent them below this line
x is 1 y is 2        this line is two steps, `x is 1` and `y is 2`: put each on a line of its own
say 1 +              `+` needs something after it: `A + B`
say (1 + 2           a `(` without its `)`
def double A0        `def` is a language of lib/language, which this file does not use: it needs the resource `lib/language`
```

It also names an argument written in small letters (`def twice x`), a question without its `?`,
a def line with nothing under it, and a phrase two files both define.

What a library's own words mean when written another way, the library says, with a **mistake**
entry (below): the line as it is often written wrong, what it means, and why. When a line cannot
be read and is written so, the compiler reads what it means, and says it only if that reads.
def-phrase-lib's `forms` and `comparison` say these:

```
if x > 0             with no `otherwise`, the lines go under the question, with a `?`: `x > 0?`
while x < 3          a loop that runs while a question is true starts with `repeat`: `repeat while x < 3`
x = 1                `=` asks whether two values are the same; a name is set with `is`: `x is 1`
```

All of it is tried only once a line has failed, so a program that compiles is read as before.
When nothing explains it, it says no word fits the line, with the phrases closest to it.

## Two words written alike

When two files a line sees both have a word written `A + B`, and the line reads the same with
either, the compiler stops. It says whose each word is, the first line of the comment above it,
what it takes and gives or its first lines, and how to choose. A library declares how a line
chooses, as statements whose facts the compiler acts on (see [KERNEL.md](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#any-other-linefact));
def-phrase-lib's `statements` say:

```
say (2 + 5 from lib/math)     the words in the brackets take lib/math's
from lib/vectors:             the lines under it take lib/vectors'
    say A + B
prefer lib/math, lib/vectors  the lines after it at its indent take lib/math's, else lib/vectors'
say C + D

resources
    lib/language
```

`from lib/vectors` without the colon says the same. The nearest choice comes first: the brackets, then the lines a choice is over, and a `prefer`
holds until another one at its indent. A file chooses itself by its own name. It is all decided
while compiling: the C is what it would be with only the chosen word.

## Clean words

A word is either **vocabulary**, about the subject and said again and again (`the total of HAND`,
`paid AMOUNT saying MESSAGE`), or a **step** of the job, said once so that the line using it reads
like a sentence (`the dealer plays HAND from DECK`). Each is short. A word sees only what it is
given, so a step that takes many things is carrying the state of the job around: give it one table
of them, or let it do less. `def-phrase check` looks at the words in the program's own files, not
its packages', and says:

| Finding | Why |
|---|---|
| a word is not used | nothing says it, in the app or in a line run while compiling |
| a word used once takes more than 2 things | a step carrying state around |
| a phrase has more than 6 words | hard to say |
| 2 lines or more come again, in the same order | a word not written yet |

Each finding is `FILE:LINE: what`, and the exit status is 1 when there is one. Moving lines into a
word should cost the app nothing: def words are compiled for the kinds they are given, and C words
are `static inline` (with `+` written as a def-phrase word, the benchmarks stayed within 2%).

## What a resource finds

`NAME`, on a line under `resources`, brings in the file `NAME.def`, or all the files of the folder `NAME`, beside the file
that says it or at the top of its package. The top
of an app is the nearest folder with a `package.txt`, so a file in the chapter `views/` can name the chapter `server`.

`BOOK/CHAPTER` brings in a chapter of a book in the `package.txt` of the app, by the name it has there:
`lib from ADDRESS`, and `math` in a line under it, is `lib/math`. A package without chapters goes by its own name, `shapes`,
for every file at its top, and `shapes/flat` for one. A file sees only what its own `package.txt` lists, and the chapters beside its own.

- A folder gives all of its `.def` files (not the file its package starts in, which is a program).
- A name found twice is an error, as is a flag, modifier, statement or language declared twice.


## Questions answered while compiling

A C word that only asks something can say so with an `answers` line, and the compiler answers it
when it knows the kinds, leaving only the chosen part of `X if QUESTION otherwise Y` in the app:

```
machine VALUE is a number
    answers int or float
    given value, gives bool
        return VALUE.tag == DL_INT || VALUE.tag == DL_FLOAT;
```

`answers and`, `answers or` and `answers not` are for words that join or turn such questions.

`answers +` and `answers -` say that, for two whole numbers, the word is C's `+` or `-` with a
check for overflow. Where both are sure to be small, the compiler writes C's own `+` or `-` with no
check, so GCC can run a loop several bytes at a time. A number written in the line is small up to
2^61 either way; so is a name of the word's own when every line that sets it gives a number written
as text of at most 2^32 either way, itself, or itself plus or minus 1 (`count is count + 1`). From
2^32 it takes 2^61 - 2^32 steps of one to reach 2^61, more than 70 years at a billion a second.
A count over a 150 KB text in def-phrase took 2.08M instructions with the check and 1.02M without
(0.88M in C).

A library word that calls no def-phrase word costs nothing to call, and an error in it is reported at
the line that uses it.


## Lines that run while compiling

A file that asks for the kernel gets the language as a table while compiling, under the name it
chooses: the resource `lib/kernel` calls it `kernel`, `lib/kernel as self` calls it `self`, as the examples here
do. A line that starts with that name and `[` runs then.

There is no name without that resource, and each file's name is its own: a library keeps working
under its name, and does not hand it to the files that use it.

**Your own keys reach one step, like words.** A file sees what it wrote, and what the files it
uses wrote themselves, not what those borrowed. A word that runs while compiling also sees the
`self` of the line that uses it, and that wins: you can add to a library's values, or replace them,
for your own lines only. If two used files set one value differently, reading it is an error;
setting it in your file chooses.

Changes to words (`self["words"]`) and new names for entries reach the same way: the file that
makes one, and the files that use it. The library whose word it is reads its own lines as before.

| In `self` | What it is | Changing it |
|---|---|---|
| `["words"][PHRASE]` | every word: `has its name`, `language` | changes the first |
| `["modifiers"]`, `["languages"]`, `["statements"]`, `["flags"]` | the entries, by name | a new name set to an existing one is another name for it |
| `["last word"]` | the word defined last | no effect |
| `["definition"]` | in a modifier, the word being made (its argument) | changes it |
| anything else | yours: any key | kept from one run to the next |

The program's own lines are read after every definition, so a change to a word reaches lines
written above it too. A word with a place that **is its name** (`[UNIT is its name]`, resource `lib/language`) and speaks of `self` is looked up
while compiling, so the app holds only the value:

```
self["units"] is a new table
self["units"]["km"] is 1000

def[UNIT is its name] AMOUNT UNIT in meters
    AMOUNT * self["units"][UNIT]

say 5 km in meters
```

The app only multiplies by 1000: the unit was looked up while compiling.

A def-phrase word of the form `def[DEFINITION is its name] NAME DEFINITION` that speaks of `self` is also a modifier: in
front of a definition it runs while compiling, with DEFINITION the table of what is being made
(`has its name`, `reads`), and `self["last word"]` the word before:

```
def[DEFINITION is its name] alongside DEFINITION
    DEFINITION["has its name"] is self["last word"]["has its name"]
```

Brackets read and set tables while the app runs too: `prices["tea"] is 3`. What runs while
compiling is built by the same compiler, run, and kept in the cache folder.


## Words that hold lines

[forms.def](forms/forms.def) has the words where only part of a line runs, lines run again, a name is
set, or a word ends: `NAME is VALUE`, `VALUE if QUESTION otherwise OTHER`, `for each ITEM in ITEMS`,
`repeat COUNT times`, `repeat while QUESTION`, `STEP until QUESTION`, `if QUESTION ... otherwise ...`,
`RULE when QUESTION`, `RULE when QUESTION.`, `otherwise RULE.`, `MADE of each ITEM in ITEMS`,
`finish with VALUE` and `finish`. They are `machine` words with flags, not part of the kernel:
`[indented BODY]` takes the lines indented under the line, `[later QUESTION]` works QUESTION out where
the word's C uses it, `[decides QUESTION]` writes only the side that runs when the answer is known
while compiling, and `[ends]` lets the word end the word it is in. Their C is written where they are
used, so they cost what the C costs.

An indented place can be in the middle of a phrase. `if QUESTION THEN otherwise ELSE` is written

```
if the count of letters > 80
    say "long"
otherwise
    say "short"
```

with `THEN` the lines under the first line, and `ELSE` the lines under `otherwise`.

### Rules

A word that chooses is written as the rules it goes by, in order, like a page of a journal, and the last says
what is so when none above it held:

```
def the address in ASKED
    turned away with "431 Request Header Fields Too Large" saying "The request is too long." when ASKED was cut off.
    hung up when ASKED never ended.
    turned away with "405 Method Not Allowed" saying "Only GET is answered." when not ((the method of ASKED) = "GET").
    otherwise the address of ASKED.
```

A question is denied in its own words: `NAME is not known` is `not (NAME is known)`, `TEXT does not contain PART`
is `not (TEXT contains PART)`, and `the values A and B are not alike` is `not (the values A and B are alike)`. This holds for
any question with `is` or `are`, or with a verb after a place, your own too; the file needs `not`, the resource `lib/logic`.
`not` itself says how, in [logic.def](logic/logic.def): `[is → is not, VERBs → does not VERB]` on its line.

The full stop is a word of its own: `RULE when QUESTION.` ends the word when QUESTION holds, and `RULE when QUESTION`
goes on to the next line, so that several may hold, and the value said last is what the word gives. RULE is a value or
a step. It is C's `if (...) { result = ...; goto end; }`, with what the loops it is in hold let go first, and
RULE is worked out only when the question is true. `otherwise` under a rule with no full stop is refused: that
rule would be unsaid by it. `finish with VALUE` ends a word anywhere else, as under a question.

### `until it`

`until it equals zero` does the line before it again until that is so of what the line names; the lines under it
run in between. It always says `it`, so the line shows that it reaches back. `repeat until QUESTION` repeats
only the lines under it.

### `each`

`the price of each item in basket` is a list of what `the price of ITEM` gives for each. `each` goes
as far out as the phrases around it take one thing: `the sum of NUMBERS` takes a list, so
`the sum of the price of each item in basket` is one number. Where it could stop in two places, the line is
refused, and says so. `each item in basket that is cheap` keeps the items it is true of, and
`for each item in basket that is cheap` does the lines under it for those.

### Things

`a size has width and height` (`lib/things`) writes `def a size with width WIDTH and height HEIGHT`, and `def the width
of SIZE` and `def the height of SIZE`. The reader sets a part where it is named, `the width of size is 3`, and hands it to
a word that changes a name, `the width of size goes up by 1`. A thing is a table, so `lib/tables`' words read it too.
