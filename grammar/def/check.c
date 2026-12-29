/* `def-phrase check PROGRAM`: what could be cleaner in the words the program defines itself (not
 * those of its packages). A word is either vocabulary, said again and again, or a step of the job,
 * said once to name what happens; each is short. It reports
 *   - a word nothing uses (lines run while compiling count too);
 *   - a word used once that takes many things: a step carrying the state of the job around;
 *   - a phrase of many words;
 *   - lines that come again, in the same order, in two places: a word not written yet.
 *   - a value said twice, `with bet bet`, where `with bet` says it;
 *   - a word with no comment over it;
 *   - a word told in the story of an app, and a file that lies beside it: a chapter has a folder of its own.
 * Each finding is a line `FILE:LINE: what`; the exit status is 1 when there is one. */
#include "def.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MOST_PLACES_ONCE = 2, /* a word used once that takes more than this carries state around */
    MOST_WORDS = 6,       /* a phrase of more words than this is hard to say */
    FEWEST_LINES = 2,     /* lines that come again this many in a row or more */
};

typedef struct { const char *file; int line; const char *what; size_t place; /* among those found */ } Finding;
static List findings; /* of Finding */
static void found(const Line *line, const char *what) {
    Finding *f = take(sizeof *f);
    *f = (Finding){line->file, line->number, what, findings.length};
    push(&findings, f);
}
static int by_place(const void *a, const void *b) {
    const Finding *x = *(Finding *const *)a, *y = *(Finding *const *)b;
    int c = strcmp(x->file, y->file);
    if (!c) c = x->line - y->line;
    return c ? c : x->place < y->place ? -1 : 1; /* qsort puts what is alike in any order */
}

static bool own(const Line *line) { return line && line->source && !in_package(line->source->path); }
static const char *phrase_said(const Word *word, const Tokens *pattern) {
    Text said = {0};
    for (int t = 0, n; t < pattern->length; t++)
        add(&said, "%s%s", t && !beside(pattern, t) ? " " : "", is_slot(pattern->at[t].text, &n) && word->names[n] ? place_text(word, pattern->at[t]) : pattern->at[t].text);
    return said.at;
}

static int *uses; /* how often each word is used, by its number */

/* ---- lines that come again: each block of def-phrase lines is a run of texts */
typedef struct { List lines; } Run; /* of Line */
static List runs; /* of Run */
static void runs_of(const List *lines) {
    Run *run = take(sizeof *run);
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        push(&run->lines, line);
        if (line->below.length) runs_of(&line->below);
    }
    if (run->lines.length >= FEWEST_LINES) push(&runs, run);
}
static const char *text_at(const Run *run, size_t i) { return ((Line *)run->lines.at[i])->text; }
/* how many lines from a[i] and b[j] are the same */
static size_t same(const Run *a, size_t i, const Run *b, size_t j) {
    size_t n = 0;
    while (i + n < a->lines.length && j + n < b->lines.length && (a != b || i + n < j) && !strcmp(text_at(a, i + n), text_at(b, j + n))) n++;
    return n;
}
static void repeated(void) {
    for (size_t r = 0; r < runs.length; r++) {
        const Run *a = runs.at[r];
        for (size_t i = 0; i < a->lines.length; i++) {
            for (size_t s = r; s < runs.length; s++) {
                const Run *b = runs.at[s];
                for (size_t j = s == r ? i + 1 : 0; j < b->lines.length; j++) {
                    size_t n = same(a, i, b, j);
                    if (n < FEWEST_LINES) continue;
                    /* only the longest: not the same lines one further on */
                    if (i > 0 && j > 0 && !strcmp(text_at(a, i - 1), text_at(b, j - 1)) && (a != b || i - 1 < j - 1)) continue;
                    const Line *first = a->lines.at[i], *again = b->lines.at[j];
                    const char *slash = strrchr(again->file, '/');
                    found(first, form("these %zu lines come again at %s:%d (`%s` ...): a word could say them once",
                                      n, slash ? slash + 1 : again->file, again->number, first->text));
                }
            }
        }
    }
}

/* an app is its story, the file it starts in, and its chapters, each a folder of its own */
static bool is_story(const Source *source) {
    const char *slash = strrchr(source->path, '/'), *start = start_of(app_folder(source->path));
    return start && !strcmp(start, slash ? slash + 1 : source->path);
}
static void files_beside(const Source *story) {
    const char *slash = strrchr(story->path, '/');
    size_t folder = slash ? slash + 1 - story->path : 0;
    if (!is_story(story)) return;
    List all = {0}; /* the files it uses, and those they use */
    push(&all, (void *)story);
    for (size_t i = 0; i < all.length; i++) {
        const Source *source = all.at[i];
        for (size_t u = 0; u < source->uses.length; u++) {
            bool known = false;
            for (size_t k = 0; k < all.length && !known; k++) known = all.at[k] == source->uses.at[u];
            if (!known) push(&all, source->uses.at[u]);
        }
        const char *path = source->path;
        if (source == story || strncmp(path, story->path, folder) || strchr(path + folder, '/') || in_package(path)) continue;
        const char *chapter = copy(path + folder, strlen(path + folder) - strlen(".def"));
        const Line top = {.file = path, .number = 1};
        found(&top, form("`%s` lies beside the story: a chapter has a folder of its own, `%s/%s.def`, with all it needs, and `%s` still brings it", chapter, chapter, chapter, chapter));
    }
}
/* the sentences that say a value twice: `with bet bet` */
static void twice_in(const List *statements);
static void twice(const Line *line, Tokens tokens, const Node *node) {
    if (!node) return;
    twice_in(&node->block);
    for (int i = 0; node->what == CALL && i < node->length; i++) {
        if (times_said(node->word, tokens, node, i) == 2) {
            const char *said = tokens.at[node->at[i]->from].text;
            found(line, form("`%s %s`: say it once, `%s`, and it is the value of that name", said, said, said));
        }
        twice(line, tokens, node->at[i]);
    }
}
static void twice_in(const List *statements) {
    for (size_t i = 0; i < statements->length; i++) {
        const Statement *statement = statements->at[i];
        if (own(statement->line)) twice(statement->line, tokens_of(statement->line, statement->line->text), statement->node);
        twice_in(&statement->block);
    }
}
int check_program(Program *program) {
    Body *main = read_all(program);
    const bool app = is_story(program->top);
    uses = take((program->words.length + 1) * sizeof *uses);
    count_uses(program, main, uses);
    for (size_t i = 0; i < program->words.length; i++)
        if (((Word *)program->words.at[i])->used_while_compiling) uses[i]++;
    for (size_t i = 0; i < program->words.length; i++) {
        const Word *word = program->words.at[i];
        if ((word->does != TREE && word->does != CCODE) || !own(word->line) || word->line->words_of) continue; /* what a line of the program made, `a size has width and height`, is not said by hand */
        for (size_t k = 0; k < word->patterns.length; k++) {
            const Line *header = word->headers.at[k];
            const Tokens *pattern = word->patterns.at[k];
            const char *said = phrase_said(word, pattern);
            if (pattern->length > MOST_WORDS)
                found(header, form("`%s` has %d words: a shorter phrase is easier to say", said, pattern->length));
        }
        const char *said = phrase_said(word, word->patterns.at[0]);
        if (!word->within && !comment_over(word->line->source->path, word->line->number).length) /* one inside another is a step of that one's story */
            found(word->line, form("`%s` has no comment over it: one sentence that says what it gives or does, and an `Example:` with its value", said));
        if (app && !word->within && word->line->source == program->top)
            found(word->line, form("`%s` is told in the story: its place is a chapter, a folder for its subject, `SUBJECT/SUBJECT.def`, and `SUBJECT` under `resources` here", said));
        const int places = word->takes - __builtin_popcount(word->around); /* of its own */
        if (!uses[i]) found(word->line, form("`%s` is not used", said));
        else if (uses[i] == 1 && places > MOST_PLACES_ONCE)
            found(word->line, form("`%s` is used once and takes %d things: give it one table of them, or let it do less", said, places));
        if (word->does == TREE) runs_of(&word->line->below);
        if (word->does == TREE && word->body) twice_in(&word->body->lines);
    }
    List top = {0};
    for (size_t i = 0; i < program->main.length; i++)
        if (own(program->main.at[i])) push(&top, program->main.at[i]);
    runs_of(&top);
    repeated();
    twice_in(&main->lines);
    files_beside(program->top);
    if (findings.length) qsort(findings.at, findings.length, sizeof *findings.at, by_place);
    for (size_t i = 0; i < findings.length; i++) {
        const Finding *f = findings.at[i];
        printf("%s:%d: %s\n", f->file, f->line, f->what);
    }
    printf("%zu finding%s\n", findings.length, findings.length == 1 ? "" : "s");
    return findings.length ? 1 : 0;
}
