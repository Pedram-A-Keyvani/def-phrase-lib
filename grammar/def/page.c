/* The sentences of a file, made the lines the reader knows: one line for each, with what belongs to it under it. A sentence ends
 * with its dot, not with its line. After a `?` or a `:` comes what belongs to it: one sentence beside it, or several indented under
 * it. `;` is between rules. It is one walk over the file's letters, while compiling, so the app is the same as from such lines. */
#include "def.h"
#include <setjmp.h>

/* where the walk is: the letter AT of the text of line L, one of LINES */
typedef struct { Program *program; const List *lines; size_t l; const char *at; const char *header; const List *capitals, *titles, *own; jmp_buf *back; bool nests; } Page; /* nests: these are the lines of a word's body, which may have words of its own */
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
/* whether the word at S starts a sentence with a capital: `Say`, and `A` where the word has no place A */
static bool page_starts(const Page *page, const char *s) {
    if (*s == 'A' && s[1] == ' ') return !page_has_place(page->header, 'A');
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
    return made;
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

static const char *page_fact(const Declared *entry, const char *fact) {
    for (size_t f = 0; f + 1 < entry->facts.length; f += 2) if (!strcmp(entry->facts.at[f], fact)) return entry->facts.at[f + 1];
    return NULL;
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
    if (!setjmp(back)) return page_sentences(page, lines);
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
    if (!setjmp(back)) return page_header(page, line, body_said);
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
    if (setjmp(back)) {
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
