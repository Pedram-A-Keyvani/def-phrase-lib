# def-phrase-lib

**Code like a story.** These are the words to tell it with. Each is judged by the [manifesto](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/MANIFESTO.md).

The words of [def-phrase](https://github.com/Pedram-A-Keyvani/def-phrase), as a book of chapters: a folder for each subject,
each with versions of its own. An app lists the ones it takes in its `package.txt`:

```
lib from github.com/Pedram-A-Keyvani/def-phrase-lib
    language  v0.1.0
    console   v0.1.0
```

`def-phrase new` writes these two, `def-phrase add my-app lib/random` adds another, and each file names what it uses under
`resources`, like `lib/random`. The chapter `language` is what the rest is written with: the language `def` itself (`def.def`,
its reader the C in `language/def/`), `machine`, the flags (`[NAME has its name]`, ...) and the statements (`cshared`,
`NAME is always VALUE`, ...), each with its hooks. The kernel knows only `resources` and the five words that declare them, and C
bodies, with the facts that let a C word hold lines, wait for a place, or end the word it is in (the chapter `forms` makes
its loops and choices so). `starter/story.txt` is the first program of a new app.

**A word is written in def-phrase unless it cannot be.** C is for what def-phrase is built
on (arithmetic, text and list access, the clock, chance) and for the few words whose
speed matters. A word has one body. When the same word is naturally said another way, that way is
another `def` (or `machine`) line directly over the same body, with the same places in capitals;
each line is a phrase of its own that a program may write and `find` lists. A word that names a
value is also said with its article, as a journal says it: `the sum of NUMBERS`, `the length of
TEXT`, `the first item of LIST`, under the shorter way. One word says one thing: `the place of
PART in WHOLE` finds an item in a list and a part in a text.

A step that only the library's own words take, like `the hex digit of byte B` of the JSON writer or
`A compared with B` of the numbers, is `[own]` (resource `language`): only the files of its own chapter see it,
so a program cannot write it and `find` does not list it.

A text grows where it is with `add PIECE to the end of TEXT`, and `copy bytes FROM to TO of TEXT
to the end of OUT` adds part of one with no text made for it: while no other name, list, table or
part has the text, it is not copied, and it has room to grow more. `with … replaced by`, the JSON
words and the case words build their texts so. A def with `[OUT is changed]` (resource `language`) is given
the name itself, so `add the json of VALUE to the end of OUT` writes a list in a list into the
same text, and the JSON reader moves the caller's place in the text with `[AT is changed]`. `joined with` is still C: in def-phrase, before
texts grew, it took 13 seconds for 20,000 items, in C 0.04. Words that look at a
text letter by letter or piece by piece (`starts with`, `ends with`, the case words) are
def-phrase. `trimmed` and `is blank` are def-phrase over three C words for the bytes of a text
(`bytes in`, `byte … of`, `bytes … to … of`): `trimmed` reads only the spaces at the ends,
and what a space is matches `words of`. So are `length of`, `part of`, `as html`, `remove`,
`sum of`, `largest of`, `smallest of`, `average of`, `first of` and `last of`, `over`, `the environment … or else`,
`rounded to … places`, `random number between` and `a random number up to`, and all of `lib/kernel`: `tell the compiler` and `the language as it
is` read and write the compiler's files with the words of `lib/files`.
`=`, `is the same as` and `contains` are def-phrase over two C words, `the numbers A and B are
equal` and `the texts A and B are equal`. `is the same as` compares the items of lists and tables
from a list of the pairs left, not by calling itself: the compiler makes a word that calls itself
once for each kind it is given, and every word that uses `=` with it. `has` is C, so `comparison`
can use `tables`.
The letters of a text are def-phrase over those bytes: `letter … of`, `letters of`, `code of`,
`letter with code`, `where in … letter … starts` and `… as a place in a text`, with one more C word,
`the text of byte`, which gives the same text of one byte each time. `count of` stays C, as the
count of a list or a table, and counts the letters of a text 8 bytes at a time; `number of letters
in` is def-phrase over it.
C that other C words share is a word of its own with a C name, like `[c dl_number] VALUE read as
a number`, so it is written once and C calls it by that name.

A def reads as what it does, step by step, not as how its letters or items move: a step that
needs a few lines is a word of its own with a name that says it. `a tab`, `a line break` and `a
quotation mark` name the letters a text in quotes cannot hold; a backslash is `"\"`, as a text
in quotes has no escapes. `cut at` gives the parts of a text as they are and `put together` joins
texts with nothing between them, so the kernel's records are read back with `cut at "\\"` and
three `replaced by`. Lists have `remove the last item of`, and the case
words `the capital of` and `the small letter of` one letter. Where a step costs instructions it
is not written so: `for each … in numbers from … to …`, in a word called for each letter, took
57% more on the `letter` benchmark, as the range is made at each call, so `where in … letter …
starts` counts with a name of its own; and the JSON escape tells a short escape by its bytes, as
comparing it with a text took 6% more on `json`.

The compiler knows what kinds of item a list can hold, and a version given `list of int` reads
them as bare numbers. `for each` and `#` have one for whole numbers and one for real numbers,
before the version for any list: a loop over a list of whole numbers reads plain C numbers. A word whose C is the same for any list, like
`count of`, needs none. A C word puts in a list it is given only the values it keeps, so the
compiler can tell what goes in.

`add` and `put` say `kept` after the kind of the value they keep, so where a name is read for the
last time they get its list or table without a copy: 20% fewer instructions on the `json`
benchmark of def-phrase-sample. They need a kernel that knows `kept` (see `machine` in the kernel's
KERNEL.md).

`words of` gives a stream: `for each word in words of TEXT` takes each word as it is made, with no
list between, and anything else gets them all as a list. On the `count` benchmark of
def-phrase-sample that is 12% fewer instructions, 18% less time and 28% less memory. It needs a
kernel that knows `stream`. As a def that gives a list, finding each
space with `space bytes at`, the `count` benchmark took 3.2 times as many instructions as with C,
`words` 1.6 times and `letter` 1.5 times: C gives equal words one text, so a table finds a word it
has by its place in memory, where each part a def makes is hashed and compared again.

Measured, and kept in C (instructions counted with valgrind):
- `with … replaced by` as `(TEXT cut at OLD) joined with NEW` took 72% more: a list of
  slices and a join cost more than one pass. Now `with … replaced by`, `split by` and `position
  of` are def-phrase over one C word, `where … is in … from byte`, which finds a text with memchr
  or memmem: the `replace` benchmark of def-phrase-sample took 2.1 times as many instructions,
  and `text` 2.2 times: each piece was a part, put in a list, then joined. With a text that
  grows, `replace` took 1.4 times as many. `split by` keeps each part as where it is in the
  text, with `keep bytes … of … in`, and `text` took 1.4 times as many. A text that grows keeps
  its room with it, and up to 16 bytes are added without a call to memcpy: `replace` takes 1.20
  times as many, and `text` 1.23 times.
- `joined with` as a def, each item after a BETWEEN and then the texts joined two by two, took
  1.9 times as many for 20,000 numbers and 2.8 times as many for `in upper case` of 130 KB: a new
  text and a new list at each step, where C makes one text.
- `letter … of` over `part of` took 32% more. Read from the bytes, with the one-byte texts of
  `the text of byte`, the `letter` benchmark of def-phrase-sample took 13.9% fewer instructions
  than v0.35.0, where in C it took 29.4% fewer. `is the same as` first asks `is a number`, which
  the compiler answers from the kinds, so `=` of two numbers is one comparison: 21% fewer.
- `length of` over `byte … of` took 3 times as many in its loop while each `+` checked for
  overflow. Now `+` and `-` say `answers +` and `answers -`, the compiler writes C's own `+` for a
  count that goes up by one, and GCC runs the loop 16 bytes at a time: 1.24 times as many.
- `json text of` letter by letter took 2.6 times as many on the `json` benchmark of
  def-phrase-sample: each letter became an item of a list, then a text again.
- `as json` in def-phrase took 2.1 times as many on the same benchmark: every row became
  about ten texts before they were joined.
- Now `as json`, `json text of` and `read as json` are def-phrase, and the C that writes and
  reads JSON between the parts of `in parallel` is in the chapter `parallel`. With pieces in a list,
  joined, the `json` benchmark took 8.5 times as many instructions as in C, and with a text
  that grows 4.4 times, each value a text of its own. Written into the caller's text with
  `[OUT is changed]`, it took 2.9 times as many. With an escape written into the same text, not
  joined from pieces, and the names of a table gone through without a list of them, it takes
  1.9 times as many. Reading those 19,667 rows back took 5 times as
  many while each value came with the byte after it in a list of two; moving the caller's place
  with `[AT is changed]`, it takes 1.7 times as many.
- Without the `given int, int` versions of `+`, `-` and `*`, the compiler no longer knows a
  sum is a whole number: a loop took 7 times as many.

| Chapter | Gives |
|---|---|
| `language` | what words are written with: `def`, `machine`, the flags and the statements (the kernel's [KERNEL.md](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md) says how entries work), and `def-phrase read`, `check`, `find`, `plan`, `describe` and `index` ([READING.md](READING.md) says how def-phrase is read; [INDEX.md](language/def/INDEX.md) says the standard find index) |
| `forms` | `is`, rules (`VALUE when QUESTION.`, `otherwise VALUE.`), `if ... otherwise`, `for each`, `each ... in`, `repeat`, `until it`, `finish with` |
| `things` | `a size has width and height`: a thing, how one is made, and its parts |
| `template` | `template PHRASE`: a word whose body is text, with its places filled in, made def-phrase while compiling |
| `console` | say, ask for (give), wait |
| `files` | what a program keeps between runs: text of, lines of, write, append, exists |
| `errors` | stopping with an error |
| `joined` | joining |
| `logic`, `comparison` | questions: either, both, not, `<`, `=`, contains, is between, is more than, is less than, is at least, is at most, is empty |
| `tables` | put, at, has, an empty table (an empty object, map or dictionary) |
| `numbers`, `math` | numbers, arithmetic, powers and roots, rounding (up and down too), absolute value, factorial, counting through |
| `formulas` | formulas as in mathematics: `x²`, `x³`, `xⁿ`, `√ ∛ ∑ π × ÷`, `n!`, `\|x\|`, `⌊x⌋ ⌈x⌉`, `≤ ≥ ≠ ∈ ∉`: `√((x₂ - x₁)² + (y₂ - y₁)²)` |
| `text`, `lists` | words of, length of, split by, case, an empty text (or string); add, remove, sum, largest, average, an empty list (or array or collection), count, size, is empty |
| `random`, `time` | chance and the clock |
| `parallel` | `for each … in parallel` and `find … in parallel where`: the items of a list in parts, each part in a process of its own, what they say in the order of the list |
| `kinds`, `formats`, `number-words` | what kind a value is; html, and json both ways (`as json`, `read as json`); numbers in words |
| `kernel` | what the kernel's tables are exchanged through: the resource `lib/kernel`, or `lib/kernel as NAME`. It tells the kernel which lines start and end what runs while compiling, so it needs a kernel that knows `LINE["runs first"]` and `LINE["runs last"]` |

A word says nothing about how it groups: the compiler reads a line by what each word takes and
gives, and by the shape of its words (see def-phrase's README). Where the kinds cannot tell, a word
says what it goes inside, like `[inside thousand]` (see [flags.def](language/flags.def)). The order of loading does not matter. A file names under `resources` only what its own bodies and C need. Tests are in `def-phrase/tests`.

## License

[MIT](LICENSE)

## Versions

Each chapter has its own, a tag like `random/v0.1.3`. **Release**, under Actions, tests the library with the compiler and gives
a new version to the chapters that changed since their last one, and to no other. The tags without a name, up to `v0.53.1`, are of
the whole library, from before it had chapters.
