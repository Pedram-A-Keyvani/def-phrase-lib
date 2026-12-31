# The find index

Every chapter of a library, and every package without chapters, has a standard find index: `find.index`, a small text file in its folder that says
which phrases its words have, what they do, an example, and words a request may use for them.
It is data only: reading it runs no hooks and changes no language behavior.

The file's first line is:

```
def-phrase index v1
```

A second line, `last`, says that the chapter is for writing other chapters, as `system` is: its phrases are offered after those that
fit nearly as well. You write it, and the generator keeps it.

After that, blank lines and lines starting with `#` are ignored. Every phrase a package defines
gets an entry, including each `def`/`machine` header stacked over the same body. A word with two
`for each`, one for each pair, has one, with the phrase as its def writes it: `AMOUNT LENGTH in OTHER`. An entry starts with `phrase PHRASE`; its other lines follow, in
any order:

| Line | Says |
|---|---|
| `phrase PHRASE` | the phrase exactly as the language writes it; it must be a phrase of that package |
| `defined PHRASE` | the phrase as its header has it, when a line says it otherwise: `until it QUESTION BODY` is defined as `STEP until QUESTION BODY`. The generator writes it, and the editor reads it |
| `description WORDS` | words from the word's comment that describe what it does |
| `example WORDS` | words from an example of the word |
| `alias WORDS` | extra words a request may use for it (`open a file` may lead to `the text of file PATH`) |

The language `def` reads the index of every library package in the app's dependency graph and uses its
words to rank phrases for `find`, `plan`, the editor's suggestions and AI skills. Each result
still names the phrase, where it is defined and the resource it needs, and a code line is
suggested only when the phrases can write one. A missing, stale or mismatched index is reported
with the command that writes or fixes it; a chapter the app does not list, or one of an app beside it, is found without one.

## Writing an index

`def-phrase index --write PROGRAM` writes the index of every library package the program uses,
from the phrases and comments in its source, and keeps the `alias` words already there:

```console
def-phrase index --write my-app
```

Edit a package's index to add `alias` words for requests its comments do not already contain;
the generator keeps them. The standard format is versioned by the first line, so its fields can
grow in a later version without changing the meaning of `v1`.
