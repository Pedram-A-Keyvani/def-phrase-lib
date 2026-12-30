/* The body of a `machine` (grammar/machine/machine.def): a `given` line for each version of the word, with the C under it, and under its
 * proofs what it `answers`. The kernel is told the kinds and where the C is, and knows none of these words. */

/* `Answers int or float.`: what the compiler may work out itself, in place of the C */
static bool is_answers(const Line *line) { return !strncmp(line->text, "answers ", 8); }
static void read_answers(Word *word, const Line *line) {
    static const struct { const char *name; unsigned kind; } asked[] = {{"nothing", NOTHING}, {"bool", BOOL}, {"int", INT}, {"float", FLOAT}, {"text", TEXT}, {"list", LIST | AS_READ}, {"table", TABLE}};
    static const char *signs[] = {"+", "-", "*", "/", "%", "<", "<=", ">", ">="};
    Tokens tokens = tokens_of(line, line->text);
    const char *first = tokens.at[1].text;
    if (word->answered) fail(line, "a word `answers` one thing");
    word->answered = line;
    for (size_t k = 0; k < sizeof signs / sizeof *signs; k++)
        if (tokens.length == 2 && !strcmp(first, signs[k])) word->as_c = signs[k];
    if (!word->as_c) word->answers = !strcmp(first, "and") ? ASKS_AND : !strcmp(first, "or") ? ASKS_OR : !strcmp(first, "not") ? ASKS_NOT : ASKS_KIND;
    if (word->takes != (word->as_c || word->answers == ASKS_AND || word->answers == ASKS_OR ? 2 : 1)) fail(line, "`answers %s` does not fit this phrase", first);
    for (int t = 1; word->answers == ASKS_KIND && t < tokens.length; t += 2) {
        unsigned kind = 0;
        for (size_t k = 0; k < sizeof asked / sizeof *asked; k++)
            if (!strcmp(tokens.at[t].text, asked[k].name)) kind = asked[k].kind;
        if (!kind || (t + 1 < tokens.length && strcmp(tokens.at[t + 1].text, "or"))) fail(line, "`answers` names kinds with `or` between, or `and`, `or`, `not`, or a sign of C as `+` or `<`");
        word->asks |= kind;
    }
}
/* `given int, value kept, gives int or float`: the kinds of the places, in order, and of what the C under it gives */
static void read_given(Word *word, Line *line) {
    if (line->wrong) note(line->wrong->help), fail(line->wrong->line, "%s", line->wrong->said);
    Tokens tokens = tokens_of(line, line->text);
    if (!tokens.length || strcmp(tokens.at[0].text, "given")) fail(line, "a C body is made of `given` lines");
    unsigned keeps = 0, blocks = block_places(word), later = later_places(word);
    bool first = !word->versions.length;
    Version *version = version_added(word, line);
    int t = 1, taken = 0;
    while (taken < word->takes && blocks & 1u << taken) taken++; /* a block has no kind */
    while (t < tokens.length && strcmp(tokens.at[t].text, "gives")) {
        const char *said = tokens.at[t++].text;
        if (!strcmp(said, ",") || (!strcmp(said, "nothing") && !word->takes)) continue;
        if (!strcmp(said, "list") && t + 1 < tokens.length && !strcmp(tokens.at[t].text, "of")) { /* a list of one kind, left as one */
            said = form("list of %s", tokens.at[t + 1].text), t += 2;
            if (!kind_named(said)) fail(line, "a list is of int, float, text or bool");
        }
        const char *kind = kind_named(said);
        bool put_there = taken < word->takes && later & 1u << taken; /* run where the C puts it: a question, or a step */
        if (kind && !strcmp(kind, "bool") && !put_there && decides_place(word) != taken) kind = NULL;
        if (kind && !strcmp(kind, "nothing") && !put_there) kind = NULL;
        if (!kind || taken >= word->takes) fail(line, "`given` lists one kind for each argument, in order");
        if (t < tokens.length && !strcmp(tokens.at[t].text, "kept")) { /* the C takes the value over */
            t++;
            if (!strcmp(kind, "int") || !strcmp(kind, "float") || !strcmp(kind, "bool") || !strcmp(kind, "nothing") || put_there)
                fail(line, "`kept` follows a kind that is not a plain number or truth, in a place worked out before the word runs");
            keeps |= 1u << taken;
        }
        version->given[taken++] = kind;
        while (taken < word->takes && blocks & 1u << taken) taken++;
    }
    if (taken != word->takes) fail(line, "`given` lists one kind for each argument, in order");
    for (; t < tokens.length; t += 2) { /* gives KIND, or gives KIND or KIND ..., or the later places it gives */
        if (t + 1 >= tokens.length || ((version->gives || version->gives_places) && strcmp(tokens.at[t].text, "or"))) fail(line, "`gives` names a kind, or kinds with `or` between");
        const char *said = tokens.at[t + 1].text, *found = kind_named(said);
        for (int n = 0; !found && n < word->takes; n++)
            if (later & ~blocks & 1u << n && !strcmp(said, word->names[n])) version->gives_places |= 1u << n;
        if (version->gives_places && !found) continue;
        if (!found) fail(line, "unknown kind %s", said);
        push(&version->among, (void *)found);
        version->gives = version->among.length > 1 ? "value" : found;
    }
    if (version->gives && !strcmp(version->gives, "nothing")) version->gives = NULL;
    if (!first && keeps != word->keeps) fail(line, "every `given` line keeps the same places: `kept` after each, or after none");
    word->keeps = keeps;
}
/* the C of a word with places worked out later is written where the word is used: `return` there would end the word around it */
static void no_return(const List *lines) {
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        size_t length = strlen("return");
        for (const char *at = strstr(line->text, "return"); at; at = strstr(at + length, "return"))
            if ((at == line->text || strchr(" ;{(", at[-1])) && strchr(" ;(", at[length])) fail(line, "a word with a place that is worked out later, or is under it, is written where it is used: give its value with `GIVE(...)`, as `return` would end the word around it");
        no_return(&line->below);
    }
}
static void read_machine(Word *word, const List *lines) {
    for (size_t i = 0; i < lines->length; i++) {
        if (is_answers(lines->at[i])) fail(lines->at[i], "what a word `answers` is a promise of its C: it goes under its `Proofs:`");
        read_given(word, lines->at[i]);
        if (later_places(word)) no_return(&((Line *)lines->at[i])->below);
    }
    if (!word->versions.length) fail(word->line, "a C body needs a `given` line");
    List proofs = word->proofs;
    word->proofs = (List){0};
    for (size_t i = 0; i < proofs.length; i++) {
        if (is_answers(proofs.at[i])) read_answers(word, proofs.at[i]);
        else push(&word->proofs, proofs.at[i]);
    }
}
