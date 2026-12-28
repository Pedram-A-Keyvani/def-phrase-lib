# How a line is read

The exact rules, for who wants to know why a line reads as it does, or writes words for others. To learn the language, read
[the guide](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/GUIDE.md); for one page, [the card](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/CARD.md).

| Part | |
|---|---|
| Reading | [lines](#lines-and-blocks), [what a file can see](#what-a-file-can-see), [how a line is grouped](#how-a-line-is-grouped), [two phrases alike](#two-phrases-alike), [when a line cannot be read](#when-a-line-cannot-be-read) |
| Words that hold lines | [how they are made](#words-that-hold-lines), [rules](#rules), [`until it`](#until-it), [`it did not work?`](#it-did-not-work), [`each`](#each), [things](#things) |
| Writing words | [clean words](#clean-words), [questions answered while compiling](#questions-answered-while-compiling), [lines that run while compiling](#lines-that-run-while-compiling) |

def-phrase is itself a word of this library: `language def`, in [def.def](language/def.def), with its reader in
[language/def/](language/def).

## Lines and blocks

A line is under another when its indentation starts with that line's and goes on. Lines under the same line are indented alike:
tabs in one and spaces in the next is an error.

## What a file can see

A file reads with its own words and those of its `resources`, **not** with what those use in turn. That goes for `lib/language`
too: a file that names `shapes` still names `lib/math` to write `2 * 3`. A line that needs a word from elsewhere says so:
``cannot read this line without the resource `lib/math` ``.

| Under `resources` | Brings in |
|---|---|
| `NAME` | the file `NAME.def` or the folder `NAME`, beside this file or at the top of the app |
| `BOOK/CHAPTER` | a chapter that `package.txt` lists: `lib/math` |
| `PACKAGE`, `PACKAGE/FILE` | every file of a package without chapters, or one |

- The top of an app is the nearest folder with a `package.txt`.
- A folder brings in all of its `.def` files, but not the file the app starts in.
- A name found twice is an error, as is a statement or language declared twice.

## How a line is grouped

A word says nothing about how it groups. A line is read every way its words could group it, and the one where each word
gets what it takes is kept:

1. **A truth** goes where a question is asked (`both`, `if`, `when`, a `given bool` place) or to a step, unless it is one word or in
   brackets. `+ - * /` take numbers.
2. **`if ... otherwise`** takes whole sides; `both`, `either` and `not` take whole questions:
   `say both total > 2 and total < 9` is `say (both (total > 2) and (total < 9))`.
3. **Signs and comparisons** join whole phrases, `* /` before `+ -`, from the left:
   `say the count of names + 1 > 2` is `say (((the count of names) + 1) > 2)`.
4. **A phrase that starts with a word** takes all that follows it: `twice 1 plus 2` is `twice (1 plus 2)`.
5. **A phrase with places at both ends** reads from the left: `1 plus 2 minus 3` is `(1 plus 2) minus 3`.
6. **A comma** closes all before it, as far as it can: `total / 3, rounded to 1 place` is `(total / 3), rounded to 1 place`.
7. **A place that may be left out** is left out only where nothing is there for it: with `NAME is "friend" when left out` for `def hello NAME`,
   `hello "Ada"` gives NAME "Ada", and `(hello) " and more"` leaves it out.
8. **A limit of a place** says how far a phrase reaches, in place of 4 and 5. With `REST is less than 100` under `Needs:` of `def COUNT hundred REST`,
   `two hundred three thousand` is `(two hundred three) thousand`, as three thousand is too much for REST. This takes numbers known while
   compiling: those in the line, and what defs of one line make of them with `+ - * /`.

A line that still reads two ways is an error that shows both, and brackets choose: `2 pounds x pence` could be `(2 pounds x) pence`,
as `x` is known only when the program runs, so write `2 pounds (x pence)`. Brackets and commas only group, so no phrase has `(`, `)`, `[`, `]` or
`,` in it. A `:` is a word like any other.

## Two phrases alike

When a line reads the same with a phrase of two files, the compiler stops, shows what each does, and says how to choose. The
nearest choice comes first:

1. `(2 + 5 from lib/math)`, for what is in the brackets
2. `from lib/math:`, for the lines under it; without the colon it is the same
3. `prefer lib/math, lib/vectors`, for the lines after it at its indent: lib/math's phrase, else lib/vectors'

A file chooses itself by its own name. It is all decided while compiling, and costs the app nothing. A library can declare other
ways to choose ([how](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#any-other-linefact)).

## When a line cannot be read

The compiler says what is wrong, and marks where:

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

It also says when a place is written in small letters (`def twice x`), a question has no `?`, or a def has nothing under it.

A library adds what its own words mean when written another way, with a [mistake](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#mistake) entry. The compiler says it only
when what it means would read:

```
if x > 0             with no `otherwise`, the lines go under the question, with a `?`: `x > 0?`
while x < 3          a loop that runs while a question is true starts with `repeat`: `repeat while x < 3`
x = 1                `=` asks whether two values are the same; a name is set with `is`: `x is 1`
```

This is all tried only after a line has failed.

## Words that hold lines

`for each`, `if`, `is` and the like are words of [forms.def](forms/forms.def), made with `machine` and flags. They cost what their C
costs, as it is written where they are used.

| Flag | Says |
|---|---|
| `[BODY is under it]` | BODY is the lines indented under the line |
| `[QUESTION is worked out later]` | QUESTION is worked out where the word's C uses it |
| `[QUESTION decides]` | when the answer is known while compiling, only that side is written |
| `[ends the word]` | the word may end the word it is in |
| `[never goes on]` | the word never comes back: no line after it runs |

A place for lines can be in the middle of a phrase: in `if QUESTION THEN otherwise ELSE`, `THEN` is the lines under the first line, and
`ELSE` those under `otherwise`.

### Rules

```
def the address in ASKED
    hung up when ASKED never ended.
    turned away with "405 Method Not Allowed" saying "Only GET is answered." when not ((the method of ASKED) = "GET").
    otherwise the address of ASKED.
```

- **`RULE when QUESTION.`** ends the word when QUESTION holds. RULE is a value or a step, worked out only then.
- **Without the full stop** the next line is read too. Several may hold, and the value said last is what the word gives. An
  `otherwise` under such a rule is refused, as it would unsay it.
- **A question is denied in its own words:** `NAME is not known`, `TEXT does not contain PART`, `the values A and B are not alike`. It holds for any
  question with `is` or `are`, or with a verb after a place, your own too. The file needs `lib/logic`.

### `until it`

It does the line before it again until what that line names is so. It always says `it`, so that the line shows it reaches back.
`repeat until QUESTION` repeats only the lines under it.

### `it did not work?`

It asks about the line before it, as far in, with all the lines under that line: after a loop, the loop. That line still gives
the word its value. When it did not work, the lines under the question can give another:

```
def the price of THING
    the share of 12 for THING
    it did not work?
        0
```

A name the line was to set may not be set after it: set it under the question, or finish there. A library can add another such
question, with a `later` place that comes first in its phrase, and [`TRY`](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#the-c-of-a-word-that-holds-lines).

### `each`

`the price of each item in basket` is a list. `each` goes as far out as the phrases around it take one thing: `the sum of NUMBERS`
takes a list, so `the sum of the price of each item in basket` is one number. Where it could stop in two places, the line is
refused.

`each item in basket that is cheap` keeps the items it is true of, and `for each` before it does the lines under it for those.

### Things

`a size has width and height` writes three words: `a size with width WIDTH and height HEIGHT`, `the width of SIZE` and
`the height of SIZE`. A part can be set (`the width of size is 3`) and changed (`the width of size goes up by 1`). A thing is a table,
so the words of `lib/tables` read it too.

## Clean words

A word is one of two things, and short in both:

- **vocabulary**, about the subject, said again and again: `the total of HAND`
- **a step** of the job, said once, so that the line using it reads like a sentence: `the dealer plays HAND from DECK`

`def-phrase check` looks at the words in the program's own files, and says:

| It finds | Because |
|---|---|
| a word that is not used | nothing says it |
| a word used once that takes more than 2 things | it carries the state of the job around: give it one thing with parts, or let it do less |
| a phrase of more than 6 words | it is hard to say |
| 2 lines or more that come again, in the same order | a word is missing |

Moving lines into a word costs the app nothing, or close to it.

## Questions answered while compiling

A C word that only asks what kind a value is says so with `answers`. When the compiler knows the kinds, only the chosen side of
an `if` is in the app:

```
machine VALUE is a number
    answers int or float
    given value, gives bool
        return VALUE.tag == DL_INT || VALUE.tag == DL_FLOAT;
```

- `answers and`, `answers or` and `answers not` are for words that join or turn such questions.
- `answers +` and `answers -` say that the word is C's `+` or `-` with a check for overflow. The check is left out where both
  numbers are sure to be small, as in a count that goes up by one, so GCC can run the loop several items at a time.

## Lines that run while compiling

With the resource `lib/kernel as self`, a line that starts with `self[` runs while compiling, and reads or changes what the
compiler knows:

| In `self` | What it is | Changing it |
|---|---|---|
| `["words"][PHRASE]` | every word: `has its name`, `language` | changes the first |
| `["languages"]`, `["statements"]`, `["flags"]` | the entries, by name (a flag is a statement about a word) | a new name set to an existing one is another name for it |
| `["last word"]` | the word defined last | no effect |
| `["definition"]` | in a def written before a definition, the word being made (its argument) | changes it |
| anything else | yours: any key | kept from one run to the next |

For example, units that are looked up while compiling, so that the app only multiplies by 1000:

```
self["units"] is a new table
self["units"]["km"] is 1000

def AMOUNT UNIT in meters
    Phrase:
    UNIT is taken as written
    Body:
    AMOUNT * self["units"][UNIT]

say 5 km in meters
```

- **The name is the file's own:** `lib/kernel` alone calls it `kernel`, and files that use this one do not get it.
- **Keys reach one step, like words.** A file sees its own, and those that the files it uses wrote themselves. Where two of those
  differ, reading the key is an error until the file sets its own.
- **The line that uses a word wins:** its own keys come before the word's, so you can add to a library's values, or replace them,
  for your lines only.
- **A change to a word** reaches the lines above it too, as the program's lines are read after every definition.

A def like `def NAME DEFINITION`, with `DEFINITION is taken as written`, that speaks of `self`, may be written before a definition: it runs then,
with DEFINITION the table of what is being made.

```
def alongside DEFINITION
    Phrase:
    DEFINITION is taken as written
    Body:
    DEFINITION["has its name"] is self["last word"]["has its name"]
```
