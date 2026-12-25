# The find index

Every library package has a standard find index: a small text file at the package root that says
which phrases its words have, what they do, an example, and words a request may use for them.
It is data only: reading it runs no hooks and changes no language behavior.

`package.txt` names the file:

```
index find.index
```

`find.index` is the default when a package's `package.txt` has no `index` line. The file's first
line is:

```
def-phrase index v1
```

After that, blank lines and lines starting with `#` are ignored. Every phrase a package defines
gets an entry, including each other `def`/`machine` header stacked over the same body when a word
has another natural way to say it. An entry starts with `phrase PHRASE`; its other lines follow, in
any order:

| Line | Says |
|---|---|
| `phrase PHRASE` | the phrase exactly as the language writes it; it must be a phrase of that package |
| `description WORDS` | words from the word's comment that describe what it does |
| `example WORDS` | words from an example of the word |
| `alias WORDS` | extra words a request may use for it (`open a file` may lead to `text of file PATH`) |

The kernel reads the index of every library package in the app's dependency graph and uses its
words to rank phrases for `find`, `plan`, the editor's suggestions and AI skills. Each result
still names the phrase, where it is defined and the `use` line it needs, and a code line is
suggested only when the phrases can write one. A missing, stale or mismatched index is reported
with the command that writes or fixes it.

## Writing an index

`def-phrase index --write PROGRAM` writes the index of every library package the program uses,
from the phrases and comments in its source, and keeps the `alias` words already there:

```console
def-phrase index --write my-app
```

Edit a package's index to add `alias` words for requests its comments do not already contain;
the generator keeps them. The standard format is versioned by the first line, so its fields can
grow in a later version without changing the meaning of `v1`.
