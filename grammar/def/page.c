/* The sentences of a file, made the lines the reader knows: one line for each, with what belongs to it under it. A sentence ends
 * with its dot, not with its line. After a `?` or a `:` comes what belongs to it: one sentence beside it, or several indented under
 * it. `;` is between rules. It is one walk over the file's letters, while compiling, so the app is the same as from such lines. */
#include "def.h"

/* where the walk is: the letter AT of the text of line L, one of LINES */
typedef struct { Program *program; const List *lines; size_t l; const char *at; const char *header; const List *capitals, *titles, *own; jmp_buf *back; bool nests; const Declared *namer; int name; } Page; /* namer: `SENTENCE, where NAME is VALUE`, and which of its words is the name */ /* nests: these are the lines of a word's body, which may have words of its own */
typedef enum { PAGE_DOT, PAGE_OPENS, PAGE_OR } PageEnd;

/* A sentence that is not one, as a half typed one, is left for whoever reads it to say so: the rest of the file is read without it. */
static Wrong page_said_wrong;
#define PAGE_WRONG(page, line, help, ...) (page_said_wrong = (Wrong){line, form(__VA_ARGS__), help}, longjmp(*(page)->back, 1))

static bool page_upper(char c) { return c >= 'A' && c <= 'Z'; }
static bool page_lower(char c) { return c >= 'a' && c <= 'z'; }
static bool page_blank(char c) { return !c || c == ' ' || c == '\t'; }
static const char *page_skip(const char *s) { while (*s == ' ' || *s == '\t') s++; return s; }
static size_t page_word(const char *s) { size_t n = 0; while (page_upper(s[n]) || page_lower(s[n])) n++; return n; }

/* the words with a capital that a phrase or a title really starts with: `Proofs:` */
static List page_capitals(const Program *program) {
    List found = {0};
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        for (size_t p = 0; p < word->patterns.length; p++) {
            const Tokens *pattern = word->patterns.at[p];
            if (pattern->length && page_upper(*pattern->at[0].text) && page_lower(pattern->at[0].text[1])) push(&found, (void *)pattern->at[0].text);
        }
    }
    for (size_t i = 0; i < program->declared.length; i++) {
        const Declared *entry = program->declared.at[i];
        if (entry->starts && page_upper(*entry->starts) && page_lower(entry->starts[1])) push(&found, (void *)entry->starts);
    }
    return found;
}
static const char *page_fact(const Declared *entry, const char *fact) {
    for (size_t f = 0; f + 1 < entry->facts.length; f += 2) if (!strcmp(entry->facts.at[f], fact)) return entry->facts.at[f + 1];
    return NULL;
}
static bool page_begins(const char *text, const char *word) {
    size_t length = strlen(word);
    return !strncmp(text, word, length) && page_blank(text[length]);
}
/* the languages, or the titles, that the file declares itself: they are not known before it is read */
typedef struct { const char *name; bool said, c; } PageOwn; /* `c`: a statement with C under it */
static List page_own(const List *lines, bool titles) {
    List found = {0};
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        bool language = page_begins(line->text, "language");
        if (!language && !page_begins(line->text, "statement")) continue;
        const char *name = page_skip(line->text + strlen(language ? "language" : "statement"));
        if (titles) { if (!language && is_title(name)) push(&found, (void *)name); continue; }
        PageOwn *own = take(sizeof *own);
        own->name = name;
        for (size_t h = 0; h < line->below.length; h++) {
            const Line *hook = line->below.at[h];
            if (page_begins(hook->text, "hook body")) { own->said = false; break; }
            for (size_t b = 0; b < hook->below.length; b++) {
                const char *text = ((Line *)hook->below.at[b])->text;
                own->said |= strstr(text, "[\"reads\"] is \"def\"") || strstr(text, "BODY_WORDS");
                own->c |= !language && (strstr(text, "[\"shared c\"] is true") || strstr(text, "[\"hook c\"] is true"));
            }
        }
        if (language || own->c) push(&found, own);
    }
    return found;
}
static bool page_has_place(const char *header, char place) {
    for (const char *s = header; s && *s; s++)
        if (*s == place && page_blank(s[1]) && (s == header || page_blank(s[-1]))) return true;
    return false;
}
/* whether the word at S starts a sentence with a capital: `Say`, and `N` where the word has no place N */
static bool page_starts(const Page *page, const char *s) {
    if (page_upper(*s) && s[1] == ' ') return !page_has_place(page->header, *s);
    if (!page_upper(*s) || !page_lower(s[1])) return false;
    size_t length = page_word(s);
    for (size_t i = 0; i < page->capitals->length; i++) {
        const char *one = page->capitals->at[i];
        if (page_word(one) == length && !strncmp(one, s, length)) return false;
    }
    return true;
}
static Line *page_line(const Line *from, const char *text) {
    Line *line = take(sizeof *line);
    *line = *from;
    line->text = text, line->below = (List){0}, line->about = 0;
    return line;
}
static List page_sentences(Page around, const List *lines);
/* what a line of the file is: the start of a word, with a body of sentences or of another language; lines of the kernel's or of C; or a sentence */
typedef enum { PAGE_SAID, PAGE_DEF, PAGE_OTHER, PAGE_RAW } PageKind;

static void page_named(Page *page, Line *line);
static void page_texts(Page *page, Line *line);
static void page_formulas(Page *page, Line *line);
static void page_raised(Page *page, Line *line);
static void page_piece(List *pieces, const Line *line, const char *start, int from) {
    Piece *piece = take(sizeof *piece);
    *piece = (Piece){from, (int)(start - line->text), line->number, line->text};
    push(pieces, piece);
}
/* the words up to the end of a sentence, or of one of its rules; the walk goes on after its sign */
static Line *page_words(Page *page, PageEnd *end) {
    const Line *first = page->lines->at[page->l], *line = first;
    const char *start = page->at, *s = start;
    Text joined = {0};
    List pieces = {0};
    page_piece(&pieces, line, start, 0);
    int depth = 0;
    char open = 0; /* the bracket not closed yet, and its line */
    const Line *opened = NULL;
    int opened_at = 0;
    for (;; s++) {
        if (*s == '"') {
            s = strchr(s + 1, '"');
            if (!s) PAGE_WRONG(page, line, NULL, "a text without its closing quote");
            continue;
        }
        if (strchr("([{", *s) && *s && !depth++) open = *s, opened = line, opened_at = (int)(s - line->text);
        if (*s && strchr(")]}", *s)) depth--;
        if (depth <= 0 && *s && strchr(".?:;", *s) && page_blank(s[1])) break;
        if (*s) continue;
        /* the line ends, and the sentence does not: it goes on in the next one */
        if (line->below.length) PAGE_WRONG(page, line, NULL, "what belongs to a sentence is under its `:`, or under a question's `?`, and this line ends with neither");
        const Line *next = page->l + 1 < page->lines->length ? page->lines->at[page->l + 1] : NULL;
        if (!next || next->number != line->number + 1 || page_starts(page, next->text)) {
            if (depth > 0) PAGE_WRONG(page, opened, under(opened, (Token){MARK, form("%c", open), opened_at, 1}), "a `%c` without its `%c`", open, open == '(' ? ')' : open == '[' ? ']' : '}');
            PAGE_WRONG(page, line, NULL, "this sentence has no end: put a `.` after it, or a `:` when something belongs to it");
        }
        add(&joined, "%s%s", start, *start ? " " : "");
        line = next, page->l++, start = line->text, s = start - 1;
        page_piece(&pieces, line, start, (int)joined.length);
    }
    size_t length = s - start;
    while (length && (start[length - 1] == ' ' || start[length - 1] == '\t')) length--;
    if (*s == '?' || *s == ';') add(&joined, "%.*s%c", (int)length, start, *s);
    else add(&joined, "%.*s", (int)length, start);
    char *text = joined.at ? joined.at : "";
    if (page_starts(page, text)) *text += 'a' - 'A';
    if (!*text || (*text == ';' && !text[1]) || (*text == '?' && !text[1])) PAGE_WRONG(page, line, NULL, "there is no sentence before this `%c`", *s);
    *end = *s == '.' ? PAGE_DOT : *s == ';' ? PAGE_OR : PAGE_OPENS;
    page->at = page_skip(s + 1);
    Line *made = page_line(first, text);
    made->pieces = pieces;
    const Line *told = page_line(made, form("%s", made->text));
    page_formulas(page, made);
    page_texts(page, made);
    page_raised(page, made);
    page_named(page, made);
    if (strcmp(told->text, made->text)) made->told = told;
    return made;
}
/* ---- `The part of card from 1 to end, where end is the length of card - 1.`: a part of a sentence said after it, by a name. It is read
 * where the name stands, as a part in brackets is: the value goes there, and `pieces` says where each part is in the file. */
typedef struct { const char *at; size_t length; } Span;
static bool page_letter(char c) { return page_upper(c) || page_lower(c) || (c >= '0' && c <= '9') || c == '_' || c == '-' || (unsigned char)c >= 0x80; }
/* past the words WORDS[from..to] at S, with blanks between them; NULL when they are not there */
static const char *page_said(const char *s, const Tokens *words, int from, int to) {
    for (int i = from; i < to; i++) {
        const char *one = words->at[i].text;
        size_t length = strlen(one);
        s = page_skip(s);
        if (strncmp(s, one, length) || (page_letter(one[length - 1]) && page_letter(s[length]))) return NULL;
        s += length;
    }
    return page_skip(s);
}
/* the first comma of S, up to END, outside brackets and texts, from which PAST is what follows: for WORDS, `where`, or for `and NAME is` */
static const char *page_comma(const char *s, const char *end, const Tokens *words, int name, bool more, const char **past) {
    static Token comma_and[] = {{MARK, ",", 0, 1}, {WORD, "and", 0, 3}};
    static const Tokens and = {comma_and, 2};
    int depth = 0;
    for (; s < end; s++) {
        if (*s == '"') { s = strchr(s + 1, '"'); if (!s) return NULL; continue; }
        depth += strchr("([{", *s) != NULL, depth -= strchr(")]}", *s) != NULL;
        if (depth || *s != ',') continue;
        if ((*past = page_said(s, words, 1, name))) return s;
        if (!more || !(*past = page_said(s, &and, 0, 2))) continue;
        const char *after = *past;
        while (page_letter(*after)) after++;
        if (after > *past && page_said(after, words, name + 1, words->length - 1)) return s;
    }
    return NULL;
}
/* where NAME stands in S, up to END, as a word outside texts; NULL when it does not */
static const char *page_stands(const char *s, const char *end, Span name) {
    for (const char *from = s; s < end; s++) {
        if (*s == '"') { s = strchr(s + 1, '"'); if (!s) return NULL; continue; }
        if (!strncmp(s, name.at, name.length) && !page_letter(s[name.length]) && (s == from || !page_letter(s[-1]))) return s;
    }
    return NULL;
}
typedef struct { Span name, value; bool used, open; } Named; /* a name, and what it is; `open`: its value is being put in its place */
typedef struct { Page *page; Line *line; const List *old; const char *start; Named named[8]; int count; Text text; List pieces; } Naming;
/* the letters FROM..TO of the sentence as it is written, next in the one that is made */
static void page_copied(Naming *n, const char *from, const char *to) {
    if (from >= to) return;
    int first = (int)(from - n->start), last = (int)(to - n->start);
    for (size_t i = 0; i < n->old->length; i++) {
        const Piece *piece = n->old->at[i], *next = i + 1 < n->old->length ? n->old->at[i + 1] : NULL;
        int begins = piece->from > first ? piece->from : first, ends = next && next->from < last ? next->from : last;
        if (begins >= ends) continue;
        Piece *made = take(sizeof *made);
        *made = (Piece){(int)n->text.length + begins - first, piece->at + begins - piece->from, piece->number, piece->of};
        push(&n->pieces, made);
    }
    add(&n->text, "%.*s", last - first, from);
}
static void page_bracket(Naming *n, const char *at, const char *bracket) { /* one the file does not have: it stands where AT does */
    size_t length = n->text.length;
    page_copied(n, at, at + 1);
    n->text.length = length, add(&n->text, "%s", bracket);
}
/* ---- `2 * (a + b)`: brackets are for formulas, with a sign in them or beside them. A sentence says its parts in words, and one that needs
 * it by a name after `where`. */
static bool page_sign(Token token) { return token.kind == SIGN || (token.kind == NUMBER && *token.text == '-') || (token.kind == MARK && !strstr(",;?.()[]{}", token.text)); }
/* whether TOKEN is a sign between two values that a word of the library is written with: `×`, `≤` */
static bool page_joins(const Program *program, Token token) {
    if (token.kind != WORD || (unsigned char)*token.text < 0x80) return false;
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        const Tokens *pattern = word->patterns.length ? word->patterns.at[0] : NULL;
        int n;
        if (pattern && pattern->length == 3 && is_slot(pattern->at[0].text, &n) && is_slot(pattern->at[2].text, &n) && !strcmp(pattern->at[1].text, token.text)) return true;
    }
    return false;
}
/* whether FROM..TO is written as a statement that is in brackets itself says: `(3 squared from lib/math)` */
static bool page_chooses(const Program *program, const Tokens *tokens, int from, int to) {
    for (size_t i = 0; i < program->declared.length; i++) {
        const Declared *entry = program->declared.at[i];
        const Tokens *words = &entry->words;
        if (strcmp(entry->kind, "statement") || words->length < 4 || strcmp(words->at[0].text, "(")) continue;
        bool all = true;
        for (int w = 1; w + 1 < words->length && all; w++) {
            if (page_upper(words->at[w].text[0])) continue;
            all = false;
            for (int t = from; t < to && !all; t++) all = tokens->at[t].kind == WORD && !strcmp(tokens->at[t].text, words->at[w].text);
        }
        if (all) return true;
    }
    return false;
}
/* whether a formula that brings in a name, `lim ln (ln x) as x → ∞`, starts before token TO: no name after `where` knows that one */
static bool page_brings(const Program *program, const Tokens *tokens, int to) {
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        for (size_t f = 0; f < word->facts.length; f++) {
            if (strcmp(((const FactKept *)word->facts.at[f])->name, "own name")) continue;
            const char *first = ((const Tokens *)word->patterns.at[0])->at[0].text;
            for (int t = 0; t < to; t++) if (!strcmp(tokens->at[t].text, first)) return true;
        }
    }
    return false;
}
static void page_formulas(Page *page, Line *line) {
    if (!strchr(line->text, '(')) return;
    Tokens tokens = tokens_of(line, line->text);
    for (int open = 0; open < tokens.length; open++) {
        if (tokens.at[open].kind != MARK || strcmp(tokens.at[open].text, "(")) continue;
        int close = open, depth = 0;
        bool sign = open && page_sign(tokens.at[open - 1]);
        for (; close < tokens.length; close++) {
            Token token = tokens.at[close];
            if (token.kind == MARK && strchr("([{", *token.text)) depth++;
            if (token.kind == MARK && strchr(")]}", *token.text) && !--depth) break;
            sign = sign || (depth == 1 && (page_sign(token) || page_joins(page->program, token)));
        }
        if (close == tokens.length) return; /* said where the sentence is read */
        const char *text = line->text, *in = text + tokens.at[open].at + 1, *end = text + tokens.at[close].at;
        const char *before = in - 1, *after = end + 1;
        sign |= close + 1 < tokens.length && page_sign(tokens.at[close + 1]);
        sign |= (unsigned char)*after >= 0x80 || (before > text && (unsigned char)before[-1] >= 0x80); /* `√(a)`, `(a)²` */
        if (sign || page_chooses(page->program, &tokens, open + 1, close) || page_brings(page->program, &tokens, open)) continue;
        if (before > text && page_letter(before[-1])) { /* `sqrt(2)`, as other languages say it: what it is here is said where it does not read */
            FactKept *kept = take(sizeof *kept);
            *kept = (FactKept){"in brackets", copy(in, (size_t)(end - in)), line};
            push(&line->facts, kept);
            continue;
        }
        PAGE_WRONG(page, line, under(line, (Token){MARK, "(", tokens.at[open].at, (int)(end + 1 - before)}),
                   "brackets are for formulas, as `2 * (a + b)`%s. Say this as `%s`", memchr(in, '"', (size_t)(end - in)) ? ", and a text has values in it, as `\"You have {chips} chips\"`" : "", brackets_said(line->text));
    }
}
/* ---- `"You have {chips} chips."`: a text with values in it is those parts joined, `("You have " chips " chips.")`. `{{` and `}}` are the signs themselves. */
/* the letters FROM..TO of a text, as a text of their own */
static void page_letters(Naming *n, const char *from, const char *to) {
    page_bracket(n, from, from[-1] == '"' ? "\"" : " \"");
    for (const char *s = from; s < to; s++) {
        if (*s != '{' && *s != '}') continue;
        page_copied(n, from, s + 1), from = ++s + 1; /* two of them are one */
    }
    page_copied(n, from, to);
    page_bracket(n, to, "\"");
}
static void page_text(Naming *n, const char *quote, const char *end) {
    bool after = false; /* the last part was a value */
    size_t parts = 0;
    bool joined = false; /* it has a value in it, and is no text alone */
    for (const char *s = quote + 1; s < end && !joined; s++)
        if (*s == '{' && *++s != '{') joined = true;
    if (joined) page_bracket(n, quote, "(");
    for (const char *s = quote + 1; s < end;) {
        const char *from = s;
        while (s < end && (*s != '{' || s[1] == '{')) {
            if (*s == '}' && s[1] != '}') PAGE_WRONG(n->page, n->line, NULL, "a `}` in a text without its `{`: write `}}` for the sign itself");
            s += *s == '{' || *s == '}' ? 2 : 1;
        }
        if (s > from) page_letters(n, from, s), after = false, parts++;
        if (s >= end) break;
        const char *value = page_skip(s + 1), *close = value;
        while (close < end && *close != '}') close++;
        if (close == end) PAGE_WRONG(n->page, n->line, NULL, "a `{` in a text without its `}`: what is in it has no text of its own, so name that after `where`. Write `{{` for the sign itself");
        const char *stop = close;
        while (stop > value && page_blank(stop[-1])) stop--;
        if (stop == value) PAGE_WRONG(n->page, n->line, NULL, "nothing is between `{` and `}`: say a value there, or write `{{}}` for the signs themselves");
        if (after || (!parts && close + 1 == end)) page_bracket(n, s, parts ? " \"\"" : "\"\""); /* a text all the same, and one between two values */
        bool one = true;
        for (const char *c = value; c < stop; c++) one &= page_letter(*c);
        page_bracket(n, s, one ? " " : " (");
        page_copied(n, value, stop);
        if (!one) page_bracket(n, close, ")");
        after = true, parts++, s = close + 1;
    }
    if (joined) page_bracket(n, end, ")");
}
static void page_texts(Page *page, Line *line) {
    if (!strpbrk(line->text, "{}")) return;
    List old = line->pieces;
    Naming n = {.page = page, .line = line, .old = &old, .start = line->text};
    const char *from = line->text;
    for (const char *s = strchr(from, '"'); s; s = strchr(from, '"')) {
        const char *end = strchr(s + 1, '"');
        size_t signs = strcspn(s + 1, "{}");
        page_copied(&n, from, s), from = end + 1;
        if (s + 1 + signs >= end) page_copied(&n, s, from);
        else page_text(&n, s, end);
    }
    page_copied(&n, from, from + strlen(from));
    line->text = n.text.at, line->pieces = n.pieces;
}
/* ---- `eˣ`, `2ⁿ⁺¹`, `10⁻²`: letters, digits and signs that are raised are what a phrase takes as raised, `POWER is raised`. They are written
 * there as what they are, `(2 raised to (n + 1))`. One that a phrase has as a sign of its own, as `²`, is that sign. */
static const struct { const char *raised, *is; } page_heights[] = {
    {"⁰", "0"}, {"¹", "1"}, {"²", "2"}, {"³", "3"}, {"⁴", "4"}, {"⁵", "5"}, {"⁶", "6"}, {"⁷", "7"}, {"⁸", "8"}, {"⁹", "9"},
    {"⁺", "+"}, {"⁻", "-"}, {"⁄", "/"}, {"⁽", "("}, {"⁾", ")"},
    {"ᵃ", "a"}, {"ᵇ", "b"}, {"ᶜ", "c"}, {"ᵈ", "d"}, {"ᵉ", "e"}, {"ᶠ", "f"}, {"ᵍ", "g"}, {"ʰ", "h"}, {"ⁱ", "i"}, {"ʲ", "j"}, {"ᵏ", "k"}, {"ˡ", "l"}, {"ᵐ", "m"},
    {"ⁿ", "n"}, {"ᵒ", "o"}, {"ᵖ", "p"}, {"ʳ", "r"}, {"ˢ", "s"}, {"ᵗ", "t"}, {"ᵘ", "u"}, {"ᵛ", "v"}, {"ʷ", "w"}, {"ˣ", "x"}, {"ʸ", "y"}, {"ᶻ", "z"},
    {"ᵅ", "α"}, {"ᵝ", "β"}, {"ᵞ", "γ"}, {"ᵟ", "δ"}, {"ᶿ", "θ"}, {"ᵠ", "φ"}, {"ᵡ", "χ"}
};
static const char *page_height(const char **s) { /* what the raised letter at S is, and S after it; NULL when it is none */
    if ((unsigned char)**s < 0xC2) return NULL;
    for (size_t i = 0; i < sizeof page_heights / sizeof *page_heights; i++) {
        size_t length = strlen(page_heights[i].raised);
        if (!strncmp(*s, page_heights[i].raised, length)) { *s += length; return page_heights[i].is; }
    }
    return NULL;
}
static bool page_is_raised(const char *s) { return page_height(&s); }
/* the first raised letter from FROM on, or TO */
static const char *page_first_raised(const char *from, const char *to) {
    while (from < to && ((unsigned char)*from < 0xC2 || !page_is_raised(from))) from++;
    return from;
}
/* the phrase that takes what is raised, and its own words between the two */
static const char *page_raises(const Program *program) {
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        for (size_t f = 0; f < word->facts.length; f++) {
            if (strcmp(((const FactKept *)word->facts.at[f])->name, "raised")) continue;
            const Tokens *pattern = word->patterns.at[0];
            Text own = {0};
            for (int p = 1; p + 1 < pattern->length; p++) add(&own, " %s", pattern->at[p].text);
            return own.at;
        }
    }
    return NULL;
}
/* what FROM..TO, all raised, is when it is not: a number right before a letter is times it, and a letter is the place of the word when it has one so */
static const char *page_lowered(const Page *page, const char *from, const char *to) {
    Text text = {0};
    char last = 0;
    while (from < to) {
        const char *is = page_height(&from);
        bool digit = *is >= '0' && *is <= '9', letter = !digit && !strchr("+-/()", *is), number = last >= '0' && last <= '9';
        bool value = number || last == ')' || last == 'a';
        if ((value && letter && last != 'a') || (value && *is == '(')) add(&text, " * ");
        if (*is == '-' && !value) { /* `⁻²` is a number, `⁻ˣ` is 0 less x */
            const char *after = from, *next = from < to ? page_height(&after) : "";
            add(&text, *next >= '0' && *next <= '9' ? "-" : "0 - ");
        } else if (strchr("+-/", *is)) add(&text, " %s ", is);
        else if (letter && !is[1] && last != 'a' && page_has_place(page->header, (char)(*is - 'a' + 'A'))) add(&text, "%c", *is - 'a' + 'A');
        else add(&text, "%s", is);
        last = letter ? 'a' : *is;
    }
    return text.at;
}
static void page_raised(Page *page, Line *line) {
    const char *own = NULL;
    if (!*page_first_raised(line->text, line->text + strlen(line->text)) || !(own = page_raises(page->program))) return;
    List old = line->pieces;
    Naming n = {.page = page, .line = line, .old = &old, .start = line->text};
    Tokens tokens = tokens_of(line, line->text);
    const char *done = line->text;
    for (int t = 0; t < tokens.length; t++) {
        const Token *token = &tokens.at[t];
        const char *begins = line->text + token->at, *ends = begins + token->length, *from = page_first_raised(begins, ends);
        if (token->kind == STRING || begins < done) continue;
        if (from == ends) continue;
        const char *to = from;
        while (page_height(&to)) {}
        if (token->kind == SIGN && from == begins && to == ends) continue; /* `x²`, a sign a phrase has */
        int base = t; /* what is raised: what stands right before it, a name, a number or brackets */
        if (from == begins) {
            if (!t || line->text + tokens.at[t - 1].at + tokens.at[t - 1].length != begins) continue;
            base = t;
            int depth = 0;
            do {
                base--;
                if (tokens.at[base].kind == MARK) depth += strchr(")]", *tokens.at[base].text) ? 1 : strchr("([", *tokens.at[base].text) ? -1 : 0;
            } while (depth > 0 && base);
        }
        const char *what = line->text + tokens.at[base].at;
        if (what < done) continue;
        page_copied(&n, done, what), page_bracket(&n, what, "("), page_copied(&n, what, from);
        page_bracket(&n, from, form("%s (", own)), page_bracket(&n, from, page_lowered(page, from, to)), page_bracket(&n, from, "))");
        done = to;
    }
    page_copied(&n, done, done + strlen(done));
    line->text = n.text.at, line->pieces = n.pieces;
}
static void page_put(Naming *n, const char *from, const char *to) {
    while (from < to) {
        const char *first = NULL;
        Named *named = NULL;
        for (int i = 0; i < n->count; i++) {
            const char *at = page_stands(from, to, n->named[i].name);
            if (at && (!first || at < first)) first = at, named = &n->named[i];
        }
        page_copied(n, from, first ? first : to);
        if (!first) return;
        Span name = named->name, value = named->value;
        bool one = true; /* a value of one word needs no brackets */
        for (size_t i = 0; i < value.length; i++) one &= page_letter(value.at[i]);
        if (named->open) PAGE_WRONG(n->page, n->line, NULL, "`%.*s` is what it is said to be: say it without its own name, or take another name", (int)name.length, name.at);
        if (named->used && !one)
            PAGE_WRONG(n->page, n->line, NULL, "`%.*s` stands twice in this sentence, and what it is would be worked out twice: set it in a sentence before this one, `%.*s is %.*s`",
                       (int)name.length, name.at, (int)name.length, name.at, (int)value.length, value.at);
        named->used = named->open = true;
        if (!one) page_bracket(n, first, "(");
        page_put(n, value.at, value.at + value.length);
        named->open = false;
        if (!one) page_bracket(n, value.at + value.length - 1, ")");
        from = first + name.length;
    }
}
/* the statement whose hook sets `names`, as `SENTENCE, where NAME is VALUE`, and which of its words the name is; NULL when there is none */
static const Declared *page_namer(const Program *program, int *name) {
    for (size_t i = 0; i < program->declared.length; i++) {
        const Declared *entry = program->declared.at[i];
        const char *names = strcmp(entry->kind, "statement") ? NULL : page_fact(entry, "names");
        for (int t = 2; names && t + 2 < entry->words.length; t++)
            if (!strcmp(entry->words.at[t].text, names) && !strcmp(entry->words.at[1].text, ",")) return *name = t, entry;
    }
    return NULL;
}
static void page_named(Page *page, Line *line) {
    if (!page->namer) return;
    const Tokens *words = &page->namer->words;
    const char *text = line->text, *end = text + strlen(text), *past;
    char sign = end > text && strchr("?;", end[-1]) ? *--end : 0;
    const char *stop = page_comma(text, end, words, page->name, false, &past);
    if (!stop) return;
    List old = line->pieces;
    Naming n = {.page = page, .line = line, .old = &old, .start = text};
    for (const char *comma = stop; comma;) {
        const char *name = past, *after = name;
        while (page_letter(*after)) after++;
        const char *value = after > name ? page_said(after, words, page->name + 1, words->length - 1) : NULL;
        comma = value ? page_comma(value, end, words, page->name, true, &past) : NULL;
        const char *ends = comma ? comma : end;
        while (value && ends > value && page_blank(ends[-1])) ends--;
        if (!value || ends <= value)
            PAGE_WRONG(page, line, NULL, "after `where` comes a name of this sentence and what it is: `say half, where half is total / 2`. To take only some of a list, say `each ... in ... that ...`");
        if (n.count == 8) PAGE_WRONG(page, line, NULL, "this sentence has more than 8 names after `where`: set some in sentences before it");
        for (int i = 0; i < n.count; i++)
            if (n.named[i].name.length == (size_t)(after - name) && !strncmp(n.named[i].name.at, name, after - name)) PAGE_WRONG(page, line, NULL, "`%.*s` is said twice after `where`", (int)(after - name), name);
        n.named[n.count++] = (Named){{name, after - name}, {value, ends - value}, false, false};
    }
    page_put(&n, text, stop);
    for (int i = 0; i < n.count; i++) {
        const Named *named = &n.named[i];
        if (!named->used) PAGE_WRONG(page, line, NULL, "`%.*s` does not stand in the sentence before `where`", (int)named->name.length, named->name.at);
        FactKept *kept = take(sizeof *kept);
        *kept = (FactKept){"named", copy(named->name.at, named->name.length), line};
        push(&line->facts, kept);
    }
    if (sign) add(&n.text, "%c", sign);
    line->text = n.text.at, line->pieces = n.pieces;
}
/* to the next line when this one is done: false when there is none */
static bool page_next(Page *page) {
    if (*page->at) return true;
    if (++page->l >= page->lines->length) return false;
    page->at = ((Line *)page->lines->at[page->l])->text;
    return true;
}
static void page_no_more_under(const Page *page, const Line *line) {
    if (!*page->at && line->below.length) PAGE_WRONG(page, line->below.at[0], NULL, "this is under a sentence that has ended: end that one with `:` when this belongs to it");
}
/* one sentence, with what belongs to it under it */
static Line *page_sentence(Page *page) {
    PageEnd end;
    const Line *line = page->lines->at[page->l];
    if (line->about && line->about < line->below.length) PAGE_WRONG(page, line->below.at[line->about], NULL, "this indentation matches no line above");
    Line *made = page_words(page, &end), *last = made;
    line = page->lines->at[page->l];
    while (end == PAGE_OR) { /* what comes after `;` is under the rule before it */
        page_no_more_under(page, line);
        if (!page_next(page)) PAGE_WRONG(page, line, NULL, "after a `;` comes another rule, or `otherwise`");
        Line *rule = page_words(page, &end);
        line = page->lines->at[page->l];
        if (end == PAGE_OPENS) PAGE_WRONG(page, line, NULL, "a rule takes no lines under it: say what it does before its `when`");
        if (end == PAGE_DOT) rule->text = form("%s;", rule->text);
        push(&last->below, rule), last = rule;
    }
    if (end == PAGE_DOT) { page_no_more_under(page, line); return made; }
    if (is_title(line->text)) { /* a title stays as it is; one that nothing declares does too, for the kernel to say so */
        bool known = !line->below.length;
        for (size_t i = 0; i < page->titles->length; i++) known |= !strcmp(page->titles->at[i], line->text);
        if (known) { made->text = line->text, made->below = page_sentences(*page, &line->below); return made; }
    }
    if (*page->at) push(&made->below, page_sentence(page));
    else if (line->below.length) made->below = page_sentences(*page, &line->below);
    else PAGE_WRONG(page, line, NULL, "nothing comes after this sentence, and its `%s` says that something does", made->text[strlen(made->text) - 1] == '?' ? "?" : ":");
    return made;
}
/* LINE in the place of what was wrong in it */
static Line *page_wrong(const Line *line) {
    Line *made = page_line(line, "");
    *(made->wrong = take(sizeof *made->wrong)) = page_said_wrong;
    return made;
}
static bool page_ruled(const char *text) { return text[strlen(text) - 1] == ';'; }
/* The rules that are the last sentence of a word end it: a line each, one after another, with its dot (`RULE when QUESTION.`). */
static void page_last(List *lines) {
    Line *last = lines->length ? lines->at[lines->length - 1] : NULL;
    if (!last) return;
    if (last->text[strlen(last->text) - 1] == '?') { page_last(&last->below); return; }
    if (!page_ruled(last->text)) return;
    lines->length--;
    for (Line *rule = last; rule; rule = rule->below.length ? rule->below.at[0] : NULL) {
        push(lines, page_line(rule, form("%.*s.", (int)strlen(rule->text) - 1, rule->text)));
    }
}
static PageKind page_kind(const Program *program, const List *own, const char *text);
static Line *page_header(Page page, const Line *line, bool body_said);
/* whether line L of the page is the start of a word: no sign ends it, and lines are under it, or under the one after it that shares them */
static bool page_starts_word(const Page *page, size_t l) {
    for (; l < page->lines->length; l++) {
        const Line *line = page->lines->at[l];
        if (strchr(".?:;", line->text[strlen(line->text) - 1])) return false;
        PageKind kind = page_kind(page->program, page->own, line->text);
        if (kind != PAGE_DEF && kind != PAGE_OTHER) return false;
        if (line->below.length) return true;
    }
    return false;
}
/* `Def A does B` is `def A does B`: the start of a word may have a capital, as a sentence may */
static void page_small(Page page, const List *lines) {
    page.lines = lines;
    for (size_t l = lines->length; l-- > 0;) { /* the last first, as words in a row share the lines under the last */
        Line *line = lines->at[l];
        if (!page_starts(&page, line->text)) continue;
        const char *written = line->text;
        char *small = form("%s", written);
        changes(&line->text, sizeof line->text);
        *small += 'a' - 'A', line->text = small;
        if (!page_starts_word(&page, l)) line->text = written;
    }
}
/* a word written where a sentence is, HERE if one may be; NULL when there is none */
static Line *page_nested(const Page *page, bool here) {
    const Line *line = page->lines->at[page->l];
    if (page->at != line->text || !page_starts_word(page, page->l)) return NULL;
    if (!here) PAGE_WRONG(page, line, NULL, "a word starts at the margin, or right in the body of another word, no further in");
    Line *made = page_header(*page, line, page_kind(page->program, page->own, line->text) == PAGE_DEF);
    made->nested = true;
    return made;
}
static List page_sentences(Page around, const List *lines) {
    List made = {0};
    if (!lines->length) return made;
    Page page = around;
    bool nests = page.nests;
    page.lines = lines, page.l = 0, page.at = ((Line *)lines->at[0])->text, page.nests = false;
    do {
        Line *word = page_nested(&page, nests);
        if (word) page.at = "";
        push(&made, word ? word : page_sentence(&page));
    } while (page_next(&page));
    return made;
}

static PageKind page_kind(const Program *program, const List *own, const char *text) {
    size_t length;
    if (page_begins(text, "language") || page_begins(text, "statement") || page_begins(text, "mistake")) return PAGE_RAW;
    for (size_t i = 0; i < own->length; i++) {
        const PageOwn *one = own->at[i];
        if (one->c && !strcmp(text, one->name)) return PAGE_RAW;
        if (!strncmp(text, one->name, length = strlen(one->name)) && (text[length] == ' ' || text[length] == '[') && !one->c) return one->said ? PAGE_DEF : PAGE_OTHER;
    }
    for (size_t i = program->declared.length; i-- > 0;) {
        const Declared *entry = program->declared.at[i];
        if (!strcmp(entry->kind, "language") && !strncmp(text, entry->name, length = strlen(entry->name)) && (text[length] == ' ' || text[length] == '[')) {
            const char *reads = page_fact(entry, "reads");
            return reads && !strcmp(reads, "def") && !page_fact(entry, "written by") ? PAGE_DEF : PAGE_OTHER;
        }
        if (!strcmp(entry->kind, "statement") && !strcmp(entry->name, text) && (page_fact(entry, "shared c") || page_fact(entry, "hook c"))) return PAGE_RAW;
    }
    return PAGE_SAID;
}
/* the lines under a word: what is said of it, its body, and what always holds */
static Line *page_header(Page page, const Line *line, bool body_said) {
    Line *made = page_line(line, line->text);
    page.header = page.header ? form("%s %s", page.header, line->text) : line->text;
    List about = {0}, body = {0}, holds = {0};
    bool title = false;
    for (size_t i = 0; i < line->below.length; i++) {
        Line *one = line->below.at[i];
        for (size_t t = 0; i >= line->about && t < page.titles->length; t++) title |= !strcmp(one->text, page.titles->at[t]);
        push(i < line->about ? &about : !title ? &body : &holds, one);
    }
    made->below = page_sentences(page, &about), made->about = made->below.length;
    Page in = page;
    in.nests = true;
    if (body_said) page_small(in, &body);
    List rest = body_said ? page_sentences(in, &body) : body, words = {0};
    if (body_said) { /* the words in it are no part of what it says */
        List said = {0};
        for (size_t i = 0; i < rest.length; i++) push(((Line *)rest.at[i])->nested ? &words : &said, rest.at[i]);
        page_last(&said), rest = said;
    }
    for (size_t i = 0; i < words.length; i++) push(&rest, words.at[i]);
    for (size_t i = 0; i < rest.length; i++) push(&made->below, rest.at[i]);
    rest = page_sentences(page, &holds);
    for (size_t i = 0; i < rest.length; i++) push(&made->below, rest.at[i]);
    return made;
}
/* sentences read as a whole: what is wrong in one takes the place of them all */
static List page_whole(Page page, const Line *line, const List *lines) {
    jmp_buf back;
    page.back = &back;
    if (!mark_back(back)) return page_sentences(page, lines);
    List wrong = {0};
    push(&wrong, page_wrong(line));
    return wrong;
}
/* what a library declares is the kernel's to read, but for a hook written in def-phrase, `hook define WORD` */
static Line *page_entry(Page page, Line *line) {
    for (size_t i = 0; i < line->below.length; i++) {
        Line *hook = line->below.at[i];
        const char *name = strrchr(hook->text, ' ');
        if (page_begins(hook->text, "hook") && page_upper(name[1])) hook->below = page_whole(page, hook, &hook->below);
    }
    return line;
}
/* the header with what is wrong under it for its body: the word is known, and its body does not read */
static Line *page_header_or_wrong(Page page, const Line *line, bool body_said) {
    jmp_buf back;
    page.back = &back;
    if (!mark_back(back)) return page_header(page, line, body_said);
    Line *made = page_line(line, line->text);
    push(&made->below, page_wrong(line));
    return made;
}
/* the sentences of the program: one that is wrong takes its line with it, and the next line starts another */
static void page_program(Page around, const List *lines, List *made) {
    if (!lines->length) return;
    Page *page = take(sizeof *page);
    jmp_buf back;
    *page = around, page->back = &back, page->lines = lines, page->at = ((Line *)lines->at[0])->text;
    if (mark_back(back)) {
        push(made, page_wrong(lines->at[page->l < lines->length ? page->l : lines->length - 1]));
        page->at = "";
        if (!page_next(page)) return;
    }
    do {
        page_nested(page, false);
        push(made, page_sentence(page));
    } while (page_next(page));
}
static void page_of(Program *program, List *lines) {
    List made = {0}, said = {0}, capitals = page_capitals(program), own = page_own(lines, false), titles = page_own(lines, true);
    push(&titles, (void *)title_of(program));
    Page page = {.program = program, .capitals = &capitals, .titles = &titles, .own = &own};
    page.namer = page_namer(program, &page.name);
    page_small(page, lines);
    for (size_t i = 0; i <= lines->length; i++) {
        Line *line = i < lines->length ? lines->at[i] : NULL;
        PageKind kind = line ? page_kind(program, &own, line->text) : PAGE_RAW;
        if (kind == PAGE_SAID) { push(&said, line); continue; }
        page_program(page, &said, &made);
        said = (List){0};
        if (line) push(&made, kind == PAGE_RAW ? page_entry(page, line) : page_header_or_wrong(page, line, kind == PAGE_DEF));
    }
    *lines = made;
}
