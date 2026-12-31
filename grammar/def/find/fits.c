/* The line to write: the words asked for, shaped as phrases. A clause of the text is matched against
 * every phrase: its words in order (a plural or a slip will do, and a word left out costs a little),
 * each place taking the words written there or another phrase. */
static Fit *fit_like(const Fit *fit, const char *text) {
    Fit *new = take(sizeof *new);
    if (fit) *new = *fit;
    new->text = text;
    return new;
}
static Fit *fit_worth(double score, const char *text) {
    Fit *fit = fit_like(NULL, text);
    fit->score = score;
    return fit;
}
static void add_use(List *uses, const char *use) { if (!has(uses, use)) push(uses, (void *)use); }
static void add_uses(List *uses, const List *more) { for (size_t u = 0; u < more->length; u++) add_use(uses, more->at[u]); }
/* the resource that brings what the file at PATH has to FROM, which asks for many */
static const char *resource_of(const char *from, const char *path) {
    static Map resources;
    static const char *asker = "";
    if (!same_text(asker, from)) resources = (Map){0}, asker = from;
    const char *use = map_get(&resources, path);
    if (!use) map_put(&resources, path, (void *)(use = use_name(from, path)));
    return use;
}
/* what a file needs to say SHAPE */
static void add_use_of(List *uses, const Shape *shape, const char *from) {
    if (shape && !shape->in_scope) add_use(uses, resource_of(from, shape->word->line->source->path));
}
/* `resource lib/math`, `resources lib/math, lib/lists`; "" when there are none */
static const char *uses_said(const List *uses) {
    Text out = {0};
    for (size_t u = 0; u < uses->length; u++) add(&out, "%s%s", u ? ", " : uses->length > 1 ? "resources " : "resource ", (char *)uses->at[u]);
    return out.length ? out.at : "";
}
/* PIECE after what OUT has, with a space where one belongs */
static void add_piece(Text *out, const char *piece) {
    const bool tight = !out->length || AMONG(piece, ((const char *[]){",", ")", "]", ":"})) || strchr("([", out->at[out->length - 1]);
    add(out, "%s%s", tight ? "" : " ", piece);
}
static const char *token_said(const Token *token) { return token->kind == STRING ? form("\"%s\"", token->text) : token->text; }
static const char *quoted(const char *text) { return form("\"%s\"", text); }
static bool is_it(const Token *token) { return !strcasecmp(token->text, "it"); }

static size_t span_at(const Clause *c, int from, int to) { return (size_t)from * (c->length + 1) + to; }
/* what a value alone is in a plan: a name it gave, or a text */
static void in_a_plan(Fit *fit, const Token *token) {
    if (has(&plan->names, lower(token->text))) fit->score = 0.8; /* `count` the plan named, not `count of` */
    else if (!is_it(token)) fit->text = quoted(fit->text); /* `say fine`, `at apples`: a word it never named is a text */
}
static Fit *write_out(const Clause *c, int from, int to) {
    const bool joined = is_joint(&c->tokens[from]); /* `and read it` starts another step */
    while (from < to - 1 && c->little[from]) from++;
    Text out = {0};
    int content = 0;
    bool words = true;
    for (int i = from; i < to; i++) {
        const Token *t = &c->tokens[i];
        add_piece(&out, token_said(t));
        content += (!c->little[i] || is_it(t)) && !is_mark(t); /* `say it` says the value before */
        words &= t->kind == WORD && !is_joint(t); /* `a and b` is two things */
    }
    const Token *first = &c->tokens[from];
    Fit *fit = fit_worth(content > 1 ? -0.5 * (content - 1) : content ? 0 : -1.5, out.at); /* a value is a word: more are likely phrases, and `the` is none */
    if (is_mark(first) && !same_text(first->text, "(")) fit->score -= 1;
    if (words && content > 1) fit->score = -0.2, fit->text = quoted(out.at); /* `say too big` says a text */
    if (plan && content == 1 && to - from == 1 && first->kind == WORD) in_a_plan(fit, first);
    if (joined) fit->score -= 2;
    return fit;
}
/* the words from..to as they are written, without the little words in front: `the list` is `list` */
static Fit *as_written(Clause *c, int from, int to) {
    Fit **written = &c->written[span_at(c, from, to)];
    return *written ? *written : (*written = write_out(c, from, to));
}
/* the name in the words from..to, which are words only: the last of them, as `a list of numbers` names `numbers` */
static Fit *name_in(Clause *c, int from, int to) {
    if (to - from > 5) return NULL; /* a name is said in a few words */
    const char *last = NULL;
    int content = 0;
    Text words = {0};
    for (int i = from; i < to; i++) {
        const Token *t = &c->tokens[i];
        if (t->kind != WORD || is_joint(t)) return NULL;
        if (!c->little[i]) add_piece(&words, last = t->text), content++;
    }
    if (!last) return NULL;
    Fit *fit = fit_worth(-0.1 * content, last); /* less than a word left out */
    fit->named_from = content > 1 ? words.at : NULL;
    return fit;
}
/* whether the brackets in the words from..to match, and in WHOLE whether they are all in one */
static bool brackets(const Clause *c, int from, int to, bool *whole) {
    int deep = 0;
    *whole = !strcmp(c->tokens[from].text, "(");
    for (int t = from; t < to; t++) {
        if (c->tokens[t].kind == STRING) continue;
        deep += !strcmp(c->tokens[t].text, "(") ? 1 : !strcmp(c->tokens[t].text, ")") ? -1 : 0;
        if (deep < 0) return false;
        if (!deep && t + 1 < to) *whole = false; /* `(a) + (b)` is not one bracket */
    }
    return !deep;
}
/* how well ASKED is WANTED: worked out once, and kept in its LIKES */
static double like_to(double *likes, const Token *asked, const PhraseWord *wanted) {
    double *like = &likes[wanted->number];
    const Token word = {.kind = wanted->kind, .text = wanted->text};
    return *like >= 0 ? *like : (*like = token_like(asked, &word));
}
static double like_at(const Clause *c, int t, const PhraseWord *wanted) { return like_to(c->likes[t], &c->tokens[t], wanted); }
static Fit *best_phrase(Clause *c, int from, int to);
/* what fills a place from..to: another phrase, or the words as written */
static Fit *place_fit(Clause *c, int from, int to) {
    bool whole;
    if (!brackets(c, from, to, &whole)) return NULL;
    const Fit *inside = whole && to - from > 2 ? place_fit(c, from + 1, to - 1) : NULL;
    if (inside && inside->shape) { /* `(dx squared + dy squared)`: what is in the brackets, in them */
        Fit *fit = fit_like(inside, form("(%s)", inside->text));
        fit->shape = NULL;
        return fit;
    }
    Fit *phrase = best_phrase(c, from, to), *written = as_written(c, from, to);
    if (phrase && phrase->shape->word->naming) phrase = NULL; /* a name is not set in the middle of a sentence */
    return phrase && phrase->score > written->score ? phrase : written;
}

/* How well one phrase covers the words from..to: its words in order, a place taking one or more words. A step is the best way on
 * from word P of the phrase at word T of the clause. */
typedef struct { double score; int next; Fit *fill; bool over; /* a little word of the text passed, the phrase's word still to come */ } Step;
typedef struct { Clause *c; const Shape *shape; int from, to, width; Step *table; } Cover;
static const double NO_WAY = -1e9;
static Step *step_at(const Cover *v, int p, int t) { return &v->table[p * v->width + (t - v->from)]; }
/* SCORE and then what is best from word P at word NEXT on, when that is better than HERE */
static void step_to(const Cover *v, Step *here, double score, int p, int next, Fit *fill) {
    const double rest = step_at(v, p, next)->score;
    if (rest > NO_WAY && score + rest > here->score) *here = (Step){score + rest, next, fill, false};
}
/* whether place N of a word takes a name: the place that has its name (`NAME is VALUE`), or one called NAME */
static bool name_place(const Word *word, int n) { return n == word->naming - 1 || (word->names[n] && !strncmp(word->names[n], "NAME", 4)); }
/* `ⁿ`, a sign that is a place: itself, and nothing else */
static void step_over_sign(const Cover *v, int p, int t, int n) {
    const Token *token = &v->c->tokens[t];
    if (t < v->to && token->kind == SIGN && same_text(token->text, v->shape->word->sign[n])) step_to(v, step_at(v, p, t), 1, p + 1, t + 1, fit_worth(1, token->text));
}
/* a place the words do not fill keeps its name, `PATH`, or is the value just named: `the average` of the numbers */
static void step_over_blank(const Cover *v, int p, int t, int n) {
    if (!v->shape->word->names[n] || step_at(v, p + 1, t)->score <= NO_WAY) return;
    const Token *next = t < v->c->length ? &v->c->tokens[t] : NULL;
    const bool filled = plan && plan->recent && !name_place(v->shape->word, n) && (!next || is_mark(next) || v->c->little[t]); /* no words that fill it come next */
    Fit *blank = filled ? fit_worth(0.2, plan->recent) : fit_worth(-0.7, v->shape->word->names[n]);
    step_to(v, step_at(v, p, t), blank->score, p + 1, t, blank);
}
static void step_over_place(const Cover *v, int p, int t, int n) {
    step_over_blank(v, p, t, n);
    for (int end = t + 1; end <= v->to; end++) {
        /* a little word between the phrase's words is passed, not swallowed into the place:
         * `number in a list` says a place is `number`, then `in ...` fits the words after */
        if ((end < v->to && v->c->little[end - 1] && !is_it(&v->c->tokens[end - 1])) || step_at(v, p + 1, end)->score <= NO_WAY) continue;
        Fit *fill = place_fit(v->c, t, end);
        if (fill && name_place(v->shape->word, n) && (fill->shape || strpbrk(fill->text, " \""))) fill = name_in(v->c, t, end); /* a name is one word */
        if (fill) step_to(v, step_at(v, p, t), fill->score, p + 1, end, fill);
    }
}
static void step_over_word(const Cover *v, int p, int t) {
    const PhraseWord *wanted = v->shape->words[p];
    Step *here = step_at(v, p, t);
    const bool content = wanted->counts;
    if (t < v->to && v->c->little[t]) { /* a little word between the phrase's words: `to a file` is `to file` */
        const double over = step_at(v, p, t + 1)->score;
        if (over > NO_WAY && over - 0.1 > here->score) *here = (Step){over - 0.1, t + 1, NULL, true};
    }
    step_to(v, here, content ? -1 : !p && article(&v->shape->pattern->at[p]) ? -0.1 : -0.8, p + 1, t, NULL); /* left out: `sum of numbers` is `the sum of numbers` */
    const double like = t < v->to ? like_at(v->c, t, wanted) : 0;
    if (like > 0) step_to(v, here, like * (content ? 1 : 0.3), p + 1, t + 1, NULL);
}
static void cover(const Cover *v) {
    const Tokens *pattern = v->shape->pattern;
    for (int p = pattern->length; p >= 0; p--)
        for (int t = v->to; t >= v->from; t--) {
            step_at(v, p, t)->score = p == pattern->length && t == v->to ? 0 : NO_WAY;
            if (p == pattern->length) continue;
            const Token *wanted = &pattern->at[p];
            int n;
            if (v->shape->words[p]) step_over_word(v, p, t);
            else if (!is_place(wanted, &n)) continue;
            else if (wanted->kind == SIGN) step_over_sign(v, p, t, n);
            else step_over_place(v, p, t, n);
        }
}

/* What was said of a phrase's own words: a phrase with no places is a word of its own, and `eight` is no slip of `height` */
typedef struct { bool said, left_out, slip, places; } Own;
/* the text of a place, and what filled it, put with FIT */
static const char *place_said(Fit *fit, const Fit *fill, bool names, bool last) {
    if (names && !fit->named) fit->named = fill->text, fit->named_from = fill->named_from;
    add_uses(&fit->uses, &fill->uses);
    if (!fill->shape || last) return fill->text;
    fit->score -= 0.05; /* a phrase in the middle keeps to itself, and is harder to read */
    return form("(%s)", fill->text);
}
/* the line that a cover gives FIT */
static const char *line_covered(const Cover *v, Fit *fit, Own *own) {
    const Tokens *pattern = v->shape->pattern;
    Text out = {0};
    for (int p = 0, t = v->from; p < pattern->length; p++) {
        const Step *step = step_at(v, p, t);
        for (; step->over; step = step_at(v, p, t)) t = step->next;
        const Token *wanted = &pattern->at[p];
        const bool written = step->next > t;
        int n;
        if (is_place(wanted, &n)) {
            add_piece(&out, place_said(fit, step->fill, name_place(v->shape->word, n), p + 1 == pattern->length));
            own->places = true;
        } else {
            add_piece(&out, token_said(wanted));
            own->said |= written && v->shape->words[p]->counts, own->left_out |= !written;
            own->slip |= written && wanted->kind == WORD && like_at(v->c, t, v->shape->words[p]) < 0.9;
        }
        t = step->next;
    }
    return out.at ? out.at : "";
}
/* TEXT asked, with its `?` */
static const char *as_asked(const char *text) { return *text && text[strlen(text) - 1] == '?' ? text : form("%s?", text); }
static Fit *shape_fit(Clause *c, const Shape *shape, int from, int to) {
    Cover v = {c, shape, from, to, to - from + 1, NULL};
    v.table = take((size_t)(shape->pattern->length + 1) * v.width * sizeof *v.table);
    cover(&v);
    if (v.table->score <= NO_WAY) return NULL;
    Fit *fit = fit_worth(v.table->score, NULL);
    fit->shape = shape;
    add_use_of(&fit->uses, shape, c->from);
    Own own = {0};
    const char *line = line_covered(&v, fit, &own);
    if ((shape->only_little ? own.left_out : !own.said) || (own.slip && !own.places)) return NULL;
    if (shape->only_little && shape->word->naming) fit->score += 0.5; /* `total is 0`: its little words are all it has */
    fit->text = asks_before(shape->word) ? as_asked(line) : line;
    return fit;
}

/* whether a word of a phrase says something: no place, no text, no little word */
static bool says_much(const PhraseWord *word) { return word && word->counts && word->kind != STRING; }
static bool has_nearly(const Clause *c, const PhraseWord *wanted, int from, int to) {
    for (int t = from; t < to; t++)
        if (like_at(c, t, wanted) > 0) return true;
    return false;
}
static bool has_token(const Clause *c, const PhraseWord *wanted, int from, int to) {
    for (int t = from; t < to; t++)
        if (!strcasecmp(c->tokens[t].text, wanted->text)) return true;
    return false;
}
/* whether a word of the phrase is among the words from..to: else it is not looked at there */
static bool may_fit(const Clause *c, const Shape *shape, int from, int to) {
    const Tokens *pattern = shape->pattern;
    bool raised = false, found = false;
    for (int t = from; t < to; t++) raised |= c->tokens[t].kind == SIGN;
    for (int p = 0; p < pattern->length; p++) {
        if (pattern->at[p].kind == SIGN && !raised) return false;
        found = found || (says_much(shape->words[p]) && has_nearly(c, shape->words[p], from, to));
    }
    if (!shape->only_little) return found;
    for (int p = 0; p < pattern->length; p++) /* `NAME is VALUE`: its little words are looked for */
        if (shape->words[p] && shape->words[p]->kind != STRING && !has_token(c, shape->words[p], from, to)) return false;
    return true;
}
static bool better_fit(const Fit *fit, const Fit *best) {
    return !best || fit->score > best->score || (fit->score == best->score && fit->shape->in_scope && !best->shape->in_scope);
}
static Fit *best_phrase(Clause *c, int from, int to) {
    const size_t key = span_at(c, from, to);
    if (c->done[key]) return c->best[key];
    c->done[key] = 1; /* while it is worked out, a place inside it takes no phrase of the same words */
    Fit *best = NULL;
    each(Shape, shape, &c->shapes) {
        Fit *fit = may_fit(c, shape, from, to) ? shape_fit(c, shape, from, to) : NULL;
        if (fit && better_fit(fit, best)) best = fit;
    }
    const Fit *later = from + 1 < to && c->little[from] ? best_phrase(c, from + 1, to) : NULL; /* `the sum of the list` is `sum of list` */
    if (later && (!best || later->score - 0.05 > best->score)) best = fit_like(later, later->text), best->score -= 0.05;
    return c->best[key] = best;
}
/* whether a line is a value only: a phrase of C that gives one, and names nothing */
static bool gives_value(const Fit *fit) {
    if (!fit->shape || fit->shape->block || fit->shape->word->naming || fit->shape->word->reads != BODY_VERSIONS) return false;
    for (size_t v = 0; v < fit->shape->word->versions.length; v++)
        if (((Version *)fit->shape->word->versions.at[v])->gives) return true;
    return false;
}
