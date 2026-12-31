/* Reading a line: every way the words could group it is listed, and the one way that gives each
 * word what it takes, in the shape its words have, is the reading. A name the body sets is that variable. */
#include "def.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Which library's word to take where two words are written alike: `prefer A, B` for the lines after it,
 * `from A:` for the lines under it, `(... from A)` inside the brackets. The nearest choice comes first. */
typedef struct Choice {
    List sources;               /* of Source, the first preferred */
    const struct Choice *outer; /* the choice around this one */
    const Source *seen_from;    /* the file whose lines `hidden` was worked out for */
    const Word *seen_within;    /* and the word they are in, which may have words of its own */
    char *hidden;               /* for each word: another word written alike comes first */
} Choice;
typedef struct { int open, start, end; Choice *choice; } Chosen; /* a bracket that chooses: where it opens, and the part read in it */
#define MOST_CHOSEN 16
typedef struct Reading {
    Program *program; Scope *scope; Line *line; Tokens tokens; List **memo; char *done; long steps;
    Choice *choice; /* what the line's place chose */
    Chosen chosen[MOST_CHOSEN];
    int chosen_count;
    List withins; /* of Within: how words are said inside a question */
    List sayable; bool looked; /* of Sayable: the words the line may say, once looked for */
} Reading;
static Choice *preferred; /* the choice for the lines being read now */

static Node *node(What what, const char *text, int length) {
    Node *n = take(sizeof *n);
    n->what = what, n->text = text, n->length = length, n->id = node_numbered();
    n->at = take(length * sizeof *n->at);
    return n;
}
/* the shared name the line's file declared, or took with the resource `NAME from FILE` */
static Global *shared_as(Program *program, const Line *line, const char *name) {
    for (size_t i = 0; i < program->globals.length; i++) {
        Global *global = program->globals.at[i];
        if (global->home == line->source && !strcmp(global->name, name)) return global;
    }
    for (size_t i = 0; i < line->source->takes.length; i++) {
        const Take *taken = line->source->takes.at[i];
        if (!strcmp(taken->name, name)) return taken->global;
    }
    return NULL;
}
static void name_it(Scope *scope, const char *name, Global *global) {
    while (scope->globals.length < scope->names.length) push(&scope->globals, NULL);
    push(&scope->names, (void *)name);
    push(&scope->globals, global);
}
/* the variable of that name: what was given, else the shared one or the body's own, whichever
 * the line's file means (the program's body also holds the first lines of libraries' shared names) */
static int find(Scope *scope, const char *name, const Global *global) {
    for (size_t i = 0; i < scope->names.length; i++)
        if (!strcmp(scope->names.at[i], name) && ((int)i < scope->parameters || global_of(scope, i) == global)) return i;
    return -1;
}
static bool is(Token token, const char *text) { return token.kind != STRING && *token.text == *text && !strcmp(token.text, text); }
/* 1 for a bracket that opens, -1 for one that closes */
static int step(Token token) {
    if (token.kind == STRING || !*token.text || token.text[1]) return 0;
    return *token.text == '(' || *token.text == '[' ? 1 : *token.text == ')' || *token.text == ']' ? -1 : 0;
}
static bool balanced(Reading *r, int from, int to) {
    int depth = 0;
    for (int i = from; i < to; i++)
        if ((depth += step(r->tokens.at[i])) < 0) return false;
    return !depth;
}


static Node *expression(Reading *r, int from, int to);
static bool steps_at(const Word *word, int n);

static int variable_of(Reading *r, const char *name) {
    Global *global = shared_as(r->program, r->line, name);
    int n = find(r->scope, name, global);
    if (n < 0 && global) name_it(r->scope, name, global), n = r->scope->names.length - 1;
    return n;
}

/* ---- tables written with brackets, and words that take words as written */
static Word *word_like(Program *program, const Line *line, const char *phrase) {
    for (size_t i = 0; i < program->words.length; i++) {
        Word *word = program->words.at[i];
        if (!sees(line, word)) continue;
        for (size_t k = 0; k < word->patterns.length; k++) {
            Tokens *pattern = word->patterns.at[k];
            Text said = {0};
            for (int t = 0; t < pattern->length; t++) add(&said, "%s%s", t ? " " : "", pattern->at[t].text);
            if (!strcmp(said.at, phrase)) return word;
        }
    }
    return NULL;
}
/* an item of a list: no word that is a line of its own, as `VALUE when QUESTION` is */
static Node *value_from(Reading *r, int from, int to) {
    Node *value = expression(r, from, to);
    for (int n = 0; value && value->what == CALL && n < value->word->takes; n++)
        if (steps_at(value->word, n)) return NULL;
    return value;
}
/* the end of the `[...]` that starts at `from`, or -1 */
static int bracket(Reading *r, int from, int to) {
    if (from >= to || !is(r->tokens.at[from], "[")) return -1;
    for (int i = from, depth = 0; i < to; i++)
        if (!(depth += step(r->tokens.at[i]))) return i + 1;
    return -1;
}
/* NAME[K][K]... as far as `to`: what is under the keys */
static Node *indexed(Reading *r, int from, int to) {
    Token name = r->tokens.at[from];
    if (name.kind != WORD || variable_of(r, name.text) < 0) return NULL;
    Node *value = node(VARIABLE, name.text, 0);
    value->variable = variable_of(r, name.text);
    for (int at = from + 1, end; at < to; at = end) {
        if ((end = bracket(r, at, to)) < 0) return NULL;
        Word *under = word_like(r->program, r->line, "A0 at A1");
        Node *key = expression(r, at + 1, end - 1);
        if (!under || !key) return NULL;
        Node *call = node(CALL, NULL, 2);
        call->word = under, call->at[0] = value, call->at[1] = key;
        value = call;
    }
    return value;
}
/* NAME[K]... is VALUE: put the value in the table before the last key */
static Node *put_under(Reading *r, int to) {
    if (to < 6 || !is(r->tokens.at[1], "[")) return NULL;
    int last = 1, end = bracket(r, 1, to);
    while (end >= 0 && end < to && is(r->tokens.at[end], "[")) last = end, end = bracket(r, end, to);
    if (end < 0 || end + 1 >= to || !is(r->tokens.at[end], "is")) return NULL;
    Word *put = word_like(r->program, r->line, "put A0 in A1 at A2");
    Node *call = node(CALL, NULL, 3);
    call->word = put;
    call->at[0] = expression(r, end + 1, to);
    call->at[1] = indexed(r, 0, last);
    call->at[2] = expression(r, last + 1, end - 1);
    if (!put || !call->at[0] || !call->at[1] || !call->at[2]) return NULL;
    Node *when = call->at[0]; /* `NAME[K] is VALUE when QUESTION`: the line is what runs when it holds */
    for (int n = 0; when->what == CALL && n < when->word->takes; n++)
        if (steps_at(when->word, n)) return call->at[0] = when->at[n], when->at[n] = call, when;
    return call;
}

/* `NAME[...]`, where NAME is the kernel, is looked up now, and written into it */
static const char *looked_up(Reading *r, const Word *word, Node **arguments, const char *text) {
    const char *found;
    const char *name = word->line->source->kernel;
    while ((found = reaching(text, name))) {
        const char *end = found + strlen(name);
        while (*end == '[') {
            int depth = 0;
            do { if (!*end) fail(word->line, "a `[` without its `]`"); depth += *end == '[' ? 1 : *end == ']' ? -1 : 0; end++; } while (depth);
        }
        Line chain = *word->line;
        chain.text = copy(found, end - found);
        chain.below = (List){0};
        Line *asked = &chain;
        for (int n = 0; n < word->takes; n++)
            if (word->written & 1u << n) asked = hook_substitute(asked, 0, word->names[n], form("\"%s\"", arguments[n]->text));
        List lines = {0};
        Line *say = line_of(r->line, form("say (%s) as json", asked->text)); /* a number stays a number, a text is quoted */
        say->source = word->line->source; /* its name for the kernel is the one written here */
        push(&lines, say);
        List reads = {0};
        push(&reads, asked);
        const char *view = self_view(r->program, r->line, &reads, r->line->source, word->line->source);
        const char *said = compile_time(r->program, r->line, lines, form("%s%s", r->program->state, view));
        size_t length = strlen(said);
        while (length && said[length - 1] == '\n') length--;
        const char *value = copy(said, length);
        if (!strcmp(value, "null")) fail(r->line, "there is nothing at %s", asked->text);
        if (!*value || *value == '{' || *value == '[' || strchr(value, '\\')) fail(r->line, "%s is not one number or plain text", asked->text);
        const char *power = *value != '"' ? strchr(value, 'e') : NULL;
        if (power && (isdigit((unsigned char)*value) || *value == '-')) { /* 1e-08: written out, as a line writes it */
            int tens = atoi(power + 1);
            value = form("%.*f", tens < 0 ? 17 - tens : 1, strtod(value, NULL));
        }
        text = form("%.*s%s%s", (int)(found - text), text, value, end);
    }
    return text;
}
static Line *filled(Reading *r, const Word *word, Node **arguments, const Line *line) {
    Line *out = take(sizeof *out);
    *out = *line;
    out->text = looked_up(r, word, arguments, line->text);
    out->below = (List){0};
    for (size_t i = 0; i < line->below.length; i++) push(&out->below, filled(r, word, arguments, line->below.at[i]));
    return out;
}
/* one word for each set of written values it is used with */
static Word *made_for(Reading *r, Word *word, Node **arguments) {
    if (word->does != TREE || !is_template(word)) return word;
    Text values = {0};
    add(&values, "%d %s", word->number, r->line->source->path); /* each file has its own `self` */
    for (int n = 0; n < word->takes; n++)
        if (word->written & 1u << n) add(&values, " %s", arguments[n]->text);
    for (size_t i = 0; i < r->program->made.length; i++)
        if (!strcmp(((Word *)r->program->made.at[i])->values, values.at)) return r->program->made.at[i];
    Word *made = take(sizeof *made);
    *made = *word;
    made->values = values.at;
    made->body = NULL;
    made->line = take(sizeof(Line));
    *made->line = *word->line;
    made->line->below = (List){0};
    for (size_t i = 0; i < word->line->below.length; i++) push(&made->line->below, filled(r, word, arguments, word->line->below.at[i]));
    made->proofs = made->promises = (List){0};
    made->needs = made->needed = (List){0};
    for (size_t i = 0; i < word->needs.length; i++) push(&made->needs, filled(r, word, arguments, word->needs.at[i]));
    for (size_t i = 0; i < word->proofs.length; i++) push(&made->proofs, filled(r, word, arguments, word->proofs.at[i]));
    push(&r->program->made, made);
    return made;
}

/* ---- Reading a part of a line: every grouping of it is listed, and the one that fits is kept.
 * A grouping fits when each place gets what it takes and the words keep their shape:
 *  - a truth goes where a question is asked or to a step, unless it is one word or in brackets;
 *  - a choice (`if ... otherwise`) takes whole sides, and `both`, `either` and `not` whole questions;
 *  - a sign (`+ - * /`, a def over one of them, or a comparison) joins whole phrases: `* /` before `+ -`, from the left;
 *    a phrase `A is ... B` compares whole phrases too: `a / b is more than 25`;
 *  - a phrase that starts with a word takes all that follows it; one with places at both ends
 *    reads from the left;
 *  - a comma closes all that came before it, as far as it can;
 *  - a number known while compiling is under the limit of its place (`REST is less than 100`).
 * One grouping left is the reading; two are an error that shows both. */
typedef struct Alt Alt;
struct Alt {
    What what;
    const char *text;   /* a literal or a name, as written */
    Word *word;         /* the word, for a phrase */
    int naming;         /* 1 + the place that has its name, or 0 */
    Alt *at[8];
    List items;         /* of Alt: a list's */
    Node *made;         /* NAME[K]..., read as it stands */
    Alt *twin;          /* for a name that a phrase reads too, as `x²`: the phrase, and for the phrase the name */
    const Word *says;   /* the word of that phrase */
    int from, to, split, said_once;
    const char *canon, *pretty;
    Kinds gives;
    bool step, paren, join, open_left, open_right, each, bare; /* bare: `each card in hand` alone; each: `the value of each card in hand`, a list of one for each */
    char role, sign;    /* role: 'c' a choice, 'l' both/either/not, 's' a sign or comparison, 'q' a question, 'p' another phrase, 'o' a step or the kernel's */
};
#define MOST_READINGS 96
static List *readings(Reading *r, int from, int to);
static Node *built(Reading *r, Alt *alt);
static bool hidden(Reading *r, size_t number, int from, int to);
static Reading apart(Reading *r, Line *line, const char *text);
static Choice *choice_for(const Reading *r, int from, int to);
static int rank_of(const Choice *choice, const Source *source);
static void placed(Node *node, int from, int at, int up, int to);

static const char *span_text(const Reading *r, int from, int to) {
    Text out = {0};
    for (int i = from; i < to; i++) add(&out, "%s%s", i > from ? " " : "", r->tokens.at[i].kind == STRING ? form("\"%s\"", r->tokens.at[i].text) : r->tokens.at[i].text);
    return out.at ? out.at : "";
}
/* a place that takes what comes, up to where the phrase goes on: `"A0"` takes a text alone, and a sign that is a place is itself */
static bool open_place(Token token, int *n) { return token.kind != STRING && token.kind != SIGN && is_slot(token.text, n); }
/* The spelling between whitespace boundaries, even when tokens_of split its punctuation. */
static bool delimiter(Token token) {
    return token.kind == MARK && (!strcmp(token.text, "(") || !strcmp(token.text, ")") ||
                                  !strcmp(token.text, "[") || !strcmp(token.text, "]") || !strcmp(token.text, ","));
}
static const char *one_word(const Line *line, Tokens tokens, int from, int limit, int *after) {
    if (from < 0 || from >= limit || limit > tokens.length || tokens.at[from].kind == STRING || delimiter(tokens.at[from])) return NULL;
    int end = from + 1;
    size_t start_at = (size_t)tokens.at[from].at;
    size_t stop_at = start_at + (size_t)tokens.at[from].length;
    while (end < limit && tokens.at[end].kind != STRING && !delimiter(tokens.at[end]) && (size_t)tokens.at[end].at == stop_at) {
        stop_at = (size_t)tokens.at[end].at + (size_t)tokens.at[end].length;
        end++;
    }
    if (after) *after = end;
    return copy(line->text + start_at, stop_at - start_at);
}
/* where the word at FROM ends, with the signs right beside it: `φβ` where `β` is a sign */
static int spelled_to(const Tokens *tokens, int from, int limit) {
    int end = from + 1;
    while (end < limit && (tokens->at[end].kind == SIGN || tokens->at[end].kind == WORD) && tokens->at[end - 1].at + tokens->at[end - 1].length == tokens->at[end].at) end++;
    return end;
}
static bool spaced_symbol(const Reading *r, int token) {
    const Token *mark = &r->tokens.at[token];
    if (mark->kind != MARK || mark->at <= 0) return false;
    const char *before = r->line->text + mark->at - 1;
    const char *after = r->line->text + mark->at + mark->length;
    return (*before == ' ' || *before == '\t') && (*after == ' ' || *after == '\t');
}
static const Alt *two_meanings(const Alt *a, const Alt *b);
static void keep(Reading *r, List *list, Alt *alt) {
    int alike = 0; /* readings that differ in what names mean, `x² + x²`: two are enough to tell */
    for (size_t i = 0; i < list->length; i++) {
        const Alt *had = list->at[i];
        alike += had->gives == alt->gives && strcmp(had->canon, alt->canon) && two_meanings(had, alt);
    }
    if (alike > 1) return;
    for (size_t i = 0; i < list->length; i++) {
        Alt *had = list->at[i];
        if (strcmp(had->canon, alt->canon)) continue;
        /* the same grouping but for how text next to text nests: as before, a phrase that starts
         * here takes all that follows, else the last word splits */
        long a = alt->split == alt->from ? 1L << 40 : alt->split, b = had->split == had->from ? 1L << 40 : had->split;
        if (a > b) list->at[i] = alt;
        return;
    }
    if (list->length == MOST_READINGS) fail(r->line, "the sentence is too tangled to read: say a part of it by a name, `..., where part is ...`");
    push(list, alt);
}
/* whether the phrase of WORD is a sign between two places: `A * B`, `A × B` */
static bool between_places(const Word *word) {
    const Tokens *p = word->patterns.at[0];
    int n;
    return p->length == 3 && is_slot(p->at[0].text, &n) && !is_slot(p->at[1].text, &n) && is_slot(p->at[2].text, &n);
}
/* what sign_under found for each word of a program: a line tries a word many times */
static struct { const Program *of; size_t count; const Word **under; bool *looked; } signs;
/* the word that WORD is written over, or itself, one whose C `answers` a sign: `A * B` for `def A × B` with the body
 * `A * B`; NULL for another word */
static const Word *sign_under(const Program *program, const Word *word) {
    if (!between_places(word)) return NULL;
    if (word->does == CCODE) return word->as_c ? word : NULL;
    if (word->does != TREE || !word->line || word->line->below.length != 1) return NULL;
    if (signs.of != program || signs.count != program->words.length) {
        signs.of = program, signs.count = program->words.length;
        signs.under = take(signs.count * sizeof *signs.under), signs.looked = take(signs.count * sizeof *signs.looked);
    }
    bool kept = word->number >= 0 && (size_t)word->number < signs.count;
    if (kept && signs.looked[word->number]) return signs.under[word->number];
    const Line *line = word->line->below.at[0];
    Tokens t = tokens_of(line, line->text);
    const Word *under = NULL;
    if (t.length == 3 && !line->below.length && is(t.at[0], word->names[0]) && is(t.at[2], word->names[1]))
        for (size_t w = 0; w < program->words.length && !under; w++) {
            const Word *other = program->words.at[w];
            if (other->does == CCODE && other->as_c && between_places(other) && is(t.at[1], ((const Tokens *)other->patterns.at[0])->at[1].text)) under = other;
        }
    if (kept) signs.looked[word->number] = true, signs.under[word->number] = under;
    return under;
}
/* '*' for a sign that joins as `*` and `/` do, '+' for one that joins as `+` and `-` do, else 0 */
static char sign_of(const Program *program, const Word *word) {
    const Word *under = sign_under(program, word);
    return !under ? 0 : strchr("+-", *under->as_c) ? '+' : strchr("*/%", *under->as_c) ? '*' : 0;
}
static bool symbol(const Word *word) {
    for (size_t k = 0; k < word->patterns.length; k++) {
        const Tokens *p = word->patterns.at[k];
        int n;
        if (p->length == 3 && is_slot(p->at[0].text, &n) && is_slot(p->at[2].text, &n) && !isalpha((unsigned char)p->at[1].text[0])) return true;
    }
    return false;
}
/* a phrase with a place at both ends, `VALUE should be EXPECTED` */
static bool between(const Word *word) {
    int n;
    const Tokens *p = word->patterns.length ? word->patterns.at[0] : NULL;
    return p && p->length > 2 && is_slot(p->at[0].text, &n) && is_slot(p->at[p->length - 1].text, &n);
}
static bool joins(const Word *word) {
    for (size_t k = 0; k < word->patterns.length; k++) {
        const Tokens *p = word->patterns.at[k];
        for (int t = 0; t < p->length; t++)
            if (p->at[t].kind == STRING) return true;
    }
    return false;
}
static bool logic(const Word *word) { return word->answers == ASKS_AND || word->answers == ASKS_OR || word->answers == ASKS_NOT; }
/* what a C word's place takes: a sign's numbers, and a truth only where a question is asked */
static Kinds place_takes(const Program *program, const Word *word, const char *given, bool step) {
    Kinds k = takes(given);
    if (k & LIST) k |= RANGE;
    if (strcmp(given, "value")) return k;
    k |= RANGE;
    if (logic(word)) return BOOL;
    if (sign_of(program, word)) return INT | FLOAT;
    return step || word->answers == ASKS_KIND ? k : k & ~BOOL;
}
/* a truth fills a place that does not ask for one when it is one word, in brackets, or said as a value: `whether chips < 10` */
static bool has_fact(const Word *word, const char *name);
static bool plain_truth(const Alt *alt) { return alt->paren || alt->to - alt->from == 1 || (alt->word && has_fact(alt->word, "is a value")); }
/* when no reading fits a line, it is read again: 1 lets any kind into a place, and running checks it
 * with its own message; 2 lets a step into a place, and the line fails saying where steps go */
static int loose;
/* a sentence that does not read is read again, with a phrase that starts with a word ending at the nearest name:
 * `the hand of player is bust` is `(the hand of player) is bust`. So what read before reads as it did */
static bool ends_near;
static bool given_fits(Kinds given, Kinds wanted, const Alt *alt) {
    if (loose == 1 || (loose == 2 && alt->step) || (listed(given) & wanted) || (given & wanted)) return true;
    return (given & BOOL) && plain_truth(alt) && (wanted & ~BOOL & ANY);
}
/* whether a version of WORD takes a step at place N: `given nothing` there */
static bool steps_at(const Word *word, int n) {
    if (word->does != CCODE || !(later_places(word) & ~block_places(word) & 1u << n)) return false;
    for (size_t v = 0; v < word->versions.length; v++)
        if (!strcmp(((const Version *)word->versions.at[v])->given[n], "nothing")) return true;
    return false;
}
/* a def's call can be a step too, whatever it gives, where a word takes nothing but steps: `tell N when N > 2; ...` */
static bool may_do(const Word *word, int n, const Alt *alt) {
    if (alt->step || !alt->word || alt->word->does != TREE || symbol(alt->word)) return alt->step;
    for (size_t v = 0; v < word->versions.length; v++)
        if (strcmp(((const Version *)word->versions.at[v])->given[n], "nothing")) return false;
    return true;
}
/* what a def gives whose body is one phrase of another word, its places and what is in brackets
 * filling that word's places: what that word gives (`def A ≥ B` over `A >= B`: a truth); else any */
static Kinds def_gives(const Program *program, const Word *word, int depth);
/* whether the C word gives nothing: a step */
static bool only_does(const Word *word) {
    bool does = word->does == CCODE && word->versions.length && !word->adds && !word->ends && word->answers == ASKS_NOTHING;
    for (size_t v = 0; v < word->versions.length; v++) does &= !((const Version *)word->versions.at[v])->gives && !((const Version *)word->versions.at[v])->gives_places;
    return does;
}
/* whether tokens FROM..TO are a step, `say VALUE` with any words for VALUE: of the words that start so, the one with the most of its own there */
static bool starts_step(const Program *program, const Word *word, const Tokens *t, int from, int to, int depth) {
    const Word *best = NULL;
    int most = 0, n;
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *other = program->words.at[w];
        const Tokens *pattern = other->patterns.length ? other->patterns.at[0] : NULL;
        if (other == word || (other->does != TREE && other->does != CCODE) || !pattern || pattern->length < 2 || pattern->at[0].kind != WORD || is_slot(pattern->at[0].text, &n) || !is(t->at[from], pattern->at[0].text)) continue;
        int at = from, own = 0;
        bool fit = true;
        for (int p = 0; p < pattern->length && fit; p++) {
            const Token *next = p + 1 < pattern->length ? &pattern->at[p + 1] : NULL;
            if (at >= to) fit = false;
            else if (pattern->at[p].kind == STRING || !is_slot(pattern->at[p].text, &n)) fit = t->at[at].kind != STRING && !strcmp(t->at[at].text, pattern->at[p].text), at++, own++;
            else if (!next) at = to;
            else for (int inside = 0, first = at; at < to && (at == first || inside || !is(t->at[at], next->text)); at++) inside += step(t->at[at]);
        }
        if (fit && at == to && own > most) best = other, most = own;
    }
    return best && (best->does == CCODE ? only_does(best) : def_gives(program, best, depth + 1) == NOTHING);
}
/* what tokens FROM..TO of a line of WORD's body give: a number, a text, or one word whose places are
 * WORD's places or groups in brackets; ANY when it is none of these */
static Kinds part_gives(const Program *program, const Word *word, const Tokens *t, int from, int to, int depth) {
    if (to - from == 1 && t->at[from].kind == STRING) return TEXT;
    if (to - from == 1 && t->at[from].kind == NUMBER) return strpbrk(t->at[from].text, ".eE") ? FLOAT : INT;
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *other = program->words.at[w];
        if (other == word || (other->does != TREE && other->does != CCODE)) continue;
        for (size_t k = 0; k < other->patterns.length; k++) {
            const Tokens *pattern = other->patterns.at[k];
            int at = from, n;
            bool fit = true;
            for (int p = 0; p < pattern->length && fit; p++) {
                if (at >= to) { fit = false; break; }
                if (pattern->at[p].kind != STRING && is_slot(pattern->at[p].text, &n)) { /* a place of WORD, or a group in brackets */
                    if (is(t->at[at], "(")) {
                        for (int depth_in = 0; at < to; at++) {
                            depth_in += is(t->at[at], "(") - is(t->at[at], ")");
                            if (!depth_in) break;
                        }
                        at++;
                    } else {
                        bool place = false;
                        for (int m = 0; m < word->takes && !place; m++) place = word->names[m] && !strcmp(word->names[m], t->at[at].text);
                        fit = place, at++;
                    }
                } else fit = t->at[at].kind != STRING && !strcmp(t->at[at].text, pattern->at[p].text), at++;
            }
            if (!fit || at != to) continue;
            if (other->does == TREE) return def_gives(program, other, depth + 1);
            Kinds out = 0;
            for (size_t v = 0; v < other->versions.length; v++)
                if (((const Version *)other->versions.at[v])->gives) out |= gives(other->versions.at[v]);
            if (other->answers != ASKS_NOTHING && !other->adds) out |= BOOL;
            return out ? out : only_does(other) ? NOTHING : ANY;
        }
    }
    return from < to && starts_step(program, word, t, from, to, depth) ? NOTHING : ANY;
}
/* whether WORD has the fact NAME, one the kernel keeps for this reader: a flag of the library says it */
static bool has_fact(const Word *word, const char *name) {
    for (size_t i = 0; i < word->facts.length; i++)
        if (!strcmp(((const FactKept *)word->facts.at[i])->name, name) && strcmp(((const FactKept *)word->facts.at[i])->value, "0")) return true;
    return false;
}
/* Whether the file that sets the fact NAME reads it too, in its C or in `self`: it is said there other than to be set */
static bool read_where_set(const char *path, const char *name) {
    FILE *file = fopen(path, "rb");
    char line[4096];
    const char *said = form("\"%s\"", name);
    bool read = false;
    while (file && !read && fgets(line, sizeof line, file)) {
        const char *at = strstr(line, said), *after = at ? at + strlen(said) : "";
        read = at && strncmp(after, "] is ", 5) && !(strncasecmp(line + strspn(line, " \t"), "add ", 4) == 0 && *after == ']');
    }
    if (file) fclose(file);
    return read;
}
/* the facts of words this reader knows, beside the kernel's; one that nothing reads would do nothing, and not say so */
static void check_facts(const Program *program) {
    static const Program *checked;
    static size_t among;
    if (checked == program && among == program->words.length) return;
    checked = program, among = program->words.length;
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        for (size_t i = 0; i < word->facts.length; i++) {
            const FactKept *fact = word->facts.at[i];
            if (strcmp(fact->name, "within") && strcmp(fact->name, "is a value") && !read_where_set(fact->line->file, fact->name))
                fail(fact->line, "nothing reads the fact `%s`: a word has none, and the file that sets it says it nowhere else, in its C or in `self`", fact->name);
        }
        for (size_t i = 0; word->does == TREE && !word->promise_of && i < word->needs.length; i++) { /* a line that starts with a name in capitals speaks of a place */
            const Line *proof = word->needs.at[i];
            size_t length = strspn(proof->text, "ABCDEFGHIJKLMNOPQRSTUVWXYZ");
            bool place = fact_in(&word->line->facts, "left out") || length < 2 || proof->text[length] != ' ' || !strncmp(proof->text + length, " of ", 4);
            for (int n = 0; n < word->takes; n++) place |= word->names[n] && strlen(word->names[n]) == length && !strncmp(word->names[n], proof->text, length);
            if (!place) fail(proof, "%.*s is no place of the phrase, so nothing is known of it", (int)length, proof->text);
        }
    }
}
/* a rule: a word that does or gives its one later place, when its question holds (`RULE when QUESTION`) */
static bool is_rule(const Word *word) {
    unsigned later = later_places(word);
    return word->does == CCODE && word->decides && !block_places(word) && later && !(later & (later - 1));
}
/* the words that may give a word's value from a line in it: rules, and those that end the word */
static struct { const Program *of; size_t among; List words; } givers;
/* moves FROM and TO of a line to the value it gives the word it is in, past what such words say around it */
static bool given_in(const Program *program, const Tokens *t, int *from, int *to) {
    if (givers.of != program || givers.among != program->words.length) {
        givers.of = program, givers.among = program->words.length, givers.words = (List){0};
        for (size_t w = 0; w < program->words.length; w++) {
            const Word *word = program->words.at[w];
            unsigned later = later_places(word);
            if (is_rule(word) || (word->does == CCODE && word->ends && later && !(later & (later - 1)))) push(&givers.words, (void *)word);
        }
    }
    bool any = false;
    for (size_t w = 0; w < givers.words.length; w++) {
        const Word *word = givers.words.at[w];
        const Tokens *pattern = word->patterns.at[0];
        int p = 0, n, at = *from, end;
        while (p < pattern->length && !is_slot(pattern->at[p].text, &n) && at < *to && is(t->at[at], pattern->at[p].text)) p++, at++;
        if (p == pattern->length || !is_slot(pattern->at[p].text, &n) || !(later_places(word) & 1u << n)) continue;
        for (end = at; p + 1 < pattern->length && end < *to; end++) { /* up to the phrase's next word */
            if (is(t->at[end], pattern->at[p + 1].text)) break;
            for (int in = is(t->at[end], "("); in && end + 1 < *to;) end++, in += is(t->at[end], "(") - is(t->at[end], ")");
        }
        if (p + 1 == pattern->length) end = *to;
        else if (end == *to) continue;
        if (end == at || (at == *from && end == *to)) continue;
        *from = at, *to = end, any = true, w = (size_t)-1; /* `finish with VALUE when QUESTION` is two of them */
    }
    return any;
}
/* what the lines in LINES that may give the word's value give, with what they had */
static Kinds finishes_give(const Program *program, const Word *word, const List *lines, Kinds had, int depth) {
    for (size_t i = 0; i < lines->length && had != ANY; i++) {
        const Line *line = lines->at[i];
        Tokens t = tokens_of(line, line->text);
        int from = 0, to = t.length;
        if (given_in(program, &t, &from, &to)) had |= part_gives(program, word, &t, from, to, depth);
        had = finishes_give(program, word, &line->below, had, depth);
    }
    return had;
}
/* whether LINES end in a step, whichever of the lines under others run: `If VALUE = EXPECTED:` and `Otherwise:` with steps under both */
static bool ends_in_step(const Program *program, const Word *word, const List *lines, int depth) {
    const Line *last = lines->at[lines->length - 1];
    if (!last->below.length) {
        Tokens t = tokens_of(last, last->text);
        return part_gives(program, word, &t, 0, t.length, depth) == NOTHING;
    }
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        if (line->below.length && !ends_in_step(program, word, &line->below, depth)) return false;
    }
    return true;
}
/* what a def gives: its last line, and each value it finishes with */
static Kinds def_gives(const Program *program, const Word *word, int depth) {
    if (word->does != TREE || !word->line || !word->line->below.length || depth > 4) return ANY;
    const List *lines = &word->line->below;
    const Line *last = lines->at[lines->length - 1];
    if (last->below.length) return ends_in_step(program, word, lines, depth) ? finishes_give(program, word, lines, NOTHING, depth) : ANY;
    Tokens t = tokens_of(last, last->text);
    for (size_t i = 0; t.length == 1 && t.at[0].kind == WORD && i + 1 < lines->length; i++) { /* the list it fills: `made is []` */
        Tokens set = tokens_of(lines->at[i], ((const Line *)lines->at[i])->text);
        const char *rest = set.length > 2 && is(set.at[0], t.at[0].text) && is(set.at[1], "is") ? ((const Line *)lines->at[i])->text + set.at[2].at : "";
        if (!strcmp(rest, "[]") || !strcmp(rest, "an empty list")) return finishes_give(program, word, lines, LIST, depth);
    }
    int from = 0, to = t.length;
    given_in(program, &t, &from, &to);
    Kinds out = part_gives(program, word, &t, from, to, depth);
    return lines->length == 1 || out == ANY ? out : finishes_give(program, word, lines, out, depth);
}
/* def_gives, worked out once for each word of a program: a line tries a word many times */
static struct { const Program *of; Kinds *known; size_t count; } once;
static Kinds def_gives_once(const Program *program, const Word *word) {
    if (once.of != program || (size_t)word->number >= once.count) {
        once.of = program, once.count = program->words.length;
        once.known = take(once.count * sizeof *once.known);
    }
    if (word->number < 0 || (size_t)word->number >= once.count) return def_gives(program, word, 0);
    if (!once.known[word->number]) once.known[word->number] = def_gives(program, word, 0);
    return once.known[word->number];
}
/* whether WORD is a part of a thing, `the width of SIZE`, as lib/things writes it: it takes a table */
static bool is_part(const Word *word) {
    return word->does == TREE && word->line && word->line->words_of && word->line->below.length == 1 && !strncmp(((const Line *)word->line->below.at[0])->text, "part \"", 6);
}
/* what the word gives with these, or false when they do not fit it */
static bool fits(const Program *program, Word *word, Alt **args, const bool *special, Alt *out) {
    int n = word->takes;
    for (int i = 0; i < n; i++)
        if (loose != 2 && args[i] && args[i]->step && !steps_at(word, i)) return false; /* a step goes where `given nothing` is */
    switch (word->does) {
    case TREE: {
        Kinds wanted = is_part(word) ? TABLE : sign_of(program, word) ? INT | FLOAT : (ANY | RANGE) & ~BOOL;
        for (int i = 0; i < n; i++)
            if (args[i] && !special[i] && !given_fits(args[i]->gives, wanted, args[i])) return false;
        out->gives = symbol(word) ? def_gives_once(program, word) : ANY; /* `A ≥ B`: what the sign it is written over gives */
        if (between(word) && def_gives_once(program, word) == NOTHING) out->gives = 0, out->step = true; /* what it does is the whole sentence's: no word takes it for a value */
        return true;
    }
    case CCODE: {
        bool step = false, any = false;
        for (size_t v = 0; v < word->versions.length; v++) step |= ((Version *)word->versions.at[v])->gives == NULL && !((Version *)word->versions.at[v])->gives_places;
        unsigned later = later_places(word);
        for (size_t v = 0; v < word->versions.length; v++) {
            const Version *version = word->versions.at[v];
            bool can = true;
            for (int i = 0; i < n && can; i++)
                if (args[i] && later & 1u << i) { /* worked out where the C uses it: any value, a step, or a question however loose */
                    if (!strcmp(version->given[i], "bool") && !(args[i]->gives & BOOL)) can = false;
                    if (loose != 2 && !strcmp(version->given[i], "nothing") != may_do(word, i, args[i])) can = false;
                } else if (args[i] && !special[i] && !given_fits(args[i]->gives, place_takes(program, word, version->given[i], step), args[i])) can = false;
            if (!can) continue;
            any = true;
            if (version->gives) out->gives |= gives(version);
            for (int i = 0; i < n; i++) /* gives PLACE or OTHER: what those places give */
                if (args[i] && version->gives_places & 1u << i) out->gives |= args[i]->gives;
        }
        if (word->answers != ASKS_NOTHING && !word->adds) out->gives |= BOOL;
        bool line = false; /* a word that may run a step is a line of its own, though it may give a value */
        for (int i = 0; i < n; i++) line |= steps_at(word, i);
        out->step = any && (!out->gives || line);
        return any;
    }
    }
    return false;
}
/* a phrase `A is ... B` says what A is: it compares whole phrases, as a sign does (`a / b is more than 25`) */
static bool says_is(const Word *word) {
    const Tokens *p = word->patterns.at[0];
    int n;
    return p->length > 2 && is_slot(p->at[0].text, &n) && p->at[1].kind == WORD && !strcmp(p->at[1].text, "is");
}
static char role_of(const Word *word, const Alt *made) {
    if (decides_place(word) >= 0 && !made->step) return 'c'; /* a choice: `A if Q otherwise B` */
    if (logic(word) || has_fact(word, "is a value")) return 'l'; /* it takes a whole question */
    if (symbol(word)) return 's';
    if (made->step || (word->does != TREE && word->does != CCODE) || joins(word)) return 'o';
    return (word->does == CCODE && made->gives == BOOL) || says_is(word) ? 'q' : 'p';
}
/* whether `word`'s phrase has the fixed word `name` */
static bool has_word(const Word *word, const char *name) {
    int n;
    for (size_t k = 0; k < word->patterns.length; k++) {
        const Tokens *p = word->patterns.at[k];
        for (int t = 0; t < p->length; t++)
            if (!is_slot(p->at[t].text, &n) && !strcmp(p->at[t].text, name)) return true;
    }
    return false;
}
/* whether place N of WORD takes many things at once: its name says so (`sum of NUMBERS`, `first of LIST`), or its C takes a list alone */
static bool takes_many(const Word *word, int n) {
    const char *name = word->names[n];
    size_t length = name ? strlen(name) : 0;
    while (length && (isdigit((unsigned char)name[length - 1]) || name[length - 1] == '_')) length--;
    if (length > 2 && name[length - 1] == 'S' && !strchr("SUI", name[length - 2])) return true;
    if (length >= 4 && !strncmp(name + length - 4, "LIST", 4)) return true;
    if (word->does != CCODE || block_places(word) & 1u << n) return false;
    bool list = word->versions.length > 0;
    for (size_t v = 0; v < word->versions.length; v++) list &= !strncmp(((const Version *)word->versions.at[v])->given[n], "list", 4);
    return list;
}
/* ---- limits: a line that always holds, of one place and a number, as `REST is less than 100` or `REST is at most 99`.
 * A grouping that puts a number there of which the line does not hold is none, when the number is known while
 * compiling: one written in the line, or what a def of one line works out from such numbers. */
/* the body of each def of one line, as it reads: it is asked for again and again */
static struct { const Program *of; size_t count; Node **body; bool *looked; } bodies;
static Node *body_read(Program *program, const Word *word);
static Node *line_alone(Program *program, const Word *word, Line *line);
static bool number_from(Program *program, const Word *word, const double *given, const bool *known, const Node *body, int *steps, double *out);
/* what WORD gives for these numbers, each known or not */
static bool number_given(Program *program, const Word *word, const double *given, const bool *known, const Node *body, int *steps, double *out) {
    if (--*steps < 0) return false;
    if (word->as_c) return known[0] && known[1] && worked_out(word->as_c, given[0], given[1], out);
    if (logic(word)) { /* a question is 1 or 0 */
        if (!known[0] || (word->takes > 1 && !known[1])) return false;
        *out = word->answers == ASKS_NOT ? !given[0] : word->answers == ASKS_AND ? given[0] && given[1] : given[0] || given[1];
        return true;
    }
    if (!body) body = body_read(program, word);
    return body && number_from(program, word, given, known, body, steps, out);
}
/* the number a part of WORD's body is, for what its places are given */
static bool number_from(Program *program, const Word *word, const double *given, const bool *known, const Node *part, int *steps, double *out) {
    if (part->what == INTEGER || part->what == REAL) return *out = atof(part->text), true;
    if (part->what == VARIABLE) return part->variable >= 0 && part->variable < word->takes && known[part->variable] && (*out = given[part->variable], true);
    if (part->what != CALL || !part->word) return false;
    double said[8] = {0};
    bool are[8] = {0};
    for (int n = 0; n < part->word->takes; n++) are[n] = part->at[n] && number_from(program, word, given, known, part->at[n], steps, &said[n]);
    return number_given(program, part->word, said, are, NULL, steps, out);
}
static bool number_of(Program *program, const Alt *alt, int *steps, double *out) {
    if (alt->what == INTEGER || alt->what == REAL) return *out = atof(alt->text), true;
    if (!alt->word || alt->made) return false;
    double said[8] = {0};
    bool are[8] = {0};
    for (int n = 0; n < alt->word->takes; n++) are[n] = alt->at[n] && number_of(program, alt->at[n], steps, &said[n]);
    return number_given(program, alt->word, said, are, NULL, steps, out);
}
enum { MOST_STEPS = 1000 }; /* past these, a number is not known while compiling */
static bool limits_off; /* a line that no grouping within the limits reads is read without them, to say which one it is over */
/* the limits of each word: the lines that hold of one place, and not of a number past any limit */
typedef struct { const Line *proof; const Node *asks; int place; } Limit;
static struct { const Program *of; size_t count; List *limits; bool *looked; } limited;
/* the one place NODE is about, -1 for none so far, -2 for more */
static int about_place(const Node *node, int so_far) {
    if (node->what == VARIABLE) return so_far == -1 || so_far == node->variable ? node->variable : -2;
    for (int n = 0; so_far != -2 && node->what == CALL && n < node->word->takes; n++) if (node->at[n]) so_far = about_place(node->at[n], so_far);
    return so_far;
}
static bool holds_of(Program *program, const Word *word, const Limit *limit, double number) {
    double given[8] = {0}, answer;
    bool known[8] = {0};
    int steps = MOST_STEPS;
    given[limit->place] = number, known[limit->place] = true;
    return !number_from(program, word, given, known, limit->asks, &steps, &answer) || answer != 0;
}
static const List *limits_of(Program *program, const Word *word) {
    static const List none;
    if (!word->needs.length || word->number < 0 || (size_t)word->number >= program->words.length) return &none;
    if (limited.of != program || limited.count != program->words.length) {
        limited.of = program, limited.count = program->words.length;
        limited.limits = take(limited.count * sizeof *limited.limits), limited.looked = take(limited.count * sizeof *limited.looked);
    }
    int at = word->number;
    if (limited.looked[at]) return &limited.limits[at];
    limited.looked[at] = true; /* a line that says its own word is read without its limits */
    List found = {0};
    for (size_t p = 0; p < word->needs.length; p++) {
        Limit limit = {word->needs.at[p], line_alone(program, word, word->needs.at[p]), -1};
        if (!limit.asks || (limit.place = about_place(limit.asks, -1)) < 0 || limit.place >= word->takes || holds_of(program, word, &limit, 1e300)) continue;
        Limit *kept = take(sizeof *kept);
        *kept = limit, push(&found, kept);
    }
    if (limited.of == program && limited.count == program->words.length) limited.limits[at] = found;
    const List *kept = memcpy(take(sizeof found), &found, sizeof found);
    return kept;
}
static bool limit_at(Program *program, const Word *word, int n) {
    const List *limits = limits_of(program, word);
    for (size_t i = 0; i < limits->length; i++) if (((const Limit *)limits->at[i])->place == n) return true;
    return false;
}
/* the first limit of WORD that does not hold of the number it is given, or NULL */
static const Limit *over_limit(Program *program, const Word *word, Alt *const *args, double *number) {
    const List *limits = word->needs.length ? limits_of(program, word) : NULL;
    for (size_t i = 0; limits && i < limits->length; i++) {
        const Limit *limit = limits->at[i];
        int steps = MOST_STEPS;
        if (args[limit->place] && number_of(program, args[limit->place], &steps, number) && !holds_of(program, word, limit, *number)) return limit;
    }
    return NULL;
}
static _Noreturn void say_over(const Line *line, const Word *word, const Limit *limit, double number) {
    fail(line, "`%s` needs `%s`, and here %s is %.15g", phrase_text(word, 0), limit->proof->text, word->names[limit->place], number);
}
static void check_limits(Program *program, const Line *line, const Alt *alt) {
    double number;
    if (!alt->word) return;
    for (int i = 0; i < alt->word->takes; i++)
        if (alt->at[i]) check_limits(program, line, alt->at[i]);
    const Limit *limit = over_limit(program, alt->word, alt->at, &number);
    if (limit) say_over(line, alt->word, limit, number);
}
/* the shape of the words: see the top of this part */
static bool shaped(Reading *r, const Word *word, const Tokens *pattern, Alt **args, char role) {
    int first = -1, last = -1, n;
    if (open_place(pattern->at[0], &n)) first = n;
    if (open_place(pattern->at[pattern->length - 1], &n)) last = n;
    bool phrase = role == 'p' || role == 'q';
    char sign = sign_of(r->program, word);
    const Token *end = &pattern->at[pattern->length - 1];
    bool after = pattern->length == 2 && first >= 0 && (end->kind == SIGN || (end->kind == MARK && strcmp(end->text, "."))); /* `x²`, `n!` */
    for (int i = 0; i < word->takes; i++) {
        const Alt *a = args[i];
        if (after && i == first && a && a->word && !a->paren && a->open_right) return false; /* it takes the value next to it: `"area: " x²` */
        if (a && a->each && !a->paren && (sign || (role == 'p' && (a->bare || !takes_many(word, i))))) return false; /* `each` reaches past what takes one */
        if (!a || a->paren || !a->word) continue;
        if (a->role == 'c' && !(word->ends || (decides_place(word) >= 0 && !word->ends && i == last) || role == 'o' || role == 'l')) return false;
        if (a->role == 'l' && (phrase || role == 's')) return false;
        if (role == 'p' && a->role == 's' && (i == first || i == last)) return false;
        if ((sign || role == 'p') && a->role == 'q' && says_is(a->word)) return false;
        if (sign && ((sign == '*' && i == 0 && a->sign == '+') || (i == 1 && a->sign && (sign == '*' || a->sign == '+')))) return false;
        /* where one of the two has a limit, the limit says how far a phrase reaches */
        int inner = -1, outer = i;
        const Tokens *in = a->word->patterns.at[0];
        if (!is_slot(in->at[i == first ? in->length - 1 : 0].text, &inner)) inner = -1;
        if (limit_at(r->program, word, outer) || (inner >= 0 && limit_at(r->program, a->word, inner))) continue;
        if (!ends_near && phrase && i == first && a->role == 'p' && a->open_right && !a->open_left) return false;
        if (phrase && first >= 0 && last >= 0 && first != last && i == last && (a->role == 'p' || a->role == 'q') && a->open_left && a->open_right) return false;
    }
    return true;
}

/* every way pattern[p..] covers tokens[t..to): where each place is; `group` ends a first place that a comma closed */
typedef struct { int from[8], to[8]; bool special[8]; int split, said_once; } Places; /* said_once: how many places are left to the word before them */
/* The place at P of PATTERN may be left to the word before it when both have the same name: of `a bet with odds ODDS and
 * chips CHIPS`, a sentence may say `with odds and chips`, and ODDS is `odds`. */
static bool named_before(const Word *word, const Tokens *pattern, int p) {
    int n, next;
    if (p < 1 || pattern->at[p].kind != WORD || !is_slot(pattern->at[p].text, &n) || is_slot(pattern->at[p - 1].text, &next)) return false;
    if (p + 1 < pattern->length && is_slot(pattern->at[p + 1].text, &next)) return false; /* nothing would tell the next place from it */
    return n != word->naming - 1 && !(word->written & 1u << n) && !word->sign[n] && word->names[n] && !strcasecmp(pattern->at[p - 1].text, word->names[n]);
}
/* How place I of what NODE says is written: 1 when the word before it stands for it, `with bet`, 2 when the same is said twice, `with bet bet` */
static int times_said(const Word *word, Tokens tokens, const Node *node, int i) {
    const Node *value = node->at[i];
    if (!word || !value || value->what != VARIABLE || value->to != value->from + 1 || value->from < 1 || value->to > tokens.length) return 0;
    const char *said = tokens.at[value->from].text, *before = tokens.at[value->from - 1].text;
    for (size_t k = 0; k < word->patterns.length; k++) {
        const Tokens *pattern = word->patterns.at[k];
        for (int p = 1, n; p < pattern->length; p++)
            if (named_before(word, pattern, p) && is_slot(pattern->at[p].text, &n) && n == i && !strcmp(pattern->at[p - 1].text, said))
                return !strcmp(before, said) ? 2 : strcmp(before, "(") ? 1 : 0;
    }
    return 0;
}
static void places_of(Reading *r, Word *word, const Tokens *pattern, int p, int t, int to, int group, Places *s, List *found) {
    if (++r->steps > 4000000) fail(r->line, "the sentence is too tangled to read: say a part of it by a name, `..., where part is ...`");
    if (p == pattern->length) {
        if (t == to) { Places *copy = take(sizeof *copy); *copy = *s; push(found, copy); }
        return;
    }
    int n;
    if (named_before(word, pattern, p) && t > 0 && variable_of(r, r->tokens.at[t - 1].text) >= 0) {
        is_slot(pattern->at[p].text, &n);
        s->from[n] = t - 1, s->to[n] = t, s->special[n] = false;
        s->said_once++;
        places_of(r, word, pattern, p + 1, t, to, -1, s, found);
        s->said_once--;
    }
    if (t >= to) return;
    Token wanted = pattern->at[p], here = r->tokens.at[t];
    if (!is_slot(wanted.text, &n)) {
        if (!is(here, wanted.text)) return;
        if (pattern->length == 3 && p == 1 && wanted.kind == MARK && symbol(word) && !spaced_symbol(r, t)) return;
        int split = s->split;
        if (split < 0) s->split = t;
        places_of(r, word, pattern, p + 1, t + 1, to, -1, s, found);
        s->split = split;
        return;
    }
    if (p == 0 && group >= 0) { /* NAME, ...: the place before the comma */
        s->from[n] = t, s->to[n] = group, s->special[n] = false;
        places_of(r, word, pattern, p + 1, group + 1, to, -1, s, found);
        return;
    }
    if (n == word->naming - 1) {
        int end;
        const char *name = one_word(r->line, r->tokens, t, to, &end);
        if (!name || variable_of(r, name) < 0) return;
        s->from[n] = t, s->to[n] = end, s->special[n] = true;
        places_of(r, word, pattern, p + 1, end, to, -1, s, found);
        return;
    }
    bool one = (word->written & 1u << n) || wanted.kind == STRING || wanted.kind == SIGN;
    if (one) {
        int end = t + 1;
        if (wanted.kind == WORD && (here.kind == WORD || here.kind == SIGN)) end = spelled_to(&r->tokens, t, to);
        else if (here.kind != wanted.kind || (wanted.kind == SIGN && strcmp(here.text, word->sign[n]))) return;
        s->from[n] = t, s->to[n] = end, s->special[n] = wanted.kind != STRING;
        int split = s->split;
        if (wanted.kind == STRING && split < 0) s->split = t;
        places_of(r, word, pattern, p + 1, end, to, -1, s, found);
        s->split = split;
        return;
    }
    s->special[n] = false;
    if (p + 1 == pattern->length) {
        if (balanced(r, t, to)) s->from[n] = t, s->to[n] = to, places_of(r, word, pattern, p + 1, to, to, -1, s, found);
        return;
    }
    int next;
    const Token *then = &pattern->at[p + 1]; /* a word of the phrase's own: the place ends where the line has it */
    bool own = !is_slot(then->text, &next);
    for (int k = t + 1, depth = 0; k < to; k++) {
        if ((depth += step(r->tokens.at[k - 1])) < 0) return; /* past the bracket the place is in */
        if (depth || (own && !is(r->tokens.at[k], then->text))) continue;
        s->from[n] = t, s->to[n] = k;
        places_of(r, word, pattern, p + 1, k, to, -1, s, found);
    }
}
/* What a sign that is a place says in a line: with `ⁿ is N`, `ⁿ` is the place N of the def the line is in, or
 * else the name `n`; NULL when neither is set. */
static const char *named_by_sign(Reading *r, const char *name) {
    if (variable_of(r, name) >= 0) return name;
    char *small = (char *)copy(name, strlen(name));
    for (char *c = small; *c; c++) *c = (char)tolower((unsigned char)*c);
    return variable_of(r, small) >= 0 ? small : NULL;
}
static Alt *simple_alt(Reading *r, int from, int to, What what, Kinds gives) {
    Alt *alt = take(sizeof *alt);
    alt->what = what, alt->from = from, alt->to = to, alt->split = -1, alt->gives = gives;
    alt->text = r->tokens.at[from].text;
    alt->canon = alt->pretty = span_text(r, from, to);
    return alt;
}
/* lines read as one, with a `\n` mark where each ends: a phrase with a block in its middle, as
 * `if Q THEN otherwise ELSE` over `if Q`, its lines, `otherwise`, and its lines */
static bool joined;
/* whether WORD is a question about the line before it, `STEP it did not work`: its one place, first in
 * its phrase, is worked out later, and it gives a truth. No line says it with that place in it. */
static bool asks_before(const Word *word) {
    if (word->does != CCODE || word->takes != 1 || later_places(word) != 1 || block_places(word) || word->ends) return false;
    for (size_t v = 0; v < word->versions.length; v++) {
        const Version *version = word->versions.at[v];
        if (!version->gives || strcmp(version->gives, "bool") || strcmp(version->given[0], "nothing")) return false; /* a step, and a yes or no */
    }
    return true;
}
/* whether WORD does the line before it again and again, `STEP until QUESTION BODY`: a step worked out
 * later, first in its phrase, then a question about what that line names, then the lines under it */
static bool repeats_before(const Word *word) {
    int n;
    const Tokens *pattern = word->patterns.length ? word->patterns.at[0] : NULL;
    if (word->does != CCODE || word->takes != 3 || later_places(word) != 7 || block_places(word) != 4 || !pattern || pattern->length < 4) return false;
    return is_slot(pattern->at[0].text, &n) && !n && is_slot(pattern->at[pattern->length - 2].text, &n) && n == 1 && is_slot(pattern->at[pattern->length - 1].text, &n) && n == 2;
}
/* the words that make a list of one for each, `MADE of each ITEM in ITEMS`: a line says them with `each` (one_for_each) */
static bool reads_each(const Word *word) {
    const Tokens *p = word->patterns.length ? word->patterns.at[0] : NULL;
    return p && p->length > 3 && is(p->at[1], "of") && is(p->at[2], "each") && word->does == CCODE;
}
/* What a line asks of every word there is, kept for each: the letters its phrases have, `asks_before` and `repeats_before`. */
typedef struct { size_t phrases, versions; unsigned long long *own; bool asks, repeats; } Met;
static struct { const Program *of; List words; /* of Met */ } met;
/* a bit for a word as written: a text without the bit has not the word */
static unsigned long long bit_of(const char *text) {
    unsigned hash = 0;
    for (; *text; text++) hash = hash * 31 + (unsigned char)*text;
    return 1ull << ((hash ^ hash >> 6 ^ hash >> 12) & 63);
}
static const Met *met_word(const Program *program, size_t number) {
    if (met.of != program) met.of = program, met.words = (List){0};
    while (met.words.length <= number) push(&met.words, take(sizeof(Met)));
    Met *known = met.words.at[number];
    const Word *word = program->words.at[number];
    if (known->own && known->phrases == word->patterns.length && known->versions == word->versions.length) return known;
    known->phrases = word->patterns.length, known->versions = word->versions.length;
    known->asks = asks_before(word), known->repeats = repeats_before(word);
    known->own = take(known->phrases * sizeof *known->own);
    for (size_t k = 0; k < known->phrases; k++) {
        const Tokens *pattern = word->patterns.at[k];
        for (int p = 0, n; p < pattern->length; p++) if (!is_slot(pattern->at[p].text, &n)) known->own[k] |= bit_of(pattern->at[p].text);
    }
    return known;
}
/* a phrase of WORD as a line says it: `it did not work?`, without the place that is the line before */
static const char *said_phrase(const Word *word, size_t k) {
    const char *phrase = phrase_text(word, k);
    if (asks_before(word)) return form("%s?", strchr(phrase, ' ') + 1);
    if (repeats_before(word)) { /* `STEP until QUESTION BODY`: `until it QUESTION BODY` */
        const char *said = strchr(phrase, ' ') + 1, *question = strrchr(said, ' ');
        while (question > said && question[-1] != ' ') question--;
        return form("%.*sit %s", (int)(question - said), said, question);
    }
    const char *of = reads_each(word) ? strstr(phrase, " of each ") : NULL; /* `MADE each ITEM in ITEMS` */
    return of ? form("%.*s%s", (int)(of - phrase), phrase, of + 3) : phrase;
}
/* two things have a part of the same name, `the odds of RESULT` and `the odds of HORSE`: one word reads both */
static bool same_shape(const Word *a, const Word *b);
static bool said_before(const Reading *r, size_t number) {
    const List *words = &r->program->words;
    if (!is_part(words->at[number])) return false;
    for (size_t i = 0; i < number; i++)
        if (is_part(words->at[i]) && sees(r->line, words->at[i]) && same_shape(words->at[i], words->at[number])) return true;
    return false;
}
/* A word of one question may say how it is said inside that question, `not` in `A is not known`: facts `within`,
 * each `SAID → OTHER` (the flag of that name). SAID is a word of the question's phrase, and OTHER the words a line
 * has in its place. Capitals in SAID stand for the rest of a word right after a place: with `VERBs → does not VERB`,
 * `TEXT contains PART` is said `TEXT does not contain PART`. */
#define ARROW " → "
typedef struct { Word *word; const char *said; Tokens other; } Within;
/* whether the line has each word of OTHER that is no part of a place: most lines say nothing so */
static size_t capitals(const char *text);
static bool may_say(const Reading *r, const Within *within) {
    size_t place = capitals(within->said);
    for (int o = 0; o < within->other.length; o++) {
        const char *text = within->other.at[o].text;
        if (place && capitals(text) == place && !strncmp(text, within->said, place)) continue;
        bool has = false;
        for (int t = 0; t < r->tokens.length && !has; t++) has = is(r->tokens.at[t], text);
        if (!has) return false;
    }
    return true;
}
/* those the line sees, and may say */
static List withins(const Reading *r) {
    List found = {0};
    for (size_t i = 0; i < r->program->words.length; i++) {
        Word *word = r->program->words.at[i];
        if (!word->facts.length || word->takes != 1 || !sees(r->line, word)) continue;
        for (size_t f = 0; f < word->facts.length; f++) {
            const FactKept *fact = word->facts.at[f];
            const char *arrow = strcmp(fact->name, "within") ? NULL : strstr(fact->value, ARROW);
            if (!arrow) continue;
            Within *within = take(sizeof *within);
            *within = (Within){word, copy(fact->value, arrow - fact->value), tokens_of(fact->line, arrow + strlen(ARROW))};
            if (may_say(r, within)) push(&found, within);
        }
    }
    return found;
}
/* the letters of TEXT that are its place, the capitals it starts with; 0 when it has none */
static size_t capitals(const char *text) {
    size_t length = 0;
    while (isupper((unsigned char)text[length])) length++;
    return length;
}
/* The phrase PATTERN of a question with OTHER for SAID, as tokens[from..to) have it, or NULL when they do not. */
static const Tokens *said_within(const Reading *r, const Within *within, const Tokens *pattern, int from, int to) {
    const Tokens *other = &within->other;
    size_t place = capitals(within->said);
    const char *ending = within->said + place;
    int n;
    for (int p = 1; p < pattern->length; p++) {
        const Token *token = &pattern->at[p];
        if (token->kind != WORD || is_slot(token->text, &n)) continue;
        size_t stem = strlen(token->text), end = strlen(ending);
        if (place ? token[-1].kind == STRING || !is_slot(token[-1].text, &n) || stem <= end || strcmp(token->text + stem - end, ending) : strcmp(token->text, within->said) != 0) continue;
        const char **said = take(other->length * sizeof *said);
        for (int o = 0; o < other->length; o++) {
            const char *text = other->at[o].text;
            said[o] = place && capitals(text) == place && !strncmp(text, within->said, place) ? form("%.*s%s", (int)(stem - end), token->text, text + place) : text;
        }
        /* the phrase may say it so already: `A is not B` */
        bool already = p + other->length <= pattern->length;
        for (int o = 0; o < other->length && already; o++) already = !strcmp(pattern->at[p + o].text, said[o]);
        for (int t = from + 1; t + other->length <= to && !already; t++) {
            bool here = true;
            for (int o = 0; o < other->length && here; o++) here = is(r->tokens.at[t + o], said[o]);
            if (!here) continue;
            Tokens *made = take(sizeof *made);
            int more = other->length - 1;
            made->at = take((pattern->length + more) * sizeof(Token)), made->length = pattern->length + more;
            for (int k = 0; k < p; k++) made->at[k] = pattern->at[k];
            for (int o = 0; o < other->length; o++) made->at[p + o] = r->tokens.at[t + o];
            for (int k = p + 1; k < pattern->length; k++) made->at[k + more] = pattern->at[k];
            return made;
        }
        if (!place) return NULL;
    }
    return NULL;
}
/* the groupings of tokens[from..to) by the words of the line (only those with lines below, for `block`) */
/* a place that is changed is given a name: `x²` is no phrase there */
static List *names_only(List *all) {
    List *kept = take(sizeof *kept);
    for (size_t i = 0; i < all->length; i++)
        if (!((Alt *)all->at[i])->says) push(kept, all->at[i]);
    return kept;
}
/* Whether the line has the words of PATTERN that are its own, all but MISSED of them. */
static bool has_words(const Reading *r, const Tokens *pattern, int missed) {
    for (int p = 0, n; p < pattern->length; p++) {
        if (is_slot(pattern->at[p].text, &n)) continue;
        bool has = false;
        for (int t = 0; t < r->tokens.length && !has; t++) has = is(r->tokens.at[t], pattern->at[p].text);
        if (!has && --missed < 0) return false;
    }
    return true;
}
/* The words a line may say: those it sees that have a phrase whose own words are all in it. A line says few of
 * the words there are, and each part of it is read by these alone. */
typedef struct { Word *word; size_t number; int naming; } Sayable; /* naming: as the line's file sees it */
static void look(Reading *r) {
    r->withins = withins(r), r->sayable = (List){0}, r->looked = true;
    int missed = r->withins.length > 0; /* a word inside a question is said for one of the question's own */
    const List *words = &r->program->words;
    unsigned long long said = 0;
    for (int t = 0; t < r->tokens.length; t++) said |= bit_of(r->tokens.at[t].text);
    for (size_t i = 0; i < words->length; i++) {
        Word *word = words->at[i];
        const Met *known = met_word(r->program, i);
        bool may = false;
        for (size_t k = 0; k < known->phrases && !may; k++) {
            unsigned long long lacks = known->own[k] & ~said;
            if (!lacks || (missed && !(lacks & (lacks - 1)))) may = has_words(r, word->patterns.at[k], missed); /* a bit it lacks is a word or more */
        }
        if (!may || !sees(r->line, word) || known->asks || known->repeats || said_before(r, i) || reads_each(word)) continue;
        const char *clash;
        Sayable *sayable = take(sizeof *sayable);
        *sayable = (Sayable){word, i, as_seen(r->line->source, word, &clash).naming};
        push(&r->sayable, sayable);
    }
}
static void phrases(Reading *r, int from, int to, bool block, int group, List *out) {
    if (!r->looked) look(r);
    for (size_t i = 0; i < r->sayable.length; i++) {
        const Sayable *sayable = r->sayable.at[i];
        Word *word = sayable->word;
        if (hidden(r, sayable->number, from, to)) continue;
        Word shape = *word;
        shape.naming = sayable->naming;
        unsigned blocks = block_places(word);
        for (size_t way = 0; way < word->patterns.length * (blocks || block || shape.naming ? 1 : 1 + r->withins.length); way++) {
            size_t k = way % word->patterns.length;
            const Within *within = way < word->patterns.length ? NULL : r->withins.at[way / word->patterns.length - 1];
            const Tokens *other = within ? said_within(r, within, word->patterns.at[k], from, to) : NULL;
            if (within && !other) continue;
            Tokens pattern = within ? *other : *(Tokens *)word->patterns.at[k];
            int tail = -1; /* a block place that ends the phrase: the lines below */
            if (pattern.length && pattern.at[pattern.length - 1].kind != STRING && is_slot(pattern.at[pattern.length - 1].text, &tail) && !(blocks & 1u << tail)) tail = -1;
            if (!block && blocks) continue; /* its blocks are lines below */
            if (block && !joined && (tail < 0 || blocks != 1u << tail)) continue; /* a line's lines below are its last place */
            if (block && joined) { /* each block in the middle is where a line ends; the last, if a block, is the lines below */
                bool below = r->line->below.length > 0;
                if (!blocks || (tail >= 0) != below) continue;
                Tokens *marked = take(sizeof *marked);
                marked->at = take(pattern.length * sizeof(Token)), marked->length = 0;
                for (int t = 0, n; t < pattern.length; t++) {
                    bool place = pattern.at[t].kind != STRING && is_slot(pattern.at[t].text, &n) && blocks & 1u << n;
                    if (!place) marked->at[marked->length++] = pattern.at[t];
                    else if (n != tail) marked->at[marked->length++] = (Token){MARK, "\n", 0, 0};
                }
                pattern = *marked;
            } else if (block) pattern.length--; /* the block place is the lines below */
            unsigned skip = block ? blocks : 0; /* places that are lines, not tokens */
            if (pattern.length <= 0) continue;
            int n0;
            if (group >= 0 && !(pattern.at[0].kind != STRING && is_slot(pattern.at[0].text, &n0))) continue;
            List found = {0};
            Places s = {.split = -1};
            places_of(r, &shape, &pattern, 0, from, to, group, &s, &found);
            for (size_t f = 0; f < found.length; f++) {
                Places *at = found.at[f];
                int n = word->takes;
                List *each[8] = {0};
                bool empty = false;
                for (int a = 0; a < n && !empty; a++) {
                    if (skip & 1u << a) continue; /* lines below */
                    if (word->around & 1u << a) { /* a place of the word that both are in */
                        Alt *one = simple_alt(r, from, from, VARIABLE, ANY);
                        one->text = one->canon = one->pretty = word->names[a];
                        each[a] = take(sizeof(List));
                        push(each[a], one);
                        continue;
                    }
                    if (word->sign[a]) {
                        const char *name = named_by_sign(r, word->names[a]);
                        if ((empty = !name)) continue;
                        Alt *one = simple_alt(r, at->from[a], at->to[a], VARIABLE, ANY);
                        one->text = name;
                        each[a] = take(sizeof(List));
                        push(each[a], one);
                        continue;
                    }
                    if (at->special[a]) { /* a name, or a word taken as written */
                        Alt *one = simple_alt(r, at->from[a], at->to[a], word->written & 1u << a ? STRING_VALUE : VARIABLE, word->written & 1u << a ? TEXT : ANY);
                        int after;
                        const char *whole = one_word(r->line, r->tokens, at->from[a], at->to[a], &after);
                        if (whole && after == at->to[a] && (!(word->written & 1u << a) || at->to[a] > at->from[a] + 1)) one->text = one->canon = one->pretty = whole;
                        each[a] = take(sizeof(List));
                        push(each[a], one);
                        continue;
                    }
                    if (a == 0 && group >= 0) { /* closed by the comma: as in brackets */
                        List *inner = readings(r, at->from[a], at->to[a]);
                        each[a] = take(sizeof(List));
                        for (size_t q = 0; q < inner->length; q++) {
                            Alt *closed = take(sizeof *closed);
                            *closed = *(Alt *)inner->at[q];
                            closed->paren = true;
                            closed->pretty = form("(%s)", closed->pretty);
                            push(each[a], closed);
                        }
                    } else each[a] = readings(r, at->from[a], at->to[a]);
                    if (changed_places(word) & 1u << a) each[a] = names_only(each[a]);
                    empty = !each[a]->length;
                }
                if (empty) continue;
                int pick[8] = {0};
                for (long combos = 0;; combos++) {
                    if (combos > 100000) fail(r->line, "the sentence is too tangled to read: say a part of it by a name, `..., where part is ...`");
                    Alt *args[8] = {0};
                    for (int a = 0; a < n; a++) args[a] = each[a] ? each[a]->at[pick[a]] : NULL;
                    Alt made = {0};
                    if (fits(r->program, &shape, args, at->special, &made) && (!within || (!made.step && made.gives & BOOL))) {
                        char role = role_of(word, &made);
                        double number;
                        if (shaped(r, word, &pattern, args, role) && (limits_off || !over_limit(r->program, word, args, &number))) {
                            Text canon = {0}, pretty = {0};
                            bool join = joins(word);
                            add(&canon, join ? "J{" : "w%d{", word->number);
                            int slot, written = 0;
                            for (int t = 0; t < pattern.length; t++) {
                                if (!is_slot(pattern.at[t].text, &slot)) { add(&pretty, "%s%s", pretty.length ? " " : "", pattern.at[t].text); continue; }
                                Alt *arg = args[slot];
                                if (!arg) continue;
                                const char *c = arg->canon;
                                if (join && arg->join && !arg->paren) c = form("%.*s", (int)strlen(c) - 3, c + 2);
                                add(&canon, "%s%s", written++ ? "," : "", c);
                                add(&pretty, "%s%s", pretty.length ? " " : "", arg->word && !arg->paren ? form("(%s)", arg->pretty) : arg->pretty);
                            }
                            add(&canon, "}");
                            Alt *alt = take(sizeof *alt);
                            *alt = made;
                            alt->what = CALL;
                            alt->word = word, alt->naming = shape.naming, alt->from = from, alt->to = to, alt->split = at->split, alt->said_once = at->said_once;
                            memcpy(alt->at, args, sizeof args);
                            alt->canon = canon.at, alt->pretty = pretty.at, alt->join = join, alt->role = role, alt->sign = sign_of(r->program, word);
                            /* a place at an end that takes one word as written takes nothing past it: `x of item_a of point` */
                            alt->open_left = open_place(pattern.at[0], &slot) && !(word->written & 1u << slot);
                            alt->open_right = open_place(pattern.at[pattern.length - 1], &slot) && !(word->written & 1u << slot);
                            if (within) { /* the word of the question, shaped as the question is */
                                Alt *whole = take(sizeof *whole);
                                *whole = *alt;
                                memset(whole->at, 0, sizeof whole->at);
                                whole->word = within->word, whole->naming = 0, whole->gives = BOOL, whole->at[0] = alt, whole->canon = form("w%d{%s}", within->word->number, alt->canon);
                                alt = whole;
                            }
                            keep(r, out, alt);
                        }
                    }
                    int a = 0;
                    while (a < n && (!each[a] || ++pick[a] == (int)each[a]->length)) { if (each[a]) pick[a] = 0; a++; }
                    if (a == n) break;
                }
            }
        }
    }
}
/* The other meaning of a name with a sign in it, `x²` where `x` is a name too: what the phrases read in it. The
 * choice around it takes one of the two by its file, as it does for two words written alike; without one, both
 * are kept, and a line that can mean either is an error (see `chosen`). NAME is NULL when no such name is set here. */
static void both_meanings(Reading *r, const char *whole, Alt *name, int from, int to, List *out) {
    List found = {0};
    bool sign = false;
    for (const char *c = whole; *c; c++) sign |= (unsigned char)*c >= 0x80;
    if (sign && r->line->source && !r->line->sees_all) {
        Line *line = take(sizeof *line);
        line->taken_apart = whole;
        Reading sub = apart(r, line, whole);
        sub.choice = choice_for(r, from, to);
        if (sub.tokens.length > 1) phrases(&sub, 0, sub.tokens.length, false, -1, &found);
        for (size_t i = 0; i < found.length; i++) {
            Alt *phrase = found.at[i], *alt = simple_alt(r, from, to, CALL, phrase->gives);
            int mine = rank_of(sub.choice, r->line->source), its = rank_of(sub.choice, phrase->word->line->source);
            if (name && mine < its) continue;
            alt->made = built(&sub, phrase), placed(alt->made, from, 0, from, to);
            alt->says = phrase->word, alt->paren = true;
            alt->canon = form("{%s}", phrase->canon), alt->pretty = whole;
            if (name && its < mine) name = NULL;
            else if (name) alt->twin = name, name->twin = alt;
            push(out, alt);
        }
    }
    if (name) push(out, name);
}
/* a literal, a name, NAME[K]..., (...) or [...]: or nothing */
static void simple(Reading *r, int from, int to, List *out) {
    Token *token = &r->tokens.at[from];
    int after;
    const char *whole = one_word(r->line, r->tokens, from, to, &after);
    if (whole && after == to && variable_of(r, whole) >= 0) {
        Alt *name = simple_alt(r, from, to, VARIABLE, ANY);
        name->text = name->canon = name->pretty = whole;
        both_meanings(r, whole, name, from, to, out);
        return;
    }
    if (to - from == 1 && token->kind == WORD) {
        both_meanings(r, token->text, NULL, from, to, out); /* a name of another body of the file */
        if (out->length) return;
    }
    if (to - from == 1) {
        if (token->kind == NUMBER) push(out, simple_alt(r, from, to, strchr(token->text, '.') ? REAL : INTEGER, strchr(token->text, '.') ? FLOAT : INT));
        if (token->kind == STRING) push(out, simple_alt(r, from, to, STRING_VALUE, TEXT));
        if (out->length) return;
    }
    if (to - from >= 4 && is(r->tokens.at[from + 1], "[") && is(r->tokens.at[to - 1], "]")) {
        Node *n = indexed(r, from, to);
        if (n) {
            Alt *alt = simple_alt(r, from, to, CALL, ANY);
            alt->made = n;
            push(out, alt);
            return;
        }
    }
    if (to - from >= 2 && is(*token, "(") && is(r->tokens.at[to - 1], ")") && balanced(r, from + 1, to - 1)) {
        int start = from + 1, end = to - 1; /* a bracket that chooses: only its part is read */
        for (int c = 0; c < r->chosen_count; c++)
            if (r->chosen[c].open == from && to - 1 >= r->chosen[c].end) start = r->chosen[c].start, end = r->chosen[c].end;
        List *inner = readings(r, start, end);
        for (size_t i = 0; i < inner->length; i++) {
            Alt *alt = take(sizeof *alt);
            *alt = *(Alt *)inner->at[i];
            alt->paren = true;
            alt->pretty = form("(%s)", alt->pretty);
            push(out, alt);
        }
        return;
    }
    if (to - from >= 2 && is(*token, "[") && is(r->tokens.at[to - 1], "]") && balanced(r, from + 1, to - 1)) {
        Alt *list = simple_alt(r, from, to, LIST_VALUE, LIST);
        Text canon = {0}, pretty = {0};
        add(&canon, "["), add(&pretty, "[");
        for (int start = from + 1, at = start, depth = 0; to - from > 2 && at < to; at++) {
            depth += step(r->tokens.at[at]);
            if (at < to - 1 && (depth || !is(r->tokens.at[at], ","))) continue;
            Node *item = at > start ? value_from(r, start, at) : NULL; /* each item is read alone */
            if (!item) return;
            Alt *one = simple_alt(r, start, at, CALL, ANY);
            one->made = item;
            push(&list->items, one);
            add(&canon, "%s%s", start > from + 1 ? "," : "", span_text(r, start, at));
            add(&pretty, "%s%s", start > from + 1 ? ", " : "", span_text(r, start, at));
            start = at + 1;
        }
        add(&canon, "]"), add(&pretty, "]");
        list->canon = canon.at, list->pretty = pretty.at;
        push(out, list);
    }
}
/* ---- `the value of each card in hand that is red`: a list, with one value for each card. What is before
 * `each` is worked out for the card: as far out as phrases take one thing, up to one that takes many. */
static Reading apart(Reading *r, Line *line, const char *text) {
    const char *taken_apart = line->taken_apart;
    *line = *r->line, line->text = text, line->taken_apart = taken_apart;
    Reading sub = *r;
    sub.line = line, sub.tokens = tokens_of(line, text), sub.chosen_count = 0, sub.looked = false;
    size_t cells = (size_t)(sub.tokens.length + 1) * (sub.tokens.length + 1);
    sub.memo = take(cells * sizeof *sub.memo), sub.done = take(cells);
    return sub;
}
/* whether what is worked out for one, ALT, is a thing for each: no place on the way to the last token, the one, takes many */
static bool of_one(const Program *program, const Alt *alt, int last) {
    if (!alt->word) return alt->what == VARIABLE;
    if (alt->step || alt->role == 'c' || alt->role == 'l') return false;
    for (int i = 0; i < alt->word->takes; i++) {
        const Alt *a = alt->at[i];
        if (!a || a->to != last) continue;
        Kinds gives = a->word && a->word->does == TREE ? def_gives_once(program, a->word) : a->gives;
        if (takes_many(alt->word, i) && a->word && !(gives & LIST && gives != ANY)) return false; /* `the sum of each row in rows` is one for each row */
        return of_one(program, a, last);
    }
    return false;
}
/* the tokens NODE was read from, in the line it is a part of: those before AT are FROM on, and the rest are UP to TO */
static void placed(Node *node, int from, int at, int up, int to) {
    if (!node) return;
    node->from = node->from < at ? node->from + from : up, node->to = node->to <= at ? node->to + from : to;
    for (int i = 0; i < node->length; i++) placed(node->at[i], from, at, up, to);
}
static const char *part_text(const Reading *r, int from, int to);
/* ---- What is said of each, after `each card in hand`: `that is red`, `who has won`, `whose odds is more than 5`, and more of it after
 * `and that` or `or whose`. It is a question about THING, the one that comes. */
typedef struct { const char *text; int *from, length; } Asked; /* a question, and the token of the line that each of its own is, or -1 */
static bool of_each(Token token) { return is(token, "that") || is(token, "who") || is(token, "whose"); }
/* the first `that`, `who` or `whose` from AT on, outside brackets; TO when there is none */
static int said_of_each(const Tokens *tokens, int at, int to) {
    for (int depth = 0; at < to; at++) {
        depth += step(tokens->at[at]);
        if (!depth && of_each(tokens->at[at])) return at;
    }
    return to;
}
static void ask_more(Asked *asked, Text *text, const char *said, int from, int tokens) { /* TOKENS more: those of the line FROM on, or none of it */
    int *grown = take((asked->length + tokens) * sizeof *grown);
    if (asked->length) memcpy(grown, asked->from, asked->length * sizeof *grown);
    for (int i = 0; i < tokens; i++) grown[asked->length + i] = from < 0 ? -1 : from + i;
    asked->from = grown, asked->length += tokens;
    if (*said) add(text, "%s%s", text->length && text->at[text->length - 1] != '(' && *said != ')' ? " " : "", said);
}
static void ask_thing(const Reading *r, Asked *asked, Text *text, const char *thing, int at) { /* a name with signs in it is several tokens */
    ask_more(asked, text, thing, at, 1);
    for (int more = tokens_of(r->line, thing).length; more > 1; more--) ask_more(asked, text, "", at, 1);
}
/* one of them, from its `that` at AT up to END. Of `whose` the part is the fewest words that name one: `the odds of THING` */
static bool ask_one(Reading *r, Asked *asked, Text *text, int at, int end, const char *thing) {
    if (at + 1 >= end) return false;
    if (!is(r->tokens.at[at], "whose")) {
        ask_thing(r, asked, text, thing, at), ask_more(asked, text, span_text(r, at + 1, end), at + 1, end - at - 1);
        return true;
    }
    for (int k = at + 2; k < end && k < at + 6 && r->tokens.at[k - 1].kind == WORD; k++) {
        const char *part = span_text(r, at + 1, k);
        Reading tried = apart(r, take(sizeof(Line)), form("the %s of %s", part, thing));
        const List *found = readings(&tried, 0, tried.tokens.length);
        if (!found->length || !((Alt *)found->at[0])->word) continue;
        ask_more(asked, text, "(", -1, 1), ask_more(asked, text, "the", -1, 1), ask_more(asked, text, part, at + 1, k - at - 1);
        ask_more(asked, text, "of", -1, 1), ask_thing(r, asked, text, thing, at), ask_more(asked, text, ")", -1, 1);
        ask_more(asked, text, span_text(r, k, end), k, end - k);
        return true;
    }
    return false;
}
/* the question from AT up to TO; its text is NULL when it is none */
static Asked asked_of(Reading *r, int at, int to, const char *thing) {
    Asked asked = {0};
    Text text = {0};
    const char *join = NULL;
    int next = to;
    for (int from = at; from < to; from = next) {
        next = to;
        for (int t = from + 1, depth = 0; t + 1 < to && next == to; t++) {
            depth += step(r->tokens.at[t]);
            if (!depth && (is(r->tokens.at[t], "and") || is(r->tokens.at[t], "or")) && of_each(r->tokens.at[t + 1])) next = t;
        }
        int first = from == at ? from : from + 1;
        if (from == at && next == to) { if (!ask_one(r, &asked, &text, first, to, thing)) return asked; break; }
        if (from != at) {
            if (join && strcmp(join, r->tokens.at[from].text)) fail(r->line, "what is said of each is joined by `and` or by `or`, not by both: say some of it in a list of its own");
            join = r->tokens.at[from].text;
            ask_more(&asked, &text, join, from, 1), ask_more(&asked, &text, "that", from + 1, 1);
        }
        ask_more(&asked, &text, "(", -1, 1);
        if (!ask_one(r, &asked, &text, first, next, thing)) return asked;
        ask_more(&asked, &text, ")", -1, 1);
    }
    asked.text = text.at;
    return asked;
}
/* NODE was read from ASKED: the tokens it has are those of the line */
static void placed_in(Node *node, const Asked *asked) {
    if (!node) return;
    int from = 0, to = 0;
    for (int t = node->from; t < node->to && t < asked->length; t++) {
        int one = asked->from[t];
        if (one < 0) continue;
        if (to <= from || one < from) from = one;
        if (one + 1 > to) to = one + 1;
    }
    node->from = from, node->to = to;
    for (int i = 0; i < node->length; i++) placed_in(node->at[i], asked);
}
static void check_each(const Reading *r);
static void one_for_each(Reading *r, int from, int to, List *out) {
    int each = -1, in = -1, that = -1;
    for (int i = from, depth = 0; i < to; i++) {
        depth += step(r->tokens.at[i]);
        if (depth || r->tokens.at[i].kind != WORD) continue;
        if (each < 0) each = is(r->tokens.at[i], "each") && !(i && is(r->tokens.at[i - 1], "for")) ? i : -1;
        else if (in < 0) in = is(r->tokens.at[i], "in") ? i : -1;
        else if (that < 0) that = of_each(r->tokens.at[i]) ? i : -1;
    }
    if (each < 0 || in < 0 || in + 1 >= to || !(r->tokens.at[each + 1].kind == WORD || r->tokens.at[each + 1].kind == SIGN) || in != spelled_to(&r->tokens, each + 1, to)) return;
    int end = that < 0 ? to : that;
    if (end == in + 1 || end + 1 == to) return;
    Word *word = word_like(r->program, r->line, that < 0 ? "A0 of each A1 in A2" : form("A0 of each A1 in A2 %s A3", r->tokens.at[that].text));
    if (!word) return;
    const char *thing = form("each-%s-%d", part_text(r, each + 1, in), r->tokens.at[each].at); /* a name of its own: the line's other names stay */
    if (find(r->scope, thing, NULL) < 0) name_it(r->scope, thing, NULL);
    Reading asked, value = apart(r, take(sizeof(Line)), form("%s %s", span_text(r, from, each), thing));
    List *questions = NULL, *values = readings(&value, 0, value.tokens.length), *all = readings(r, in + 1, end);
    Asked about = {0};
    if (that >= 0) {
        about = asked_of(r, that, to, thing);
        if (!about.text) return;
        asked = apart(r, take(sizeof(Line)), about.text);
        if (asked.tokens.length != about.length) return;
        questions = readings(&asked, 0, asked.tokens.length);
    }
    for (size_t v = 0; v < values->length; v++) {
        Alt *one = values->at[v];
        if (one->gives == BOOL || !of_one(r->program, one, value.tokens.length)) continue;
        for (size_t a = 0; a < all->length; a++) {
            Alt *items = all->at[a];
            if (items->step || !(items->gives & (LIST | RANGE | STREAM | TABLE | TEXT)) || (!items->paren && (items->join || strchr("slcq", items->role ? items->role : 'p')))) continue;
            for (size_t q = 0; q < (questions ? questions->length : 1); q++) {
                Alt *question = questions ? questions->at[q] : NULL, *alt = take(sizeof *alt);
                if (question && question->gives != BOOL && question->gives != ANY) continue;
                Node *made = node(CALL, NULL, word->takes);
                made->word = word, made->naming = 2, made->from = from, made->to = to;
                made->at[0] = built(&value, one), placed(made->at[0], from, each - from, each, to);
                made->at[1] = node(VARIABLE, thing, 0), made->at[1]->variable = variable_of(r, thing), made->at[1]->from = each + 1, made->at[1]->to = in;
                made->at[2] = built(r, items);
                if (question) made->at[3] = built(&asked, question), placed_in(made->at[3], &about);
                const char *pretty = one->pretty, *is_here = strstr(pretty, thing);
                alt->what = CALL, alt->word = word, alt->made = made, alt->each = true, alt->bare = that < 0 && !one->word, alt->role = 'p', alt->gives = LIST;
                alt->from = from, alt->to = to, alt->split = each;
                alt->at[0] = one, alt->at[2] = items, alt->at[3] = question; /* to tell two readings apart */
                alt->canon = form("each{%s,%s,%s}", one->canon, items->canon, question ? question->canon : "");
                alt->pretty = is_here ? form("%.*s%s%s", (int)(is_here - pretty), pretty, span_text(r, each, to), is_here + strlen(thing)) : span_text(r, from, to);
                keep(r, out, alt);
            }
        }
    }
}
static List *readings(Reading *r, int from, int to) {
    size_t key = (size_t)from * (r->tokens.length + 1) + to;
    if (r->done[key]) return r->memo[key];
    r->done[key] = 1;
    List *out = r->memo[key] = take(sizeof(List));
    if (from >= to) return out;
    simple(r, from, to, out);
    if (out->length) return out;
    /* a comma closes all that came before it, as far as it can: the last one at the top of this part */
    int comma = -1;
    for (int i = from, depth = 0; i < to; i++) {
        depth += step(r->tokens.at[i]);
        if (!depth && is(r->tokens.at[i], ",")) comma = i;
    }
    if (comma > from) phrases(r, from, to, false, comma, out);
    if (!out->length) phrases(r, from, to, false, -1, out);
    one_for_each(r, from, to, out);
    return out;
}
static Node *built(Reading *r, Alt *alt) {
    if (alt->made) {
        if (!alt->made->to) alt->made->from = alt->from, alt->made->to = alt->to;
        return alt->made;
    }
    Node *n;
    if (!alt->word) {
        if (alt->what == LIST_VALUE) {
            n = node(LIST_VALUE, NULL, alt->items.length);
            for (size_t i = 0; i < alt->items.length; i++) n->at[i] = built(r, alt->items.at[i]);
        } else {
            n = node(alt->what, alt->text, 0);
            if (alt->what == VARIABLE) n->variable = variable_of(r, alt->text);
        }
    } else {
        n = node(alt->what, NULL, alt->word->takes);
        for (int i = 0; i < alt->word->takes; i++) n->at[i] = alt->at[i] ? built(r, alt->at[i]) : NULL;
        const char *clash;
        as_seen(r->line->source, alt->word, &clash);
        if (clash) fail(r->line, "%s change a word of this line differently (%s:%d): change it in this file to choose", clash, strrchr(alt->word->line->file, '/') ? strrchr(alt->word->line->file, '/') + 1 : alt->word->line->file, alt->word->line->number);
        n->word = alt->word->written ? made_for(r, alt->word, n->at) : alt->word;
        n->naming = alt->naming;
    }
    n->from = alt->from, n->to = alt->to;
    return n;
}
/* the first words where two readings of the same grouping differ */
static bool unlike(Alt **a, Alt **b) {
    if ((*a)->word != (*b)->word) return true;
    if (!(*a)->word) return false;
    for (int i = 0; i < (*a)->word->takes; i++) {
        Alt *x = (*a)->at[i], *y = (*b)->at[i];
        if (x && y && unlike(&x, &y)) { *a = x, *b = y; return true; }
    }
    return false;
}
/* whether two words have the same first phrase, but for what they call their places */
static bool same_shape(const Word *a, const Word *b) {
    const Tokens *x = a->patterns.at[0], *y = b->patterns.at[0];
    if (x->length != y->length) return false;
    for (int t = 0, n, m; t < x->length; t++) {
        bool slot = is_slot(x->at[t].text, &n);
        if (slot != is_slot(y->at[t].text, &m) || (slot ? n != m : strcmp(x->at[t].text, y->at[t].text) != 0)) return false;
    }
    return true;
}

/* ---- choosing between words written alike */

/* what this file calls a file it uses: as its resources name it */
static const char *library_of_source(const Line *line, const Source *source) {
    if (package_of(source->path) != package_of(line->file)) return use_name(line->file, source->path);
    const char *file = source->path, *here = line->source ? line->source->path : "";
    const char *slash = strrchr(here, '/');
    if (slash && !strncmp(file, here, slash - here + 1)) file += slash - here + 1; /* by its place from this file */
    if (!strncmp(file, "./", 2)) file += 2;
    size_t length = strlen(file);
    return length > 4 && !strcmp(file + length - 4, ".def") ? copy(file, length - 4) : file;
}
/* the file this line's file uses by NAME, or the file itself; NULL for none */
static Source *library_named(const Line *line, const char *name) {
    Source *here = line->source;
    if (!here) return NULL;
    for (size_t i = 0; i <= here->uses.length; i++) {
        Source *source = i < here->uses.length ? here->uses.at[i] : here;
        if (!strcmp(library_of_source(line, source), name) || !strcmp(use_name(line->file, source->path), name)) return source;
    }
    return NULL;
}
/* the names this file can choose: for an error that names one it cannot */
static const char *libraries_here(const Line *line) {
    Text out = {0};
    for (size_t i = 0; i < line->source->uses.length; i++) {
        const char *name = library_of_source(line, line->source->uses.at[i]);
        if (!out.length || !strstr(form(", %s, ", out.at), form(", %s, ", name))) add(&out, "%s%s", out.length ? ", " : "", name);
    }
    return out.length ? out.at : "none";
}
/* where a file comes in a choice, the nearest choice first; past the end when it is in none */
static int rank_of(const Choice *choice, const Source *source) {
    int rank = 0;
    for (; choice; choice = choice->outer)
        for (size_t i = 0; i < choice->sources.length; i++, rank++)
            if (choice->sources.at[i] == source) return rank;
    return 1 << 30;
}
/* the choice for the part of the line from FROM to TO: the innermost (... from NAME) around it */
static Choice *choice_for(const Reading *r, int from, int to) {
    const Chosen *in = NULL;
    for (int c = 0; c < r->chosen_count; c++) {
        const Chosen *it = &r->chosen[c];
        if (it->start <= from && to <= it->end && (!in || it->open > in->open)) in = it;
    }
    return in ? in->choice : r->choice;
}
/* whether the choice takes another word written like word NUMBER, from a file it puts first */
static bool hidden(Reading *r, size_t number, int from, int to) {
    Choice *choice = choice_for(r, from, to);
    if (!choice) return false;
    const List *words = &r->program->words;
    if (choice->seen_from != r->line->source || choice->seen_within != r->line->within || !choice->hidden) {
        choice->hidden = take(words->length + 1);
        choice->seen_from = r->line->source, choice->seen_within = r->line->within;
        for (size_t i = 0; i < words->length; i++) {
            const Word *one = words->at[i];
            if (!sees(r->line, one)) continue;
            int rank = rank_of(choice, one->line->source);
            for (size_t j = 0; j < words->length && !choice->hidden[i]; j++) {
                const Word *other = words->at[j];
                choice->hidden[i] = other != one && rank_of(choice, other->line->source) < rank && sees(r->line, other) && same_shape(one, other);
            }
        }
    }
    return choice->hidden[number];
}
/* the words of the line from token FROM to token TO, as written */
static const char *part_text(const Reading *r, int from, int to) {
    if (from >= to) return "";
    const Token *first = &r->tokens.at[from], *last = &r->tokens.at[to - 1];
    return copy(r->line->text + first->at, last->at + last->length - first->at);
}
/* the statements that choose between words written alike: each one whose hook sets `prefer`,
 * `prefer below`, or `prefer within` with `part`; made again when entries were declared since */
static struct { const Program *of; size_t declared; List choosers; } choosing;
static const List *choosers_of(const Program *program) {
    if (choosing.of == program && choosing.declared == program->declared.length) return &choosing.choosers;
    choosing.of = program, choosing.declared = program->declared.length, choosing.choosers = (List){0};
    static const char *const PREFERS[] = {"prefer", "prefer below", "prefer within"};
    for (size_t i = 0; i < program->declared.length; i++) {
        const Declared *known = program->declared.at[i];
        if (strcmp(known->kind, "statement")) continue;
        Chooser chooser = {known->words, known->names, PREFER_AFTER, NULL, NULL, known->home};
        for (size_t f = 0; f + 1 < known->facts.length; f += 2) {
            const char *fact = known->facts.at[f], *value = known->facts.at[f + 1];
            for (int k = 0; k < 3; k++)
                if (!strcmp(fact, PREFERS[k])) chooser.prefers = (Prefers)k, chooser.files = value;
            if (!strcmp(fact, "part")) chooser.part = value;
        }
        if (!chooser.files) continue;
        if ((chooser.prefers == PREFER_WITHIN) != (chooser.part != NULL)) fail(NULL, "%s: `prefer within` goes with `part`: the words in the brackets that are read", known->home->path);
        Chooser *kept = take(sizeof *kept);
        *kept = chooser;
        push(&choosing.choosers, kept);
    }
    return &choosing.choosers;
}
/* whether a choosing statement reaches this line: declared in its file or a file it uses */
static bool reached_by(const Line *line, const Chooser *chooser) {
    if (line->source == chooser->home || (line->also && line->also == chooser->home)) return true;
    for (size_t i = 0; i < line->source->uses.length; i++)
        if (line->source->uses.at[i] == chooser->home) return true;
    return false;
}
/* what a hook wrote, with what the names of `words` took written in */
static const char *written_in(const Chooser *chooser, const char *said, const char **args) {
    for (int n = 0; n < 8 && chooser->names[n]; n++)
        if (!strcmp(said, chooser->names[n])) return args[n];
    Text out = {0};
    add(&out, "%s", "");
    for (const char *at = said; *at;) {
        int taken = -1;
        for (int n = 0; n < 8 && chooser->names[n] && taken < 0; n++) {
            size_t length = strlen(chooser->names[n]);
            if (!strncmp(at, chooser->names[n], length) && !isalnum((unsigned char)at[length])) taken = n;
        }
        if (taken < 0) { add(&out, "%c", *at++); continue; }
        add(&out, "%s", args[taken]);
        at += strlen(chooser->names[taken]);
    }
    return out.at;
}
/* the files a list of names says, `lib/math, lib/vectors`, as a choice; NULL when one is not used here */
static Choice *choice_of(const Line *line, const char *names, bool or_fail) {
    Choice *choice = take(sizeof *choice);
    for (const char *at = names; *at;) {
        at += strspn(at, " ,");
        size_t length = strcspn(at, ",");
        while (length && at[length - 1] == ' ') length--;
        if (length) {
            const char *name = copy(at, length);
            Source *source = library_named(line, name);
            if (!source && or_fail) fail(line, "this file does not use %s: it uses %s", name, libraries_here(line));
            if (!source) return NULL;
            push(&choice->sources, source);
        }
        at += length;
        at += strspn(at, " ");
    }
    return choice->sources.length ? choice : NULL;
}
/* whether tokens FROM..TO are written as a choosing statement's `words`, from its word P on; END[n]
 * is where what the n-th name took ends. A name takes one or more words, the fewest that fit first. */
static void args_of(const Reading *r, const Chooser *chooser, const int *ends, const char **args);
static bool chooser_fits(const Reading *r, const Chooser *chooser, int p, int t, int to, int *ends) {
    if (p == chooser->words.length) {
        if (t != to || chooser->prefers != PREFER_WITHIN) return t == to;
        const char *args[8]; /* in brackets, only where it names files the line's file uses, and its part is whole */
        args_of(r, chooser, ends, args);
        for (int n = 0; n < 8 && chooser->names[n]; n++)
            if (!strcmp(chooser->names[n], chooser->part) && !balanced((Reading *)r, ends[2 * n], ends[2 * n + 1])) return false;
        return choice_of(r->line, written_in(chooser, chooser->files, args), false) != NULL;
    }
    Token word = chooser->words.at[p];
    int n = -1;
    for (int k = 0; k < 8 && chooser->names[k]; k++)
        if (word.kind == WORD && !strcmp(word.text, chooser->names[k])) n = k;
    if (n < 0) return t < to && r->tokens.at[t].kind != STRING && !strcmp(r->tokens.at[t].text, word.text) && chooser_fits(r, chooser, p + 1, t + 1, to, ends);
    for (int end = t + 1; end <= to; end++) {
        ends[2 * n] = t, ends[2 * n + 1] = end;
        if (chooser_fits(r, chooser, p + 1, end, to, ends)) return true;
    }
    return false;
}
/* what each name of a statement's `words` took on this line */
static void args_of(const Reading *r, const Chooser *chooser, const int *ends, const char **args) {
    for (int n = 0; n < 8; n++) args[n] = chooser->names[n] ? part_text(r, ends[2 * n], ends[2 * n + 1]) : NULL;
}
/* the line is a choosing statement: its choice, around OUTER, and whether it is for the lines under it */
static const char *unchosen; /* a line written as a choosing statement, naming files not used here: what it names */
static Choice *chosen_by_line(Reading *r, const Choice *outer, bool *below) {
    unchosen = NULL;
    const Program *program = r->program;
    for (size_t c = 0; c < choosers_of(program)->length; c++) {
        const Chooser *chooser = choosers_of(program)->at[c];
        int ends[16] = {0};
        if (chooser->prefers == PREFER_WITHIN || !reached_by(r->line, chooser) || !chooser_fits(r, chooser, 0, 0, r->tokens.length, ends)) continue;
        const char *args[8];
        args_of(r, chooser, ends, args);
        const char *files = written_in(chooser, chooser->files, args);
        Choice *choice = choice_of(r->line, files, false);
        if (!choice) { unchosen = files; continue; } /* not a file used here: may be a line of other words */
        choice->outer = outer;
        *below = chooser->prefers == PREFER_BELOW;
        return choice;
    }
    return NULL;
}
/* each bracket on the line written as a choosing statement's `words` that chooses within it */
static void find_chosen(Reading *r) {
    const Program *program = r->program;
    for (int open = 0; open < r->tokens.length; open++) {
        if (!is(r->tokens.at[open], "(")) continue;
        int close = open + 1;
        for (int depth = 1; close < r->tokens.length; close++) {
            depth += step(r->tokens.at[close]);
            if (!depth) break;
        }
        if (close >= r->tokens.length) continue;
        for (size_t c = 0; c < choosers_of(program)->length; c++) {
            const Chooser *chooser = choosers_of(program)->at[c];
            int ends[16] = {0};
            if (chooser->prefers != PREFER_WITHIN || !reached_by(r->line, chooser) || !chooser_fits(r, chooser, 0, open, close + 1, ends)) continue;
            const char *args[8];
            args_of(r, chooser, ends, args);
            Choice *choice = choice_of(r->line, written_in(chooser, chooser->files, args), false);
            int part = -1;
            for (int n = 0; n < 8 && chooser->names[n]; n++)
                if (!strcmp(chooser->names[n], chooser->part)) part = n;
            if (!choice || part < 0 || !balanced(r, ends[2 * part], ends[2 * part + 1])) continue;
            if (r->chosen_count == MOST_CHOSEN) fail(r->line, "too many choices in one sentence: say some of it in a sentence of its own");
            r->chosen[r->chosen_count++] = (Chosen){open, ends[2 * part], ends[2 * part + 1], choice};
            break;
        }
    }
    for (int c = 0; c < r->chosen_count; c++) { /* each choice is inside the next one around it, then the line's */
        const Chosen *around = NULL;
        for (int d = 0; d < r->chosen_count; d++) {
            const Chosen *it = &r->chosen[d];
            if (d != c && it->open < r->chosen[c].open && r->chosen[c].open < it->end && (!around || it->open > around->open)) around = it;
        }
        r->chosen[c].choice->outer = around ? around->choice : r->choice;
    }
}
/* ---- two words written alike: what each is, and how to keep one */

/* the first line of the comment just above line NUMBER of a file: what its writer says the word does */
static const char *comment_above(const char *path, int number) {
    List comment = comment_over(path, number);
    return comment.length ? comment.at[0] : "";
}
/* a kind as `given` writes it (`int or float`), in words */
static const char *kinds_in_words(const char *kinds) {
    static const char *words[][2] = {{"value", "any value"}, {"int", "a whole number"}, {"float", "a number"}, {"bool", "true or false"},
                                     {"text", "a text"}, {"list", "a list"}, {"table", "a table"}, {"range", "a range"}, {"stream", "texts made one at a time"}, {"nothing", "nothing"}};
    Text out = {0};
    add(&out, "%s", "");
    for (const char *at = kinds; *at;) {
        size_t length = strcspn(at, " ");
        const char *said = copy(at, length);
        for (size_t k = 0; k < sizeof words / sizeof *words; k++)
            if (!strcmp(said, words[k][0])) said = words[k][1];
        add(&out, "%s", said);
        at += length;
        if (*at) add(&out, " "), at++;
    }
    return out.at;
}
/* the library a word is in, as this line's file would name it under `resources` */
static const char *library_of(const Line *line, const Word *word) { return library_of_source(line, word->line->source); }
/* where a word is, what its writer says of it, and what it does: its versions, or its first lines */
static void tell_word(Text *out, const Line *line, const Word *word, bool mine) {
    const char *file = word->line->file;
    if (mine) add(out, "\n  yours, at %s:%d:", file, word->line->number);
    else add(out, "\n  %s's, at %s:%d:", library_of(line, word), file, word->line->number);
    const char *comment = comment_above(file, word->line->number);
    if (*comment) add(out, "\n      %s", comment);
    if (word->does == CCODE) {
        for (size_t v = 0; v < word->versions.length; v++) {
            const Version *version = word->versions.at[v];
            add(out, "\n      given ");
            for (int k = 0; k < word->takes; k++) add(out, "%s%s", k ? ", " : "", kinds_in_words(version->given[k]));
            add(out, ", it gives ");
            for (size_t k = 0; k < version->among.length; k++)
                add(out, "%s%s", k ? " or " : "", kinds_in_words(version->among.at[k]));
            if (!version->among.length) add(out, "%s", version->gives ? kinds_in_words(version->gives) : "nothing");
        }
        return;
    }
    add(out, "\n      %s", word->line->text);
    const List *below = &word->line->below;
    for (size_t k = 0; k < below->length && k < 3; k++) add(out, "\n          %s", ((Line *)below->at[k])->text);
    if (below->length > 3) add(out, "\n          ...");
}
/* two words with the same phrase, both seen by this line: say what each does, and how to keep one */
/* a choosing statement as it would be written here: its part the words that tie, its files FILE */
static const char *chooser_written(const Chooser *chooser, const char *part, const char *file) {
    Text out = {0};
    add(&out, "%s", "");
    for (int t = 0; t < chooser->words.length; t++) {
        const Token *token = &chooser->words.at[t];
        const char *said = token->text;
        if (chooser->part && !strcmp(said, chooser->part)) said = part;
        else if (token->kind == WORD) {
            for (int n = 0; n < 8 && chooser->names[n]; n++)
                if (!strcmp(said, chooser->names[n])) said = file;
        }
        bool tight = out.length && (out.at[out.length - 1] == '(' || !strcmp(said, ")") || !strcmp(said, ":"));
        add(&out, "%s%s", out.length && !tight ? " " : "", said);
    }
    return out.at;
}
static const Program *program_of_tie; /* the program whose line ties: its choosing statements */
/* how a line takes FIRST's or SECOND's: the statements the libraries declare for it */
static void ways_to_choose(Text *out, const Line *line, const char *part, bool mine, const char *first, const char *second) {
    bool any = false;
    const char *needs = NULL; /* the file that declares them, when this one does not use it */
    for (int prefers = PREFER_WITHIN; prefers >= PREFER_AFTER; prefers--) /* the statements the libraries declare for it */
        for (size_t c = 0; c < choosers_of(program_of_tie)->length; c++) {
            const Chooser *chooser = choosers_of(program_of_tie)->at[c];
            if ((int)chooser->prefers != prefers) continue;
            static const char *const FOR[] = {"for the lines after it", "for the lines under it", "for this part of the line"};
            add(out, "\n  - %s: %s", FOR[prefers], chooser_written(chooser, part, second));
            if (!reached_by(line, chooser) && !needs) needs = library_of_source(line, chooser->home);
            any = true;
            break;
        }
    if (needs) add(out, "\n  (these need the resource `%s`)", needs);
    if (any && !mine) add(out, "\n  (or the same with %s)", first);
    else if (any) add(out, "\n  (to take yours: the same with %s)", first);
    if (!any && !mine) add(out, "\n  - use only one of %s and %s in this file", first, second);
}
static _Noreturn void two_alike(const Line *line, const Word *a, const Word *b, const char *part) {
    if (b->line->source == line->source && a->line->source != line->source) { const Word *t = a; a = b, b = t; }
    bool mine = a->line->source == line->source, both_mine = mine && b->line->source == line->source;
    const char *phrase = phrase_text(a, 0);
    Text out = {0};
    add(&out, "Two words are written `%s`, and this line could mean either:", phrase);
    tell_word(&out, line, a, mine);
    tell_word(&out, line, b, both_mine);
    const char *first = library_of(line, a), *second = library_of(line, b);
    add(&out, "\nTo fix it, choose one:");
    if (both_mine)
        add(&out, "\n  - remove one of them (line %d or line %d)\n  - or give one a phrase of its own, and write that phrase where you mean it",
            a->line->number, b->line->number);
    else {
        if (mine) add(&out, "\n  - to use %s's everywhere: remove yours (line %d), or give yours a phrase of its own", second, a->line->number);
        ways_to_choose(&out, line, part, mine, first, second);
    }
    note(out.at);
    fail(line, "`%s` is two words here", phrase);
}
/* a name of this file that a phrase reads too: what each is, and how to take one */
static _Noreturn void name_or_phrase(const Line *line, const char *name, const Word *word) {
    const Line *set = name_line(line->source, name);
    bool mine = word->line->source == line->source;
    Text out = {0};
    add(&out, "`%s` is a name here, and `%s` reads it too, so this line could mean either:", name, phrase_text(word, 0));
    add(&out, "\n  your name");
    if (set) add(&out, ", set at %s:%d:\n      %s", set->file, set->number, set->text);
    tell_word(&out, line, word, mine);
    add(&out, "\nTo fix it, choose one:\n  - call the name something else%s", set ? form(" (line %d)", set->number) : "");
    if (mine) add(&out, "\n  - or give the def another sign (line %d)", word->line->number);
    else ways_to_choose(&out, line, name, true, library_of_source(line, line->source), library_of(line, word));
    note(out.at);
    fail(line, "`%s` has two meanings here", name);
}
/* the first name where A and B differ only in what it means; NULL when they differ in something else */
static const Alt *two_meanings(const Alt *a, const Alt *b) {
    if (a->twin && !strcmp(a->twin->canon, b->canon)) return a->says ? a : b;
    if (b->twin && !strcmp(b->twin->canon, a->canon)) return b->says ? b : a;
    if (a->word != b->word || !a->word) return NULL;
    const Alt *found = NULL;
    for (int i = 0; i < a->word->takes && !found; i++)
        if (a->at[i] && b->at[i]) found = two_meanings(a->at[i], b->at[i]);
    return found;
}
/* how many places the reading leaves out: `hello` where the phrase is `hello NAME`, or to the word before them */
static int left_out(const Alt *a) {
    int count = a->word && a->word->line && !!fact_in(&a->word->line->facts, "left out");
    count += a->said_once;
    for (int i = 0; a->word && i < a->word->takes; i++) count += a->at[i] ? left_out(a->at[i]) : 0;
    return count;
}
/* a place is left out only where nothing is there for it: `hello "Ada"` gives `hello NAME` its name */
static List fewest_left_out(const List *found) {
    List kept = {0};
    for (size_t i = 0, fewest = 0; i < found->length; i++) {
        size_t count = (size_t)left_out(found->at[i]);
        if (!i || count < fewest) fewest = count, kept.length = 0;
        if (count == fewest) push(&kept, found->at[i]);
    }
    return kept;
}
/* the one reading among these; NULL for none; an error for two */
static Node *chosen(Reading *r, List *all) {
    const List kept = fewest_left_out(all), *found = &kept;
    if (!found->length) return NULL;
    if (limits_off) check_limits(r->program, r->line, found->at[0]);
    if (found->length > 1 && loose != 2) {
        Alt *a = found->at[0], *b = found->at[1];
        for (size_t i = 1; i < found->length; i++) {
            const Alt *name = two_meanings(a, found->at[i]);
            if (name) program_of_tie = r->program, name_or_phrase(r->line, name->pretty, name->says);
        }
        if (!strcmp(a->pretty, b->pretty)) unlike(&a, &b);
        if (a->each != b->each) /* one list, or what is around it for each */
            fail(r->line, "`each` may stop here or reach further out: `%s` may be one value with a list in it, or a list of one for each. Say what is "
                          "said of each by a name, `the count of cheap, where cheap is each ... in ...`, or write `for each` with a line under it", span_text(r, a->from, a->to));
        if (!strcmp(a->pretty, b->pretty) && a->word && b->word && a->word != b->word && same_shape(a->word, b->word))
            program_of_tie = r->program, two_alike(r->line, a->word, b->word, part_text(r, a->from, a->to));
        if (!strcmp(a->pretty, b->pretty) && a->word && b->word && a->word != b->word)
            fail(r->line, "two words read this equally well: %s:%d and %s:%d", a->word->line->file, a->word->line->number, b->word->line->file, b->word->line->number);
        fail(r->line, "this sentence reads two ways: %s, and %s. Say a part of it by a name, `..., where part is ...`, or close one with a comma", a->pretty, b->pretty);
    }
    return built(r, found->at[0]);
}
static Node *expression(Reading *r, int from, int to) { return chosen(r, readings(r, from, to)); }
/* the lines below a line that is not a question: a word that runs them */
static Node *phrase(Reading *r, int from, int to, bool block) {
    List found = {0};
    phrases(r, from, to, block, -1, &found);
    return chosen(r, &found);
}

/* a line of carets under TOKEN, for the note under the line */
static const char *under(const Line *line, Token token) {
    Text out = {0};
    add(&out, "    ");
    for (int i = 0; i < token.at; i++)
        if ((line->text[i] & 0xC0) != 0x80) add(&out, " "); /* one space a letter, however many bytes */
    for (int i = token.at; i < token.at + token.length; i++)
        if ((line->text[i] & 0xC0) != 0x80) add(&out, "^");
    return out.at;
}
#define FAIL_AT(line, token, ...) (note(noted() ? form("%s\n%s", under(line, token), noted()) : under(line, token)), fail(line, __VA_ARGS__))

/* The words that set a name, as SOURCE sees them. They are asked for at every line, and are the same until a
 * word is made or changed. */
typedef struct { const Word *word; int named; } Namer; /* named: the place that has the name */
static struct { const Program *program; const Source *source; size_t words; long version; List namers; } known_namers;
static const List *namers_for(const Program *program, const Source *source) {
    if (known_namers.program == program && known_namers.source == source && known_namers.words == program->words.length && known_namers.version == program->version)
        return &known_namers.namers;
    List found = {0};
    for (size_t w = 0; w < program->words.length; w++) {
        const char *clash;
        const Word *word = program->words.at[w];
        int naming = as_seen(source, word, &clash).naming;
        if (naming <= 0) continue;
        Namer *namer = take(sizeof *namer);
        *namer = (Namer){word, naming - 1};
        push(&found, namer);
    }
    known_namers.program = program, known_namers.source = source, known_namers.words = program->words.length, known_namers.version = program->version, known_namers.namers = found;
    return &known_namers.namers;
}
/* the names a body sets: wherever a line starts like a word that sets one */
static void names(Program *program, List *lines, Scope *scope) {
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        Tokens tokens = tokens_of(line, line->text);
        bool question = tokens.length && is(tokens.at[tokens.length - 1], "?");
        if (tokens.length && !question) {
            const List *namers = namers_for(program, line->source);
            for (size_t w = 0; w < namers->length; w++) {
                const Word *word = ((const Namer *)namers->at[w])->word;
                int named = ((const Namer *)namers->at[w])->named;
                for (size_t k = 0; k < word->patterns.length; k++) { /* the place that has its name, a word between the words around it */
                    Tokens *pattern = word->patterns.at[k];
                    int q = 0, n;
                    while (q < pattern->length && !(is_slot(pattern->at[q].text, &n) && n == named)) q++;
                    if (q == pattern->length) continue;
                    bool plain = true, same = q < tokens.length;
                    for (int p = 0; p < q; p++) plain &= !is_slot(pattern->at[p].text, &n);
                    for (int p = 0; plain && same && p < q; p++) same = is(tokens.at[p], pattern->at[p].text);
                    if (plain && !same) continue; /* the words before it start the line */
                    int seen = 0; /* else they are in the line, in order: `add "b" to the end of out` */
                    for (int p = 0; !plain && p < q && seen >= 0; p++) {
                        if (is_slot(pattern->at[p].text, &n)) { seen += !p; continue; }
                        if (!p && !is(tokens.at[0], pattern->at[0].text)) { seen = -1; break; }
                        while (seen >= 0 && seen < tokens.length && !is(tokens.at[seen], pattern->at[p].text)) seen++;
                        seen = seen < tokens.length ? seen + 1 : -1;
                    }
                    if (seen < 0) continue;
                    int t = plain ? q : seen > 1 ? seen : 1, last = plain ? q : tokens.length - 1;
                    const char *name = NULL;
                    for (; t <= last && !name; t++) {
                        if (t && tokens.at[t - 1].at + tokens.at[t - 1].length == tokens.at[t].at) continue; /* only the start of a spelling */
                        if (q && !(t && is(tokens.at[t - 1], pattern->at[q - 1].text))) continue;
                        int after;
                        const char *whole = one_word(line, tokens, t, tokens.length, &after);
                        if (!whole) continue;
                        bool followed = q + 1 == pattern->length ? after == tokens.length : after < tokens.length && is(tokens.at[after], pattern->at[q + 1].text);
                        if (followed) name = whole;
                    }
                    if (!name) continue;
                    for (int s = 0; s < tokens.length; s++) /* `φβ is 2` where `β` is a sign: here it is a name */
                        if (tokens.at[s].kind == SIGN && strstr(name, tokens.at[s].text)) keep_name(line->source, name, line);
                    Global *global = shared_as(program, line, name);
                    if (find(scope, name, global) < 0) name_it(scope, name, global);
                }
            }
        }
        names(program, &line->below, scope);
    }
}

/* Setting a name is a line's own work, or the work of a step place: in the middle of a sentence
 * it could free a value the line is still using. */
static const char *shown(const Word *word);
static void in_place(Line *line, Node *node, bool alone) {
    if (node->what == CALL && node->naming && !alone && !reads_each(node->word)) fail(line, "a name cannot be set in the middle of a sentence");
    if (node->what == CALL && node->word->ends && !alone) fail(line, "`%s` ends the word it is in, so it is a sentence of its own", shown(node->word));
    for (int i = 0; i < node->length; i++)
        if (node->at[i]) in_place(line, node->at[i], alone && node->what == CALL && steps_at(node->word, i)); /* a step place is the line's own step */
}

/* tokens FROM..TO as a part of a name, `NAME[K]...`: the name itself, a part written so, or a word
 * whose body is one line, a part of one of its places (`TABLE[ITEM]`), with the line's values in
 * its places; `x of item_a of point` is `point["item_a"]["x"]`. NULL when they are none of these. */
static struct Source *things; /* the file whose words put a value in the part name_part gave, when the line's file need not use them */
static const char *name_part(Reading *r, int from, int to, int depth) {
    if (from >= to || depth > 16) return NULL;
    int after;
    const char *whole = one_word(r->line, r->tokens, from, to, &after);
    if (whole && after == to && variable_of(r, whole) >= 0) return whole;
    if (r->tokens.at[from].kind == WORD && is(r->tokens.at[from + 1], "[") && bracket(r, from + 1, to) >= 0) {
        int end = from + 1;
        while (end >= 0 && end < to && is(r->tokens.at[end], "[")) end = bracket(r, end, to);
        if (end == to && variable_of(r, r->tokens.at[from].text) >= 0) return span_text(r, from, to);
    }
    if (is(r->tokens.at[from], "(") && is(r->tokens.at[to - 1], ")") && balanced(r, from + 1, to - 1)) return name_part(r, from + 1, to - 1, depth + 1);
    List *alts = readings(r, from, to);
    for (size_t a = 0; a < alts->length; a++) {
        const Alt *alt = alts->at[a];
        const Word *word = alt->word;
        if (!word || word->does != TREE || !word->line || word->line->below.length != 1) continue;
        const Line *body = word->line->below.at[0];
        Tokens part = tokens_of(body, body->text);
        if (part.length == 4 && is(part.at[0], "part") && part.at[1].kind == STRING && is(part.at[2], "of")) { /* a part of a thing (lib/things): `the width of SIZE` */
            Token key = part.at[1], of = part.at[3];
            part.at = take(5 * sizeof(Token));
            part.at[0] = of, part.at[1] = (Token){MARK, "[", 0, 0}, things = word->line->words_of;
            part.at[2] = key, part.at[3] = (Token){MARK, "]", 0, 0};
        }
        if (body->below.length || part.length < 4 || part.at[0].kind != WORD || !is(part.at[1], "[") || !is(part.at[part.length - 1], "]")) continue;
        Text said = {0};
        bool whole = true, placed = false;
        for (int t = 0; t < part.length && whole; t++) {
            const char *text = part.at[t].kind == STRING ? form("\"%s\"", part.at[t].text) : part.at[t].text;
            for (int n = 0; n < word->takes && part.at[t].kind == WORD; n++) {
                if (!word->names[n] || strcmp(word->names[n], part.at[t].text) || !alt->at[n]) continue;
                const Alt *value = alt->at[n];
                if (t == 0) text = name_part(r, value->from, value->to, depth + 1), placed = true, whole = text != NULL; /* the table: a name, or a part of one */
                else text = word->written & 1u << n ? form("\"%s\"", value->text)
                          : value->to - value->from > 1 ? form("(%s)", span_text(r, value->from, value->to)) : span_text(r, value->from, value->to);
            }
            if (whole) add(&said, "%s%s", t ? " " : "", text);
        }
        if (whole && placed) return said.at;
    }
    return NULL;
}
/* PHRASE is VALUE, where PHRASE is a part of a name through words (name_part): the value is put in
 * that part, as `NAME[K]... is VALUE` puts it. `x of point is 10` is `point["x"] is 10`. */
/* NODE was read from a line that is not as it is written: from the token FIRST on it has the words of its line BY tokens on, and before that
 * none of them. SEEN: a node may stand twice */
static void moved(Node *node, int first, int by, List *seen) {
    if (!node) return;
    for (size_t i = 0; i < seen->length; i++) if (seen->at[i] == node) return;
    push(seen, node);
    if (node->to <= first) node->from = node->to = 0;
    else node->from += by, node->to += by;
    for (int i = 0; node->what == CALL && i < node->length; i++) moved(node->at[i], first, by, seen);
}
static Node *put_through(Reading *r, int to) {
    for (int k = 1, depth = 0; k < to - 1; k++) {
        depth += step(r->tokens.at[k - 1]);
        if (depth || !is(r->tokens.at[k], "is")) continue;
        things = NULL;
        const char *part = name_part(r, 0, k, 0);
        if (!part || !strchr(part, '[')) continue;
        Line rewritten = *r->line;
        if (things) rewritten.words_of = things;
        rewritten.text = form("%s is %s", part, span_text(r, k + 1, to));
        Reading again = *r;
        again.line = &rewritten;
        again.tokens = tokens_of(&rewritten, rewritten.text);
        size_t cells = (size_t)(again.tokens.length + 1) * (again.tokens.length + 1);
        again.memo = take(cells * sizeof *again.memo), again.done = take(cells);
        Node *put = put_under(&again, again.tokens.length);
        if (!put) continue;
        int value = again.tokens.length - (to - k - 1); /* where what it is starts */
        List seen = {0};
        moved(put, value, k + 1 - value, &seen);
        return put;
    }
    return NULL;
}

/* the word of a question about the line before it, `it did not work?`, that LINE is, or NULL */
static Word *about_before(const Program *program, const Line *line, const Tokens *tokens) {
    int length = tokens->length - (tokens->length && is(tokens->at[tokens->length - 1], "?")), n;
    for (size_t w = 0; w < program->words.length; w++) {
        Word *word = program->words.at[w];
        if (!met_word(program, w)->asks) continue;
        for (size_t k = 0; k < word->patterns.length; k++) {
            const Tokens *pattern = word->patterns.at[k];
            if (pattern->length != length + 1 || length < 1 || !is_slot(pattern->at[0].text, &n)) continue;
            bool same = true;
            for (int t = 0; same && t < length; t++) same = is(tokens->at[t], pattern->at[t + 1].text);
            if (!same) continue;
            if (!sees(line, word)) fail(line, "cannot read this sentence without the resource `%s`", use_name(line->file, word->line->source->path));
            return word;
        }
    }
    return NULL;
}
/* the word LINE starts with that does the line before it again, `until it ...`, or NULL; the question starts at token AT */
static Word *again_before(const Program *program, const Line *line, const Tokens *tokens, int *at) {
    for (size_t w = 0; w < program->words.length; w++) {
        Word *word = program->words.at[w];
        if (!met_word(program, w)->repeats || !sees(line, word)) continue;
        for (size_t k = 0; k < word->patterns.length; k++) {
            const Tokens *pattern = word->patterns.at[k];
            int fixed = pattern->length - 3; /* the step, the question and the lines are the rest */
            bool same = tokens->length > fixed;
            for (int t = 0; same && t < fixed; t++) same = is(tokens->at[t], pattern->at[t + 1].text);
            if (same) return *at = fixed, word;
        }
    }
    return NULL;
}
static bool no_lines_needed; /* the question being read may have no lines under it */
static Reading read_whole(Program *program, Scope *scope, Line *line, Statement *statement) {
    Reading r = {program, scope, line, tokens_of(line, line->text), NULL, NULL, 0, preferred, {{0}}, 0};
    find_chosen(&r);
    size_t cells = (size_t)(r.tokens.length + 1) * (r.tokens.length + 1);
    r.memo = take(cells * sizeof *r.memo);
    r.done = take(cells);
    int to = r.tokens.length, from = 0;
    if (to && is(r.tokens.at[to - 1], "?")) {
        statement->question = true;
        to--;
        if (to > 1 && is(r.tokens.at[0], "is")) from = 1;
        statement->node = expression(&r, from, to);
    } else if (line->below.length || joined) {
        statement->node = phrase(&r, 0, to, true);
        if (statement->node) statement->node->to = to;
    } else if (!(statement->node = put_under(&r, to)) && !(statement->node = put_through(&r, to))) statement->node = expression(&r, 0, to);
    return r;
}
/* adds `the resource X` for each file whose words the reading takes and the line's file does not use */
static void missing(const Line *line, const Node *node, Text *needed) {
    if (!node) return;
    const char *path = node->word ? node->word->line->source->path : NULL;
    bool used = path && !strcmp(path, line->source->path);
    for (size_t i = 0; path && i < line->source->uses.length; i++) used |= !strcmp(((Source *)line->source->uses.at[i])->path, path);
    if (path && !used) {
        const char *use = form("the resource `%s`", use_name(line->file, path));
        if (!needed->length || !strstr(needed->at, use)) add(needed, "%s%s", needed->length ? " and " : "", use);
    }
    for (int i = 0; i < node->length; i++) missing(line, node->at[i], needed);
}

/* reads the line again with every word of `program`, and says which files it took */
static void wanted(Program *program, const Scope *scope, Line *line, Text *needed) {
    Scope more = {{0}, scope->parameters, {0}};
    for (size_t i = 0; i < scope->names.length; i++) name_it(&more, scope->names.at[i], global_of(scope, i));
    Line alone = *line;
    alone.below = (List){0};
    List one = {0};
    push(&one, &alone);
    names(program, &one, &more);
    Statement tried = {0};
    line->sees_all = true;
    read_whole(program, &more, line, &tried);
    line->sees_all = false;
    if (tried.node) missing(line, tried.node, needed);
}

/* ---- why a line cannot be read: what to say instead of "no word fits it". Each check names
 * what is wrong and where, and how it is written; the first that finds something says it. They
 * run only when a line has failed, so nothing here costs the app or a good build anything. */


/* LINE, of the word whose places it names, read by itself; NULL when it is a question with lines under it */
static Node *line_alone(Program *program, const Word *word, Line *line) {
    if (line->below.length || !line->source) return NULL;
    Choice *around = preferred;
    int was_loose = loose;
    bool was_near = ends_near;
    bool was_joined = joined, was_off = limits_off;
    preferred = NULL, loose = 0, ends_near = false, joined = false, limits_off = false;
    Scope places = {0};
    for (int n = 0; n < word->takes; n++) name_it(&places, word->names[n], NULL);
    places.parameters = word->takes;
    Statement statement = {0};
    read_whole(program, &places, line, &statement);
    preferred = around, loose = was_loose, ends_near = was_near, joined = was_joined, limits_off = was_off;
    return statement.question ? NULL : statement.node;
}
static Node *body_read(Program *program, const Word *word) {
    if (word->does != TREE || !word->line || word->line->below.length != 1 || word->number < 0 || (size_t)word->number >= program->words.length) return NULL;
    if (bodies.of != program || bodies.count != program->words.length) {
        bodies.of = program, bodies.count = program->words.length;
        bodies.body = take(bodies.count * sizeof *bodies.body), bodies.looked = take(bodies.count * sizeof *bodies.looked);
    }
    if (bodies.looked[word->number]) return bodies.body[word->number];
    bodies.looked[word->number] = true; /* a body that says its own word finds none: its number is not known */
    return bodies.body[word->number] = line_alone(program, word, word->line->below.at[0]);
}
static List names_known; /* of Source: those whose names with signs in them are known, see own_names */
/* What reading lines changes outside the compiler's memory, put back after something is tried */
static void reading_remembers(void) {
    remember(&met, sizeof met);
    remember(&names_known, sizeof names_known), remember(&known_namers, sizeof known_namers), remember(&preferred, sizeof preferred), remember(&loose, sizeof loose), remember(&ends_near, sizeof ends_near), remember(&joined, sizeof joined);
    remember(&no_lines_needed, sizeof no_lines_needed), remember(&unchosen, sizeof unchosen), remember(&program_of_tie, sizeof program_of_tie);
    remember(&once, sizeof once), remember(&givers, sizeof givers), remember(&signs, sizeof signs), remember(&bodies, sizeof bodies), remember(&limited, sizeof limited), remember(&limits_off, sizeof limits_off), remember(&choosing, sizeof choosing);
}
typedef struct { Program *program; const Scope *scope; const Line *line; const char *text; bool block; } Trying;
static const char *read_line(void *given) {
    const Trying *t = given;
    Line tried = *t->line;
    tried.text = t->text;
    tried.below = (List){0};
    if (t->block) push(&tried.below, line_of(t->line, t->text)); /* only this line is read now: any line below will do */
    Tokens tokens = tokens_of(&tried, tried.text);
    const Word *about = t->block && tokens.length && is(tokens.at[tokens.length - 1], "?") ? about_before(t->program, &tried, &tokens) : NULL;
    if (about) return shown(about);
    Scope more = {{0}, t->scope->parameters, {0}}; /* the names it would set, as a body's lines do */
    for (size_t i = 0; i < t->scope->names.length; i++) name_it(&more, t->scope->names.at[i], global_of(t->scope, i));
    List one = {0};
    push(&one, &tried);
    names(t->program, &one, &more);
    Statement statement = {0};
    Reading read = read_whole(t->program, &more, &tried, &statement);
    if (!statement.node) return NULL;
    if (statement.question) { /* it asks for a truth: not `say 1?` */
        int to = read.tokens.length - 1, from = to > 1 && is(read.tokens.at[0], "is");
        List *found = readings(&read, from, to);
        if (!found->length || ((Alt *)found->at[0])->gives != BOOL) return NULL;
    }
    in_place(&tried, statement.node, !statement.question); /* a name set inside a question is no question */
    return statement.node->word ? shown(statement.node->word) : "";
}
/* What TEXT, read as a line in LINE's place, is read as: the first phrase of its word ("" for a
 * reading without one), or NULL when it does not read. With BLOCK it has a line under it; a
 * question (`...?`) reads only when it asks for a truth. It is only tried: a line that fails there
 * does not stop this one with another error. */
static const char *reading_of(Program *program, const Scope *scope, const Line *line, const char *text, bool block) {
    reading_remembers();
    return tried(read_line, &(Trying){program, scope, line, text, block});
}
/* ---- a line written as a formula: `square root of (dx squared + dy squared)` is `√(dx² + dy²)`.
 * A formula is a def written with marks alone (`def √NUMBER`, `def |NUMBER|`) whose body is one phrase
 * (`square root of NUMBER`): where a line says that phrase, the formula says it too. Only `find`
 * asks, so nothing here costs a build. */

typedef struct { const Word *word; const Node *body; } Formula;
/* a def written with marks alone, of one line: `def A × B` over `A * B` */
static bool formula_word(const Word *word) {
    if (word->does != TREE || !word->line || word->line->below.length != 1 || ((Line *)word->line->below.at[0])->below.length) return false;
    const Tokens *p = word->patterns.at[0];
    bool marked = false;
    for (int t = 0; t < p->length; t++) {
        if (open_place(p->at[t], NULL)) continue;
        if (!is_symbol(p->at[t])) return false; /* `the lines of NUMBER!`: said in words */
        marked = true;
    }
    return marked;
}
/* whether NODE says what BODY says, its places in PLACES */
static bool says(const Node *body, const Node *node, const Node **places, int takes) {
    if (!body || !node) return body == node;
    if (body->what == VARIABLE && body->variable < takes) {
        if (!places[body->variable]) places[body->variable] = node;
        return true;
    }
    if (body->what != node->what || body->length != node->length) return false;
    if (body->what == CALL) {
        if (body->word != node->word) return false;
        for (int i = 0; i < body->length; i++)
            if (!says(body->at[i], node->at[i], places, takes)) return false;
        return true;
    }
    return body->text && node->text && !strcmp(body->text, node->text);
}
/* the text of tokens FROM..TO of the line, as written */
static const char *written(const Line *line, const Tokens *tokens, int from, int to) {
    const Token *first = &tokens->at[from], *last = &tokens->at[to - 1];
    return copy(line->text + first->at, last->at + last->length - first->at);
}
/* whether TEXT is one group in brackets: `(a + b)` or `[a, b]`, not `(a) + (b)` */
static bool bracketed(const char *text) {
    size_t n = strlen(text);
    if (n < 2 || !((text[0] == '(' && text[n - 1] == ')') || (text[0] == '[' && text[n - 1] == ']'))) return false;
    int depth = 0;
    for (size_t i = 0; i < n; i++) {
        depth += (text[i] == '(' || text[i] == '[') - (text[i] == ')' || text[i] == ']');
        if (!depth && i + 1 < n) return false;
    }
    return true;
}
/* TEXT, a line made here, with its brackets that are no formula said another way: the last is left out, as a phrase takes all that comes
 * after it, and another is a name: `add part to list, where part is the first item of other` */
static const char *brackets_apart(const char *text, bool inner) {
    static const char *names[] = {"part", "other", "third", "fourth"};
    size_t length = strlen(text), ends = length;
    while (ends && strchr(".?:;", text[ends - 1])) ends--;
    char *said = copy(text, ends);
    const char *sign = text + ends;
    Text told = {0};
    int open[32], count = 0, named = 0;
    bool signs[33] = {false}, quoted = false;
    for (int i = 0; said[i]; i++) {
        char c = said[i];
        if (c == '"') quoted = !quoted;
        if (quoted || c == '"' || c == ' ') continue;
        if (c == '(' && count < 32) { open[count++] = i, signs[count] = false; continue; }
        if (c != ')') { /* a sign, and not the `-` of a word */
            bool sign_here = !isalnum((unsigned char)c) && !strchr(",[]{}._'", c) && !(c == '-' && i && isalnum((unsigned char)said[i - 1]));
            signs[count] |= sign_here;
            continue;
        }
        if (!count) return text;
        int from = open[--count], before = from, after = i + 1;
        while (before && said[before - 1] == ' ') before--;
        while (said[after] == ' ') after++;
        bool formula = signs[count + 1];
        if (before && !isalnum((unsigned char)said[before - 1]) && !strchr("\"[](){},._'", said[before - 1])) formula = true;
        if (said[after] && !isalnum((unsigned char)said[after]) && !strchr("\"[](){},._'", said[after])) formula = true;
        if (formula) continue;
        const char *part = copy(said + from + 1, i - from - 1);
        if (!said[after] && !count) { said = (char *)form("%.*s%s", from, said, part); break; }
        if ((count && !inner) || named == 4) continue; /* the one around it says it */
        add(&told, ", %s %s is %s", named ? "and" : "where", names[named], part);
        said = (char *)form("%.*s%s%s", from, said, names[named], said + i + 1);
        i = from + (int)strlen(names[named++]) - 1;
    }
    return form("%s%s%s", said, told.length ? told.at : "", sign);
}
static const char *brackets_said(const char *text) {
    const char *said = brackets_apart(text, false);
    return strcmp(said, text) ? said : brackets_apart(text, true); /* the one around it is a formula's, and stays */
}
typedef struct { const Line *line; Tokens tokens; List formulas; bool worded; } Rewriting;
/* NODE as written, its phrases that a formula says written as the formula */
static const char *as_formula(Rewriting *r, const Node *node) {
    if (!node || node->from < 0 || node->to > r->tokens.length || node->from >= node->to) return NULL;
    for (size_t f = 0; f < r->formulas.length; f++) {
        const Formula *formula = r->formulas.at[f];
        const Node *places[8] = {0};
        if (!says(formula->body, node, places, formula->word->takes)) continue;
        const Tokens *p = formula->word->patterns.at[0];
        if (node->what == CALL) {
            const Tokens *said = node->word->patterns.at[0];
            for (int t = 0; t < said->length; t++) r->worded |= said->at[t].kind == WORD && islower((unsigned char)said->at[t].text[0]);
        }
        Text out = {0};
        add(&out, "%s", "");
        bool apart = p->length == 3 && open_place(p->at[0], NULL) && open_place(p->at[2], NULL), whole = true; /* `A × B`; `√A`, `|A|` and `Aⁿ` stand together */
        for (int t = 0, n; t < p->length && whole; t++) {
            const char *part = p->at[t].text;
            if (is_slot(part, &n)) {
                if (n >= 8 || !places[n] || !(part = as_formula(r, places[n]))) return NULL;
                if (p->at[t].kind == SIGN) { /* only the name it says: `x to the power of n` */
                    const char *sign = formula->word->sign[n];
                    if (!(whole = !strcasecmp(part, formula->word->names[n]) || !strcmp(part, sign))) break;
                    part = sign;
                } else if (strchr(part, ' ') && !bracketed(part) && !(t && t + 1 < p->length)) part = form("(%s)", part);
            }
            add(&out, "%s%s", t && apart ? " " : "", part);
        }
        if (!whole) continue;
        return out.at;
    }
    /* a phrase of another word: as written, with what is in its places written again */
    const char *text = written(r->line, &r->tokens, node->from, node->to);
    if (node->what != CALL) return text;
    Text out = {0};
    add(&out, "%s", "");
    int at = r->tokens.at[node->from].at, end = r->tokens.at[node->to - 1].at + r->tokens.at[node->to - 1].length;
    for (bool more = true; more;) { /* its places from the left */
        more = false;
        const Node *next = NULL;
        for (int i = 0; i < node->length; i++) {
            const Node *place = node->at[i];
            if (place && place->from >= 0 && place->from < place->to && place->to <= r->tokens.length && r->tokens.at[place->from].at >= at &&
                (!next || place->from < next->from))
                next = place;
        }
        if (!next) break;
        const char *part = as_formula(r, next);
        if (!part) return NULL;
        int from = r->tokens.at[next->from].at, to = r->tokens.at[next->to - 1].at + r->tokens.at[next->to - 1].length;
        add(&out, "%.*s%s", from - at, r->line->text + at, part);
        at = to, more = true;
    }
    add(&out, "%.*s", end - at, r->line->text + at);
    return out.at;
}
static Program *formula_all;
/* every library loaded once for formula checks: a query of many steps reads them with it */
static Program *formula_all_program(void) {
    return formula_all ? formula_all : (formula_all = load_all());
}
typedef struct { Program *program, *all; const char *text; bool any_name; } Formulating;
static const char *formulate(void *given) {
    const Formulating *f = given;
    Program *program = f->program, *all = f->all;
    const char *text = f->text;
    Rewriting r = {0};
    const char *home = NULL;
    for (size_t w = 0; w < all->words.length; w++) {
        Word *word = all->words.at[w];
        if (!formula_word(word)) continue;
        Line *body = word->line->below.at[0];
        Scope places = {0};
        for (int m = 0; m < word->takes; m++) name_it(&places, word->names[m], NULL);
        places.parameters = word->takes;
        body->sees_all = true;
        Statement statement = {0};
        read_whole(all, &places, body, &statement);
        if (!statement.node) continue;
        Formula *formula = take(sizeof *formula);
        *formula = (Formula){word, statement.node};
        push(&r.formulas, formula);
        home = word->line->source->path;
    }
    Line *line = take(sizeof *line);
    *line = (Line){0};
    line->file = program->top->path, line->text = text, line->number = 1, line->source = program->top, line->sees_all = true;
    r.line = line, r.tokens = tokens_of(line, text);
    Scope scope = {0};
    List one = {0};
    push(&one, line);
    names(all, &program->main, &scope);
    names(all, &one, &scope);
    for (int t = 0; t < r.tokens.length; t++) {
        const Token token = r.tokens.at[t];
        bool known = token.kind != WORD || !islower((unsigned char)token.text[0]) || find(&scope, token.text, NULL) >= 0;
        for (size_t w = 0; w < all->words.length && !known && !f->any_name; w++) {
            const Word *word = all->words.at[w];
            for (size_t k = 0; k < word->patterns.length && !known; k++) {
                const Tokens *p = word->patterns.at[k];
                for (int q = 0; q < p->length && !known; q++) known = !strcmp(p->at[q].text, token.text);
            }
        }
        if (!known) name_it(&scope, token.text, NULL);
    }
    Statement statement = {0};
    read_whole(all, &scope, line, &statement);
    const char *said = statement.node ? as_formula(&r, statement.node) : NULL;
    return said ? form("%s\n%s", r.worded && home ? said : text, r.worded && home ? home : "") : NULL;
}
/* TEXT read with every word there is, and written as a formula; NULL when it does not read. It is only
 * tried. Its names are those the program's lines set, those it sets, and the words no phrase has (`dx`);
 * ANY_NAME: any word in lower case may be one too (`a`) */
static const char *formula_tried(Program *program, const char *text, bool any_name) {
    Program *all = formula_all_program();
    reading_remembers();
    return tried(formulate, &(Formulating){program, all, text, any_name});
}
bool reads_as_written(Program *program, const char *text) { return formula_tried(program, text, false) != NULL; }
const char *formula_of(Program *program, const char *text, const char **use) {
    const char *said = formula_tried(program, text, false);
    if (!said) said = formula_tried(program, text, true);
    char *cut = said ? strchr(said, '\n') : NULL;
    if (!cut) return NULL;
    *cut = 0;
    bool used = !cut[1] || !strcmp(program->top->path, cut + 1);
    for (size_t i = 0; i < program->top->uses.length; i++) used |= !strcmp(((Source *)program->top->uses.at[i])->path, cut + 1);
    *use = used ? NULL : use_name(program->top->path, cut + 1);
    return said;
}

/* how many words a text has */
static int words_in(const char *text) {
    int words = 0;
    for (const char *s = text; *s; s++) words += !isspace((unsigned char)*s) && (s == text || isspace((unsigned char)s[-1]));
    return words;
}
/* the line as the phrases would say it, each tried here first: a line that reads, or one that would
 * with another resource */
static const char *rewritten(Program *program, const Scope *scope, const Line *line) {
    List rewrites = rewrites_of(program, line, 6);
    Text out = {0};
    int shown = 0;
    bool unsure = false; /* a line that needs a resource cannot be tried here: only the best of those is shown */
    for (size_t i = 0; i < rewrites.length && shown < 3; i++) {
        const Rewrite *rewrite = rewrites.at[i];
        if (*rewrite->uses ? unsure : !reading_of(program, scope, line, rewrite->text, line->below.length > 0)) continue;
        unsure |= *rewrite->uses != 0;
        if (!shown++) add(&out, "    did you mean:\n");
        add(&out, "      %s%s%s\n", brackets_said(rewrite->text), *rewrite->uses ? "    with the " : "", rewrite->uses);
    }
    return out.at ? out.at : "";
}
/* a phrase of WORD as it is written on a line of its own: without the block place that ends it, as
 * that is the lines below */
static const char *shown(const Word *word) {
    if (block_places(word)) {
        const char *said = phrase_text(word, 0), *last = strrchr(said, ' ');
        const Tokens *pattern = word->patterns.length ? word->patterns.at[0] : NULL;
        int tail = -1;
        if (last && pattern && pattern->length && is_slot(pattern->at[pattern->length - 1].text, &tail) && block_places(word) & 1u << tail) return copy(said, last - said);
        return said;
    }
    return phrase_text(word, 0);
}
/* the text of the line from token FROM to token TO */
static const char *tokens_text(const Reading *r, int from, int to) {
    if (from >= to) return "";
    const Token *last = &r->tokens.at[to - 1];
    return copy(r->line->text + r->tokens.at[from].at, last->at + last->length - r->tokens.at[from].at);
}

/* a bracket without its other half */
static void check_brackets(const Reading *r) {
    Token open[64];
    int depth = 0;
    for (int t = 0; t < r->tokens.length; t++) {
        Token token = r->tokens.at[t];
        if (token.kind == STRING) continue;
        if (is(token, "(") || is(token, "[")) { if (depth < 64) open[depth] = token; depth++; continue; }
        if (!is(token, ")") && !is(token, "]")) continue;
        if (!depth) FAIL_AT(r->line, token, "a `%s` with no `%s` before it", token.text, is(token, ")") ? "(" : "[");
        depth--;
        if (depth < 64 && (*open[depth].text == '(') != is(token, ")"))
            FAIL_AT(r->line, open[depth], "a `%s` closed by `%s`", open[depth].text, token.text);
    }
    if (depth) FAIL_AT(r->line, open[depth - 1 < 64 ? depth - 1 : 63], "a `%s` without its `%s`", open[depth - 1 < 64 ? depth - 1 : 63].text, *open[depth - 1 < 64 ? depth - 1 : 63].text == '(' ? ")" : "]");
}

/* two steps on one line: `x is 1 y is 2` */
static void check_two_steps(const Reading *r) {
    for (int k = 2; k + 2 <= r->tokens.length; k++) {
        if (r->tokens.at[k].kind != WORD) continue;
        const char *first = tokens_text(r, 0, k), *second = tokens_text(r, k, r->tokens.length);
        if (reading_of(r->program, r->scope, r->line, first, false) && reading_of(r->program, r->scope, r->line, second, false))
            FAIL_AT(r->line, r->tokens.at[k], "this sentence is two steps, `%s` and `%s`: put a `.` between them", first, second);
    }
}

/* a question without its `?`, with the lines that run when it is true under it */
static void check_question(const Reading *r) {
    const Line *line = r->line;
    if (!r->tokens.length || is(r->tokens.at[r->tokens.length - 1], "?") || !line->below.length) return;
    if (reading_of(r->program, r->scope, line, form("%s?", line->text), false))
        fail(line, "this is a question: end it with `?` (`%s?`), and what comes after it is done when it is true", line->text);
}

/* whether the capitals of a mistake's words are a name of it, and which */
static int place_of(const Mistake *mistake, const char *text) {
    for (int t = 0; t < mistake->words.length; t++)
        if (mistake->words.at[t].kind == WORD && !strcmp(mistake->words.at[t].text, text) && isupper((unsigned char)*text)) {
            for (const char *c = text; *c; c++) if (!isupper((unsigned char)*c) && !isdigit((unsigned char)*c) && *c != '_') return -1;
            return t;
        }
    return -1;
}
/* whether tokens FROM.. of the line are the mistake's words P..: each name in capitals takes one
 * or more of them; TAKEN[p] is where name p ends */
static bool written_as(const Reading *r, const Mistake *mistake, int p, int t, int *taken) {
    if (p == mistake->words.length) return t == r->tokens.length;
    Token word = mistake->words.at[p];
    if (place_of(mistake, word.text) == p) {
        for (int end = t + 1; end <= r->tokens.length; end++) {
            taken[p] = end;
            if (written_as(r, mistake, p + 1, end, taken)) return true;
        }
        return false;
    }
    return t < r->tokens.length && r->tokens.at[t].kind != STRING && !strcmp(r->tokens.at[t].text, word.text) &&
           written_as(r, mistake, p + 1, t + 1, taken);
}
/* a line written as a library says its words are often written wrong (`mistake`): what is meant,
 * when that reads. One whose `write` has no place of it is an example, not this line: those are said
 * when no other is, whatever the line's places hold (EXAMPLES) */
static void check_written(const Reading *r, bool examples) {
    const Line *line = r->line;
    for (size_t m = 0; m < r->program->mistakes.length; m++) {
        const Mistake *mistake = r->program->mistakes.at[m];
        bool reached = line->source == mistake->home;
        for (size_t u = 0; !reached && u < line->source->uses.length; u++) reached = line->source->uses.at[u] == mistake->home;
        int taken[64] = {0};
        if (!reached || mistake->words.length > 64 || !written_as(r, mistake, 0, 0, taken)) continue;
        /* WRITE, with what each name took */
        Line meant = *line;
        Tokens write = tokens_of(&meant, mistake->write);
        Text out = {0};
        add(&out, "%s", "");
        int done = 0;
        bool example = true;
        for (int t = 0; t < write.length; t++) {
            int p = write.at[t].kind == WORD ? place_of(mistake, write.at[t].text) : -1;
            if (p < 0) continue;
            example = false;
            int from = 0;
            for (int q = 0; q < p; q++) from = place_of(mistake, mistake->words.at[q].text) == q ? taken[q] : from + 1;
            add(&out, "%.*s%s", write.at[t].at - done, mistake->write + done, tokens_text(r, from, taken[p]));
            done = write.at[t].at + write.at[t].length;
        }
        add(&out, "%s", mistake->write + done);
        if (examples != example) continue;
        if (!example && !reading_of(r->program, r->scope, line, out.at, line->below.length > 0)) continue;
        Token first = r->tokens.at[0]; /* the first of its own words */
        for (int p = 0, t = 0; p < mistake->words.length; p++) {
            if (place_of(mistake, mistake->words.at[p].text) == p) { t = taken[p]; continue; }
            first = r->tokens.at[t];
            break;
        }
        FAIL_AT(line, first, example ? "%s, as in `%s`" : "%s: `%s`", mistake->because, out.at);
    }
}
static void check_mistakes(const Reading *r) { check_written(r, false), check_written(r, true); }

/* a word that takes lines under it, without them: `repeat 3 times` */
static void check_block(const Reading *r) {
    if (r->line->below.length) return;
    const char *word = reading_of(r->program, r->scope, r->line, r->line->text, true);
    if (word) fail(r->line, "`%s` does what is under it: end it with a `:`, and say what after that", *word ? word : r->line->text);
}

/* the word whose body LINES hold LINE, among WORD's lines and below */
static bool holds(const List *lines, const Line *line) {
    for (size_t i = 0; i < lines->length; i++)
        if (lines->at[i] == line || holds(&((Line *)lines->at[i])->below, line)) return true;
    return false;
}
/* how far apart two words are: letters to change, add, remove, or swap with the next */
static int distance(const char *a, const char *b) {
    int n = strlen(a), m = strlen(b);
    if (n > 40 || m > 40 || abs(n - m) > 2) return 99;
    int d[41][41];
    for (int i = 0; i <= n; i++) d[i][0] = i;
    for (int j = 0; j <= m; j++) d[0][j] = j;
    for (int i = 1; i <= n; i++)
        for (int j = 1; j <= m; j++) {
            int best = d[i - 1][j - 1] + (a[i - 1] != b[j - 1]);
            if (d[i - 1][j] + 1 < best) best = d[i - 1][j] + 1;
            if (d[i][j - 1] + 1 < best) best = d[i][j - 1] + 1;
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1] && d[i - 2][j - 2] + 1 < best) best = d[i - 2][j - 2] + 1;
            d[i][j] = best;
        }
    return d[n][m];
}
/* TEXT with each whole word of NAMES (a NULL-ended list) in capitals, but not in quotes */
static char *in_capitals(const char *text, const char **names) {
    Text out = {0};
    bool quoted = false;
    for (const char *s = text; *s;) {
        if (*s == '"') quoted = !quoted;
        bool starts = !quoted && (isalnum((unsigned char)*s) || *s == '_') && (s == text || !(isalnum((unsigned char)s[-1]) || s[-1] == '_'));
        const char *end = s;
        if (starts) while (isalnum((unsigned char)*end) || *end == '_') end++;
        bool named = false;
        for (const char **n = names; starts && *n && !named; n++) named = strlen(*n) == (size_t)(end - s) && !strncmp(*n, s, end - s);
        if (!named) { add(&out, "%.*s", starts ? (int)(end - s) : 1, s), s = starts ? end : s + 1; continue; }
        for (; s < end; s++) add(&out, "%c", toupper((unsigned char)*s));
    }
    return out.length ? out.at : (char *)"";
}
/* the words of WORD's phrase its body LINES use as names, no other word has and nothing sets */
static void names_meant(const Word *word, const List *lines, const Program *program, Scope *scope, List *names) {
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        Tokens tokens = tokens_of(line, line->text);
        for (int t = 0; t < tokens.length; t++) {
            const char *name = tokens.at[t].text;
            if (tokens.at[t].kind != WORD || !has_word(word, name) || find(scope, name, NULL) >= 0) continue;
            bool other = false, seen = false;
            for (size_t w = 0; w < program->words.length && !other; w++)
                other = program->words.at[w] != word && has_word(program->words.at[w], name);
            for (size_t n = 0; n < names->length && !seen; n++) seen = !strcmp(names->at[n], name);
            if (!other && !seen) push(names, (void *)name);
        }
        names_meant(word, &line->below, program, scope, names);
    }
}
/* WORD's line and its body, each line that changes, with those NAMES in capitals: what fixes `def twice x` */
static void rewrite_places(const Line *line, const List *names) {
    const char **all = take((names->length + 1) * sizeof *all);
    for (size_t n = 0; n < names->length; n++) all[n] = names->at[n];
    static int last; /* a line of the file that holds several sentences is written once */
    for (size_t p = 0; p < line->pieces.length || !p; p++) {
        const Piece *piece = line->pieces.length ? line->pieces.at[p] : NULL;
        Line *of = take(sizeof *of);
        *of = *line;
        if (piece) of->text = piece->of, of->number = piece->number;
        const char *text = in_capitals(of->text, all);
        if (of->number != last && strcmp(text, of->text)) rewrite(of, text);
        last = of->number;
    }
    for (size_t i = 0; i < line->below.length; i++) rewrite_places(line->below.at[i], names);
}
/* a name in small letters where its word's argument is meant (`def twice x`), a word no phrase
 * here has, or a name nothing sets: the first of them, with what is close to it */
static void check_words(const Reading *r) {
    const Line *line = r->line;
    Program *program = r->program;
    for (int t = 0; t < r->tokens.length; t++) {
        Token token = r->tokens.at[t];
        const Sign *sign = token.kind == SIGN ? sign_beside(line, token.text, strlen(token.text), false) : NULL;
        if (sign && *sign->place && !named_by_sign((Reading *)r, sign->place)) { /* `2ⁿ` */
            char *small = (char *)copy(sign->place, strlen(sign->place));
            for (char *c = small; *c; c++) *c = (char)tolower((unsigned char)*c);
            FAIL_AT(line, token, "`%s` is %s here, and %s is not set before this: set it before (`%s is ...`)", token.text, small, small, small);
        }
        if (token.kind != WORD || is(token, "is") || find(r->scope, token.text, NULL) >= 0) continue;
        /* is it a word of the phrase whose body this line is? */
        for (size_t w = 0; w < program->words.length; w++) {
            const Word *word = program->words.at[w];
            if (word->does != TREE || !word->line || !holds(&word->line->below, line) || !has_word(word, token.text)) continue;
            char *capitals = (char *)copy(token.text, strlen(token.text));
            for (char *c = capitals; *c; c++) *c = (char)toupper((unsigned char)*c);
            List names = {0};
            push(&names, (void *)token.text);
            names_meant(word, &word->line->below, program, r->scope, &names);
            rewrite_places(word->line, &names);
            FAIL_AT(line, token, "%s is a word of the phrase `%s`, not its argument: an argument is written in capitals, in the def's line and in its body (`%s` for %s)",
                    token.text, phrase_text(word, 0), capitals, token.text);
        }
        if (t + 1 < r->tokens.length && r->tokens.at[t + 1].kind == WORD && article(&token)) continue; /* `an empty object`: the word after it says more */
        bool known = false;
        for (size_t w = 0; w < program->words.length && !known; w++)
            known = sees(line, program->words.at[w]) && has_word(program->words.at[w], token.text);
        for (size_t g = 0; g < program->globals.length && !known; g++) known = !strcmp(((Global *)program->globals.at[g])->name, token.text);
        if (known || (line->source->kernel && !strcmp(line->source->kernel, token.text))) continue;
        /* nothing here has it: what is close to it */
        int limit = strlen(token.text) < 4 ? 0 : strlen(token.text) < 6 ? 1 : 2, closest = limit + 1;
        const char *close = NULL;
        Text phrases = {0};
        int listed = 0;
        for (size_t i = 0; i < r->scope->names.length; i++) {
            int d = distance(token.text, r->scope->names.at[i]);
            if (d < closest) closest = d, close = r->scope->names.at[i];
        }
        const char *name = close;
        for (size_t w = 0; w < program->words.length; w++) {
            const Word *word = program->words.at[w];
            if (!sees(line, word)) continue;
            bool named = false; /* one phrase of a word is named, not each of its other ways to say it */
            for (size_t k = 0; k < word->patterns.length && !named; k++) {
                const Tokens *pattern = word->patterns.at[k];
                for (int p = 0, n; p < pattern->length; p++) {
                    if (is_slot(pattern->at[p].text, &n) || !isalpha((unsigned char)*pattern->at[p].text)) continue;
                    int d = distance(token.text, pattern->at[p].text);
                    if (d > closest || d > limit) continue;
                    if (d < closest || name) closest = d, name = NULL, phrases = (Text){0}, listed = 0;
                    close = pattern->at[p].text;
                    const char *said = phrase_text(word, k);
                    if (listed < 3 && (!phrases.length || !strstr(phrases.at, said))) add(&phrases, "%s`%s`", listed++ ? ", " : "", said);
                    named = true;
                    break;
                }
            }
        }
        if (name) FAIL_AT(line, token, "%s is not set here: did you mean %s?", token.text, name);
        if (!close) { /* a word of a library this file does not use */
            Program *all = load_all();
            for (size_t w = 0; w < all->words.length; w++) {
                const Word *word = all->words.at[w];
                if (!has_word(word, token.text) || !word->line || !word->line->source) continue;
                if (word->own && package_of(word->line->source->path) != package_of(line->file)) continue; /* a step of another package's words */
                const char *name = use_name(line->file, word->line->source->path), *more = more_uses(line->file, line->number, form("the resource `%s`", name));
                FAIL_AT(line, token, "%s is not set before this, and no word this file uses has it: set it before "
                        "(`%s is ...`), or for `%s`, the resource `%s`%s%s", token.text, token.text, shown(word), name, *more ? "; the file also needs " : "", more);
            }
        }
        if (close) FAIL_AT(line, token, "no word here has `%s`: did you mean %s%s?", token.text, listed > 1 ? "one of " : "", phrases.at);
        if (t > 1 && is(r->tokens.at[t - 1], ".")) /* `point.x`, of another language */
            FAIL_AT(line, token, "a part is not taken with `.`: say once what has parts, as in `a size has width and height` (the resource `lib/things`), "
                    "and a part is called by its name, `the %s of %s`. What a table has at a name is `%s at \"%s\"` (the resource `lib/tables`)",
                    token.text, r->tokens.at[t - 2].text, r->tokens.at[t - 2].text, token.text);
        if (t + 1 < r->tokens.length && is(r->tokens.at[t + 1], ":")) /* `{x: 1}`, of another language */
            FAIL_AT(line, token, "no value here is written `{%s: ...}`: say once what has parts, as in `a size has width and height` (the resource `lib/things`), "
                    "and one is made with them, `a size with width 3 and height 2`. A table takes a value at a time, "
                    "`put 1 in point at \"%s\"` (the resource `lib/tables`)", token.text, token.text);
        bool called = t + 1 < r->tokens.length && !strcmp(r->tokens.at[t + 1].text, "("); /* `sqrt(x)`, of another language */
        if (called)
            FAIL_AT(line, token, "no word here is written `%s(...)`: a word is a phrase of the listed words, with its values in its places and no "
                    "brackets around them", token.text);
        if (!t && r->tokens.length > 1) /* `set x is 4`: a line of another language */
            FAIL_AT(line, token, "no word here starts with `%s`: a sentence is a phrase of the listed words, or `NAME is VALUE`", token.text);
        FAIL_AT(line, token, "%s is not set before this, and no word here has it: set it before (`%s is ...`)",
                token.text, token.text);
    }
}

/* a word that would give the place after it its value, `with bet and chips`, when no such name is set */
static void check_said_once(const Reading *r) {
    for (int t = 1; t <= r->tokens.length; t++) {
        Token token = r->tokens.at[t - 1];
        if (token.kind != WORD || variable_of(r, token.text) >= 0) continue;
        for (size_t w = 0; w < r->program->words.length; w++) {
            const Word *word = r->program->words.at[w];
            if (!sees(r->line, word)) continue;
            for (size_t k = 0; k < word->patterns.length; k++) {
                const Tokens *pattern = word->patterns.at[k];
                for (int p = 1; p < pattern->length; p++) {
                    if (strcmp(pattern->at[p - 1].text, token.text) || !named_before(word, pattern, p)) continue;
                    if (p + 1 < pattern->length ? t == r->tokens.length || !is(r->tokens.at[t], pattern->at[p + 1].text) : t < r->tokens.length) continue;
                    if (!has_words(r, pattern, 0)) continue;
                    FAIL_AT(r->line, token, "`%s` needs a value: write one after it, as `%s 1`, or set `%s` before (`%s is ...`) and it is that: `%s`",
                            token.text, token.text, token.text, token.text, phrase_text(word, k));
                }
            }
        }
    }
}
/* a word whose phrase goes on past the end of the line, or starts before it: `say 1 +` */
static void check_ends(const Reading *r) {
    if (!r->tokens.length) return;
    check_said_once(r);
    Token ends[2] = {r->tokens.at[r->tokens.length - 1], r->tokens.at[0]};
    for (int e = 0; e < 2; e++) {
        Token token = ends[e];
        if (token.kind == STRING || token.kind == NUMBER) continue;
        for (size_t w = 0; w < r->program->words.length; w++) {
            const Word *word = r->program->words.at[w];
            if (!sees(r->line, word)) continue;
            for (size_t k = 0; k < word->patterns.length; k++) {
                const Tokens *pattern = word->patterns.at[k];
                int n, p = e ? 1 : pattern->length - 2; /* the word before its last place, or after its first */
                if (p < 0 || p >= pattern->length || is_slot(pattern->at[p].text, &n) || strcmp(pattern->at[p].text, token.text)) continue;
                if (!is_slot(pattern->at[e ? 0 : pattern->length - 1].text, &n) || block_places(word) & 1u << n) continue;
                if (!e && named_before(word, pattern, pattern->length - 1) && variable_of(r, token.text) >= 0) continue; /* it has one */
                FAIL_AT(r->line, token, "`%s` needs something %s it: `%s`", token.text, e ? "before" : "after", phrase_text(word, k));
            }
        }
    }
}

/* whether LINE has the words of an entry said by its pattern, in order: `has` of `a THING has PARTS` */
static bool has_entry_words(const char *line, const char *name) {
    char *rest;
    for (const char *word = strtok_r(copy(name, strlen(name)), " ", &rest); word; word = strtok_r(NULL, " ", &rest)) {
        if (!islower((unsigned char)*word)) continue; /* a place */
        size_t length = strlen(word);
        const char *at = line;
        while ((at = strstr(at, word)) && ((at > line && at[-1] != ' ') || (at[length] && at[length] != ' '))) at++;
        if (!at) return false;
        line = at + length;
    }
    return true;
}
/* a line that starts with an entry (`def`, `shared`) of a library the file does not use */
static void check_entries(const Reading *r) {
    const Line *line = r->line;
    Program *all = load_all();
    for (size_t d = 0; d < all->declared.length; d++) {
        const Declared *entry = all->declared.at[d];
        size_t length = strlen(entry->starts);
        if (strcmp(entry->kind, "language") && strcmp(entry->kind, "statement")) continue;
        if (strncmp(line->text, entry->starts, length) || (line->text[length] && line->text[length] != ' ')) continue;
        if (!entry->home || (!strcmp(entry->kind, "statement") && !has_entry_words(line->text, entry->name))) continue;
        bool used = !strcmp(line->source->path, entry->home->path); /* load_all reads its own copy of each file */
        for (size_t u = 0; !used && u < line->source->uses.length; u++) used = !strcmp(((Source *)line->source->uses.at[u])->path, entry->home->path);
        if (used) continue;
        const char *name = use_name(line->file, entry->home->path), *more = more_uses(line->file, line->number, form("the resource `%s`", name));
        FAIL_AT(line, r->tokens.at[0], "`%s` is a %s of %s, which this file does not use: it needs the resource `%s`%s%s", entry->starts, entry->kind,
                name, name, *more ? "; the file also needs " : "", more);
    }
}

/* `whose` with no part of each after it */
static void check_each(const Reading *r) {
    for (int t = 0; t < r->tokens.length; t++) {
        if (!is(r->tokens.at[t], "whose") || t < 4) continue;
        int k = t + 1;
        while (k < r->tokens.length && r->tokens.at[k].kind == WORD && !is(r->tokens.at[k], "is") && !is(r->tokens.at[k], "has")) k++;
        if (k == t + 1 || k == r->tokens.length) FAIL_AT(r->line, r->tokens.at[t], "after `whose` comes a part of each and what is so of it, as `whose odds is more than 5`");
        const char *part = copy(r->line->text + r->tokens.at[t + 1].at, r->tokens.at[k - 1].at + r->tokens.at[k - 1].length - r->tokens.at[t + 1].at), *said = form("the %s of ", part);
        bool known = false;
        for (size_t w = 0; w < r->program->words.length && !known; w++) known = !strncmp(phrase_text(r->program->words.at[w], 0), said, strlen(said));
        if (!known) FAIL_AT(r->line, r->tokens.at[t + 1], "no word here says `the %s of ...`, so nothing has it as a part", part);
    }
}
static void say_why(Reading *r) {
    check_each(r);
    check_entries(r);
    check_brackets(r);
    check_mistakes(r);
    check_question(r);
    check_block(r);
    check_two_steps(r);
    check_words(r);
    check_ends(r);
}

static List statements(Program *program, List *lines, Scope *scope);
/* whether LINE goes on with a phrase whose block is the lines before it: it starts with a word that
 * follows a block place in the middle of a phrase, as `otherwise` */
static bool continues(const Program *program, const Line *line) {
    Tokens tokens = tokens_of(line, line->text);
    if (!tokens.length || tokens.at[0].kind != WORD) return false;
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        unsigned blocks = block_places(word);
        for (size_t k = 0; blocks && k < word->patterns.length; k++) {
            const Tokens *pattern = word->patterns.at[k];
            for (int t = 0, n; t + 1 < pattern->length; t++)
                if (pattern->at[t].kind != STRING && is_slot(pattern->at[t].text, &n) && blocks & 1u << n && !strcmp(pattern->at[t + 1].text, tokens.at[0].text)) return true;
        }
    }
    return false;
}
/* the lines after LINES[I] that go on with its phrase: each after one with lines below */
static int continued(const Program *program, const List *lines, size_t i) {
    int n = 0;
    while (i + n + 1 < lines->length && ((Line *)lines->at[i + n])->below.length && continues(program, lines->at[i + n + 1])) n++;
    return n;
}
/* LINES[I] and the USED lines after it read as one phrase, each block in its middle the lines below
 * one of them; NULL when they do not read so */
static Statement *read_joined(Program *program, List *lines, size_t i, int used, Scope *scope) {
    Line *line = lines->at[i], *whole = take(sizeof *whole);
    *whole = *line;
    Text text = {0};
    for (int k = 0; k <= used; k++) { /* each line without its comment, which would hide the lines after it */
        const Line *part = lines->at[i + k];
        Tokens tokens = tokens_of(part, part->text);
        int end = tokens.length ? tokens.at[tokens.length - 1].at + tokens.at[tokens.length - 1].length : 0;
        add(&text, "%s%.*s", k ? "\n" : "", end, part->text);
    }
    whole->text = text.at;
    whole->below = ((Line *)lines->at[i + used])->below;
    Statement *statement = take(sizeof *statement);
    statement->line = line;
    joined = true;
    read_whole(program, scope, whole, statement);
    joined = false;
    Node *node = statement->node;
    if (!node || node->what != CALL || !block_places(node->word)) return NULL;
    in_place(line, node, true);
    const Tokens *pattern = node->word->patterns.at[0];
    int k = 0;
    for (int t = 0, n; t < pattern->length; t++) /* the blocks in their order, each the lines below its line */
        if (pattern->at[t].kind != STRING && is_slot(pattern->at[t].text, &n) && block_places(node->word) & 1u << n) {
            Node *lines_below = take(sizeof *lines_below);
            lines_below->what = BLOCK, lines_below->id = node_numbered();
            lines_below->block = statements(program, &((Line *)lines->at[i + k++])->below, scope);
            node->at[n] = lines_below;
        }
    return statement;
}
/* ---- A place named after the word that makes its value: `POINT1` after `point at X and Y`, whose
 * body puts its parts in a table (`point["x"] is X`). A part the line takes of it is one of those. */
/* the parts a word's body puts in, the texts of `NAME["PART"] is ...`, each once */
static void parts_put(const List *lines, Text *parts) {
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        Tokens t = tokens_of(line, line->text);
        if (t.length >= 5 && t.at[0].kind == WORD && is(t.at[1], "[") && t.at[2].kind == STRING && is(t.at[3], "]") && is(t.at[4], "is")) {
            const char *quoted = form("\"%s\"", t.at[2].text);
            if (!parts->length || !strstr(parts->at, quoted)) add(parts, "%s%s", parts->length ? ", " : "", quoted);
        }
        parts_put(&line->below, parts);
    }
}
/* the word PLACE is named after, by its first word in small letters (`POINT1`: `point at X and Y`),
 * when that word puts parts in; NULL otherwise */
static const Word *maker_of(const Program *program, const char *place, Text *parts) {
    char base[64];
    size_t n = 0;
    for (const char *c = place; *c && n + 1 < sizeof base; c++) {
        if (isdigit((unsigned char)*c) || (unsigned char)*c >= 0x80 || *c == '_') break; /* `1`, `₁`: which one it is */
        base[n++] = (char)tolower((unsigned char)*c);
    }
    base[n] = 0;
    if (!n) return NULL;
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        const Tokens *pattern = word->patterns.at[0];
        if (word->does != TREE || !word->line || pattern->at[0].kind != WORD || strcmp(pattern->at[0].text, base)) continue;
        *parts = (Text){0};
        parts_put(&word->line->below, parts);
        if (parts->length) return word;
    }
    return NULL;
}
/* LINE, in the body of a word: each part it takes of a place named after a word that makes it */
static void check_parts(const Program *program, const Line *line, const Tokens *tokens) {
    bool takes_one = false;
    for (int t = 0; t + 3 < tokens->length && !takes_one; t++) takes_one = tokens->at[t + 2].kind == STRING && is(tokens->at[t + 1], "[");
    if (!takes_one) return;
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        if (word->does != TREE || !word->line || !holds(&word->line->below, line)) continue;
        for (int t = 0; t + 3 < tokens->length; t++) {
            Token place = tokens->at[t];
            if (place.kind != WORD || !is(tokens->at[t + 1], "[") || tokens->at[t + 2].kind != STRING || !is(tokens->at[t + 3], "]")) continue;
            bool named = false;
            for (int n = 0; n < word->takes && !named; n++) named = word->names[n] && !strcmp(word->names[n], place.text);
            Text parts = {0};
            const Word *maker = named ? maker_of(program, place.text, &parts) : NULL;
            if (!maker || strstr(parts.at, form("\"%s\"", tokens->at[t + 2].text))) continue;
            FAIL_AT(line, tokens->at[t + 2], "%s is a %s, made by `%s`: it has %s, not \"%s\"", place.text, ((const Tokens *)maker->patterns.at[0])->at[0].text,
                    phrase_text(maker, 0), parts.at, tokens->at[t + 2].text);
        }
        return;
    }
}

/* ---- A question about the line before it: `it did not work?`. Its word's phrase starts with a later
 * place, which the line leaves out: that place is the line before, with all that is under it. */
static List statements(Program *program, List *lines, Scope *scope);
static void ask_about_before(Program *program, Line *line, const Tokens *tokens, Word *word, List *read, Scope *scope) {
    if (!is(tokens->at[tokens->length - 1], "?")) fail(line, "this is a question: end it with `?` (`%s?`), and what comes after it is done when it is true", line->text);
    if (!line->below.length) fail(line, "a question needs what to do when it is true, beside it or indented under it");
    if (!read->length) fail(line, "`it` is the sentence before this one, and there is none: write this after the one it asks about, as far in");
    Node *before = take(sizeof *before), *node = take(sizeof *node);
    before->what = BLOCK, before->id = node_numbered();
    push(&before->block, read->at[--read->length]);
    node->what = CALL, node->word = word, node->id = node_numbered(), node->to = tokens->length - 1;
    node->at = take(sizeof *node->at), node->at[0] = before, node->length = 1;
    Statement *statement = take(sizeof *statement);
    statement->line = line, statement->question = true, statement->node = node;
    statement->block = statements(program, &line->below, scope);
    push(read, statement);
}

/* `until it equals zero`: `it` is what the line before names. That line is done, then the question is
 * asked: while it does not hold, the lines under it run and the line before is done again. */
static void repeat_before(Program *program, Line *line, const Tokens *tokens, Word *word, int at, List *read, Scope *scope) {
    const char *start = tokens->at[0].text;
    if (is(tokens->at[tokens->length - 1], "?")) fail(line, "`%s` is no question: write it without the `?`", line->text);
    if (!read->length) fail(line, "`it` is what the sentence before this one names, and there is none: write this after the one that is done again, as far in");
    const Node *done = ((Statement *)read->at[read->length - 1])->node;
    const char *name = done && done->what == CALL && done->naming ? scope->names.at[done->at[done->naming - 1]->variable] : NULL;
    Text asked = {0};
    bool said = false;
    size_t from = tokens->at[at].at;
    for (int t = at; t < tokens->length; t++) { /* the question, with what `it` is in its place */
        if (tokens->at[t].kind != WORD || strcmp(tokens->at[t].text, "it")) continue;
        said = true;
        if (!name) fail(line, "`it` is what the sentence before this one names, and that one names nothing");
        add(&asked, "%.*s%s", (int)(tokens->at[t].at - from), line->text + from, name);
        from = tokens->at[t].at + tokens->at[t].length;
    }
    if (!said) fail(line, "the sentence before this one is done again until this holds, so say it of `it`, what that one names: `%s it ...`; to repeat only what is under it, write `repeat %s ...`", start, start);
    add(&asked, "%s?", line->text + from);
    Node *before = take(sizeof *before), *under = take(sizeof *under), *node = take(sizeof *node);
    Line *question = take(sizeof *question);
    *question = *line, question->text = asked.at;
    List one = {0};
    push(&one, question);
    no_lines_needed = !line->below.length;
    const Statement *truth = statements(program, &one, scope).at[0];
    List seen = {0};
    moved(truth->node, 0, at, &seen);
    before->what = under->what = BLOCK, before->id = node_numbered(), under->id = node_numbered();
    push(&before->block, read->at[--read->length]);
    under->block = truth->block;
    node->what = CALL, node->word = word, node->id = node_numbered(), node->to = tokens->length;
    node->at = take(3 * sizeof *node->at), node->length = 3;
    node->at[0] = before, node->at[1] = truth->node, node->at[2] = under;
    Statement *statement = take(sizeof *statement);
    statement->line = line, statement->node = node;
    push(read, statement);
}

/* `the odds of horse goes up by 1`: a word changes a name, and this is a part of one. The part is given
 * a name for a moment, which the line changes, and is put back. */
static bool change_part(Program *program, Line *line, const Tokens *tokens, List *read, Scope *scope) {
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        const Tokens *pattern = word->patterns.length ? word->patterns.at[0] : NULL;
        int n;
        if (!pattern || word->does != TREE || pattern->length < 2 || !is_slot(pattern->at[0].text, &n) || !(changed_places(word) & 1u << n) || !sees(line, word)) continue;
        for (size_t p = 0; p < word->patterns.length; p++) {
            pattern = word->patterns.at[p];
            int fixed = 0; /* the words after the name */
            while (1 + fixed < pattern->length && !is_slot(pattern->at[1 + fixed].text, &n)) fixed++;
            for (int k = 2, depth = 0; k + fixed <= tokens->length; k++) {
                depth += step(tokens->at[k - 1]);
                bool same = !depth && fixed;
                for (int t = 0; same && t < fixed; t++) same = is(tokens->at[k + t], pattern->at[1 + t].text);
                if (!same) continue;
                size_t cells = (size_t)(tokens->length + 1) * (tokens->length + 1);
                Reading r = {program, scope, line, *tokens, take(cells * sizeof(List)), take(cells), 0, preferred, {{0}}, 0};
                const char *part = name_part(&r, 0, k, 0);
                if (!part || !strchr(part, '[')) break;
                const char *said = span_text(&r, 0, k);
                List three = {0};
                push(&three, line_of(line, form("the-part is %s", said)));
                push(&three, line_of(line, form("the-part %s", line->text + tokens->at[k].at)));
                push(&three, line_of(line, form("%s is the-part", said)));
                names(program, &three, scope);
                List done = statements(program, &three, scope);
                for (size_t i = 0; i < done.length; i++) push(read, done.at[i]);
                return true;
            }
        }
    }
    return false;
}

/* where the `that` is of a line that picks one with a word such as `find ITEM in ITEMS in parallel that QUESTION`, or 0 */
static int picks_one(const Reading *r) {
    int that = said_of_each(&r->tokens, 0, r->tokens.length), n;
    if (that < 4 || that >= r->tokens.length || !is(r->tokens.at[2], "in")) return 0;
    for (size_t w = 0; w < r->program->words.length; w++) {
        const Word *word = r->program->words.at[w];
        const Tokens *p = word->patterns.length ? word->patterns.at[0] : NULL;
        if (p && p->length > 5 && is(p->at[0], r->tokens.at[0].text) && is_slot(p->at[1].text, &n) && word->naming == n + 1 && is(p->at[2], "in")
            && is(p->at[p->length - 2], "that") && is_slot(p->at[p->length - 1].text, &n) && later_places(word) & 1u << n && sees(r->line, word)) return that;
    }
    return 0;
}
/* what a line asks of THING from its `that` on */
static const char *asked_of_line(Reading *r, int that, const char *thing) {
    size_t cells = (size_t)(r->tokens.length + 1) * (r->tokens.length + 1);
    r->memo = take(cells * sizeof *r->memo), r->done = take(cells);
    const char *question = asked_of(r, that, r->tokens.length, thing).text;
    if (!question) check_each(r), fail(r->line, "say what is so of each after `%s`, as `that is red`", r->tokens.at[that].text);
    return question;
}
static List statements(Program *program, List *lines, Scope *scope) {
    bool bare = no_lines_needed;
    no_lines_needed = false;
    List read = {0};
    Choice *before = preferred; /* a `prefer` reaches the lines after it in its block, and what is below them */
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        if (line->wrong) note(line->wrong->help), fail(line->wrong->line, "%s", line->wrong->said);
        for (size_t f = 0; f < line->facts.length; f++) { /* `..., where end is ...` */
            const FactKept *kept = line->facts.at[f];
            if (!strcmp(kept->name, "named") && find(scope, kept->value, NULL) >= 0) fail(line, "`%s` has a value here already: take another name after `where`", kept->value);
        }
        Reading said = {program, scope, line, tokens_of(line, line->text), NULL, NULL, 0, preferred, {{0}}, 0};
        check_parts(program, line, &said.tokens);
        bool below = false;
        Choice *choice = chosen_by_line(&said, before, &below); /* a line that says which word to take where two are alike */
        const char *said_files = unchosen;
        if (choice && !below) {
            if (line->below.length) fail(line, "this takes nothing under it: it chooses for what comes after it");
            preferred = choice;
            continue;
        }
        if (choice) {
            if (!line->below.length) fail(line, "this chooses for what is under it: end it with a `:`, and say what after that");
            Choice *around = preferred;
            choice->outer = around;
            preferred = choice;
            List under = statements(program, &line->below, scope);
            preferred = around;
            for (size_t k = 0; k < under.length; k++) push(&read, under.at[k]);
            continue;
        }
        Word *about = about_before(program, line, &said.tokens);
        if (about) { ask_about_before(program, line, &said.tokens, about, &read, scope); continue; }
        int asked = 0;
        Word *again = again_before(program, line, &said.tokens, &asked);
        if (again) { repeat_before(program, line, &said.tokens, again, asked, &read, scope); continue; }
        int picks = picks_one(&said);
        if (picks) { /* `find card in hand in parallel that is red`: its question is of `card` */
            const char *question = asked_of_line(&said, picks, said.tokens.at[1].text);
            Line *all = take(sizeof *all);
            *all = *line;
            all->text = form("%s that (%s)", copy(line->text, said.tokens.at[picks - 1].at + said.tokens.at[picks - 1].length), question);
            line = all, said.line = all, said.tokens = tokens_of(all, all->text);
        }
        if (line->below.length && said.tokens.length > 6 && is(said.tokens.at[0], "for") && is(said.tokens.at[1], "each") && is(said.tokens.at[3], "in")) {
            int that = said_of_each(&said.tokens, 5, said.tokens.length);
            if (that < said.tokens.length) { /* `for each card in hand that is red`: its lines are under `card is red?` */
                Line *all = take(sizeof *all), *asked = take(sizeof *asked);
                *all = *asked = *line;
                all->text = copy(line->text, said.tokens.at[that - 1].at + said.tokens.at[that - 1].length);
                const char *question = asked_of_line(&said, that, said.tokens.at[2].text);
                asked->text = form("%s?", question);
                all->below = (List){0}, push(&all->below, asked);
                line = all, said.line = all, said.tokens = tokens_of(all, all->text);
            }
        }
        if (!line->below.length && change_part(program, line, &said.tokens, &read, scope)) continue;
        Statement *whole = NULL;
        for (int used = continued(program, lines, i); used > 0 && !whole; used--)
            if ((whole = read_joined(program, lines, i, used, scope))) i += used;
        if (whole) { push(&read, whole); continue; }
        Statement *statement = take(sizeof *statement);
        statement->line = line;
        Reading r = read_whole(program, scope, line, statement);
        if (!statement->node) {
            ends_near = true;
            Reading again = read_whole(program, scope, line, statement);
            ends_near = false;
            if (statement->node) r = again;
        }
        if (!statement->node) limits_off = true, read_whole(program, scope, line, statement), limits_off = false, statement->node = NULL; /* over a limit? */
        if (!statement->node && !line->sees_all) { /* would words of a file not used here read it? */
            Text needed = {0};
            wanted(program, scope, line, &needed);
            if (!needed.length) wanted(load_all(), scope, line, &needed);
            if (needed.length) {
                const char *more = more_uses(line->file, line->number, needed.at);
                fail(line, "cannot read this sentence without %s%s%s", needed.at, *more ? "; the file also needs " : "", more);
            }
            for (int t = 0; t < r.tokens.length; t++) /* a name a used file shares, not taken here */
                for (size_t g = 0; g < program->globals.length; g++) {
                    const Global *global = program->globals.at[g];
                    if (strcmp(global->name, r.tokens.at[t].text) || find(scope, global->name, NULL) >= 0) continue;
                    for (size_t u = 0; u < line->source->uses.length; u++) {
                        if (line->source->uses.at[u] != global->home) continue;
                        const char *file = strrchr(global->home->path, '/') + 1;
                        fail(line, "cannot read this sentence without the resource `%s from %.*s`", global->name, (int)(strlen(file) - 4), file);
                    }
                }
            bool meant = reaching(line->text, "self") || reaching(line->text, "kernel");
            for (size_t u = 0; u < line->source->uses.length; u++) meant |= reaching(line->text, ((Source *)line->source->uses.at[u])->kernel) != NULL;
            if (!line->source->kernel && meant)
                fail(line, "to reach the kernel, write `kernel as NAME` under `resources`");
        }
        int to = r.tokens.length - statement->question;
        if (!statement->node && !statement->question && line->below.length && expression(&r, 0, to)) {
            check_question(&r);
            if (line->text[strlen(line->text) - 1] == ';') fail(line, "this is the last of some rules, so no other comes after it: end it with a `.`");
            fail(line, "`%s` takes nothing under it: end it with a `.`, or put a loop or a question (`...?`) over what comes after", line->text);
        }
        for (loose = 1; !statement->node && loose <= 2; loose++) r = read_whole(program, scope, line, statement);
        if (loose == 3 && statement->node) in_place(line, statement->node, !statement->question), statement->node = NULL; /* says where steps go */
        loose = 0;
        if (!statement->node) {
            if (said_files) choice_of(line, said_files, true); /* says which file it names that is not used here */
            const char *rewrite = rewritten(program, scope, line); /* what it may mean, said under any error */
            if (*rewrite) note(copy(rewrite, strlen(rewrite) - 1));
            if (line->text[strlen(line->text) - 1] == ';')
                fail(line, "cannot read this rule: no word fits it, or its value goes nowhere. Rules give a value only as the last sentence of a word; elsewhere each does something, as `say \"one\" when N = 1`");
            say_why(&r);
            const char *close = *rewrite ? "" : suggest(program, line);
            if (*close) note(copy(close, strlen(close) - 1));
            else if (!*rewrite && words_in(line->text) >= 3) /* a line that says something no phrase says */
                note("    say what it does in plain words, and `def-phrase plan \"...\"` writes it as phrases");
            fail(line, "cannot read this sentence: no word fits it, or it uses a name that is never set");
        }
        const char *called = fact_in(&line->facts, "in brackets");
        if (called) fail(line, "brackets are for formulas, as `2 * (a + b)`. A word is said as its phrase, with a blank before `%s`", called);
        in_place(line, statement->node, !statement->question);
        if (line->below.length) {
            List below = statements(program, &line->below, scope);
            Node *node = statement->node;
            int tail = -1;
            const Tokens *pattern = node->what == CALL ? node->word->patterns.at[0] : NULL;
            if (pattern && pattern->length && is_slot(pattern->at[pattern->length - 1].text, &tail) && block_places(node->word) & 1u << tail) {
                Node *lines = take(sizeof *lines); /* a block place: the lines below */
                lines->what = BLOCK, lines->id = node_numbered(), lines->block = below;
                node->at[tail] = lines;
            } else if (statement->question) statement->block = below;
            else statement->node->block = below;
        } else if (statement->question && !bare) fail(line, "a question needs what to do when it is true, beside it or indented under it");
        const Statement *over = read.length ? read.at[read.length - 1] : NULL;
        const Node *end = over && !over->question ? over->node : NULL;
        if (end && end->what == CALL && end->word->ends && !end->word->decides) fail(line, "this is never reached: the sentence before it, `%s`, ends the word", over->line->text);
        push(&read, statement);
    }
    preferred = before;
    return read;
}

/* the names of a file that have signs in them, before any line of it is read: they are the same in all its lines */
static void own_names(Program *program, Source *source) {
    for (size_t i = 0; i < names_known.length; i++)
        if (names_known.at[i] == source) return;
    if (source->read) push(&names_known, source);
    for (size_t t = 0; t < source->takes.length; t++) {
        const char *name = ((const Take *)source->takes.at[t])->name;
        for (const char *c = name; *c; c++)
            if ((unsigned char)*c >= 0x80) { keep_name(source, name, NULL); break; }
    }
    Scope none = {0};
    List own = {0};
    for (size_t i = 0; i < program->main.length; i++)
        if (((Line *)program->main.at[i])->source == source) push(&own, program->main.at[i]);
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        for (size_t i = 0; word->does == TREE && word->line && word->line->source == source && i < word->line->below.length; i++) push(&own, word->line->below.at[i]);
    }
    names(program, &own, &none);
}
/* WORD is the one whose body they are, or NULL; what it promises (`Proofs:`) sets no name: `0 is less than 100` */
List read_body(Program *program, const Word *word, List *lines, Scope *scope) {
    reading_remembers();
    check_facts(program);
    for (size_t i = 0; i < lines->length; i++)
        if (((Line *)lines->at[i])->source) own_names(program, ((Line *)lines->at[i])->source);
    if (!word || !word->promise_of) names(program, lines, scope);
    Choice *around = preferred; /* a body is read with its own choices, not those of a line that made it */
    preferred = NULL;
    List read = statements(program, lines, scope);
    preferred = around;
    return read;
}
