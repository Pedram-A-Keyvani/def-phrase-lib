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
speed matters. One meaning has one phrase: `the largest of NUMBERS`, and no `biggest of` or `maximum of`
beside it. A word that names a value starts with its article, as a journal says it: `the sum of NUMBERS`,
`the length of TEXT`, `the first item of LIST`. Other words a person may ask with are `alias` words in the
chapter's `find.index`, so `find "the biggest number"` leads to the phrase. One phrase says one thing: `the
place of PART in WHOLE` finds an item in a list and a part in a text.

How the words are made, and what each way of writing them cost, is in [MAKING.md](MAKING.md).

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
| `tables` | put, at, has, a new table, filled in from |
| `numbers`, `math` | numbers, arithmetic, powers and roots, rounding (up and down too), absolute value, factorial, counting through |
| `formulas` | formulas as in mathematics: `x²`, `x³`, `xⁿ`, `√ ∛ ∑ π × ÷`, `n!`, `\|x\|`, `⌊x⌋ ⌈x⌉`, `≤ ≥ ≠ ∈ ∉`: `√((x₂ - x₁)² + (y₂ - y₁)²)` |
| `text`, `lists` | words of, length of, split by, case, an empty text; add, remove, item, sum, largest, average, an empty list, count, is empty |
| `random`, `time` | chance and the clock |
| `parallel` | `for each … in parallel` and `find … in parallel where`: the items of a list in parts, each part in a process of its own, what they say in the order of the list |
| `kinds`, `formats`, `number-words` | what kind a value is; html, and json both ways (`as json`, `read as json`); numbers in words |
| `kernel` | what the kernel's tables are exchanged through: the resource `lib/kernel`, or `lib/kernel as NAME`. It tells the kernel which lines start and end what runs while compiling, so it needs a kernel that knows `LINE["runs first"]` and `LINE["runs last"]` |

A word says nothing about how it groups: the compiler reads a line by what each word takes and
gives, and by the shape of its words (see [READING.md](READING.md)). Where the kinds cannot tell, a word
says what it goes inside, like `[inside thousand]` (see [flags.def](language/flags.def)). The order of loading does not matter. A file names under `resources` only what its own bodies and C need. Tests are in `def-phrase/tests`.

## License

[MIT](LICENSE)

## Versions

What changed is in the [changelog](CHANGELOG.md).
Each chapter has its own, a tag like `random/v0.1.3`. **Release**, under Actions, tests the library with the compiler and gives
a new version to the chapters that changed since their last one, and to no other. The tags without a name, up to `v0.53.1`, are of
the whole library, from before it had chapters.
