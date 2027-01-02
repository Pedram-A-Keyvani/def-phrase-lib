/* Why a line cannot be read: what to say instead of "no word fits it". */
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
static void check_mistakes(const Reading *r) { check_written(r, false); }
static void check_examples(const Reading *r) { check_written(r, true); }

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
        if (known || is_brought_in(r, t) || (line->source->kernel && !strcmp(line->source->kernel, token.text))) continue;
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
/* a phrase that brings in a name, `∫ x² dx from 0 to 3`, with a part of it left out */
static void check_own_name(const Reading *r) {
    int at = -1;
    const char *way = one_to_finish(r, &at);
    if (way) FAIL_AT(r->line, r->tokens.at[at], "a part is left out here: it is written as `%s`", way);
}
static void say_why(Reading *r) {
    check_each(r);
    check_entries(r);
    check_brackets(r);
    check_mistakes(r), check_examples(r);
    check_own_name(r);
    check_question(r);
    check_block(r);
    check_two_steps(r);
    check_words(r);
    check_ends(r);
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
