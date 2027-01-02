/* ---- `∫ x² dx from 0 to 3`: a phrase that brings a name of its own, which is one only in the place that says it: `X is a name only in
 * HEIGHT`. The phrase is read with another name there, one that no sentence has, so a name `x` around it stays what it is. */
#define OWN "own_"
static const char *fact_said(const Word *word, const char *name) {
    each(FactKept, fact, &word->facts) if (!strcmp(fact->name, name)) return fact->value;
    return "";
}
static int place_of_fact(const Word *word, const char *fact) {
    for (int n = 0; n < word->takes; n++) if (!strcmp(word->names[n], fact_said(word, fact))) return n;
    fail(word->line, "`%s` is no place of this phrase", fact_said(word, fact));
}
typedef struct { Reading *r; Word *word; int name, in; } Owner; /* name, in: its places for the name, and for what the name is in */

/* A part of the line written again, and the token of the line that each of its own is. */
typedef struct { Text text; int from[512], length; } Again;
/* what the line has before token T, as a blank or nothing */
static const char *gap(const Reading *r, int t) { return t && r->tokens.at[t - 1].at + r->tokens.at[t - 1].length == r->tokens.at[t].at ? "" : " "; }
static void again(Again *a, const Reading *r, const char *before, const char *said, int t) {
    if (a->length == 512) fail(r->line, "the sentence is too long to read");
    add(&a->text, "%s%s", before, said);
    a->from[a->length++] = t;
}
/* the tokens FROM up to TO, with THING for each that is NAME */
static void again_all(Again *a, const Reading *r, int from, int to, const char *name, const char *thing) {
    for (int t = from; t < to; t++) {
        const Token *token = &r->tokens.at[t];
        bool it = name && token->kind == WORD && !strcmp(token->text, name);
        again(a, r, a->length ? gap(r, t) : "", it ? thing : token->kind == STRING ? form("\"%s\"", token->text) : token->text, t);
    }
}
/* the reading of it; false when it has other tokens than it was written with */
static bool read_again(const Again *a, Reading *r, Reading *sub) {
    *sub = apart(r, take(sizeof(Line)), a->text.at);
    return sub->tokens.length == a->length;
}
static void in_line(Node *node, const Again *a) { /* where NODE was read from, in the line */
    Asked asked = {a->text.at, (int *)a->from, a->length};
    placed_in(node, &asked);
}
/* TEXT with each name that was brought in as the sentence has it */
static const char *as_named(const Reading *r, const char *text) {
    each(Brought, own, &r->own) {
        Text out = {0};
        for (const char *at; (at = strstr(text, own->thing)); text = at + strlen(own->thing)) add(&out, "%.*s%s", (int)(at - text), text, own->name);
        text = form("%s%s", out.at ? out.at : "", text);
    }
    return text;
}
/* ONE, a reading of a part that was written again, as a part of the line */
static Alt *as_part(Reading *sub, Alt *one, const Again *a, bool closed) {
    Alt *alt = take(sizeof *alt);
    *alt = *one, alt->made = built(sub, one), alt->paren |= closed;
    in_line(alt->made, a);
    alt->pretty = as_named(sub, alt->pretty);
    alt->from = a->from[one->from], alt->to = a->from[one->to - 1] + 1;
    return alt;
}
/* the phrase as it was written again in WHOLE, with what the name is in read with the name */
static void said_so(const Owner *o, const Tokens *pattern, int from, int to, const Again *whole, Reading *sub, const Places *at, const char *name, const char *thing, List *out) {
    Reading *r = o->r;
    Again inner = {0};
    Reading own, around = *r;
    Brought *brought = take(sizeof *brought);
    *brought = (Brought){name, thing, r->line}, around.own = (List){0};
    push(&around.own, brought);
    each(Brought, other, &r->own) push(&around.own, other);
    int first = at->from[o->in], last = at->to[o->in];
    again_all(&inner, sub, first, last, name, thing);
    if (!read_again(&inner, &around, &own)) return;
    for (int i = 0; i < inner.length; i++) inner.from[i] = whole->from[inner.from[i]];
    List *all[8] = {0};
    int pick[8] = {0}, turn;
    for (int n = 0; n < o->word->takes; n++) {
        if (n == o->name) continue;
        all[n] = n == o->in ? readings(&own, 0, own.tokens.length) : readings(sub, at->from[n], at->to[n]);
        if (!all[n]->length) return;
    }
    Saying say = {.r = r, .word = o->word, .shape = *o->word, .pattern = *pattern, .from = from, .to = to, .group = -1};
    say.shape.naming = o->name + 1;
    Places places = *at;
    places.split = from, places.special[o->name] = true;
    for (;;) {
        Alt *args[8] = {0};
        for (int n = 0; n < o->word->takes; n++) {
            if (n != o->name) { args[n] = as_part(n == o->in ? &own : sub, all[n]->at[pick[n]], n == o->in ? &inner : whole, n == o->in); continue; }
            args[n] = simple_alt(r, whole->from[at->from[n]], whole->from[at->from[n]] + 1, VARIABLE, ANY);
            args[n]->text = args[n]->canon = thing, args[n]->pretty = name;
        }
        Alt *alt = grouping(&say, &places, args);
        if (alt) keep(r, out, alt);
        for (turn = 0; turn < o->word->takes && (!all[turn] || ++pick[turn] == (int)all[turn]->length); turn++) pick[turn] = 0;
        if (turn == o->word->takes) return;
    }
}
/* the phrase with the name that token T says, after the letter or the word BEFORE */
static void named_at(const Owner *o, const Tokens *pattern, int from, int to, int t, const char *before, List *out) {
    Reading *r = o->r;
    bool beside = !is(r->tokens.at[t], before); /* `dx` */
    int next = beside ? t + 1 : t + 2;
    const char *name = beside ? r->tokens.at[t].text + strlen(before) : r->tokens.at[t + 1].text;
    bool twice = !strncmp(name, OWN, strlen(OWN));
    each(Brought, own, &r->own) twice |= !strcmp(own->name, name);
    if (twice) fail(((Brought *)r->own.at[r->own.length - 1])->line, "a name is brought in twice here, one inside the other: give one of them another name");
    const char *thing = form(OWN "%s_%d", name, r->tokens.at[t].at);
    if (find(r->scope, thing, NULL) < 0) {
        name_it(r->scope, thing, NULL);
        while (r->scope->written.length < r->scope->names.length) push(&r->scope->written, NULL);
        r->scope->written.at[r->scope->names.length - 1] = (void *)name;
    }
    Again whole = {0};
    Reading sub;
    again_all(&whole, r, from, t, NULL, NULL);
    again(&whole, r, " ", before, t), again(&whole, r, " ", thing, next - 1);
    for (int i = next; i < to; i++) again_all(&whole, r, i, i + 1, NULL, NULL);
    if (!read_again(&whole, r, &sub)) return;
    Word shape = *o->word;
    shape.naming = o->name + 1;
    List found = {0};
    Places start = {.split = -1};
    places_of(&sub, &shape, pattern, 0, 0, sub.tokens.length, -1, &start, &found);
    each(Places, at, &found) said_so(o, pattern, from, to, &whole, &sub, at, name, thing, out);
}
/* the word of PATTERN before the place NAME, and what it is there */
static const char *before_its_name(const Tokens *pattern, int name) {
    int p = 1, n;
    while (p < pattern->length && !(is_slot(pattern->at[p].text, &n) && n == name)) p++;
    return pattern->at[p - 1].text;
}
/* the name that token T brings in after BEFORE, `x` of `dx` and of `for x`, or NULL */
static const char *brought_at(const Reading *r, int t, int to, const char *before) {
    const Token *token = &r->tokens.at[t];
    if (token->kind != WORD) return NULL;
    if (!strcmp(token->text, before) && t + 1 < to && r->tokens.at[t + 1].kind == WORD) return r->tokens.at[t + 1].text;
    bool beside = !before[1] && *token->text == *before && isalpha((unsigned char)token->text[1]); /* one letter may have the name right beside it */
    return beside ? token->text + 1 : NULL;
}
static void with_own_name(Reading *r, int from, int to, List *out) {
    const List words = speaking(r->program, OWNS);
    each(Word, word, &words) {
        each(Tokens, pattern, &word->patterns) {
            if (!is(r->tokens.at[from], pattern->at[0].text) || !sees(r->line, word)) continue;
            const Owner owner = {r, word, place_of_fact(word, "own name"), place_of_fact(word, "own name in")};
            const char *before = before_its_name(pattern, owner.name);
            for (int t = from + 1, depth = 0; t < to; t++) {
                depth += step(r->tokens.at[t]);
                if (!depth && brought_at(r, t, to, before)) named_at(&owner, pattern, from, to, t, before, out);
            }
        }
    }
}
/* whether the line has each word of PATTERN, a phrase of WORD that brings in a name, in their order, and that name (NAMED) */
static bool is_all_there(const Reading *r, const Word *word, const Tokens *pattern, bool *named) {
    const char *before = before_its_name(pattern, place_of_fact(word, "own name"));
    int p = 0, n;
    for (int t = 0; t < r->tokens.length; t++) {
        bool brings = p && brought_at(r, t, r->tokens.length, before);
        *named |= brings;
        if (p == pattern->length) continue;
        if (is(r->tokens.at[t], pattern->at[p].text) || (brings && pattern->at[p].text == before)) p++;
        while (p < pattern->length && is_slot(pattern->at[p].text, &n)) p++;
    }
    return p == pattern->length;
}
/* how the first phrase is written that starts as token AT does and brings in a name, when no such phrase is all there; NULL when one is, or none is meant */
static const char *one_to_finish(const Reading *r, int *at) {
    const List words = speaking(r->program, OWNS);
    const char *way = NULL;
    bool named = false;
    each(Word, word, &words) {
        if (!sees(r->line, word)) continue;
        for (size_t k = 0; k < word->patterns.length; k++) {
            const Tokens *pattern = word->patterns.at[k];
            int start = 0;
            while (start < r->tokens.length && !is(r->tokens.at[start], pattern->at[0].text)) start++;
            if (start == r->tokens.length || (*at >= 0 && !is(r->tokens.at[*at], pattern->at[0].text))) continue;
            if (is_all_there(r, word, pattern, &named)) return NULL;
            *at = start;
            if (!way) way = strchr(word->line->text, ' ') + 1; /* as it is written, after `def` or `machine` */
        }
    }
    return named ? way : NULL;
}
/* whether token T is a name that the line brings in, or what brings it in: when the line does not read, it is not that the name was never set */
static bool is_brought_in(const Reading *r, int t) {
    const List words = speaking(r->program, OWNS);
    each(Word, word, &words) {
        if (!sees(r->line, word)) continue;
        each(Tokens, pattern, &word->patterns) {
            const char *before = before_its_name(pattern, place_of_fact(word, "own name"));
            bool starts = false;
            for (int i = 0; i < r->tokens.length; i++) {
                starts |= is(r->tokens.at[i], pattern->at[0].text);
                const char *name = starts && i ? brought_at(r, i, r->tokens.length, before) : NULL;
                if (name && (i == t || !strcmp(name, r->tokens.at[t].text))) return true;
            }
        }
    }
    return false;
}
