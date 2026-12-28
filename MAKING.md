# Making the library's words

For who adds or changes a word of the library.

## Rules

1. **Write it in def-phrase**, unless it cannot be. C is for what def-phrase is built on (arithmetic, text and list access, the
   clock, chance) and for the few words whose speed matters.
2. **One meaning has one phrase.** No `biggest of` beside `the largest of`. Other words someone may ask with are `alias` words in the
   chapter's [find.index](language/def/INDEX.md).
3. **One phrase says one thing**, whatever it is given: `the place of PART in WHOLE` is for a list and for a text.
4. **A phrase that names a value starts with its article:** `the sum of NUMBERS`, `an empty list`.
5. **A def tells what it does**, step by step, not how its letters or items move. A step of a few lines is a word of its own.
   One that only its chapter needs is `only in this chapter`.
6. **C that words share** is a word with a C name, the flag `c calls it dl_number`, so it is written once.
7. **Name only the resources** a file's own bodies and C need.

Judge a word by the [manifesto](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/MANIFESTO.md). Its tests are in the compiler's `tests/`.

## A version

**Release**, under Actions, tests the library with the compiler, then gives a new version, a tag like `random/v0.1.3`, to each
chapter that changed, and to no other. The tags without a name, up to `v0.53.1`, are from before there were chapters.

## What makes a word fast

| Do | Why |
|---|---|
| grow a text with `add PIECE to the end of TEXT` | it is not copied while no one else has it |
| take the caller's name with `OUT is changed` | the pieces go straight into its text, with none made for them |
| say `given list of int` where it helps | the loop reads plain C numbers |
| say `given int, int` for a sign | without it a loop took 7 times as many instructions |
| say `kept` for a value a C word keeps | the value is not copied when it is read for the last time: 20% fewer on `json` |
| give a stream, as `the words of` does | no list is made between: 12% fewer on `count`, and 28% less memory |
| say `answers +` for a word that is C's `+` | the check for overflow goes where both numbers are small |
| keep `for each ... in numbers from ... to ...` out of a word called for each letter | the range is made at every call: 57% more on `letter` |

A C word may put in a list it is given only the values it `kept`: the compiler counts on it to know what the list holds.

A word that calls itself is made once for each kind it is given. So `=` compares lists from a list of the pairs left, and does not
call itself.

## What was measured

How many instructions def-phrase takes for each one of C, counted with valgrind. The benchmarks are those of
[def-phrase-sample](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/benchmarks/README.md).

In def-phrase now:

| Word | Measured on | Was | Is | What helped |
|---|---|---|---|---|
| `with ... replaced by` | `replace` | 2.1 | 1.20 | a text that grows, not pieces joined |
| `split by` | `text` | 2.2 | 1.23 | each part kept as where it is in the text |
| `as json` | `json` | 8.5 | 1.9 | writing into the caller's text |
| `read as json` | 19,667 rows | 5 | 1.7 | moving the caller's place, with `AT is changed` |
| `the length of` | its loop | 3 | 1.24 | `answers +` |

Still in C:

| Word | Why |
|---|---|
| `the words of` | 3.2 on `count`, 1.6 on `words`: C gives equal words one text, so a table finds a word by its place in memory |
| `joined with` | 1.9 for 20,000 numbers, 2.8 for 130 KB in upper case: it made a new text at each step |
| `the count of` | it counts the letters of a text 8 bytes at a time |
| `has` | so that `comparison` can use `tables` |
