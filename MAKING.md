# How the library's words are made

For who changes a word of the library: which are def-phrase and which are C, and what was measured. To
use the words, the [README](README.md) is enough.

## Which words are C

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
and what a space is matches `the words of`. So are `the length of`, `the part of`, `as html`, `remove`,
`the sum of`, `the largest of`, `the smallest of`, `the average of`, `filled in from`, `the environment … or else`,
`rounded to … places`, `a random number between` and `a random number up to`, and all of `lib/kernel`: `tell the compiler` and `the language as it
is` read and write the compiler's files with the words of `lib/files`.
`=`, `is the same as` and `contains` are def-phrase over two C words, `the numbers A and B are
equal` and `the texts A and B are equal`. `is the same as` compares the items of lists and tables
from a list of the pairs left, not by calling itself: the compiler makes a word that calls itself
once for each kind it is given, and every word that uses `=` with it. `has` is C, so `comparison`
can use `tables`.
The letters of a text are def-phrase over those bytes: `letter … of`, `the letters of`, `the code of`,
`the letter with code`, `where in … letter … starts` and `… as a place in a text`, with one more C word,
`the text of byte`, which gives the same text of one byte each time. `the count of` stays C, as the
count of a list or a table, and counts the letters of a text 8 bytes at a time; `the length of`
is def-phrase over it.
C that other C words share is a word of its own with a C name, like `[c dl_number] VALUE read as
a number`, so it is written once and C calls it by that name.

A def reads as what it does, step by step, not as how its letters or items move: a step that
needs a few lines is a word of its own with a name that says it. `a tab`, `a line break` and `a
quotation mark` name the letters a text in quotes cannot hold; a backslash is `"\"`, as a text
in quotes has no escapes. `split exactly by` gives the parts of a text as they are and `put together` joins
texts with nothing between them, so the kernel's records are read back with `split exactly by "\\"` and
three `replaced by`. Lists have `remove the last item of`, and the case
words `the capital of` and `the small letter of` one letter. Where a step costs instructions it
is not written so: `for each … in numbers from … to …`, in a word called for each letter, took
57% more on the `letter` benchmark, as the range is made at each call, so `where in … letter …
starts` counts with a name of its own; and the JSON escape tells a short escape by its bytes, as
comparing it with a text took 6% more on `json`.

The compiler knows what kinds of item a list can hold, and a version given `list of int` reads
them as bare numbers. `for each` and `item … of` have one for whole numbers and one for real numbers,
before the version for any list: a loop over a list of whole numbers reads plain C numbers. A word whose C is the same for any list, like
`count of`, needs none. A C word puts in a list it is given only the values it keeps, so the
compiler can tell what goes in.

`add` and `put` say `kept` after the kind of the value they keep, so where a name is read for the
last time they get its list or table without a copy: 20% fewer instructions on the `json`
benchmark of def-phrase-sample. They need a kernel that knows `kept` (see `machine` in the kernel's
KERNEL.md).

`the words of` gives a stream: `for each word in the words of TEXT` takes each word as it is made, with no
list between, and anything else gets them all as a list. On the `count` benchmark of
def-phrase-sample that is 12% fewer instructions, 18% less time and 28% less memory. It needs a
kernel that knows `stream`. As a def that gives a list, finding each
space with `space bytes at`, the `count` benchmark took 3.2 times as many instructions as with C,
`words` 1.6 times and `letter` 1.5 times: C gives equal words one text, so a table finds a word it
has by its place in memory, where each part a def makes is hashed and compared again.

## What was measured

Instructions, counted with valgrind:

- `with … replaced by` as `(TEXT split exactly by OLD) joined with NEW` took 72% more: a list of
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
- Writing a text as json letter by letter took 2.6 times as many on the `json` benchmark of
  def-phrase-sample: each letter became an item of a list, then a text again.
- `as json` in def-phrase took 2.1 times as many on the same benchmark: every row became
  about ten texts before they were joined.
- Now `as json` and `read as json` are def-phrase, and the C that writes and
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
