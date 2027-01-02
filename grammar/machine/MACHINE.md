# A word in C

`machine` starts a word whose body is C, once for each kind of values it takes. Write one only for what cannot be said in sentences, or
for speed that was measured. [machine.def](machine.def) has the words of its lines; [KERNEL.md](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/KERNEL.md#the-c-of-a-word-that-holds-lines)
has what the C may write, as `GIVE` and `SET`; and [runtime/dl.h](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/runtime/dl.h) has the values.

```
Say square 7.

machine square NUMBER
    given int gives int
        return NUMBER * NUMBER;

resources
    lib/grammar
    lib/console
```

Output: `49`

| Part | Read it to |
|---|---|
| [The kinds](#the-kinds) | say what the C takes and gives |
| [To keep a value](#to-keep-a-value) | put what it is given in a list, a table or a text |
| [Texts and streams](#texts-and-streams), [Lists](#lists) | work with those |
| [What the compiler works out](#what-the-compiler-works-out) | let it skip the C |
| [A word that holds lines](#a-word-that-holds-lines) | write a loop, a choice, or an end |

## The kinds

A `given` line names the kinds `value`, `int`, `float`, `bool`, `text`, `list` and `table`, and two
that are made as they are gone through: `range`, whole numbers from one to another, and `stream`,
texts made one at a time. A stream's `next` gives the next text, its `rest` all those left as a
list, and its `done` lets go of what it holds; the word that makes it says what they are (see
`dl_stream` in [runtime/dl.h](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/runtime/dl.h)). A place given `range` or `stream` takes one as it is, and
anywhere else it is a list. A version that gives one is written out where it is used, so a loop
that takes `next` from it at once calls that function itself.

## To keep a value

C borrows what it is given: to keep a value, it calls `dl_keep`. With `kept` after a kind, the C
takes the value over instead, and the caller gives it one of its own. A list or table a name holds
is copied when something keeps it, so each holds its own; but where the name is read for the last
time, the C gets the name's own value, uncopied, and the name is unset. A read is the last when no
line after it can read the name before a line sets it again with `is`, counting that the lines
under a word may run again. A word's places, names shared with other words, and a name that a
word's C reads after its lines, like the item of `for each`, are always copied.

```
All is [].
Row is [1, 2].
Put row last in all.
Say all.

machine put ITEM last in LIST
    given value kept, list
        dl_list_add(LIST, dl_kept(ITEM));

resources
    lib/grammar
    lib/forms
    lib/console
```

Output: `[[1, 2]]`. `row` is read for the last time, so `all` holds it without a copy.

## Texts and streams

A text is whole, with its letters after it; a part of another text, which it holds (its `owner`);
or a text that grows, with no owner and its letters apart from it, in room for `dl_room_of` of its
length (see [runtime/dl.h](https://github.com/Pedram-A-Keyvani/def-phrase/blob/main/runtime/dl.h)). A C word may add to the end of a text that grows where
it is when nothing else has it, that is when its count is 1, and then it forgets its hash. When the
text is let go of, its letters are too.

```
shared c
    static bool dl_byte_next(dl_stream s, dl_value *item) {
        if (s->at == s->whole->length) return false;
        *item = dl_of_text(dl_text_part(s->whole, s->at++, 1));
        return true;
    }
    static dl_list dl_byte_rest(dl_stream s) {
        dl_list all = dl_list_new();
        for (dl_value byte; dl_byte_next(s, &byte);) dl_list_add(all, byte);
        return all;
    }

Say how many come in each byte of "abc".
Say each byte of "abc".

machine each byte of TEXT
    given text kept, gives stream
        return dl_stream_new(TEXT, dl_byte_next, dl_byte_rest, NULL);

machine how many come in STREAM
    given stream, gives int
        int64_t n = 0;
        for (dl_value one; STREAM.as.stream->next(STREAM.as.stream, &one); n++) dl_drop(one);
        return n;

resources
    lib/grammar
    lib/console
```

Output: `3`, then `["a", "b", "c"]`: `say` is given a list.

## Lists

A list holds items of any kinds, and it can change. Its kinds of item are worked out with it, as
a name's kinds are, and grow at each use that puts a value in it: `[1, 2]` is a list of `int`,
`add "x" to it` makes it a list of `int` and `text`. A C word puts in a list it is given only the
values it keeps, the places marked `kept`, and `for each` only an item its lines set; a def puts
in a list what the words in it put in its place. What a word gives back can be what it was given,
so a value put in that is put in those too. A name set to a list holds a copy of its own.

A version given `list of int`, `list of float`, `list of text` or `list of bool` reads the items as
that kind, and is chosen for a list whose items can only be of that kind. Versions are tried in
order, so it comes before the one given `list`. Such a list keeps them bare, as C numbers and
truths, except a list of texts, whose items may be pieces of one text: read them with
`dl_list_get`. A def given a list whose items can be of more than one kind is made once more for
each of those kinds, and the call picks the one that fits as the program runs; a list of mixed
kinds, or of no items, gets the def made for the rest.

```
Say first of [7, 8].
Say first of ["a", 1].

machine first item of LIST
    given list of int, gives int
        return LIST->items.same[0].i;
    given list, gives value
        return dl_list_get(LIST, 0);

def first of NUMBERS
    First item of NUMBERS.

resources
    lib/grammar
    lib/console
```

Output: `7`, then `a`. The first call is to a `first of` made for a list of whole numbers: it has a
whole number to give, with no check of its kind.

## What the compiler works out

An `answers` line under the `Proofs:` of a word in C, as `Answers int or float.`, lets the compiler work the word out, in place of its C:

| `answers` | The word gives |
|---|---|
| `and`, `or`, `not` | the questions it is given, joined or turned |
| `int or float`, or other kinds | whether its place is one of these kinds |
| `+`, `-`, `*`, `/`, `%` | what C's sign makes of its two numbers |
| `<`, `<=`, `>`, `>=` | what C's sign says of its two numbers |

A wrong one makes the word wrong, so it is an error when the C `gives` another kind, or when another line of the word says the opposite.
[tests/trusted.py](../../tests/trusted.py) compares the rest with what the C gives.

## A word that holds lines

[The flags](../flags/flags.def) say what a place is.

**Lines under the sentence**, with `BODY is under it`:

```
Do 2 times:
    Say "hi".

machine do COUNT times BODY
        BODY is under it.
    given int
        for (int64_t again = 0; again < COUNT; again++) BODY

resources
    lib/grammar
    lib/console
```

Output: `hi`, then `hi`

**Two of them**, and `QUESTION decides` which is done. When the answer is known while compiling, only that one is written:

```
Check 2 > 1:
    Say "bigger".
Else:
    Say "not bigger".

machine check QUESTION THEN else ELSE
        THEN is under it.
        ELSE is under it.
        QUESTION decides.
    given bool
        if (QUESTION) THEN else ELSE

resources
    lib/grammar
    lib/console
    lib/comparison
```

Output: `bigger`

**A question asked each time**, with `QUESTION is worked out later`:

```
x is 1.
As long as x < 100:
    x is x * 3.
Say x.

machine as long as QUESTION BODY
        BODY is under it.
        QUESTION is worked out later.
    given bool
        while (QUESTION) BODY

resources
    lib/grammar
    lib/forms
    lib/console
    lib/comparison
    lib/math
```

Output: `243`

**The end of the word it is said in**, with `ends the word`:

```
Say size of 0.
Say size of 1.
Say size of 7.

machine stop with VALUE
        VALUE is worked out later.
        Ends the word.
    given value
        END(VALUE);

def size of N
    Stop with "none" when N = 0.
    Stop with "one" when N = 1.
    "many".

resources
    lib/grammar
    lib/forms
    lib/console
    lib/comparison
```

Output: `none`, `one`, then `many`

**One of two values**, with the other never worked out:

```
Say loud "a" or else loud "b" by 2 < 1.

machine YES or else NO by QUESTION
        YES is worked out later.
        NO is worked out later.
        QUESTION decides.
    given value, value, bool gives YES or NO
        if (QUESTION) GIVE(YES); else GIVE(NO);

def loud TEXT
    Say "working out " TEXT.
    TEXT.

resources
    lib/grammar
    lib/console
    lib/comparison
    lib/joined
```

Output: `working out b`, then `b`

**A list, made one value at a time**, each worked out where the C says:

```
Tries is 3 tries at (6 * 7).
Say tries.

machine COUNT tries at MADE
        MADE is worked out later.
    given int, value, gives list
        for (int64_t n = 0; n < COUNT; n++) ADD(MADE);

resources
    lib/grammar
    lib/forms
    lib/console
    lib/math
```

Output: `[42, 42, 42]`

**A name that the sentence brings**, with `NAME is a name only in STEPS`: what STEPS is with the name set to each value, as the C says.
`SET(NAME, VALUE)` sets it, and STEPS, used in the C, is worked out with that. What the C gets so is its own: `dl_drop` lets go of it.

```
K is 7.
Say the largest of k * (10 - k) for k up to 9.
Say k.

machine the largest of HEIGHT for NAME up to LAST
        NAME is a name only in HEIGHT.
    given int, value, int, gives int
        int64_t largest = INT64_MIN;
        for (int64_t n = 1; n <= LAST; n++) {
            SET(NAME, dl_int(n));
            int64_t height = HEIGHT;
            if (height > largest) largest = height;
        }
        GIVE(largest);
    Proofs:
    NAME >= 1.
    LAST >= NAME.

resources
    lib/grammar
    lib/forms
    lib/console
    lib/comparison
    lib/math
```

Output: `25`, then `7`

What is under `Proofs:` of NAME holds in HEIGHT. One letter before NAME may have it right beside it: `d NAME` is said `dx`.

**How fast it grows**, for `d/dx` of `lib/formulas`: `Its slope is the cosine of ANGLE * the slope of ANGLE.` under `machine the sine of ANGLE`.

**A step that may go wrong.** `It broke?` is about the sentence before it, as [READING.md](../../READING.md) tells:

```
Say 1 / 0.
It broke?
    Say "carried on, though " 2 + 2.

machine STEP it broke
        STEP is worked out later.
    given nothing, gives bool
        GIVE(!TRY(STEP));

resources
    lib/grammar
    lib/console
    lib/math
    lib/joined
```

Output: `carried on, though 4`
