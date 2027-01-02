# What changed

The newest first. The benchmarks are those of [def-phrase-sample](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/benchmarks/README.md).

## Next

- **Integrals, limits, derivatives and sums**, in `formulas`, as mathematics writes them, each with a name of its own:

  ```
  Say ∫ x² dx from 0 to 3.
  Say ∫ 1 ÷ x² dx from 1 to ∞.
  Say lim sin x ÷ x as x → 0.
  Say d/dx x³ at 2.
  Say ∑ 1 ÷ 2ᵏ for k from 1 to 20.
  ```

  An integral has about 11 digits after a few hundred places of its formula. One that does not settle on a number is an error, and so is a limit that
  is another one from each side. A derivative is exact: it is told by the rules of calculus, and is a limit only where a word has no rule.
- **`∞` is a value**, more than every number, in `formulas`: `Best is ∞`, `5 ÷ ∞` is 0, and `lim x² as x → ∞` is `∞`. A sum can go to it: `∑ 1 ÷ 2ᵏ for k from 0 to ∞` is 2. `∞ - ∞` and its like are errors,
  and so is a number too large to hold: it does not become `∞`.
- **A word can say how fast it grows**, for `d/dx`: `Its slope is the cosine of ANGLE * the slope of ANGLE`. A def of one line needs no such line.
- **Powers are raised**: `eˣ`, `2ⁿ⁺¹`, `10⁻²`, `27¹⁄³`. Before, it was `xⁿ` alone. With them, `e`, `exp`, `sin`, `cos`, `tan` and `ln`, and `-NUMBER`.
- In `math`: `the sine of ANGLE`, `the cosine`, `the tangent`, `the natural logarithm of NUMBER` and `the exponential of POWER`.
- **Fractions are worked out nearly four times as fast**: 100,000 rounds of a loop with a root take 35 million instructions, not 123 million. A
  fraction past 64 bits stays one, `1e+20`, where it was an error, and so one of 2^52 or more is shown as a fraction, `1e+16`.
- **A word can bring a name of its own**, `NAME is a name only in PLACE`, and take what is raised, `POWER is raised`: flags, for any library. They need
  def-phrase v0.67.0.

## 2027-01-01, later: fetch is new, v0.1.0; things v0.10.0, system v0.5.0, web v0.6.0, grammar v0.12.0

- **A thing may have its parts under it**, in `things`, a sentence for each, and a thing in a thing in the same way:

  ```
  Bo is a horse with:
      Name is "Bo".
      Odds is 3.
  ```

- **`fetch` is a new chapter**: `the page at ADDRESS` is a page or data from the web. A request is a thing, with an address, a method, headers and a
  message, and `the answer to request` is what the server says. The system's `curl` does it, so nothing is linked into the app, and `https` is as
  safe as the system keeps it.
- In `system`: `what the system hears from PROGRAM run with ARGUMENTS and given INPUT` runs another program, with no command line between, and
  `the path of a private file the system makes for TEXT` is a file that only who runs the app may read.

## 2027-01-01: every chapter has a new version, as it needs def-phrase v0.66.0: grammar and comparison v0.11.0, lists, math, text and kinds v0.10.0, things v0.9.0, forms v0.8.0; csv, units and money are new, v0.1.0

- **`no THINGS`**, in `lists`: a question that holds for 0, and for an empty text, list or table. `No people? Give up because "nobody came".`
- **What gives up asks first**, here and in every page: `QUESTION? Give up because MESSAGE.` It reads in the order it happens.
- **A program starts at the top of its file, and its words come under it.** A sentence of the program below a word is an error that says where it goes.
  `plan` writes them in that order. `Shared NAME is VALUE` and `NAME is always VALUE` are for the whole file, so they may stand among its words.
- Comparing a list or a table with what is not like it is known at once: a hundred times as fast.
- **`csv` is a new chapter**: `TEXT read as csv` is a table for each row, `TEXT split as csv` a list for each, and `ROWS as csv` the text again. It is
  told in def-phrase alone, and reads 300,000 rows in a third of a second.
- **`units` is a new chapter**: lengths, weights, times and temperatures in another unit, `distance km in miles`. Units that do not fit together are
  an error while compiling, and the app only multiplies or divides.
- **`money` is a new chapter**: an amount is a whole number of cents, so nothing is ever a cent off. `12.50 euros`, `price as euros`, and shares that add
  up to the whole again: `bill shared among 3`, `bill shared by [50, 30, 20]`. A part of a cent is an error until it is said how it is rounded.
- [MACHINE.md](grammar/machine/MACHINE.md) is a page on words in C, which was part of the compiler's.
- The tests of the language are here, with the language: `sh tests/all.sh`.
- `NUMBER rounded half up`, in `math`, as bills are rounded; `rounded` takes the even one of the two.
- **`def-phrase check` and `describe` are told in def-phrase**, in `grammar/commands/`. Their C is gone.
- `def-phrase describe` says the sentence that `it did not work?` or `until it` is about, which it left out.
- `end the app with code CODE` and `end the app because MESSAGE`, in `errors`: how an app says to whoever runs it how it went, with nothing of its
  own lines.
- What the compiler tells a library is as it was written: spaces at the ends of a text were lost. It is read six times as fast.
- Compiling is faster: `black-jack` in 30 ms instead of 40, `website` in 49 instead of 114. A sentence such as `words is the words of TEXT` had the whole
  library read each time, to see what else might say it.
- **`find` and `plan` take two thirds of the time they took**, and `problems` five sixths. Trying whether a sentence reads
  copied all that the compiler knew; now only what the try changes is kept, and put back.
- A long request to `find` or `plan`, of two or three lines, is answered up to fifteen times as fast: in 0.8 s instead of 12.
- `describe` reads the one word it is asked about, so it takes 15 ms in any program, and works while another sentence is wrong.
- `in upper case` and `in lower case` are one step for the whole text, not one for each letter.
- A list or a table that is made and then named is not copied: it is taken as it is.
- A word for each pair, with two `for each`, is one phrase in the index, not hundreds.
- The error for a bracket inside the bracket of a formula says a name for it: it repeated the sentence.
- **Proofs take a fraction of the time**, so a program compiles in up to a third less. One that was wrong is gone: what a question said of one value,
  when it may be answered another way each time, could be taken to be said of another.

## 2026-12-31: every chapter has a new version, as it needs def-phrase v0.65.0: grammar and comparison v0.10.0, lists, math, text and kinds v0.9.0, things v0.8.0, forms v0.7.0

- **`where` says a part of a sentence by a name, after it:** `The part of card from 1 to end, where end is the length of card - 1.` It costs nothing:
  the apps are the same.
- **`that`, `who` and `whose` pick**: `each horse in horses whose odds is more than 5`, `each player in players who has a blackjack`, and more after
  `and that` or `or that`.
- **`while` goes after a step**, `Add a card to hand while the count of hand < 5.`, and `whether QUESTION` is the yes or no itself.
- **A text holds values:** `"You have {chips} chips."`; `{{` and `}}` are the signs themselves.
- **Brackets are for formulas only**, with a sign in them or beside them: `2 * (a + b)`. Anywhere else they are an error, which shows the sentence without
  them. To change a program: leave them out, close a part with a comma, or name it after `where`.
- A phrase in the middle ends at the nearest name when the sentence reads in no other way: `the hand of player is bust`.
- **`Def` may have a capital**, as a sentence may, and so may the other languages and `Resources`.
- **A word that can only call itself is an error while compiling**, with def-phrase v0.65.0: it was found only when it ran.
- `def-phrase read` tells the words of `each ... in ... that`, and it and `check` say when a file is not there.

## 2026-12-30: every chapter has a new version, as it needs def-phrase v0.64.0: grammar and comparison v0.9.0, lists, math, text and kinds v0.8.0, things v0.7.0, console v0.5.0

- **C is written in machines, a small step each.** `things` has no C: `a size has width and height` is told in def-phrase. In `console`, `kernel`,
  `joined`, `lists` and `math` no C is shared between words any more; in `testing` only its two counters are.
- **What stays shared C, and why:** in `text`, how words come one at a time and how a text grows, for speed; in `system`, what
  differs between systems; in `parallel`, how the parts of an app start, talk and end; in `numbers`, one step that two machines take.
- `parallel` sends its values as bytes, not as JSON.
- **`things` leaves other sentences alone**: a line such as `(PLAYER has a blackjack) and ...` is not taken for a new thing.
- `the count of` is faster for short words, and `the words of` for all: 3 to 6% fewer instructions on `words`, `count` and `letter`.

## 2026-12-30: grammar and comparison v0.8.0, lists, math, text and kinds v0.7.0, numbers v0.6.0, testing v0.2.0

- **`move item 1 of list to place 3`**, in `lists`, moves all the items between at once. `remove item PLACE of LIST` is told with it, as fast as
  its C was, and `remove the last item of LIST` is faster.
- **`joined with`, `to the power of` and `the factorial of` have no C**, nor has the wording of `VALUE should be EXPECTED`. `joined with` takes a text too:
  `"abc" joined with "-"`.
- `the whole part of 7 divided by 2`, in `math`: 3, always a whole number.
- `VALUE as a number` of a whole number is known to be one, and a text that grows begins with more room: both make programs faster.
- A def between two places that ends in `If` and `Otherwise` with steps under them is a step, as one that ends in a step is.
- **Sorting is told in def-phrase**: `sorted`, `in the order of` and `sorted by` are `def`s now. Long lists take about the time they took, by
  another list a fifth more; lists of 20 take a quarter more, by another list half as much again. What is not a list says so.
- **`N is n * 2.` sets `n`**: a name of one letter loses the capital that starts a sentence, as any name does.
- `"Fig" comes before "pear"`, in `comparison`: texts by the alphabet, numbers by size. `the kind of VALUE`, in `kinds`: "a list".

## 2026-12-30: grammar v0.7.0, system, folders, store and testing v0.1.0

- **`system` is new, and `files`, `folders`, `store`, `web`, `time` and `random` have no C left.** Each word of `system` asks the operating system
  for one thing, `what the system reads from PATH`, and what differs between systems is there once. A chapter that needs the system uses it.
- `the lines of TEXT`, in `text`.
- **A find index may say `last`**: its words are for writing other chapters, and `find` offers them after the everyday ones.
- **`store` is new**: `remember score as "best"`, and in the next run `the remembered "best" or else 0`. Also `forget "best"`.
- **`folders` is new**: `the files in "notes"`, `the folders in "photos"`, `make folder "notes/2026"`, `delete folder ...`, `folder PATH exists`.
- **`files` copies, moves and deletes**: `copy file "a.txt" to "b.txt"`, which never writes over a file that is there. Also `the size of file PATH`
  and `the name of file PATH`.
- **`testing` is new**: `1 + 1 should be 2`, `(delete file "none") should not work`, and `end the tests`.
- **A def between two places that does something, `VALUE should be EXPECTED`, takes whole sides**: `1 + 1 should be 2` is `(1 + 1) should be 2`.
- **Lists are sorted**: `numbers sorted`, `horses sorted by odds`, `names in the order of the length of each name in names`. Also
  `ITEMS in reverse`, `ITEMS without repeats` and `the first 3 items of LIST`.
- **`dates` is new**: `10 days after today`, `the days from START to END`, `the weekday of DATE`, `DATE in words`.
- **`web` is new**: the web server of the website sample, `the next request on port 8000` and `respond "200 OK" with PAGE typed "text/html"`.
- **`html`, `css` and `javascript` are in `grammar`**: words whose body is a page, a style sheet or a script. They were the website sample's.
  Each may take values now, as a `template` does: `html the page about NAME`.
- **Each part of `grammar` has a folder of its own**, with its `.def` and its C: `def`, `machine`, `template`, `flags`, `result` and
  `statements`. Programs write `lib/grammar` as before. It needs def-phrase v0.62.0.
- **The comment over `language machine` lists the words of its lines**, `given`, `gives`, `kept`, `of`, `or` and `answers`, with what each means. The
  editor colors and explains them from there, and names none of them itself.
- **Every chapter has a new version**, made for def-phrase v0.61.0: one that had not changed still used older versions of the others, which that
  def-phrase refuses, so a new app did not run. A release now tries each chapter by itself.
- **`machine` reads its own body**, as `def` does: `given`, `gives`, `kept` and `answers` are the library's (`grammar/machine/machine.c`), and the compiler
  knows none of them. How a word in C is written can change without a new compiler.
- **What a word in C `answers` is under its `Proofs:`**, with the rest that it promises: `Answers int or float.` The compiler refuses one that its C
  or another line contradicts, and a test compares each with what the C gives.
- The words of `kinds` have no `Proofs:`: the compiler takes from `answers int or float` that a number is no text. It needs def-phrase v0.61.0.
- **Most shared words say what always holds of them**, so more of what a program says of itself can be proven: `the average of ITEMS` is a number,
  `a random item of LIST` is one of it, `add ITEM to LIST` leaves it with something in it. 139 lines are proven, and those of words in C are
  tested with odd values. It needs def-phrase v0.60.0.
- `a random whole number` is made in one step. A game with a fixed seed draws other numbers than before.
- **A value is said once.** `a player with hand (two cards from deck) and bet and chips` takes your `bet` and `chips`; it was `bet bet and chips chips`.
  It holds for any place that has the name of the word before it, as in `the letter with code CODE`. `def-phrase check` finds what is said twice.
- `def-phrase read` says every sentence: those under `if`, `repeat`, `until` and `for each` were left out, and the words of `until it ...`,
  `(1 + 2 from lib/math)` and `the odds of horse is ... when ...` were told of the wrong place.
- **`template` is in `grammar`**, with the other languages. Take `lib/template` out of `package.txt` and `resources`. A template needs no
  other chapter now, keeps its blank lines, and is filled in in a third of the time.
- `for each NAMES in ITEMS` and `REST is 0 when left out` are made by the library's own C. The compiler has no flag left that is the library's.
- A value under `if`, `for each` or `repeat`, which was dropped without a word, is an error. Say it as a rule.
- A fact that nothing reads is an error.
- `def-phrase index --models` is half as long: how to write a program, then the phrases. How to add to the language is
  `def-phrase index --kernel`.
- The tests of the library's words are here, in `tests/programs`, and [MAKING.md](MAKING.md) says how to add to the library.
- `package.txt` says which compiler the library needs: `needs def-phrase v0.59.0`.
- **A program is told in sentences.** A `.` ends one, not its line, so sentences can make a paragraph. `?` and `:` open what belongs to one,
  beside it or under it. `;` is "or else" between rules, with `otherwise` last. A sentence may start with a capital. The dot no longer
  means `finish with`: write that. See [how a sentence is read](READING.md#sentences).

  | Was | Is |
  |---|---|
  | `say total` | `Say total.` |
  | `for each n in names`, lines | `For each n in names:`, sentences |
  | `0 when N < 1.`, more lines | `Finish with 0 when N < 1.` |
  | `"a" when N < 1.` / `otherwise "b".` | `"a" when N < 1; otherwise "b".` |
- A sentence still being written stops only what reads it: `find`, `index` and `words` go on. `read` says where in the file each part of a
  sentence is.
- A word may be written inside another, in any language: a `template`, a `def`, a `machine`. Only that word says it, and it has that word's
  places. See [a word inside a word](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#a-word-inside-a-word).
- A value that a later sentence takes the place of is an error, and so is what comes after a sentence that always ends the word.
- The flag `comes after rules` is gone, and `from FILES` without a colon.
- The chapter `language` is called `grammar`, as it holds statements too, and `language` is a word of the kernel. In an app, write
  `grammar` and its version in `package.txt`, and `lib/grammar` under each `resources`. The new version of any chapter needs it.
- `A × B` and `A ÷ B` can stand in a proof, as `A * B` and `A / B` can.

## v0.3.0: `comparison`, `forms`, `language` and `things`; `kinds` v0.2.0

- `def-phrase check` finds a word with no comment over it, and a word told in the file an app starts in.
- The page for models shows an app with its chapter, comments, needs and proofs, and says when a program is finished.
- What a loop asked is known after it: `until it is at least 1` shows what `the share of BILL for PEOPLE` needs. A loop says so under
  its `Proofs:`, with a new phrase, `QUESTION when it ends`.
- `WHOLE contains PART`, `ITEM is one of ITEMS` and the parts of a thing (`the name of WAY`) can stand in a proof: a def can prove that
  what it chooses is allowed.

## Most chapters, v0.2.0

- A def has its flags and limits on lines of their own, further in than its body, and so does a word in C. `def[...]` and `machine[...]` are no more:

  ```
  def COUNT thousand REST
          REST is 0 when left out
          COUNT is less than 1000
          REST is less than 1000
      COUNT × 1000 + REST
  ```

  A line there that is no flag is a question, which whoever uses the word shows first: a need.

- `Proofs:`, after the body, says what always holds once the word ends, `the result` being what it gives.
  A line may use any phrase, and is shown by what the phrases in it prove of themselves: a chain of proven phrases.
- `def-phrase proofs FILE` shows the chain and what is not proven. `def-phrase run` says how many are left and asks those needs as it
  runs; `def-phrase build` refuses until none is.
- The arithmetic, comparison, list and choice phrases have needs and proofs: `A / B` needs `not (B = 0)`, and an average a list that is not empty.
- `never goes on` is for a word that ends the program, and a word in C says the lists it changes: `LIST is changed`.
- The title `Proofs:` is a statement of the library, so another library can declare its own.
- A flag is declared as a statement with `hook define`: `statement NAMES is changed`. There is no `flag` and no `modifier` entry.
- A limit may be said in any words: `REST is at most 99`, or a question of your own, decides how a line is grouped as
  `REST is less than 100` does.
- Fixed: a line of the program that gives a value, with `it did not work?` under it, did not compile.

## The chapters, each v0.1.0

The library is a book: each chapter has versions of its own, and an app takes the ones it needs. It needs def-phrase v0.56.0.

- One meaning has one phrase, and a phrase that names a value starts with `the` or `a`. These took the place of others:

  | Say | Not any more |
  |---|---|
  | `item 2 of list` | `list # 2`, `list No. 2` |
  | `the first item of`, `the last item of` | `first of`, `last of` |
  | `the largest of`, `the smallest of`, `the average of` | `biggest of`, `highest of`, `maximum of`; `lowest of`, `minimum of`; `mean of` |
  | `the count of ITEMS`, `the length of TEXT` | `size of`, `number of letters in` |
  | `the place of PART in WHOLE` | `position of` |
  | `remove ITEM from LIST` | `delete`, `drop` |
  | `an empty list`, `an empty text`, `a new table` | `an empty array`, `collection`, `string`, `object`, `map`, `dictionary`, `table` |
  | `is more than`, `is less than`, `equals` | `is bigger than`, `greater`, `larger`, `smaller`, `fewer`; `is the same as` |
  | `TEXT in upper case`, `in lower case` | `in uppercase`, `in lowercase` |
  | `VALUE as a number`, `VALUE as a text`, `VALUE as json` | `read as a number`, `as text`, `json text of` |
  | `TEXT split exactly by SEPARATOR` | `cut at` |
  | `TABLE filled in from DEFAULTS` | `over` |
  | `say VALUE`, `write TEXT to file PATH`, `the time` | `show`, `save`, `time` |

  `def-phrase find` leads from most of the old words to the phrase: `find "biggest of numbers"`. The forms without
  the article, like `sum of`, are gone too.
- A flag is a short sentence about the word or one of its places. Two places are two sentences: `[THEN is under it, ELSE is under it]`.

  | Say | Not any more |
  |---|---|
  | `[HTML is a word]` | `[literal HTML]` |
  | `[for each SIGN in ...]` | `[for SIGN in ...]` |
  | `[NAME is set]` | `[NAME has its name]` |
  | `[ITEM is taken as written]` | `[ITEM is its name]` |
  | `[only in this chapter]` | `[own]` |
  | `[BODY is under it]` | `[indented BODY]` |
  | `[QUESTION is worked out later]` | `[later QUESTION]` |
  | `[QUESTION decides]` | `[decides QUESTION]` |
  | `[ends the word]` | `[ends]` |
  | `[comes after rules]` | `[follows rules]` |
  | `[can differ each time]` | `[outside]` |
  | `[c calls it NAME]` | `[c NAME]` |
  | `shared c`, on a line of its own | `cshared` |
- `[REST is 0 when left out]` lets a line leave a place out: with it, `def AMOUNT pounds REST` reads
  `2 pounds` and `2 pounds 50`.
- `[REST is less than 100]` gives a place a limit, which says how a line is read: `two hundred three thousand` is 203000. It takes
  the place of `[inside NAMES]`, which is gone.
- A def over a sign joins as the sign does: `n " × " N " = " n × N` reads one way.

## v0.53.1

Adds the MIT license, and changes no words.

## v0.53.0

Writes formulas as mathematics does (`xⁿ`, `∛x`, `|x|`, `⌊x⌋`, `∑ items`), needs def-phrase v0.53.0, and every benchmark takes as long as with v0.52.0.

## v0.52.0

Denies a question in its own words (`HAND is not bust`, `PATHS does not contain PAGE`), and needs def-phrase v0.52.0.

## v0.51.0

Tells choices as rules (`VALUE when QUESTION.`), a line done again as `until it ...`, a list of one for each as `each ... in`, and a thing by its parts (`a result has news and odds`), and needs def-phrase v0.51.0.

## v0.50.1

Lets `find` and `plan` write `it did not work?` and `give up because`.

## v0.50.0

Tells trouble as a story does, with `it did not work?` and `give up because` in place of `fail with`, and needs def-phrase v0.50.0.

## v0.49.0

Has what a file uses under `resources`, at its end, needs def-phrase v0.49.0, and builds the same program again.

## v0.48.1

Runs on Windows, and every benchmark takes as long as with v0.47.1.

## v0.47.1

Runs on a Mac, and builds the same program again, over a runtime that takes memory for the parts of texts 2 MB at a time, not 3.

## v0.47.0

Needs def-phrase v0.47.0, and builds the same program again.

## v0.46.0

Adds `NAME is always VALUE`, needs def-phrase v0.46.0, and builds the same program again.

## v0.45.0

Needs def-phrase v0.45.0, and builds the same program for every benchmark.

## v0.44.0

Reads the words as a journal says them: `the sum of`, `the first item of`, `a random number between`, `a line break`, `put together` and `is empty`, and keeps the steps of its own words (`[own]`) out of programs and `find`. `text` now runs 23% more than v0.35.0 and `words` 2% more (the same C less one wrapper, laid out differently by the C compiler, in the same time).

## v0.43.0

Writes in def-phrase the words that were C, over a text that grows where it is and the flag `[ITEM is changed]`, for a def that sets the name it is given. Against v0.35.0, on small inputs, `count` runs 17% fewer instructions, `letter` 21% fewer, `json` 88% more, `text` 25% more, `replace` 20% more, `list` 3% more (a padding instruction in its loop, in the same time), `fib` 1% more and the rest as many. The compiler now wants spaces around a sign between two numbers: `3 * 4`, not `3*4`.

## v0.42.0

Adds each library's standard find index: `find` and `plan` rank their phrases from `find.index`, written by `def-phrase index --write`.

## v0.41.0

Adds `VALUE as a text`, which gives a text as it is, with nothing copied, where `"" VALUE` copied it, and builds the same program again.

## v0.40.0

Says `[indented BODY]` for `[block BODY]`, which is all the compiler now reads, adds `lib/parallel`, and builds the same program for every benchmark again.

## v0.39.0

Writes `random number between` and the compiler's records in def-phrase, and builds the same program for every benchmark as v0.38.0.

## v0.38.0

Adds `the number TEXT holds` and keeps one version of `count of` for every list; `words` runs 0.45% more instructions, in the same time, and the rest as with v0.37.0.

## v0.37.0

Adds `an empty list`, `an empty text` and `an empty table`, and versions of `for each`, `count of`, `#`, `sum of` and `largest of` for a list of whole numbers. With the compiler as it is now, on small inputs, `count` runs 17% fewer instructions, `letter` 28% fewer, `json` 4% fewer, `list` 3% more, and the rest as many: `list` has one padding instruction in a loop one instruction shorter, and takes about 10% less time.

## v0.36.0

Moves C the library shared into words of its own.

## v0.17.0 to v0.35.0

Change only `def-phrase find`, `plan`, `describe`, `help`, `index`, the messages, the comments, comparisons in words (`is more than`), new words (`square root of`, `to the power of`) and formulas in a file of their own (resource `lib/formulas`), the flags `[NAME has its name]` and `[ITEM is its name]` in place of `naming` and `[ITEM as written]`, and build the same program for every benchmark as v0.16.0: from v0.27.0 its C also holds the new words, unused.

## v0.16.0

Runs every one in as many instructions as v0.14.0 or fewer: `letter` 40% fewer, `json` 5%, `words` 5%, `replace` 3%, `text` 1%.
