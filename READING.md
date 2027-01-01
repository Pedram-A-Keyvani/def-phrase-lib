# How a sentence is read

The exact rules, for who wants to know why a sentence reads as it does, or writes words for others. To learn the language, read
[the guide](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/GUIDE.md); for one page, [the card](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/CARD.md).

| Part | |
|---|---|
| Reading | [sentences](#sentences), [what a file can see](#what-a-file-can-see), [how a sentence is grouped](#how-a-sentence-is-grouped), [two phrases alike](#two-phrases-alike), [when a sentence cannot be read](#when-a-sentence-cannot-be-read) |
| Words that hold sentences | [how they are made](#words-that-hold-sentences), [rules](#rules), [`until it`](#until-it), [`it did not work?`](#it-did-not-work), [`each`](#each), [`where` and the like](#where-and-the-like), [things](#things) |
| Writing words | [clean words](#clean-words), [questions answered while compiling](#questions-answered-while-compiling), [sentences that run while compiling](#sentences-that-run-while-compiling) |

def-phrase is itself a word of this library: `language def`, in [def.def](grammar/def/def.def), with its reader in
[grammar/def/](grammar/def).

## Sentences

A sentence ends with its sign, not with its line:

| Sign | What it says |
|---|---|
| `.` | the sentence ends |
| `?` or `:` | what comes after belongs to it: one sentence beside it, or those indented under it |
| `;` | or else: another [rule](#rules) comes |

- **A sign counts** when a blank or the end of the line comes after it, outside a text and outside brackets: not in `2.5`, `"a. b"` or `(ask: 1)`.
- **Lines are free.** Sentences may share a line, and one may go on in the next line, as far in as it started.
- **A capital** may start a sentence or a word: `Def area of SIZE` is `def area of SIZE`, `Say` is `say`, `Total` is `total`, and `N` is `n` where the word has no place N. A phrase that is written with one, as `Proofs:`, keeps it.
  A lone `A` is the place A where the word has one, and else the word `a`.
- **Under** is further in: the indentation starts with that of the line above and goes on. Sentences under the same one are indented alike;
  tabs in one line and spaces in the next is an error.
- **Lines, not sentences:** `def` lines, comments, the names under `resources`, and C.

A forgotten dot is an error where it is missing, when a blank line or a capital comes next, or when the two halves read as two steps.

All of this is worked out in one walk over the file, while compiling. The app is the same however its sentences are laid out.

## What a file can see

A file reads with its own words and those of its `resources`, **not** with what those use in turn. That goes for `lib/grammar`
too: a file that names `shapes` still names `lib/math` to write `2 * 3`. A sentence that needs a word from elsewhere says so:
``cannot read this sentence without the resource `lib/math` ``.

| Under `resources` | Brings in |
|---|---|
| `NAME` | the file `NAME.def` or the folder `NAME`, beside this file or in a folder above it, up to the top of the app |
| `BOOK/CHAPTER` | a chapter that `package.txt` lists: `lib/math`, with [its parts](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/PACKAGES.md#the-shape-of-an-app) |
| `PACKAGE`, `PACKAGE/FILE` | every file of a package without chapters, or one |

A word written [inside another](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#a-word-inside-a-word) is seen by
that word alone.

- The top of an app is the nearest folder with a `package.txt`.
- A folder brings in all of its `.def` files, but not the file the app starts in.
- A name found twice is an error, as is a statement or language declared twice.

## How a sentence is grouped

A word says nothing about how it groups. A sentence is read every way its words could group it, and the one where each word
gets what it takes is kept:

1. **A truth** goes where a question is asked (`both`, `if`, `when`, a `given bool` place) or to a step, unless it is one word or in
   brackets. `+ - * /` take numbers.
2. **`if ... otherwise`** takes whole sides; `both`, `either` and `not` take whole questions:
   `say both total > 2 and total < 9` is `say (both (total > 2) and (total < 9))`.
3. **Signs and comparisons** join whole phrases, `* /` before `+ -`, from the left:
   `say the count of names + 1 > 2` is `say (((the count of names) + 1) > 2)`.
4. **A phrase that starts with a word** takes all that follows it: `twice 1 plus 2` is `twice (1 plus 2)`. When the sentence reads in no way so,
   it ends at the nearest name: `the hand of player is bust` is `(the hand of player) is bust`.
5. **A phrase with places at both ends** reads from the left: `1 plus 2 minus 3` is `(1 plus 2) minus 3`.
6. **A comma** closes all before it, as far as it can: `total / 3, rounded to 1 place` is `(total / 3), rounded to 1 place`.
7. **A place that may be left out** is left out only where nothing is there for it: with `NAME is "friend" when left out` for `def hello NAME`,
   `hello "Ada"` gives NAME "Ada", and `(hello) " and more"` leaves it out.
8. **A limit of a place** says how far a phrase reaches, in place of 4 and 5. With `REST is less than 100` over the body of `def COUNT hundred REST`,
   `two hundred three thousand` is `(two hundred three) thousand`, as three thousand is too much for REST. This takes numbers known while
   compiling: those in the sentence, and what defs of one sentence make of them with `+ - * /`.
9. **A place with the name of the word before it** can be left to that word: with `with bet BET`, `with bet` gives BET your `bet`. It is so only
   where no value comes next, the name is set, and a word of the phrase or the end follows.

A sentence that still reads two ways is an error that shows both, and a name chooses: `2 pounds x pence` could be `(2 pounds x) pence`,
as `x` is known only when the program runs, so write `2 pounds rest, where rest is x pence`.

**Brackets are for formulas**, with a sign in them or beside them: `2 * (a + b)`, `√(the area of SIZE)`. Anywhere else they are an error that shows
how to say it. They and commas only group, so no phrase has `(`, `)`, `[`, `]` or `,` in it. A `:` can be a word of a phrase, said in brackets.

**A text holds values** between `{` and `}`: `"You have {chips} chips."` is its parts joined, by `lib/joined`. `{{` and `}}` are the signs themselves.

## Two phrases alike

When a sentence reads the same with a phrase of two files, the compiler stops, shows what each does, and says how to choose. The
nearest choice comes first:

1. `(2 + 5 from lib/math)`, for what is in the brackets
2. `From lib/math:`, for what is under it
3. `Prefer lib/math, lib/vectors.`, for what comes after it, as far in: lib/math's phrase, else lib/vectors'

A file chooses itself by its own name. It is all decided while compiling, and costs the app nothing. A library can declare other
ways to choose ([how](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#any-other-linefact)).

## When a sentence cannot be read

The compiler says what is wrong, and marks where:

```
Total is 1.
Say totl + 1.        totl is not set here: did you mean total?
Say lenght of "a".   no word here has `lenght`: did you mean `the length of TEXT`?
Say count + 1.       ... set it before (`count is ...`), or for `the count of ITEMS`, the resource `lib/lists`
Say 1                this sentence has no end: put a `.` after it, or a `:` when something belongs to it
x is 1 y is 2.       this sentence is two steps, `x is 1` and `y is 2`: put a `.` between them
Say 1 +.             `+` needs something after it: `A + B`
Say (1 + 2.          a `(` without its `)`
def double A0        `def` is a language of lib/grammar, which this file does not use: it needs the resource `lib/grammar`
```

It also says when a place is written in small letters (`def twice x`), a question has no `?`, or a def has nothing under it.

A library adds what its own words mean when written another way, with a [mistake](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#mistake) entry. The compiler says it only
when what it means would read:

```
If x > 0:            with no `otherwise`, what is done goes after the question, with a `?`: `x > 0?`
While x < 3:         a loop that runs while a question is true starts with `repeat`: `repeat while x < 3`
x = 1.               `=` asks whether two values are the same; a name is set with `is`: `x is 1`
```

This is all tried only after a sentence has failed.

## Words that hold sentences

`for each`, `if`, `is` and the like are words of [forms.def](forms/forms.def), made with `machine` and flags. They cost what their C
costs, as it is written where they are used.

| Flag | Says |
|---|---|
| `BODY is under it` | BODY is what is under the sentence |
| `QUESTION is worked out later` | QUESTION is worked out where the word's C uses it |
| `QUESTION decides` | when the answer is known while compiling, only that side is written |
| `ends the word` | the word may end the word it is in |
| `never goes on` | the word never comes back: nothing after it is done |

A place for sentences can be in the middle of a phrase: in `if QUESTION THEN otherwise ELSE`, `THEN` is what is under `if`, and
`ELSE` what is under `otherwise`.

### Rules

```
def the address in ASKED
    Hung up when ASKED never ended;
    turned away with "405 Method Not Allowed" saying "Only GET is answered." when not the method of ASKED = "GET";
    otherwise the address of ASKED.
```

- **The first rule that holds** is the one, and only its value or step is worked out. `otherwise` is the last.
- **At the end of a word,** rules give its value. Elsewhere each is a step: `Say "won" when bet > 0; otherwise say "lost".`
- **A rule alone,** `Say "low" when chips < 10.`, is done or not, and what comes after it is read all the same.
- **Only `finish` leaves a word early:** `Finish with 0 when CHIPS <= 0.`
- **A value is not lost:** one that a later sentence would take the place of is an error.
- **A question is denied in its own words:** `NAME is not known`, `TEXT does not contain PART`, `the values A and B are not alike`. It holds for any
  question with `is` or `are`, or with a verb after a place, your own too. The file needs `lib/logic`.

### `until it`

It does the sentence before it again until what that one names is so. It always says `it`, which shows that it reaches back.
`repeat until QUESTION` repeats only what is under it.

### `it did not work?`

It asks about the sentence before it, as far in, with all that is under that one: after a loop, the loop. That sentence still gives
the word its value. When it did not work, what is under the question can give another:

```
def the price of THING
    The share of 12 for THING. It did not work? 0.
```

A name the sentence was to set may not be set after it: set it under the question, or finish there. A library can add another such
question, with a `later` place that comes first in its phrase, and [`TRY`](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#the-c-of-a-word-that-holds-lines).

### `each`

`the price of each item in basket` is a list. `each` goes as far out as the phrases around it take one thing: `the sum of NUMBERS`
takes a list, so `the sum of the price of each item in basket` is one number. Where it could stop in two places, the sentence is
refused.

`each item in basket that is cheap` keeps the items it is true of, and `for each` before it does what is under it for those.

### `where` and the like

Each says one thing, of what is nearest before it:

| Word | Says | Example |
|---|---|---|
| `where` | what a name of the sentence is | `The part of CARD from 1 to end, where end is the length of CARD - 1.` |
| `that` | which ones | `each n in numbers that is more than 6 and that is less than 9` |
| `who` | the same, of people | `each player in players who has a blackjack` |
| `whose` | which ones, by a part | `each horse in horses whose odds is more than 5` |
| `when` | only if so | `Say "low" when chips < 10.` |
| `while` | again, as long as it is so | `Add a card to hand while the count of hand < 5.` |
| `whether` | the yes or no itself | `Low is whether chips < 10.` |

- **`where` only names.** Its value is read where the name stands, as if it was in brackets there, so it costs nothing. A name with more than one
  word of value stands once, and is not one that is set already. More come after `, and NAME is ...`.
- **`where` goes last**, after a `when`, and before the sign that ends the sentence.
- **`whose`** takes the fewest words that name a part. What is asked of each is joined by `and` or by `or`, not by both.

### Things

`A size has width and height.` writes four words: `a size with width WIDTH and height HEIGHT`, `a new size`, `the width of SIZE`
and `the height of SIZE`. `Floor is a size with:` stands for `floor is a new size`, and each sentence under it, `Width is 3.`, for
`the width of floor is 3`. A part can be set (`the width of size is 3`) and changed (`the width of size goes up by 1`). A thing is a table,
so the words of `lib/tables` read it too.

A value that has the name of its part is said once: `Player is a player with hand two cards from deck and bet and chips.` takes your
`bet` and `chips`. `def-phrase check` finds `bet bet`.

## Clean words

A word is one of two things, and short in both:

- **vocabulary**, about the subject, said again and again: `the total of HAND`
- **a step** of the job, said once, so that the sentence using it reads well: `the dealer plays HAND from DECK`

`def-phrase check` looks at the words in the program's own files, and says:

| It finds | Because |
|---|---|
| a word that is not used | nothing says it |
| a word used once that takes more than 2 things | it carries the state of the job around: give it one thing with parts, or let it do less |
| a phrase of more than 6 words | it is hard to say |
| a value said twice, `with bet bet` | [once is enough](#how-a-sentence-is-grouped) |
| 2 sentences or more that come again, in the same order | a word is missing |

Moving sentences into a word costs the app nothing, or close to it.

## Questions answered while compiling

A C word that only asks what kind a value is says so with `answers`, under its `Proofs:`. When the compiler knows the kinds, only the chosen side of
an `if` is in the app:

```
machine VALUE is a number
    given value, gives bool
        return VALUE.tag == DL_INT || VALUE.tag == DL_FLOAT;
    Proofs:
    Answers int or float.
```

- `Answers and.`, `Answers or.` and `Answers not.` are for words that join or turn such questions.
- `Answers +.` and `Answers -.` say that the word is C's `+` or `-` with a check for overflow. The check is left out where both
  numbers are sure to be small, as in a count that goes up by one, so GCC can run the loop several items at a time.

## Sentences that run while compiling

With the resource `lib/kernel as self`, a sentence that starts with `self[` runs while compiling, and reads or changes what the
compiler knows:

| In `self` | What it is | Changing it |
|---|---|---|
| `["words"][PHRASE]` | every word: `has its name`, `language`, `is seen`, `is here`, and the facts libraries keep | changes the first |
| `["languages"]`, `["statements"]`, `["flags"]` | the entries, by name (a flag is a statement about a word) | a new name set to an existing one is another name for it |
| `"last word"` | the word defined last | no effect |
| `"definition"` | in a def written before a definition, the word being made (its argument) | changes it |
| anything else | yours: any key | kept from one run to the next |

For example, units that are looked up while compiling, so that the app only multiplies by 1000:

```
Say 5 km in meters.

self["units"] is a new table.
self["units"]["km"] is 1000.

def AMOUNT UNIT in meters
        UNIT is taken as written.
    AMOUNT * self["units"][UNIT].
```

- **The name is the file's own:** `lib/kernel` alone calls it `kernel`, and files that use this one do not get it.
- **Keys reach one step, like words.** A file sees its own, and those that the files it uses wrote themselves. Where two of those
  differ, reading the key is an error until the file sets its own.
- **The sentence that uses a word wins:** its own keys come before the word's, so you can add to a library's values, or replace them,
  for your sentences only.
- **A change to a word** reaches what is above it too, as the program's sentences are read after every definition.

A def like `def NAME DEFINITION`, with `DEFINITION is taken as written`, that speaks of `self`, may be written before a definition: it runs then,
with DEFINITION the table of what is being made.

```
def alongside DEFINITION
        DEFINITION is taken as written.
    DEFINITION["has its name"] is self["last word"]["has its name"].
```
