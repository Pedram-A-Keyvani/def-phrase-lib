# Writing entries

The words a library is written with. The kernel reads only `use` and the five words that
declare an entry: `language`, `modifier`, `statement`, `flag` and `mistake`. Every other word of a line,
like `def`, `machine`, `naming` or `cshared`, is declared in a library: one folder for each kind
of entry (`languages/`, `modifiers/`, `statements/`, `flags/`), one file for each, and what it does is said by its hooks: def-lang that sets facts the kernel acts on, or C. A library, or a program, can declare its own, or leave one out.

A file must `use` what declares a word, or declare its own entries, before it writes that word. A language is used by its own file: `languages/def`, `languages/machine` (`lib/languages/def` and so on from outside this package). For the other entries the folder will do: `modifiers`, `statements` or `flags`.

A statement, flag or mistake is declared as it is written: `statement prefer FILES`,
`flag for NAMES in ITEMS`, `mistake if QUESTION`. Its names in capitals take the words in their
places, up to the next word of the pattern, and its hooks call them by those names.

An entry has these lines under it:

  words PATTERN        how a statement, flag or mistake is written, when its name is not:
                       its name is the pattern otherwise, so `flag for NAMES in ITEMS` needs none.
  hook define          a language, modifier or flag: runs when a word is made, before its
                       phrase is read. A language first, then the modifiers in front of it
                       from the left, then a flag: `language[flag, flag] phrase`.
  hook body            a language: runs when the lines below a word are known.
  hook line            a statement: runs when its line is read.
  write LINE           a mistake: what a line written as its `words` means, with what the
                       names took written in. Said when a line cannot be read, if LINE reads.
  because TEXT         a mistake: why, said before LINE.

A mistake is how a library's words are written wrong, by someone used to another language; it is
declared where the words are (`forms.def` says `while x < 3` means `repeat while x < 3`), has no hooks, and
reaches the files that use its file.

The C is the body of `void hook(Hook *self)`, written against src/def-phrase.h:
  self->word      the word being made (takes, naming, block, later, decides,
                  ends, inside, reads, versions), self->before the word made before it
  self->phrase    the phrase as written; a hook may change it
  self->line      the header, or the statement's line, with the lines below it
  self->args[]    what the names of `words` took, in order
  self->replace   lines to read in the place of the header or statement
  self->program   what the program keeps: words, shared C, its own lines
  self->lines, self->scope, self->read   hook read and hook lines: the lines, the names they
                  see, and the tree read from them (a Statement for each line)
  self->body      hook done: the tree that was made
  self->status    hook command: what `def-phrase COMMAND` exits with

A language can bring its own reader, in C: `hook read` reads a word's body into a tree, `hook lines`
a program's own lines, `hook done` runs when a tree is made, and `hook command` runs the commands of
`def-phrase` the kernel does not know. `def` does (`languages/def.def`, with its C in `languages/def/`,
included under `c for hooks`, C the hooks of a file share). Or a language writes its body as
def-lang while compiling, with `hook body WORD`: WORD["text"] is the body as written,
WORD["places"] the names of the places, and what it adds to WORD["lines"] becomes the body, seeing
the words of the language's file too (`template.def`).

`hook define WORD` is written in def-lang instead, with WORD the table of the word being made and
the names in capitals of `words` what they took:

    language recipe
        hook define WORD
            WORD["reads"] is "def"

    flag inside NAMES
        hook define WORD
            add "NAMES" to WORD["inside"]

Its facts: `naming` (true or false), `reads` (the name of the language whose
`hook read` reads the body, like "def"; "c", a body of `given` lines, which the kernel reads; or
"nothing"), `block` (`add "NAMES" to WORD["block"]`: places that take the lines indented under the
line), `later` (places worked out where the word's C uses them: a question, a step, or a value it
gives), `decides` (`"NAME"`: the question that picks the first later place or the second, and only
that one is written when the answer is known while compiling), `ends` (true: the word's C may end
the word it is in), `literal` (`add "NAMES" to WORD["literal"]` adds words), `inside`
(words whose phrases this one goes inside, added the same way) and `one for
each` (`"NAMES in [a b, c d]"`: the line once for each item, as `[for ...]` does).
`hook line LINE` is a statement's, with these facts of its line that the kernel knows: `shared c`
(true: the lines below are C the library's words share) and `hook c` (true: C the file's hooks
share). Any other fact is for the language that reads the line: the kernel keeps the line in its
place, and keeps the statement's facts for the reader. def-lang knows three, which say which
file's word a line takes where two words are written alike, with the files named in a text, the
first taken first: `prefer` for the lines after it in its block, `prefer below` for the lines
under it, and `prefer within` for a bracket on a line, with `part` the name of `words` that takes
the words read in it (`statements/prefer.def` and `statements/from.def`). def-lang knows these
lines anywhere: under a question, or in a word. `statements/shared.def` makes a shared name with a
`hook line` in C.
What the names of `words` took is written in where they stand, in a text too. Lines that only set a fact to a number, a text, true or
false the kernel does itself, so the words this library is written with are declared so. Any
other def-lang runs while compiling, and its file needs `use kernel`: it may read `self`, like
`WORD["naming"] is self["last word"]["naming"]`.
