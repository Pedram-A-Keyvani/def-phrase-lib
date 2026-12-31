/* The small parts of a line: names, tables written with brackets, and words that take words as written. */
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
