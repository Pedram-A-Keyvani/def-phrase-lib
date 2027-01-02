# def-phrase-lib

**Code like a story.** These are the words to tell it with: the library of [def-phrase](https://github.com/Pedram-A-Keyvani/def-phrase).

New here? Start with [the guide](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/GUIDE.md).

## Use it

The library is a book of chapters, a folder for each subject. An app lists the ones it takes in its `package.txt`, each with a
version:

```
lib from github.com/Pedram-A-Keyvani/def-phrase-lib
    grammar  v0.1.0
    console  v0.3.0
```

`def-phrase add my-app lib/random` adds a chapter. A file that uses it has `lib/random` under its `resources`.

## The chapters

To find a phrase by what it does, `def-phrase find "WORDS"`. Each chapter's `.def` file has all of its words, with examples.

| To tell a story | |
|---|---|
| `grammar` | how sentences are written: `def` and `machine`, the flags, `shared`, `is always`, `prefer`, `Proofs:`; and words whose body is text, `template`, `html`, `css` and `javascript`; in every file |
| `forms` | `is`, `when`, `otherwise`, `if`, `for each`, `each ... in`, `repeat`, `until it`, `finish with` |
| `things` | a thing and its parts: `a size has width and height` |
| `errors` | `it did not work?`, `give up because` |

| To speak with the world | |
|---|---|
| `console` | say, ask for, wait |
| `files` | read, write, append, copy, move and delete a file; does it exist |
| `folders` | the files in a folder, make and delete one |
| `store` | `remember score as "best"`: what the program still knows when it runs again |
| `time` | the clock |
| `dates` | `3 weeks after today`, the days from one date to another, the weekday, a date in words |
| `web` | a web server for your own computer: the next request, and the answer to it |
| `fetch` | a page or data from the web, over `https` too: `the page at "https://pypi.org"`, or the answer to a request with an address, headers and a message. It uses the system's `curl` |
| `random` | chance |
| `system` | what only the operating system can do; the chapters above are written with it |

| Numbers | |
|---|---|
| `math` | arithmetic, powers, roots, rounding, factorial, sine, cosine, logarithm |
| `formulas` | as mathematics writes it: `x²`, `eˣ`, `√`, `π`, `×`, `÷`, `n!`, `\|x\|`, `≤`, `∈`; sums, integrals, limits and derivatives: `∫ x² dx from 0 to 3`, and `∞` |
| `numbers` | a text as a number |
| `units` | `5 km in miles`, `weight pounds in kg`, `90 minutes in hours`, `20 celsius in fahrenheit` |
| `money` | whole cents, never one off: `12.50 euros`, `price as euros`, `bill shared among 3` |
| `number-words` | numbers in words: `two thousand three hundred` |

| Texts, lists and tables | |
|---|---|
| `text` | words of, length of, part of, split by, replace, upper and lower case |
| `joined` | texts joined: `"Hello " name` |
| `lists` | add, remove, item, count, sum, largest, average; sorted, in reverse, without repeats |
| `tables` | put, at, has, a new table |
| `formats` | HTML and JSON |
| `csv` | the tables of spreadsheets: `the text of file "horses.csv", read as csv`, `horses as csv` |

| Questions | |
|---|---|
| `comparison` | `=`, `<`, `>`, is more than, is between, is empty, contains |
| `logic` | both, either, not |
| `kinds` | what kind a value is |
| `testing` | `1 + 1 should be 2`: a program that tests words |

| For more | |
|---|---|
| `parallel` | go through a list in several processes at once |
| `kernel` | what the compiler knows, while it compiles |
| `starter` | the first program of a new app |

## More

| Page | Is about |
|---|---|
| [READING.md](READING.md) | the exact rules a sentence is read by |
| [MAKING.md](MAKING.md) | adding a word or a new behavior, here or in a library of your own |
| [MACHINE.md](grammar/machine/MACHINE.md) | writing a word in C: kinds, lists, loops and choices |
| [INDEX.md](grammar/def/INDEX.md) | `find.index`, which `find` ranks phrases with |
| [CHANGELOG.md](CHANGELOG.md) | what changed |

An AI agent starts at [AGENTS.md](AGENTS.md).

## License

[MIT](LICENSE)
