/* What a place takes, what a word gives, and whether a word fits what its places are given. */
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
static bool plain_truth(const Alt *alt) { return alt->paren || alt->to - alt->from == 1 || (alt->word && has_fact(alt->word, "is a value")); }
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
static bool known_fact(const char *name) {
    static const char *const known[] = {"within", "is a value", "raised", "own name", "own name in", "slope", "is the slope", "slope tried", "slope there", "slope else"};
    for (size_t i = 0; i < sizeof known / sizeof *known; i++) if (!strcmp(known[i], name)) return true;
    return false;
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
            if (!known_fact(fact->name) && !read_where_set(fact->line->file, fact->name))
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
