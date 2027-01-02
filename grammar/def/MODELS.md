# Writing def-phrase

def-phrase is a language whose words are phrases of plain English. It is not in your training data.
This page says how a program and a word are written. Read it, then write only with the phrases listed under **Phrases**,
exactly as they are written there. (To add a flag, a statement, a language or a word in C, `def-phrase index --kernel` is the page.) A place in CAPITALS takes a value. Nothing from another language
reads: there are no braces, `let`, `set`, `x = ...`, `print(...)`, `sqrt(x)`, `x ^ 2`,
`point.x`, `{x: 1}`, `//` or `#` comments, `return` or `import`, and texts are not joined with `+`.

## Code like a story

A program is a story of how a job is done, told in order, in sentences. Write what happens, as a person would tell it; not how a
machine does it.

**How a sentence is written:**

- It starts with a capital and ends with a dot: `Total is 0.` The end of a line ends nothing. Sentences that belong together may
  share a line, and a long one may go on in the next line, no further in.
- `?` or `:` opens what belongs to a sentence: one sentence beside it, `Total > 21? Say "Too many.".`, or several under it, four
  spaces in.
- `;` means "or else", between rules: `"child" when AGE < 13; "teenager" when AGE < 20; otherwise "adult".` The first that holds
  is the one, and `otherwise` is the last.
- Inside a sentence, everything is as each phrase is listed: a name keeps its small letters, `Say total.`
- A value with the name of the word before it is said once: for `a size with width WIDTH and height HEIGHT`, write
  `a size with width and height 2` when `width` is set, not `width width`.
- `def` lines, comments and the names under `resources` are no sentences: they have no dot.

**How a story is told:**

- Say what a thing is before using it: `Bmi is body mass index of weight and height.`
- A part with a name of its own, like dealing a hand, is a new word, so the lines that use it stay
  the story and its details are told once, elsewhere.
- What may turn out one way or another is a question after it, `total > 21?`, with what happens
  then beside or under it.
- Trouble is a part of the story too. It is not planned for inside a sentence; the next one tells it:

```
Notes is the text of file "notes.txt".
It did not work?
    Say "I have no notes yet, because " the reason.
    Notes is "".
```

`it` is the whole sentence before, with what is under it: after a loop, the loop. A word that cannot
go on says `No people? Give up because "there is nobody to share with".` When no sentence asks, the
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

A file on its own may have words too: what happens comes first, at the top, and the words under it.

The story, `dinner.def`:

```
What each person pays for a dinner, with a tip of 10 percent.
=============================================================

Ask for bill.
Until it is at least 0:
    Say "A bill is 0 or more.".

Ask for people.
Until it is at least 1:
    Say "Somebody has to pay.".

Say "Each pays " the share of bill for people.

resources
    lib/grammar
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
        BILL is at least 0.
    BILL + BILL / 10.
    Proofs:
    The result is at least 0.

What each of PEOPLE pays of BILL, with its tip.
Example: the share of 50 for 4
         → 13.75
-----------------------------------------------
def the share of BILL for PEOPLE
        BILL is at least 0.
        PEOPLE is at least 1.
    (BILL with its tip) / PEOPLE.
    Proofs:
    The result is at least 0.

resources
    lib/grammar
    lib/comparison
    lib/math
```

**A program is finished when it has all of these**, not when it runs:

1. **Chapters.** The story has no `def`. Each word is in the chapter of its subject, and the story names the
   chapter under `resources`: `bill`. A chapter has its own `resources`.
2. **Comments.** At the top of each file, what it is, with `===` under it. Over each `def`, one sentence
   and an `Example:`, with `---` under them.
3. **Needs and proofs.** A word that does not work for every value says so: a need over its body
   (`BILL is at least 0.`). Whoever uses it shows it: `Until it is at least 0:` after asking, or a rule before. What always holds of what it gives goes under
   `Proofs:`. Look for one in each word that works out a number or chooses. A line that `def-phrase proofs`
   cannot show is taken out, and said to the person; never write one that says nothing.
4. **Small words.** A word does one thing. One that finds, chooses and says is three.
5. **The checks.** `def-phrase check` has 0 findings, `def-phrase proofs` says `all proven`, and each
   `Example:` gives what it says.

How the sentences are written:

- A file ends with `resources`, the files it uses, a name on each line under it, `lib/grammar`
  first. A phrase needs the resource it is listed under.
- `ask for NAME` asks the user for a value and names it; a number typed is a number. A thing of
  several numbers, like a point, is asked for a number at a time: `ask for x1`, `ask for y1`. `say VALUE`
  writes a line. `"TEXT" VALUE` is one text, so `say "Your BMI is: " bmi` needs the resource `lib/joined` and a
  space at the end of the text.
- `NAME is VALUE` (resource `lib/forms`) names a value, and names it again later. A name is its
  exact non-whitespace spelling and may include punctuation, as in `a+b`, `a/b`, or `a!~;b`.
  `a+b` is one name, never addition; write `a + b` for addition.
- The program starts at the top of its file, and its words come under it. A sentence says one thing.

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
- The value of the body's last sentence is what the word gives. A word that chooses says rules last, with `;` between them.
- **To do something, ask first; to choose a value, say the value first**: `No people? Give up because "nobody came".`, but `"child" when AGE < 13`.
- Only `finish` leaves a word before its end: `Finish with 0 when CHIPS <= 0.` A value that a later one would take the place of is
  an error.

```
What a person of AGE is called.
Example: age group of 15
         → "teenager"
-------------------------------
def age group of AGE
    "child" when AGE < 13;
    "teenager" when AGE < 20;
    otherwise "adult".
```
- A line of a new word is `def` and its phrase, nothing between them. Every place is used in the body.
- What is said of the word goes right under its line, eight spaces in, over the body: a flag (`BMI is a word.`, for a word
  in capitals that is not a place), or a question that whoever uses the word shows first (`REST is less than 100.`).
- What always holds once it ends goes last, under `Proofs:`, a sentence each (`The result is at least 0.`).
  `def-phrase proofs FILE` says what is not shown, and a program is built only when all is. A question or a rule before
  the sentence shows it: `Finish with 0 when PEOPLE = 0.`
  The BMI below has a flag only:

```
The body mass index for a WEIGHT in kilograms and a HEIGHT in meters.
Example: the BMI of 70 and 1.75
         → 22.857142857142858
---------------------------------------------------------------------
def the BMI of WEIGHT and HEIGHT
        BMI is a word.
    WEIGHT / HEIGHT².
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
    [].
```
- A text of several lines, or a step that only one word needs, may be a word inside that word, four spaces in. Only that word says it,
  and it has that word's places, except in a `machine`. It needs no comment of its own:

```
What NAME is sent about EVENT.
------------------------------
def invite NAME to EVENT
    template the letter
        Dear NAME,
          come to EVENT!
    Say the letter.
```
- Put a word between two places: `distance from A to B`, not `distance A B`.
- Over it, a comment: one sentence saying what it gives, with the units of its values; then `Example:`
  with values in its places, and under it `         → ` and the value it gives; then a line of `---`
  as long as the longest line of the comment. The example is run.
- A word can use other new words, and a body can use questions and loops, so a new word can work out
  anything that is not listed, with `repeat COUNT times` and names the body sets again. Look for a
  listed phrase first: `the square root of NUMBER`, `NUMBER to the power of POWER` and `NUMBER squared`
  are in `lib/math`.
- A thing of several parts is said in one sentence, `a THING has PART and PART` (resource `lib/things`). It gives
  `a size with width W and height H`, which makes one, and `the width of SIZE` for each part, which also
  sets it: `the width of size is 4`, `the width of size goes up by 1`. One with many parts has them under it, a
  sentence for each: `Floor is a size with:`, then `Width is 4.` and `Height is 3.` In one sentence they are joined with `and`, and
  a value may have any words:

```
The size of a floor, in meters.
-------------------------------
A size has width and height.

The area of SIZE, in square meters.
Example: area of a size with width 3 and height 2
         → 6
---------------------------------------------------
def area of SIZE
    The width of SIZE * the height of SIZE.
```
- A word can name what it gives: the flag `NAME is set` makes NAME the
  name of a variable, which gets what the word gives. With `def keep VALUE as
  NAME` and the body `VALUE`, `keep 3 as count` names 3 `count`, as `count is 3` does.

- A formula is written as in mathematics, with `× ÷ √ ∛ ∑ π e ≤ ≥ ≠ ∈ ∉`, `n!`, `|x|`, `⌊x⌋`, `⌈x⌉`, `x²`, `sin x`, `cos x`, `tan x`
  and `ln x` (resource `lib/formulas`, and `lib/math` for `+ -`). Names and places take subscripts: `(A₁ + A₂)² ÷ 2`, `√B`, `n ≠ 0`.
- **Powers are raised**: letters, digits and the signs `⁺ ⁻ ⁄ ⁽ ⁾`, as `eˣ`, `2ⁿ⁺¹`, `10⁻²`, `27¹⁄³`. A number beside a letter is times it: `e²ˣ`. What has
  no raised letters is named, `2ᵏ, where k is x²`, and for `e` there is `exp (-x²)`. There is no `^`.
- **A formula can bring a name of its own**, which is one only in what is added up, or goes to its limit; a name `x` of the program stays what it is:

  | Written | Is |
  |---|---|
  | `∑ n² for n from 1 to 10` | a sum |
  | `∫ x² dx from 0 to 3`, `∫ 1 ÷ x² dx from 1 to ∞` | an integral: the area between the two |
  | `lim sin x ÷ x as x → 0`, `as n → ∞` | a limit, which can be `∞` |
  | `d/dx x³ at 2`, `d/dx ln x at ∞` | a derivative: how steep it is there |

  Integrals and limits have about 11 digits. A derivative is exact where each word of the formula has a rule, as those of `lib/math` and defs of
  one line do. One that has no number, as `∫ 1 ÷ x dx from 0 to 1`, is an error.
- **`∞` is a value**, more than every number: `Best is ∞`, `5 ÷ ∞` is 0, `∞ + 1` is `∞`. `∞ - ∞`, `∞ ÷ ∞` and `0 × ∞` are errors, as they could be anything.
- A sign right beside a place, like `²` in `def NUMBER²`, is part of the phrase; with the flag `ⁿ is N`, `ⁿ` is the
  place N, and a line says it with the name `n`. A name may have any
  sign in it: `x² is 3`. Where `x` is a name too, `x²` in a line can mean
  either, and is an error until the line says which: `(x² from lib/formulas)` is x squared, and `(x² from FILE)`, with
  this file's own name, is the name. Better, call the name something else.

## Sentences that hold others

| Sentence | Says |
|---|---|
| `QUESTION?` | what is beside or under it is done when it holds: `Total > 21? Say "Too many.".` |
| `If QUESTION: … Otherwise: …` | what is under `If` when it holds, else what is under `Otherwise`. They are steps: a value there is an error, so a word that chooses its value says rules |
| `VALUE if QUESTION otherwise OTHER` | one of two values |
| `VALUE when QUESTION; VALUE when QUESTION; otherwise VALUE.` | rules, last in a word: it gives the first whose question holds |
| `STEP when QUESTION; otherwise STEP.` | the same with steps, anywhere |
| `STEP when QUESTION.` | the step only when it holds; what comes after is read all the same |
| `A is not known`, `TEXT does not contain PART` | a question denied in its own words, for any question with `is`, `are`, or a verb after its first place (`HAND beats OTHER`: `HAND does not beat OTHER`); it is `not` of the question, resource `lib/logic`, where `not` says how |
| `For each ITEM in ITEMS:` | what is under it, for each item |
| `Repeat COUNT times:`, `Repeat while QUESTION:`, `Repeat until QUESTION:` | what is under it, again and again |
| `Until it QUESTION.` | does the sentence before it again, until what that names is so; with a `:`, what is under it is done in between |
| `SAID of each ITEM in ITEMS` | a list of what is said of each: `the price of each item in basket` |
| `each ITEM in ITEMS that …`, `who …`, `whose PART …` | only those it is so of: `that is cheap`, `who has won`, `whose price is more than 5`; more after `and that`, `or whose` |
| `SENTENCE, where NAME is VALUE` | what a name in the sentence is: `Say half, where half is total / 2.`; more after `, and NAME is VALUE` |
| `STEP while QUESTION` | the step again and again: `Add a card to hand while the count of hand < 5.` |
| `whether QUESTION` | the yes or no itself, to keep or to give: `Low is whether chips < 10.` |
| `NAME goes up by AMOUNT` | a number changes; `goes down by` too (resource `lib/math`) |
| `It did not work?` | what is beside or under it is done when the sentence before could not be; `the reason` says why |
| `give up because MESSAGE` | stops, and says the message, unless a sentence asks `It did not work?` |

## How a line is grouped

Words say nothing about grouping: a line is read the one way where every word gets what it takes.

- `* / × ÷` join before `+ -`, from the left: `a + b × c` is `a + (b × c)`. A power,
  `!`, `√`, `∛` and `∑` take the value next to them: `√a + b²` is `(√a) + (b²)`. A word takes all up to a sign: `sin x ÷ x` is `(sin x) ÷ x`,
  and `sin (2 × x)` needs its brackets.
- A phrase that starts with a word takes all that follows: `say "x: " x` is `say ("x: " x)`;
  `half of n squared` is `half of (n squared)`.
- A comma closes all before it: `w / h squared, rounded to 1 place`.
- A phrase in the middle ends at the nearest name when the sentence reads in no other way: `the hand of player is bust`.
- Brackets are for formulas only, with a sign in them or beside them: `(x2 - x1) squared + (y2 - y1) squared`. Anywhere else they are an
  error: leave them out, close a part with a comma, or name it after `where`.
- A text holds values between `{` and `}`: `"You have {chips} chips."` (resource `lib/joined`). `{{` and `}}` are the signs themselves. A value with
  a text of its own in it is named after `where`.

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
    COUNT * PRICE * (1 + RATE / 100).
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
Ask for height.
Ask for weight.
Bmi is body mass index of weight and height.
Say "Your BMI is: " bmi.

The body mass index of a person of WEIGHT kilograms and HEIGHT meters.
Example: body mass index of 70 and 1.75
         → 22.857142857142858
----------------------------------------------------------------------
def body mass index of WEIGHT and HEIGHT
    WEIGHT / HEIGHT squared.

resources
    lib/grammar
    lib/console
    lib/math
    lib/forms
    lib/joined
```

Request: let me type numbers until i type 0, then tell me how many there were, their average and the largest

```def
Numbers is [].
Ask for number.
Until it equals zero:
    Add number to numbers.
Say "You gave {the count of numbers} numbers.".
Say "Their average is " the average of numbers.
Say "The largest is " the largest of numbers.

resources
    lib/grammar
    lib/console
    lib/forms
    lib/lists
    lib/comparison
    lib/number-words
    lib/joined
```

Request: i have a basket with tea for 3 and jam for 5, tell me what is over 4 and what it all costs

```def
An item has name and price.

Basket is [an item with name "tea" and price 3, an item with name "jam" and price 5].
For each item in basket that is over 4:
    Say "{the name of item} costs {the price of item}".
Say "Together: " the sum of the price of each item in basket.

True if ITEM costs more than PRICE.
Example: an item with name "jam" and price 5, is over 4
         → True
--------------------------------------------------------
def ITEM is over PRICE
    The price of ITEM > PRICE.

resources
    lib/grammar
    lib/things
    lib/console
    lib/forms
    lib/lists
    lib/comparison
    lib/joined
```

Request: ask me for my age and tell me if i am a child, a teenager or an adult

```def
Ask for age.
Until it is between 0 and 130:
    Say "An age is a number from 0 to 130.".
Say "You are: " age group of age.

What a person of AGE is called.
Example: age group of 15
         → "teenager"
-------------------------------
def age group of AGE
    "child" when AGE < 13;
    "teenager" when AGE < 20;
    otherwise "adult".

resources
    lib/grammar
    lib/console
    lib/forms
    lib/comparison
    lib/joined
```
