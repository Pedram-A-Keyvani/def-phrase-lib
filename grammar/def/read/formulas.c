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
        changes(&body->sees_all, sizeof body->sees_all), body->sees_all = true;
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
