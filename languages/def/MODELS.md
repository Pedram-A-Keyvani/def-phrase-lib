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
notes is text of file "notes.txt"
it did not work?
    say "I have no notes yet, because " the reason
    notes is ""
```

`it` is the whole line before, with the lines under it: after a loop, the loop. A word that cannot
go on says `give up because "there is nobody to share with" when people = 0`. When no line asks, the
program stops there and says why. What was done before the trouble stays done. There is no `try`,
`catch` or `throw`.

## A program

```
How heavy a person is for their height.
=======================================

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
    lib/languages/def
    lib/console
    lib/math
    lib/forms
    lib/joined
```

- A file ends with `resources`, the files it uses, a name on each line under it, `lib/languages/def`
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
| `list` | items in order, counted from 1 | `[3, 9, 2]`; the second item of a list xs is `xs # 2` (resource `lib/lists`) |
| `table` | values under names, the parts of one thing | made by a word of its own, below; a part `SIZE["width"]` (resource `lib/tables`) |
| `range` | whole numbers from one to another | `numbers from 1 to 10`, gone through with `for each` |
| `nothing` | no value: what a word that only does something gives, like `say` | |
| `value` | any of these | |

Take the phrase whose kinds fit the values it is given: `length of TEXT` for a text, `count of ITEMS`
for a list. A value of several parts is one table, not a name of several words. `def-phrase kinds
FILE` says the kinds the compiler worked out for each name and each new word, as
`area of (int) and (int) gives int`: a check that a word takes and gives what you meant.

## A new word

When no phrase works out what the program needs, write a new word for it, over the program's lines:

- `def PHRASE` and its body indented four spaces under it. Its places are words in CAPITALS; in the
  body they are what the word was given, and lower-case names are the body's own.
- The value of the body's last line is what the word gives. `finish with VALUE` gives VALUE at once.
- A line of a new word is `def` and its phrase, nothing between them. Only a flag goes in brackets
  after `def`: a word in capitals that is not a place, like `BMI`, is written `def[literal BMI] BMI of
  WEIGHT and HEIGHT` (resource `lib/flags`). Every place is used in the body.
- A word may have more than one phrase, all sharing one body. Another natural way to say the same
  word is a `def` line of its own directly over the body, with the same places in capitals and no
  blank line between the lines; the comment is over the first. Each line is a phrase of its own: a
  program may write any of them, and `find` lists each. Use only a real synonym that means exactly
  what the word gives, not a merely similar word. A `machine` with a C body takes another `machine`
  line the same way; `def` and `machine` lines never share a body, and only the first line has flags.

```
A list with no items in it yet, as [] is.
Example: an empty list
         → []
-----------------------------------------
def an empty list
def an empty array
def an empty collection
    []
```
- Put a word between two places: `distance from A to B`, not `distance A B`.
- Over it, a comment: one sentence saying what it gives, with the units of its values; then `Example:`
  with values in its places, and under it `         → ` and the value it gives; then a line of `---`
  as long as the longest line of the comment. The example is run.
- A word can use other new words, and a body can use questions and loops, so a new word can work out
  anything that is not listed, with `repeat COUNT times` and names the body sets again. Look for a
  listed phrase first: `square root of NUMBER`, `NUMBER to the power of POWER` and `NUMBER squared`
  are in `lib/math`.
- A value of several parts is a table (resource `lib/tables`), made by a word of its own, a line for each
  part; a place named after that word, with a number or a subscript if there are more (`SIZE`,
  `SIZE1`, `SIZE₂`), is what it makes, and its parts are taken as `SIZE1["width"]`. The compiler
  checks they are the parts the word puts in:

```
A size of W meters across and H meters high.
Example: size of 3 by 2
         → {"width": 3, "height": 2}
--------------------------------------------
def size of W by H
    size is a new table
    size["width"] is W
    size["height"] is H
    size

The floor area of SIZE, in square meters.
Example: area of (size of 3 by 2)
         → 6
-----------------------------------------
def area of SIZE
    SIZE["width"] * SIZE["height"]
```

- A word can be a part of a table, so that the part reads in words: the flag `[PART is its name]`
  (resource `lib/flags`) makes the value of PART the name written there, as a text. With `def[PART is its
  name] PART of TABLE` and the body `TABLE[PART]`, `width of size` is `size["width"]`, and `width of size
  is 3` sets it, as `size["width"] is 3` does, in a word's body too. Parts of parts read the same
  way: `width of floor of house` is `house["floor"]["width"]`.
- A word can name what it gives: the flag `[NAME has its name]` (resource `lib/flags`) makes NAME the
  name of a variable, which gets what the word gives. With `def[NAME has its name] keep VALUE as
  NAME` and the body `VALUE`, `keep 3 as count` names 3 `count`, as `count is 3` does.

- A formula is written as in mathematics, with `× ÷ ² ³ √ ≤ ≥ ≠` (resource `lib/formulas`, and
  `lib/math` for `+ -`), and names and places with subscripts: `(A₁ + A₂)² ÷ 2`, `√B`, `n ≠ 0`.

## Lines that hold lines

| Line | Says |
|---|---|
| `QUESTION?` | the lines indented under it run when it holds: `total > 21?` |
| `if QUESTION`, lines, `otherwise`, lines | the lines under `if` when it holds, else those under `otherwise` |
| `VALUE if QUESTION otherwise OTHER` | one of two values |
| `STEP when QUESTION` | runs one step when the question holds |
| `for each ITEM in ITEMS` | the lines indented under it, for each item |
| `repeat COUNT times`, `repeat while QUESTION` | the lines indented under it, again and again |
| `it did not work?` | the lines indented under it run when the line before it could not be done; `the reason` says why |
| `give up because MESSAGE` | stops, and says the message, unless a line asks `it did not work?` |

## How a line is grouped

Words say nothing about grouping: a line is read the one way where every word gets what it takes.

- `* / × ÷` join before `+ -`, from the left: `a + b × c` is `a + (b × c)`. `²`, `³` and `√` take
  the value next to them: `√a + b²` is `(√a) + (b²)`.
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
what is asked for, what is worked out, and what is said.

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
    lib/languages/def
    lib/console
    lib/math
    lib/forms
    lib/joined
```

Request: let me type numbers until i type 0, then tell me how many there were, their average and the largest

```def
numbers is []
ask for number
repeat while number is more than 0
    add number to numbers
    ask for number
say "You gave " (count of numbers) " numbers."
say "Their average is " average of numbers
say "The largest is " largest of numbers

resources
    lib/languages/def
    lib/console
    lib/forms
    lib/lists
    lib/comparison
    lib/joined
```
