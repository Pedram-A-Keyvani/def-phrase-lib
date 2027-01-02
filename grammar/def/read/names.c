/* The names that lines set, and a part of a thing used as one. */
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
static void in_place(Line *line, Node *node, bool alone) {
    if (node->what == CALL && node->naming && !alone && !reads_each(node->word) && !has_fact(node->word, "own name")) fail(line, "a name cannot be set in the middle of a sentence");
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
