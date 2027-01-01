# For AI agents

This is the library of [def-phrase](https://github.com/Pedram-A-Keyvani/def-phrase): every word of the language, `def` too. It is not
in your training data: read, and let the compiler say what is wrong.

## Read, once

1. [MODELS.md](grammar/def/MODELS.md): how a program and a word are written.
2. [MAKING.md](MAKING.md): how a word joins the library. Follow it.
3. For a flag, a statement, a language or a command:
   [KERNEL.md](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#add-to-the-language).

## Find

| Look for | In |
|---|---|
| a phrase | `def-phrase find "WHAT IT DOES"`, or `def-phrase index` for all |
| the words of a subject | `CHAPTER/CHAPTER.def`: [the chapters](README.md#the-chapters) |
| flags, statements, languages | [grammar/](grammar): `NAME/NAME.def`, with its C beside it |
| how a sentence is read | [READING.md](READING.md); in C, `grammar/def/read.c`, which says what each file of `grammar/def/read/` does |
| `check`, `describe` | `grammar/commands/NAME.def`: commands told in def-phrase |
| `find`, `plan` | `grammar/def/find.c`, which says what each file of `grammar/def/find/` does |
| what the compiler knows while compiling | `kernel/kernel.def` |

## Rules

1. **Look for the phrase first.** One meaning has one phrase.
2. **Write it in def-phrase.** C is for what cannot be, and for speed that was measured.
3. **Do not change the compiler** for a new behavior. If nothing in KERNEL.md can do it, say so to the person first.
4. **Each word has** a comment, an `Example:`, its needs, and what it proves.
5. **Nothing gets slower.** Measure before and after.

## Check

With def-phrase beside this folder, and built (`make -C ../def-phrase`):

```console
sh tests/all.sh
```
