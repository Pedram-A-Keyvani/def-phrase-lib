/* `def-phrase describe LINE [PROGRAM]`: a draft of the comment over the def at LINE of the program's
 * file, said as a plan says it: a line for each of its lines, the lines under one indented under it. A
 * word written with a sign, as `N * 2`, is said as its comment says it, `N times 2`; any other as it is
 * written. The last line, when it gives a value, is what the def gives. Why the def is there, and an
 * example of it, are left for its writer. */
#include "def.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

typedef struct { const char *step; int depth, line; } Described;

static const Program *describing;
/* what WORD's comment says first: to the end of its first sentence, or its first `:` or `;`. Words made
 * one for each sign share a comment, `A plus B, or A minus B`: each says its own part of it */
static const char *first_said(const Word *word) {
    List comment = about(word, 0);
    Text all = {0};
    for (size_t c = 0; c < comment.length && strncmp(comment.at[c], "Example:", 8); c++) add(&all, "%s%s", all.length ? " " : "", (char *)comment.at[c]);
    if (!all.length) return NULL;
    size_t end = 0;
    bool quoted = false;
    for (; all.at[end]; end++) {
        if (all.at[end] == '`') quoted = !quoted;
        if (!quoted && strchr(".:;", all.at[end]) && (!all.at[end + 1] || all.at[end + 1] == ' ')) break;
    }
    const char *said = copy(all.at, end);
    if (!strncmp(said, "True if ", 8)) said += 8;
    const Line *header = word->headers.at[0];
    int mine = -1, alike = 0;
    for (size_t w = 0; w < describing->words.length; w++) {
        const Word *other = describing->words.at[w];
        const Line *at = other->headers.length ? other->headers.at[0] : NULL;
        if (!at || at->number != header->number || strcmp(at->source->path, header->source->path)) continue;
        if (other == word) mine = alike;
        alike++;
    }
    if (alike > 1) {
        List parts = {0};
        for (const char *s = said, *or; s; s = or ? or + 5 : NULL) {
            or = strstr(s, ", or ");
            push(&parts, or ? copy(s, or - s) : (char *)s);
        }
        if (parts.length != (size_t)alike) return NULL;
        said = parts.at[mine];
    }
    if (isupper((unsigned char)said[0]) && islower((unsigned char)said[1])) { /* `The item at ...`, in the middle of a line */
        char *lowered = copy(said, strlen(said));
        lowered[0] = (char)tolower((unsigned char)lowered[0]);
        said = lowered;
    }
    return said;
}
/* whether the word of NODE is written with a sign on the line: a mark of its own but brackets and commas */
static bool signed_call(const Node *node, Tokens tokens, int limit) {
    for (int t = node->from; t < node->to && t < limit; t++) {
        bool own = tokens.at[t].kind == MARK && !strchr("()[],", tokens.at[t].text[0]);
        for (int i = 0; own && i < node->length; i++) {
            const Node *inside = node->at[i];
            if (inside && inside->what != BLOCK && inside->to > inside->from && t >= inside->from && t < inside->to) own = false;
        }
        if (own) return true;
    }
    return false;
}
static const char *said_node(const Node *node, const Line *line, Tokens tokens, int limit);
/* PART of a line said in words, in brackets when its words have an `and` or an `or` that were a sign on
 * the line, so that they are not read with the words around them */
static const char *said_part(const Node *part, const Line *line, Tokens tokens, int limit) {
    const char *said = said_node(part, line, tokens, limit);
    bool bracketed = part->from > 0 && part->to < limit && tokens.at[part->from - 1].kind == MARK && !strcmp(tokens.at[part->from - 1].text, "(");
    if (bracketed || !(strstr(said, " and ") || strstr(said, " or "))) return said;
    const char *as_is = form("%.*s", tokens.at[part->to - 1].at + tokens.at[part->to - 1].length - tokens.at[part->from].at, line->text + tokens.at[part->from].at);
    return strstr(as_is, " and ") || strstr(as_is, " or ") ? said : form("(%s)", said);
}
/* NODE as it is written, each of its parts said as said_node says it */
static const char *written_as_is(const Node *node, const Line *line, Tokens tokens, int limit) {
    int to = node->to < limit ? node->to : limit;
    if (to <= node->from) return "";
    Text out = {0};
    int at = tokens.at[node->from].at;
    for (int t = node->from; t < to; t++) {
        const Node *part = NULL;
        for (int i = 0; node->what == CALL && i < node->length && !part; i++) {
            const Node *inside = node->at[i];
            if (inside && inside->what != BLOCK && inside->to > inside->from && inside->from == t && inside->to <= to) part = inside;
        }
        if (!part) continue;
        add(&out, "%.*s%s", tokens.at[t].at - at, line->text + at, said_part(part, line, tokens, limit));
        t = part->to - 1;
        at = tokens.at[t].at + tokens.at[t].length;
    }
    add(&out, "%.*s", tokens.at[to - 1].at + tokens.at[to - 1].length - at, line->text + at);
    return out.at;
}
/* SAID with what fills the places of NODE's word; NULL when it does not name each of them */
static const char *places_filled(const char *said, const Node *node, const Line *line, Tokens tokens, int limit) {
    const Word *word = node->word;
    Text out = {0};
    unsigned named = 0, places = 0;
    for (int i = 0; i < word->takes && i < node->length; i++)
        if (node->at[i] && node->at[i]->what != BLOCK && word->names[i]) places |= 1u << i;
    for (const char *s = said; *s;) {
        size_t n = 0;
        while (is_letter((unsigned char)s[n])) n++;
        int place = -1;
        for (int i = 0; n && i < word->takes && place < 0; i++)
            if (places & 1u << i && strlen(word->names[i]) == n && !strncmp(s, word->names[i], n)) place = i;
        if (place >= 0) add(&out, "%s", said_part(node->at[place], line, tokens, limit)), named |= 1u << place;
        else add(&out, "%.*s", (int)(n ? n : 1), s);
        s += n ? n : 1;
    }
    return named == places ? out.at : NULL;
}
/* NODE said in words: a word written with a sign as its comment says it, with what fills its places,
 * when the comment names each of them, and only to its first comma when that names them too;
 * anything else as it is written */
static const char *said_node(const Node *node, const Line *line, Tokens tokens, int limit) {
    const char *said = node->what == CALL && signed_call(node, tokens, limit) ? first_said(node->word) : NULL;
    const char *comma = said ? strstr(said, ", ") : NULL, *done = comma ? places_filled(copy(said, comma - said), node, line, tokens, limit) : NULL;
    if (!done && said) done = places_filled(said, node, line, tokens, limit);
    return done ? done : written_as_is(node, line, tokens, limit);
}
/* whether NODE, a def's last line, gives the def its value: a value, or a word of C that gives one and names nothing */
static bool gives_def_value(const Node *node) {
    if (node->what != CALL) return node->what != BLOCK;
    if (node->naming || block_places(node->word) || node->word->reads != BODY_VERSIONS) return false;
    for (size_t v = 0; v < node->word->versions.length; v++)
        if (((Version *)node->word->versions.at[v])->gives) return true;
    return false;
}
static void described(List *steps, const List *statements, int depth, bool last_gives) {
    for (size_t s = 0; s < statements->length; s++) {
        const Statement *statement = statements->at[s];
        const Node *node = statement->node;
        if (!node) continue;
        const Line *line = statement->line;
        Tokens tokens = tokens_of(line, line->text);
        const char *step = said_node(node, line, tokens, tokens.length);
        if (!*step) step = line->text; /* a line read as other words than its own */
        if (statement->question) step = form("%s?", step);
        else if (last_gives && s + 1 == statements->length && gives_def_value(node)) step = form("gives %s", step);
        Described *d = take(sizeof *d);
        *d = (Described){step, depth, line->number};
        push(steps, d);
        if (node->what == CALL && block_places(node->word)) { /* each block, the words before it when it is not the first */
            const Tokens *pattern = node->word->patterns.at[0];
            Text before = {0};
            bool first = true;
            for (int t = 0, n; t < pattern->length; t++) {
                bool slot = pattern->at[t].kind != STRING && is_slot(pattern->at[t].text, &n);
                if (!slot) { add(&before, "%s%s", before.length ? " " : "", pattern->at[t].text); continue; }
                if (block_places(node->word) & 1u << n && n < node->length && node->at[n]) {
                    if (!first && before.length) {
                        Described *between = take(sizeof *between);
                        *between = (Described){before.at, depth, line->number};
                        push(steps, between);
                    }
                    described(steps, &node->at[n]->block, depth + 1, false);
                    first = false;
                }
                before = (Text){0};
            }
        }
        described(steps, &statement->block, depth + 1, false);
        described(steps, &node->block, depth + 1, false);
    }
}
void describe_def(Program *program, const char *at, bool json) {
    char *end;
    long number = strtol(at, &end, 10);
    if (!*at || *end || number < 1) fail(NULL, "write `def-phrase describe [--json] LINE [PROGRAM]`: LINE is the number of the def's line");
    describing = program;
    read_all(program);
    const Word *word = NULL;
    for (size_t w = 0; w < program->words.length && !word; w++) {
        const Word *each = program->words.at[w];
        for (size_t k = 0; k < each->headers.length && !word; k++) {
            const Line *header = each->headers.at[k];
            if (header->source == program->top && header->number == number) word = each;
        }
    }
    if (!word) fail(NULL, "no word is defined at line %ld of %s: give the line of its `def`", number, program->top->path);
    if (word->written) fail(NULL, "`%s` is made anew for each use, from what is written in it: say what it does yourself", phrase_text(word, 0));
    if (word->does != TREE || !word->body) fail(NULL, "`%s` is not written in def-phrase: say what it does yourself", phrase_text(word, 0));
    List steps = {0};
    described(&steps, &word->body->lines, 0, true);
    Text draft = {0};
    size_t widest = 3;
    for (size_t i = 0; i < steps.length; i++) {
        const Described *d = steps.at[i];
        add(&draft, "%*s%s\n", 4 * d->depth, "", d->step);
        if (4 * d->depth + letters_in(d->step) > widest) widest = 4 * d->depth + letters_in(d->step);
    }
    for (size_t l = 0; l < widest; l++) add(&draft, "-");
    add(&draft, "\n");
    if (!json) {
        fputs(draft.at, stdout);
        return;
    }
    /* {"phrase", "line", "draft", "steps": [{"step", "depth", "line"}]} */
    Text out = {0};
    add(&out, "{\"phrase\": "), json_text(&out, phrase_text(word, 0));
    add(&out, ", \"line\": %ld, \"draft\": ", number), json_text(&out, draft.at);
    add(&out, ", \"steps\": [");
    for (size_t i = 0; i < steps.length; i++) {
        const Described *d = steps.at[i];
        add(&out, "%s{\"step\": ", i ? ", " : ""), json_text(&out, d->step);
        add(&out, ", \"depth\": %d, \"line\": %d}", d->depth, d->line);
    }
    add(&out, "]}\n");
    fputs(out.at, stdout);
}
