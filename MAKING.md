# Making a library

How to add a word, or a new behavior, to this library or to one of your own. The compiler stays as it is: everything the language
can do is said here.

1. [Where it goes](#where-it-goes)
2. [A word, step by step](#a-word-step-by-step)
3. [A new behavior](#a-new-behavior)
4. [What to keep in mind](#what-to-keep-in-mind)
5. [Words in C](#words-in-c)
6. [Speed](#speed)
7. [Chapters](#chapters)
8. [Tests](#tests)
9. [A version](#a-version)

## Where it goes

Take the first that is enough:

| You want | Write | In |
|---|---|---|
| something that is said already | nothing: add how you asked for it as an `alias` in the [find index](grammar/def/INDEX.md) | the chapter's `find.index` |
| a new phrase | a `def` | the chapter of its subject |
| what def-phrase cannot do, or not fast enough | a `machine`, in C, for that one step | the same |
| a loop, a choice, a way to end a word | a `machine` whose places are lines | [forms](forms/forms.def) |
| something new to say of a word | a flag: a `statement` with `hook define` | [grammar/flags/flags.def](grammar/flags/flags.def), or the chapter that needs it |
| a sentence that stands for others | a `statement` that writes them | [grammar/statements/statements.def](grammar/statements/statements.def), or that chapter |
| to tell someone what to write instead | a `mistake` | beside the word it is about |
| a body that is not sentences, as text or HTML | a `language` | [grammar](grammar) when any program may want it, else a chapter |

[KERNEL.md](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#add-to-the-language) has every hook and fact for these.

## A word, step by step

1. **Look for it.** `def-phrase find "how far apart two numbers are"`. If a phrase says it, you are done.
2. **Say it aloud.** Write a sentence of a program that uses it, before the word itself. Does it read as a story?
3. **Write it**, with its comment, an example, its needs and its proofs:

   ```
   Say the gap between 3 and 10.

   How far apart A and B are.
   Example: the gap between 3 and 10
            → 7
   ---------------------------------
   def the gap between A and B
       B - A when A < B;
       otherwise A - B.
       Proofs:
       The result is at least 0.
   ```

4. **Prove it.** `def-phrase proofs FILE`. A line that is not shown is taken out, or its reason is found. Nearly every shared word has one:
   the least or the most it gives, its kind, or what a place is afterwards (`The count of LIST > 0 when it ends`). Leave it out only when
   nothing useful always holds, as of a word that prints, or when `answers` or `gives` says it already.
5. **Write the find index.** `def-phrase index --write PROGRAM`, with a program that lists the chapter.
6. **[Test it](#tests)**, and [measure it](#speed) when it has a loop or C.
7. **Say it** in [CHANGELOG.md](CHANGELOG.md), under **Next**.

## A new behavior

Most need a few facts and no C. This flag gives the word it is under a second phrase, and this statement does a step twice:

```
Also said OTHER: the word is said as OTHER too.
-----------------------------------------------
statement also said OTHER
    hook define WORD
        Add "def OTHER" to WORD["instead"].
        Add "    {phrase}" to WORD["instead"], where phrase is WORD["phrase"].
        Add "def {phrase}" to WORD["instead"], where phrase is WORD["phrase"].
        For each line in WORD["text"] split exactly by a line break:
            Add "    {line}" to WORD["instead"].

Twice STEP: does STEP two times.
--------------------------------
statement twice STEP
    hook line LINE
        Add "STEP" to LINE["instead"].
        Add "STEP" to LINE["instead"].

Twice say 4 doubled.

def double NUMBER
        Also said NUMBER doubled.
    NUMBER * 2.

resources
    lib/grammar
    lib/kernel
    lib/console
    lib/forms
    lib/joined
    lib/lists
    lib/math
    lib/tables
    lib/text
```

Output: `8`, then `8`

- **Facts first**, then lines that run while compiling, then C. Facts cost nothing: nothing is run or compiled for them.
- **A hook costs compile time only.** What it leaves in the app is plain words.
- **A fact of your own** is any name the kernel does not have. The file that sets it reads it too, or it is an error.
- **If nothing fits**, the kernel has a gap. Close it so that the next behavior like yours is a library's too, and never name a word
  of the library there.

## What to keep in mind

**The story**

- One meaning has one phrase. No `biggest of` beside `the largest of`.
- One phrase says one thing, whatever it is given: `the place of PART in WHOLE` is for a list and for a text.
- A phrase that names a value starts with its article: `the sum of NUMBERS`, `an empty list`. A phrase that does something starts
  with what it does: `add ITEM to LIST`.
- A def tells what it does, not how its letters or items move. A step of a few lines is a word of its own; one that only its
  chapter needs is `only in this chapter`.
- Judge it by the [manifesto](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/MANIFESTO.md).

**How it reads**

- Put a word between two places: `paid AMOUNT on BET`, not `paid AMOUNT BET`.
- Try it inside other phrases: `the count of your phrase + 1`, `not your phrase`, `each` of it. `def-phrase read FILE` shows the
  groups.
- Look for a phrase that starts alike. Two that fit one sentence make it an error for whoever uses both.

**No surprise**

- What a word changes, reads from outside or ends, it says: `LIST is changed`, `can differ each time`, `never goes on`.
- What it cannot do is a need (`PEOPLE is at least 1`) or `give up because MESSAGE`, never a wrong value.
- An error says what to write instead.
- It does the same on Linux, a Mac and Windows. What a system has of its own stays in C, behind one phrase.

**No lists of words.** Work from what is declared, a flag, a fact, a kind, and not from names written in C.

## Words in C

- **Order the versions** from the narrow to the wide: `given list of int` before `given list`, `value` last. The first that fits is taken.
- **Borrow, keep, give.** C borrows what it is given, and the caller owns what it returns. `dl_keep` keeps a value; `kept` after a kind takes
  it over. A test fails when anything is left unfreed.
- **A text has no zero at its end.** Print it with its length: `%.*s` with `(int)TEXT->length, TEXT->at`.
- **Fail with** `dl_error(where, ...)`, after freeing what the C holds.
- **Ask the system through [`system`](system/system.def)**: files, folders, the network, the clock. When it lacks a word, add it there, one thing it asks for,
  and write your chapter in def-phrase.
- **C does one step, and a phrase uses it.** When a word is slow without C, look for the step that is missing, and tell the word with it:
  `remove item PLACE of LIST` was C, and is `move item PLACE of LIST to place last, where last is the count of LIST`, then `remove the last item of LIST`.
- **Share C** as a word with a C name (`c calls it dl_number`), so it is written once. Small helpers go under `shared c`.
- **Say what the compiler can count on:** under `Proofs:`, `Answers +.` for a word that is C's `+`, and `Answers int.` for a
  question about a kind; over the C, `LIST is changed`. The lines under `Proofs:` of a word in C are taken as true, and tested with odd values: whole numbers past 2⁵³, fractions near 0, mixed
  kinds.
- **A place is not called as a macro of C is**: `NULL`, `EOF`.

[MACHINE.md](grammar/machine/MACHINE.md) has an example of each kind, of a loop, a choice and a list, and
[dl.h](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/runtime/dl.h) what a value is.

## Speed

A word in def-phrase should cost what its C would. Compare with C, and before with after: `def-phrase c PROGRAM` shows the C, and

```console
def-phrase build my-program my-app
valgrind --tool=callgrind ./my-app
```

counts instructions, which do not change from run to run as times do.

| Do | Why |
|---|---|
| grow a text with `add PIECE to the end of TEXT` | it is not copied while no one else has it |
| take the caller's name with `OUT is changed` | the pieces go straight into its text, with none made for them |
| say `given int, int` for a sign | without it a loop took 7 times as many instructions |
| say `given list of int` where it helps | the loop reads plain C numbers |
| say `kept` for a value a C word keeps | it is not copied when it is read for the last time: 20% fewer on `json` |
| give a stream, as `the words of` does | no list is made between: 28% fewer on `count` |
| say `Answers +.` for a word that is C's `+` | the check for overflow goes where both numbers are small |
| keep `for each ... in numbers from ... to ...` out of a word called for each letter | the range is made at every call: 57% more on `letter` |

- A C word may put in a list it is given only the values it `kept`: the compiler counts on it to know what the list holds.
- A word that calls itself is made once for each kind it is given. So `=` compares lists from a list of the pairs left, and does not call
  itself.

What was measured, in instructions for each one of C, on the
[benchmarks](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/benchmarks/README.md):

| Word | Measured on | In def-phrase | What helped, or why it is in C |
|---|---|---|---|
| `with ... replaced by` | `replace` | 1.20 | a text that grows, not pieces joined |
| `split by` | `text` | 1.23 | each part kept as where it is in the text |
| `the length of` | its loop | 1.24 | `answers +` |
| `read as json` | 19,667 rows | 1.7 | moving the caller's place, with `AT is changed` |
| `as json` | `json` | 1.9 | writing into the caller's text |
| `joined with` | 100,000 numbers | faster, 0.6 of the time | a text that grows, with room to begin with |
| `to the power of` | powers up to 20 | faster, 0.7 of the time | `the whole part of A divided by B`, which stays a whole number |
| `sorted` | 200,000 numbers, and texts | the same | `move item` for runs of 16, then a merge |
| `sorted` | 20 numbers | 1.3 | the same; a loop that counts asks for no memory |
| `in the order of` | 200,000 names, and 20 | 1.2, and 1.6 | the same, by places, each mark looked up |
| `the words of` | `count` | 1.4, so in C | a stream makes no list; both give equal words one text, which a table finds by its place in memory |

`the count of` is in C to count letters 8 bytes at a time, and `has` so that `comparison` can use `tables`.

## Chapters

- **A chapter is a subject**, a folder with a file of its name: `random/random.def`. How the language itself is written is one subject,
  `grammar`: each language, the flags and the statements are a part of it, a folder with its `.def` and its C.
- **A new word goes in the chapter of its subject.** A new chapter is for a new subject, not for one more word.
- **A file names only what it needs** under `resources`. Whoever takes a chapter gets all it uses.
- **A new chapter** has a row in [the README](README.md#the-chapters), and starts at `v0.1.0`.

## Tests

| What | Where | Tests |
|---|---|---|
| `Example:` in a comment | over the word | what it gives. Write one for each word that gives a value |
| `Proofs:` | under it | what always holds |
| `NAME.def` with `NAME.out` | [tests/programs](tests/programs) | what an example cannot show: what it changes, says or asks for (`NAME.in`) |
| `NAME.def` with `NAME.err` | the same | the error, letter for letter |
| `NAME.c` | the same | lines the C must contain, or not: `not dl_list_new` |

Keep [def-phrase](https://github.com/Pedram-A-Keyvani/def-phrase) beside this folder, and built. Every test, or only some:

```console
sh tests/all.sh
```

```console
sh tests/all.sh programs examples
```

`fetch` asks a server it starts here, `finds` is what `find`, `plan` and the like answer, `trusted` asks each proof of a word in C of odd values, `pages` runs the examples of
this page and of [MACHINE.md](grammar/machine/MACHINE.md), and `memory` is every program again, stopped where it reads or writes outside its
memory. The workflows **Mac** and **Windows**, under Actions, run them there.

## A version

**Release**, under Actions, runs every test, then gives a tag like `random/v0.1.3` to each chapter that changed, and to no other.

| The change | Number |
|---|---|
| a program written before still reads and does the same | `patch`, or `minor` with new words |
| a phrase is gone, or means something else | `minor` before `v1.0.0`, `major` after |

- **A phrase that has to go** first gets a `mistake` that says the new one.
- **When it needs a newer compiler**, say so in [package.txt](package.txt): `needs def-phrase v0.59.0`.
