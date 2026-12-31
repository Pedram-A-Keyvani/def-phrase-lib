/* A sentence about the one before it, `it did not work?` and `until it ...`, and one that changes a part of a thing. */
/* the word of a question about the line before it, `it did not work?`, that LINE is, or NULL */
static Word *about_before(const Program *program, const Line *line, const Tokens *tokens) {
    int length = tokens->length - (tokens->length && is(tokens->at[tokens->length - 1], "?")), n;
    const List words = speaking_of_before(program, false);
    each(Word, word, &words) {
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
    const List words = speaking_of_before(program, true);
    each(Word, word, &words) {
        if (!sees(line, word)) continue;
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
/* ---- A question about the line before it: `it did not work?`. Its word's phrase starts with a later
 * place, which the line leaves out: that place is the line before, with all that is under it. */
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
