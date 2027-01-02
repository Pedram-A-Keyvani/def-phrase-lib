/* `def-phrase read FILE`: how each sentence of the file is read, for a tool to show.
 *   LINE \t OWN \t PARTS \t PHRASE      (one for each word of the sentence)
 *   LINE \t = \t TEXT \t TEXT with the grouping in parentheses \t PLACES
 * OWN are the word's own words and PARTS what fills it, each `from-to` letters of TEXT; a word that is both is in both (`with bet`, for
 * `with bet BET`). PLACES is where TEXT is in
 * the file, each `FROM:LINE:AT`: from its letter FROM it is on LINE, at letter AT after its indentation. All count from 0, but a line from 1. */
#include "def.h"
#include <stdio.h>
#include <string.h>

static bool mark(Tokens tokens, int i, const char *text) { return tokens.at[i].kind == MARK && !strcmp(tokens.at[i].text, text); }
/* a part written in parentheses takes them with it, as far as its word's own range, and what chooses in them: `(1 + 2 from lib/math)` */
/* NODE as the line says it: a phrase that another stands in for (read/slopes.c) is a place of that one */
static const Node *as_said(const Node *node) { return node && node->word && has_fact(node->word, "slope else") ? node->at[place_of_fact(node->word, "slope else")] : node; }
static void widen(Tokens tokens, const Node *inside, int *from, int *to) {
    *from = inside->from, *to = inside->to;
    for (int i = 0; inside->to <= inside->from && inside->what == CALL && i < inside->length; i++) { /* no words of its own: those of its parts */
        int start, end;
        if (!inside->at[i]) continue;
        widen(tokens, as_said(inside->at[i]), &start, &end);
        if (end > start && (*to <= *from || start < *from)) *from = start;
        if (end > *to) *to = end;
    }
    if (*to <= *from) return;
    if (*from > 0 && *to < tokens.length && mark(tokens, *from - 1, "(")) {
        int end = *to;
        for (int depth = 1; end < tokens.length; end++)
            if (!(depth += mark(tokens, end, "(") - mark(tokens, end, ")"))) break;
        if (end < tokens.length) *to = end;
    }
    while (*from > 0 && *to < tokens.length && mark(tokens, *from - 1, "(") && mark(tokens, *to, ")")) --*from, ++*to;
}
static int letters_to(const char *text, int at) {
    int letters = 0;
    for (int i = 0; i < at; i++) letters += (text[i] & 0xC0) != 0x80;
    return letters;
}
static void span(Text *out, const char *text, Tokens tokens, int from, int to) {
    add(out, "%s%d-%d", out->length ? "," : "", letters_to(text, tokens.at[from].at), letters_to(text, tokens.at[to - 1].at + tokens.at[to - 1].length));
}
static const char *where_of(const Line *line) {
    Text said = {0};
    for (size_t i = 0; i < line->pieces.length; i++) {
        const Piece *piece = line->pieces.at[i];
        add(&said, "%s%d:%d:%d", i ? "," : "", letters_to(line->text, piece->from), piece->number, letters_to(piece->of, piece->at));
    }
    return said.at ? said.at : "";
}
/* the word's phrase as written: the one whose fixed words are those the line has */
static const char *phrase_of(const Word *word, Tokens tokens, const char *own) {
    const char *first = NULL;
    for (size_t k = 0; k < word->patterns.length; k++) {
        const Tokens *pattern = word->patterns.at[k];
        Text said = {0};
        int n, t = 0;
        bool fits = true;
        for (int p = 0; p < pattern->length; p++) {
            bool slot = is_slot(pattern->at[p].text, &n);
            add(&said, "%s%s", p && !beside(pattern, p) ? " " : "", slot && word->names[n] ? place_text(word, pattern->at[p]) : pattern->at[p].text);
            if (slot) continue;
            while (t < tokens.length && !(own[t] && !strcmp(tokens.at[t].text, pattern->at[p].text))) t++;
            fits &= t++ < tokens.length;
        }
        if (fits) return said.at;
        if (!first) first = said.at;
    }
    return first ? first : "";
}
/* whether the word of WORD's phrase right before its place N is TEXT: `that` of `each ITEM in ITEMS that QUESTION` */
static bool word_before(const Word *word, int n, const char *text) {
    int at;
    for (size_t p = 0; p < word->patterns.length; p++) {
        const Tokens *pattern = word->patterns.at[p];
        for (int t = 1; t < pattern->length; t++)
            if (is_slot(pattern->at[t].text, &at) && at == n && !strcmp(pattern->at[t - 1].text, text)) return true;
    }
    return false;
}
static void shown_phrases(const Program *program, const Line *line, Tokens tokens, const Node *node, int *opens, int *closes, bool root, bool print) {
    node = as_said(node);
    if (!node) return;
    if (node->word && node->to > node->from) {
        char *own = take(tokens.length + 1);
        memset(own + node->from, 1, node->to - node->from);
        Text parts = {0}, fixed = {0};
        int around = -1, first = node->to; /* the place that has all of it, `the price of each item in basket`, and where the first of the others starts */
        for (int i = 0; i < node->length; i++) {
            const Node *inside = as_said(node->at[i]);
            int from, to;
            if (!inside) continue;
            widen(tokens, inside, &from, &to);
            if (to <= from) continue;
            if (from < node->from || to > node->to) from = inside->from, to = inside->to;
            if (to - from > 1 && word_before(node->word, i, tokens.at[from].text)) from++; /* it is that word, and what is asked about */
            if (from == node->from && to == node->to) around = i;
            else if (from < first) first = from;
            if (around != i && times_said(node->word, tokens, node, i) != 1) memset(own + from, 0, to - from); /* `with bet` is a word of the phrase and its value */
            span(&parts, line->text, tokens, from, to);
        }
        if (around >= 0) memset(own + node->from, 0, (first < node->to ? first - 1 : node->to) - node->from); /* its own words are around the others */
        for (int i = node->from; i < node->to; i++)
            if (own[i] && tokens.at[i].length) span(&fixed, line->text, tokens, i, i + 1);
        if (print) printf("%d\t%s\t%s\t%s\n", line->number, fixed.length ? fixed.at : "", parts.length ? parts.at : "", phrase_of(node->word, tokens, own));
        if (!root && !(node->from > 0 && node->to < tokens.length && mark(tokens, node->from - 1, "(") && mark(tokens, node->to, ")")))
            opens[node->from]++, closes[node->to - 1]++;
    }
    for (int i = 0; i < node->length; i++) shown_phrases(program, line, tokens, node->at[i], opens, closes, false, print);
}
/* the line with its grouping in parentheses, and how many groups it has */
static const char *grouped(const Program *program, const Line *line, const Node *node, bool print, int *groups) {
    Tokens tokens = tokens_of(line, line->text);
    int *opens = take((tokens.length + 1) * sizeof(int)), *closes = take((tokens.length + 1) * sizeof(int));
    shown_phrases(program, line, tokens, node, opens, closes, true, print);
    Text said = {0};
    int copied = 0;
    *groups = 0;
    for (int t = 0; t < tokens.length; t++) {
        add(&said, "%.*s", tokens.at[t].at - copied, line->text + copied);
        for (int n = 0; n < opens[t]; n++) add(&said, "(");
        add(&said, "%.*s", tokens.at[t].length, line->text + tokens.at[t].at);
        for (int n = 0; n < closes[t]; n++) add(&said, ")");
        copied = tokens.at[t].at + tokens.at[t].length;
        *groups += opens[t];
    }
    return tokens.length ? form("%.*s\t%s", copied, line->text, said.at) : NULL;
}
const char *read_as(const Program *program, const Line *line, const Node *node) {
    int groups;
    const char *both = node ? grouped(program, line, node, false, &groups) : NULL;
    return both && groups >= 2 ? strchr(both, '\t') + 1 : NULL;
}
static void lines_of(const Program *program, const List *statements);
/* the lines a word holds, as those under `if`, `repeat` and `until`, wherever it stands in the sentence */
static void lines_held(const Program *program, const Node *node) {
    if (!node) return;
    lines_of(program, &node->block);
    for (int i = 0; node->what == CALL && i < node->length; i++) lines_held(program, node->at[i]);
}
static void lines_of(const Program *program, const List *statements) {
    for (size_t i = 0; i < statements->length; i++) {
        const Statement *statement = statements->at[i];
        const Line *line = statement->line;
        int groups;
        const char *both = line->source == program->top ? grouped(program, line, statement->node, true, &groups) : NULL;
        if (both) printf("%d\t=\t%s\t%s\n", line->number, both, where_of(line));
        lines_of(program, &statement->block);
        lines_held(program, statement->node);
    }
}
void show_reading(Program *program) {
    Body *main = read_all(program);
    lines_of(program, &main->lines);
    for (size_t i = 0; i < program->words.length; i++) {
        const Word *word = program->words.at[i];
        if (word->does == TREE && word->body) lines_of(program, &word->body->lines);
        for (size_t p = 0; p < word->needed.length + word->promises.length; p++) { /* its needs, and the lines under `Proofs:` */
            const Word *asked = p < word->needed.length ? word->needed.at[p] : word->promises.at[p - word->needed.length];
            if (asked->body) lines_of(program, &asked->body->lines);
        }
    }
}
