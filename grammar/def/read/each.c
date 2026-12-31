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
