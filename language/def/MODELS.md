# Writing def-phrase

def-phrase is a language whose words are phrases of plain English. It is not in your training data.
The page before this one, the kernel's, says how every language of def-phrase reads: `resources`, the words
that declare entries, the facts of a word, and how a word becomes C. This page says how a program is
written in the language `def`. Read both, then write only with the phrases listed under **Phrases**,
exactly as they are written there. A place in CAPITALS takes a value. Nothing from another language
reads: there are no semicolons, braces, `let`, `set`, `x = ...`, `print(...)`, `sqrt(x)`, `x ^ 2`,
`point.x`, `{x: 1}`, `//` or `#` comments, `return` or `import`, and texts are not joined with `+`.

## Code like a story

A program is a story of how a job is done, told in order. Write what happens, one thing a line, as
a person would tell it; not how a machine does it.

- Say what a thing is before using it: `bmi is body mass index of weight and height`.
- A part with a name of its own, like dealing a hand, is a new word, so the lines that use it stay
  the story and its details are told once, elsewhere.
- What may turn out one way or another is a question after it, `total > 21?`, with what happens
  then under it.
- Trouble is a part of the story too. It is not planned for inside a line; the next line tells it:

```
notes is the text of file "notes.txt"
it did not work?
    say "I have no notes yet, because " the reason
    notes is ""
```

`it` is the whole line before, with the lines under it: after a loop, the loop. A word that cannot
go on says `give up because "there is nobody to share with" when people = 0`. When no line asks, the
program stops there and says why. What was done before the trouble stays done. There is no `try`,
`catch` or `throw`.

## A program

An app is a folder: the file it starts in is the story, with no `def` in it, and its words are in
chapters, a folder for each subject.

```text
dinner/
    package.txt        start dinner.def, and the chapters of the library it uses
    dinner.def         the story
    bill/
        bill.def       the words of a bill
```

The story, `dinner.def`:

```
What each person pays for a dinner, with a tip of 10 percent.
=============================================================

ask for bill
until it is at least 0
    say "A bill is 0 or more."

ask for people
until it is at least 1
    say "Somebody has to pay."

say "Each pays " the share of bill for people

resources
    lib/language
    lib/console
    lib/forms
    lib/comparison
    lib/joined
    bill
```

The chapter, `bill/bill.def`:

```
The words of a bill: its tip, and what each one pays.
=====================================================

BILL with a tip of 10 percent added, in the money of BILL.
Example: 50 with its tip
         → 55
----------------------------------------------------------
def BILL with its tip
        BILL is at least 0
    BILL + BILL / 10
    Proofs:
    the result is at least 0

What each of PEOPLE pays of BILL, with its tip.
Example: the share of 50 for 4
         → 13.75
-----------------------------------------------
def the share of BILL for PEOPLE
        BILL is at least 0
        PEOPLE is at least 1
    (BILL with its tip) / PEOPLE
    Proofs:
    the result is at least 0

resources
    lib/language
    lib/comparison
    lib/math
```

**A program is finished when it has all of these**, not when it runs:

1. **Chapters.** The story has no `def`. Each word is in the chapter of its subject, and the story names the
   chapter under `resources`: `bill`. A chapter has its own `resources`.
2. **Comments.** At the top of each file, what it is, with `===` under it. Over each `def`, one sentence
   and an `Example:`, with `---` under them.
3. **Needs and proofs.** A word that does not work for every value says so: a need over its body
   (`BILL is at least 0`). Whoever uses it shows it: `until it is at least 0` after asking, or a rule before the line. What always holds of what it gives goes under
   `Proofs:`. Look for one in each word that works out a number or chooses. A line that `def-phrase proofs`
   cannot show is taken out, and said to the person; never write one that says nothing.
4. **Small words.** A word does one thing. One that finds, chooses and says is three.
5. **The checks.** `def-phrase check` has 0 findings, `def-phrase proofs` says `all proven`, and each
   `Example:` gives what it says.

How the lines are written:

- A file ends with `resources`, the files it uses, a name on each line under it, `lib/language`
  first. A phrase needs the resource it is listed under.
- `ask for NAME` asks the user for a value and names it; a number typed is a number. A thing of
  several numbers, like a point, is asked for a number at a time: `ask for x1`, `ask for y1`. `say VALUE`
  writes a line. `"TEXT" VALUE` is one text, so `say "Your BMI is: " bmi` needs the resource `lib/joined` and a
  space at the end of the text.
- `NAME is VALUE` (resource `lib/forms`) names a value, and names it again later. A name is its
  exact non-whitespace spelling and may include punctuation, as in `a+b`, `a/b`, or `a!~;b`.
  `a+b` is one name, never addition; write `a + b` for addition.
- The program's lines run from the top. A line says one thing.

## Values and their kinds

Every value is of a kind, and each phrase under **Phrases** says the kinds it is given and gives:
`given int, int, gives bool` is a phrase of two places, each a whole number, that gives true or false.
No kind is written in a program: the compiler works out each from the values, and a new word's
from how it is used.

| Kind | Is | Written |
|---|---|---|
| `int` | a whole number | `3`, `-2` |
| `float` | a number with a point; dividing whole numbers gives one (`7 / 2` is 3.5) | `2.5` |
| `bool` | true or false: what a question gives | `true`, `false`, `A > B` |
| `text` | letters | `"Ann"` |
| `list` | items in order, counted from 1 | `[3, 9, 2]`; the second item of a list xs is `item 2 of xs` (resource `lib/lists`) |
| `table` | values under names, the parts of one thing | `a size with width 3 and height 2`, once `a size has width and height` says so (resource `lib/things`); a part `the width of SIZE` |
| `range` | whole numbers from one to another | `numbers from 1 to 10`, gone through with `for each` |
| `nothing` | no value: what a word that only does something gives, like `say` | |
| `value` | any of these | |

Take the phrase whose kinds fit the values it is given: `the length of TEXT` for a text, `the count of ITEMS`
for a list. A value of several parts is one table, not a name of several words. `def-phrase kinds
FILE` says the kinds the compiler worked out for each name and each new word, as
`area of (int) and (int) gives int`: a check that a word takes and gives what you meant.

## A new word

When no phrase works out what the program needs, write a new word for it, in the chapter of its subject:

- `def PHRASE` and its body indented four spaces under it. Its places are words in CAPITALS; in the
  body they are what the word was given, and lower-case names are the body's own.
- The value of the body's last line is what the word gives. A word that chooses is told as rules,
  `VALUE when QUESTION.` and at the end `otherwise VALUE.`: the full stop ends the word there. Without it
  the next line is read too.

```
What a person of AGE is called.
Example: age group of 15
         → "teenager"
-------------------------------
def age group of AGE
    "child" when AGE < 13.
    "teenager" when AGE < 20.
    otherwise "adult".
```
- A line of a new word is `def` and its phrase, nothing between them. Every place is used in the body.
- What is said of the word goes right under its line, eight spaces in, over the body: a flag (`BMI is a word`, for a word
  in capitals that is not a place), or a question that whoever uses the word shows first (`REST is less than 100`).
- What always holds once it ends goes last, under `Proofs:`, a question a line (`the result is at least 0`).
  `def-phrase proofs FILE` says what is not shown, and a program is built only when all is. A question or a rule before
  the line shows it: `0 when PEOPLE = 0.`
  The BMI below has a flag only:

```
The body mass index for a WEIGHT in kilograms and a HEIGHT in meters.
Example: the BMI of 70 and 1.75
         → 22.857142857142858
---------------------------------------------------------------------
def the BMI of WEIGHT and HEIGHT
        BMI is a word
    WEIGHT / HEIGHT²
```
- One meaning has one phrase: `the largest of NUMBERS`, and no `biggest of` beside it. A phrase that
  names a value starts with `the` or `a`. Other words a person may ask for it with go in its comment,
  where `find` reads them.

```
A list with no items in it yet, as [] is.
Example: an empty list
         → []
-----------------------------------------
def an empty list
    []
```
- Put a word between two places: `distance from A to B`, not `distance A B`.
- Over it, a comment: one sentence saying what it gives, with the units of its values; then `Example:`
  with values in its places, and under it `         → ` and the value it gives; then a line of `---`
  as long as the longest line of the comment. The example is run.
- A word can use other new words, and a body can use questions and loops, so a new word can work out
  anything that is not listed, with `repeat COUNT times` and names the body sets again. Look for a
  listed phrase first: `the square root of NUMBER`, `NUMBER to the power of POWER` and `NUMBER squared`
  are in `lib/math`.
- A thing of several parts is said in one line, `a THING has PART and PART` (resource `lib/things`). It gives
  `a size with width W and height H`, which makes one, and `the width of SIZE` for each part, which also
  sets it: `the width of size is 4`, `the width of size goes up by 1`. The parts are joined with `and`, and
  a value of more than one word goes in brackets:

```
The size of a floor, in meters.
-------------------------------
a size has width and height

The area of SIZE, in square meters.
Example: area of (a size with width 3 and height 2)
         → 6
---------------------------------------------------
def area of SIZE
    the width of SIZE * the height of SIZE
```
- A word can name what it gives: the flag `NAME is set` makes NAME the
  name of a variable, which gets what the word gives. With `def keep VALUE as
  NAME` and the body `VALUE`, `keep 3 as count` names 3 `count`, as `count is 3` does.

- A formula is written as in mathematics, with `× ÷ √ ∛ ∑ π ≤ ≥ ≠ ∈ ∉`, `n!`, `|x|`,
  `⌊x⌋`, `⌈x⌉`, `x²`, `x³`, and `xⁿ` for the power of the name `n` (resource `lib/formulas`, and `lib/math` for
  `+ -`); any other power is said in words, `2 to the power of 10`. Names and places take subscripts: `(A₁ + A₂)² ÷ 2`, `√B`, `n ≠ 0`.
- A sign right beside a place, like `²` in `def NUMBER²`, is part of the phrase; with the flag `ⁿ is N`, `ⁿ` is the
  place N, and a line says it with the name `n`: `def NUMBERⁿ` reads `xⁿ`. A name may have any
  sign in it: `x² is 3`. Where `x` is a name too, `x²` in a line can mean
  either, and is an error until the line says which: `(x² from lib/formulas)` is x squared, and `(x² from FILE)`, with
  this file's own name, is the name. Better, call the name something else.

## Lines that hold lines

| Line | Says |
|---|---|
| `QUESTION?` | the lines indented under it run when it holds: `total > 21?` |
| `if QUESTION`, lines, `otherwise`, lines | the lines under `if` when it holds, else those under `otherwise` |
| `VALUE if QUESTION otherwise OTHER` | one of two values |
| `VALUE when QUESTION.` | a rule: when it holds, the word gives VALUE and ends there; a step is said the same way, `say "none" when N = 0.` |
| `A is not known`, `TEXT does not contain PART` | a question denied in its own words, for any question with `is`, `are`, or a verb after its first place (`HAND beats OTHER`: `HAND does not beat OTHER`); it is `not` of the question, resource `lib/logic`, where `not` says how |
| `otherwise VALUE.` | the last of some rules |
| `STEP when QUESTION` | with no full stop, the next line is read all the same |
| `for each ITEM in ITEMS` | the lines indented under it, for each item |
| `repeat COUNT times`, `repeat while QUESTION`, `repeat until QUESTION` | the lines indented under it, again and again |
| `until it QUESTION` | does the line before it again, until what that line names is so; lines indented under it run in between |
| `SAID of each ITEM in ITEMS` | a list of what is said of each: `the price of each item in basket`; `each item in basket that is cheap` keeps some |
| `NAME goes up by AMOUNT` | a number changes; `goes down by` too (resource `lib/math`) |
| `it did not work?` | the lines indented under it run when the line before it could not be done; `the reason` says why |
| `give up because MESSAGE` | stops, and says the message, unless a line asks `it did not work?` |

## How a line is grouped

Words say nothing about grouping: a line is read the one way where every word gets what it takes.

- `* / × ÷` join before `+ -`, from the left: `a + b × c` is `a + (b × c)`. A power (`²`, `ⁿ`),
  `!`, `√`, `∛` and `∑` take the value next to them: `√a + b²` is `(√a) + (b²)`.
- A phrase that starts with a word takes all that follows: `say "x: " x` is `say ("x: " x)`;
  `half of n squared` is `half of (n squared)`.
- A comma closes all before it: `w / h squared, rounded to 1 place`.
- When unsure, use parentheses: `(x2 - x1) squared + (y2 - y1) squared`.

## Comments

A comment is plain English lines with a line of `---` under them; there is no `#` or `//` before
them. The compiler never reads a comment, so its words are not words of the program: nothing in a
comment is defined, set or used. There are three places for one:

- At the top, what the file is, with a line of `===` under it.
- Just over a `def`, what the word gives, as in **A new word**:

```
The price of COUNT things of PRICE each, with the tax of RATE percent.
Example: cost of 3 at 10 with 20 percent tax
         → 36
----------------------------------------------------------------------
def cost of COUNT at PRICE with RATE percent tax
    COUNT * PRICE * (1 + RATE / 100)
```

- Where a line is needed that no listed phrase says and no new word you can write works out: a
  comment saying what that line should do, in place of the line and of the lines that need its value,
  with an empty line over it (a comment's lines go back to one). Do not make up a word, a flag or a
  name for it: a person writes it later. A program need not be whole: write what you can.

```
The day of the week of the date, from its day, month and year.
--------------------------------------------------------------
```

A comment is on lines of its own, never at the end of a line, and nowhere else.

## Requests, and what is written for them

Each request below is said as a person says it, and the program under it is what is written for it:
what is asked for, what is worked out, and what is said. Each is a single file, with no app around it, so its
words are over its lines. In an app they go in a chapter, as in **A program**.

Request: i give my height and my weight, and i want to know my BMI

```def
The body mass index of a person of WEIGHT kilograms and HEIGHT meters.
Example: body mass index of 70 and 1.75
         → 22.857142857142858
----------------------------------------------------------------------
def body mass index of WEIGHT and HEIGHT
    WEIGHT / HEIGHT squared

ask for height
ask for weight
bmi is body mass index of weight and height
say "Your BMI is: " bmi

resources
    lib/language
    lib/console
    lib/math
    lib/forms
    lib/joined
```

Request: let me type numbers until i type 0, then tell me how many there were, their average and the largest

```def
numbers is []
ask for number
until it equals zero
    add number to numbers
say "You gave " (the count of numbers) " numbers."
say "Their average is " the average of numbers
say "The largest is " the largest of numbers

resources
    lib/language
    lib/console
    lib/forms
    lib/lists
    lib/comparison
    lib/number-words
    lib/joined
```

Request: i have a basket with tea for 3 and jam for 5, tell me what is over 4 and what it all costs

```def
an item has name and price

True if ITEM costs more than PRICE.
Example: (an item with name "jam" and price 5) is over 4
         → True
--------------------------------------------------------
def ITEM is over PRICE
    the price of ITEM > PRICE

basket is [an item with name "tea" and price 3, an item with name "jam" and price 5]
for each item in basket that is over 4
    say the name of item " costs " the price of item
say "Together: " the sum of the price of each item in basket

resources
    lib/language
    lib/things
    lib/console
    lib/forms
    lib/lists
    lib/comparison
    lib/joined
```

Request: ask me for my age and tell me if i am a child, a teenager or an adult

```def
What a person of AGE is called.
Example: age group of 15
         → "teenager"
-------------------------------
def age group of AGE
    "child" when AGE < 13.
    "teenager" when AGE < 20.
    otherwise "adult".

ask for age
until it is between 0 and 130
    say "An age is a number from 0 to 130."
say "You are: " age group of age

resources
    lib/language
    lib/console
    lib/forms
    lib/comparison
    lib/joined
```
