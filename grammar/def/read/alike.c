/* ---- choosing between words written alike */

/* what this file calls a file it uses: as its resources name it */
static const char *library_of_source(const Line *line, const Source *source) {
    if (package_of(source->path) != package_of(line->file)) return use_name(line->file, source->path);
    const char *file = source->path, *here = line->source ? line->source->path : "";
    const char *slash = strrchr(here, '/');
    if (slash && !strncmp(file, here, slash - here + 1)) file += slash - here + 1; /* by its place from this file */
    if (!strncmp(file, "./", 2)) file += 2;
    size_t length = strlen(file);
    return length > 4 && !strcmp(file + length - 4, ".def") ? copy(file, length - 4) : file;
}
/* the file this line's file uses by NAME, or the file itself; NULL for none */
static Source *library_named(const Line *line, const char *name) {
    Source *here = line->source;
    if (!here) return NULL;
    for (size_t i = 0; i <= here->uses.length; i++) {
        Source *source = i < here->uses.length ? here->uses.at[i] : here;
        if (!strcmp(library_of_source(line, source), name) || !strcmp(use_name(line->file, source->path), name)) return source;
    }
    return NULL;
}
/* the names this file can choose: for an error that names one it cannot */
static const char *libraries_here(const Line *line) {
    Text out = {0};
    for (size_t i = 0; i < line->source->uses.length; i++) {
        const char *name = library_of_source(line, line->source->uses.at[i]);
        if (!out.length || !strstr(form(", %s, ", out.at), form(", %s, ", name))) add(&out, "%s%s", out.length ? ", " : "", name);
    }
    return out.length ? out.at : "none";
}
/* where a file comes in a choice, the nearest choice first; past the end when it is in none */
static int rank_of(const Choice *choice, const Source *source) {
    int rank = 0;
    for (; choice; choice = choice->outer)
        for (size_t i = 0; i < choice->sources.length; i++, rank++)
            if (choice->sources.at[i] == source) return rank;
    return 1 << 30;
}
/* the choice for the part of the line from FROM to TO: the innermost (... from NAME) around it */
static Choice *choice_for(const Reading *r, int from, int to) {
    const Chosen *in = NULL;
    for (int c = 0; c < r->chosen_count; c++) {
        const Chosen *it = &r->chosen[c];
        if (it->start <= from && to <= it->end && (!in || it->open > in->open)) in = it;
    }
    return in ? in->choice : r->choice;
}
/* whether the choice takes another word written like word NUMBER, from a file it puts first */
static bool hidden(Reading *r, size_t number, int from, int to) {
    Choice *choice = choice_for(r, from, to);
    if (!choice) return false;
    const List *words = &r->program->words;
    if (choice->seen_from != r->line->source || choice->seen_within != r->line->within || !choice->hidden) {
        choice->hidden = take(words->length + 1);
        choice->seen_from = r->line->source, choice->seen_within = r->line->within;
        for (size_t i = 0; i < words->length; i++) {
            const Word *one = words->at[i];
            if (!sees(r->line, one)) continue;
            int rank = rank_of(choice, one->line->source);
            for (size_t j = 0; j < words->length && !choice->hidden[i]; j++) {
                const Word *other = words->at[j];
                choice->hidden[i] = other != one && rank_of(choice, other->line->source) < rank && sees(r->line, other) && same_shape(one, other);
            }
        }
    }
    return choice->hidden[number];
}
/* the words of the line from token FROM to token TO, as written */
static const char *part_text(const Reading *r, int from, int to) {
    if (from >= to) return "";
    const Token *first = &r->tokens.at[from], *last = &r->tokens.at[to - 1];
    return copy(r->line->text + first->at, last->at + last->length - first->at);
}
/* the statements that choose between words written alike: each one whose hook sets `prefer`,
 * `prefer below`, or `prefer within` with `part`; made again when entries were declared since */
static struct { const Program *of; size_t declared; List choosers; } choosing;
static const List *choosers_of(const Program *program) {
    if (choosing.of == program && choosing.declared == program->declared.length) return &choosing.choosers;
    choosing.of = program, choosing.declared = program->declared.length, choosing.choosers = (List){0};
    static const char *const PREFERS[] = {"prefer", "prefer below", "prefer within"};
    for (size_t i = 0; i < program->declared.length; i++) {
        const Declared *known = program->declared.at[i];
        if (strcmp(known->kind, "statement")) continue;
        Chooser chooser = {known->words, known->names, PREFER_AFTER, NULL, NULL, known->home};
        for (size_t f = 0; f + 1 < known->facts.length; f += 2) {
            const char *fact = known->facts.at[f], *value = known->facts.at[f + 1];
            for (int k = 0; k < 3; k++)
                if (!strcmp(fact, PREFERS[k])) chooser.prefers = (Prefers)k, chooser.files = value;
            if (!strcmp(fact, "part")) chooser.part = value;
        }
        if (!chooser.files) continue;
        if ((chooser.prefers == PREFER_WITHIN) != (chooser.part != NULL)) fail(NULL, "%s: `prefer within` goes with `part`: the words in the brackets that are read", known->home->path);
        Chooser *kept = take(sizeof *kept);
        *kept = chooser;
        push(&choosing.choosers, kept);
    }
    return &choosing.choosers;
}
/* whether a choosing statement reaches this line: declared in its file or a file it uses */
static bool reached_by(const Line *line, const Chooser *chooser) {
    if (line->source == chooser->home || (line->also && line->also == chooser->home)) return true;
    for (size_t i = 0; i < line->source->uses.length; i++)
        if (line->source->uses.at[i] == chooser->home) return true;
    return false;
}
/* what a hook wrote, with what the names of `words` took written in */
static const char *written_in(const Chooser *chooser, const char *said, const char **args) {
    for (int n = 0; n < 8 && chooser->names[n]; n++)
        if (!strcmp(said, chooser->names[n])) return args[n];
    Text out = {0};
    add(&out, "%s", "");
    for (const char *at = said; *at;) {
        int taken = -1;
        for (int n = 0; n < 8 && chooser->names[n] && taken < 0; n++) {
            size_t length = strlen(chooser->names[n]);
            if (!strncmp(at, chooser->names[n], length) && !isalnum((unsigned char)at[length])) taken = n;
        }
        if (taken < 0) { add(&out, "%c", *at++); continue; }
        add(&out, "%s", args[taken]);
        at += strlen(chooser->names[taken]);
    }
    return out.at;
}
/* the files a list of names says, `lib/math, lib/vectors`, as a choice; NULL when one is not used here */
static Choice *choice_of(const Line *line, const char *names, bool or_fail) {
    Choice *choice = take(sizeof *choice);
    for (const char *at = names; *at;) {
        at += strspn(at, " ,");
        size_t length = strcspn(at, ",");
        while (length && at[length - 1] == ' ') length--;
        if (length) {
            const char *name = copy(at, length);
            Source *source = library_named(line, name);
            if (!source && or_fail) fail(line, "this file does not use %s: it uses %s", name, libraries_here(line));
            if (!source) return NULL;
            push(&choice->sources, source);
        }
        at += length;
        at += strspn(at, " ");
    }
    return choice->sources.length ? choice : NULL;
}
/* whether tokens FROM..TO are written as a choosing statement's `words`, from its word P on; END[n]
 * is where what the n-th name took ends. A name takes one or more words, the fewest that fit first. */
static bool chooser_fits(const Reading *r, const Chooser *chooser, int p, int t, int to, int *ends) {
    if (p == chooser->words.length) {
        if (t != to || chooser->prefers != PREFER_WITHIN) return t == to;
        const char *args[8]; /* in brackets, only where it names files the line's file uses, and its part is whole */
        args_of(r, chooser, ends, args);
        for (int n = 0; n < 8 && chooser->names[n]; n++)
            if (!strcmp(chooser->names[n], chooser->part) && !balanced((Reading *)r, ends[2 * n], ends[2 * n + 1])) return false;
        return choice_of(r->line, written_in(chooser, chooser->files, args), false) != NULL;
    }
    Token word = chooser->words.at[p];
    int n = -1;
    for (int k = 0; k < 8 && chooser->names[k]; k++)
        if (word.kind == WORD && !strcmp(word.text, chooser->names[k])) n = k;
    if (n < 0) return t < to && r->tokens.at[t].kind != STRING && !strcmp(r->tokens.at[t].text, word.text) && chooser_fits(r, chooser, p + 1, t + 1, to, ends);
    for (int end = t + 1; end <= to; end++) {
        ends[2 * n] = t, ends[2 * n + 1] = end;
        if (chooser_fits(r, chooser, p + 1, end, to, ends)) return true;
    }
    return false;
}
/* what each name of a statement's `words` took on this line */
static void args_of(const Reading *r, const Chooser *chooser, const int *ends, const char **args) {
    for (int n = 0; n < 8; n++) args[n] = chooser->names[n] ? part_text(r, ends[2 * n], ends[2 * n + 1]) : NULL;
}
/* the line is a choosing statement: its choice, around OUTER, and whether it is for the lines under it */
static const char *unchosen; /* a line written as a choosing statement, naming files not used here: what it names */
static Choice *chosen_by_line(Reading *r, const Choice *outer, bool *below) {
    unchosen = NULL;
    const Program *program = r->program;
    for (size_t c = 0; c < choosers_of(program)->length; c++) {
        const Chooser *chooser = choosers_of(program)->at[c];
        int ends[16] = {0};
        if (chooser->prefers == PREFER_WITHIN || !reached_by(r->line, chooser) || !chooser_fits(r, chooser, 0, 0, r->tokens.length, ends)) continue;
        const char *args[8];
        args_of(r, chooser, ends, args);
        const char *files = written_in(chooser, chooser->files, args);
        Choice *choice = choice_of(r->line, files, false);
        if (!choice) { unchosen = files; continue; } /* not a file used here: may be a line of other words */
        choice->outer = outer;
        *below = chooser->prefers == PREFER_BELOW;
        return choice;
    }
    return NULL;
}
/* each bracket on the line written as a choosing statement's `words` that chooses within it */
static void find_chosen(Reading *r) {
    const Program *program = r->program;
    for (int open = 0; open < r->tokens.length; open++) {
        if (!is(r->tokens.at[open], "(")) continue;
        int close = open + 1;
        for (int depth = 1; close < r->tokens.length; close++) {
            depth += step(r->tokens.at[close]);
            if (!depth) break;
        }
        if (close >= r->tokens.length) continue;
        for (size_t c = 0; c < choosers_of(program)->length; c++) {
            const Chooser *chooser = choosers_of(program)->at[c];
            int ends[16] = {0};
            if (chooser->prefers != PREFER_WITHIN || !reached_by(r->line, chooser) || !chooser_fits(r, chooser, 0, open, close + 1, ends)) continue;
            const char *args[8];
            args_of(r, chooser, ends, args);
            Choice *choice = choice_of(r->line, written_in(chooser, chooser->files, args), false);
            int part = -1;
            for (int n = 0; n < 8 && chooser->names[n]; n++)
                if (!strcmp(chooser->names[n], chooser->part)) part = n;
            if (!choice || part < 0 || !balanced(r, ends[2 * part], ends[2 * part + 1])) continue;
            if (r->chosen_count == MOST_CHOSEN) fail(r->line, "too many choices in one sentence: say some of it in a sentence of its own");
            r->chosen[r->chosen_count++] = (Chosen){open, ends[2 * part], ends[2 * part + 1], choice};
            break;
        }
    }
    for (int c = 0; c < r->chosen_count; c++) { /* each choice is inside the next one around it, then the line's */
        const Chosen *around = NULL;
        for (int d = 0; d < r->chosen_count; d++) {
            const Chosen *it = &r->chosen[d];
            if (d != c && it->open < r->chosen[c].open && r->chosen[c].open < it->end && (!around || it->open > around->open)) around = it;
        }
        r->chosen[c].choice->outer = around ? around->choice : r->choice;
    }
}
/* ---- two words written alike: what each is, and how to keep one */

/* the first line of the comment just above line NUMBER of a file: what its writer says the word does */
static const char *comment_above(const char *path, int number) {
    List comment = comment_over(path, number);
    return comment.length ? comment.at[0] : "";
}
/* a kind as `given` writes it (`int or float`), in words */
static const char *kinds_in_words(const char *kinds) {
    static const char *words[][2] = {{"value", "any value"}, {"int", "a whole number"}, {"float", "a number"}, {"bool", "true or false"},
                                     {"text", "a text"}, {"list", "a list"}, {"table", "a table"}, {"range", "a range"}, {"stream", "texts made one at a time"}, {"nothing", "nothing"}};
    Text out = {0};
    add(&out, "%s", "");
    for (const char *at = kinds; *at;) {
        size_t length = strcspn(at, " ");
        const char *said = copy(at, length);
        for (size_t k = 0; k < sizeof words / sizeof *words; k++)
            if (!strcmp(said, words[k][0])) said = words[k][1];
        add(&out, "%s", said);
        at += length;
        if (*at) add(&out, " "), at++;
    }
    return out.at;
}
/* the library a word is in, as this line's file would name it under `resources` */
static const char *library_of(const Line *line, const Word *word) { return library_of_source(line, word->line->source); }
/* where a word is, what its writer says of it, and what it does: its versions, or its first lines */
static void tell_word(Text *out, const Line *line, const Word *word, bool mine) {
    const char *file = word->line->file;
    if (mine) add(out, "\n  yours, at %s:%d:", file, word->line->number);
    else add(out, "\n  %s's, at %s:%d:", library_of(line, word), file, word->line->number);
    const char *comment = comment_above(file, word->line->number);
    if (*comment) add(out, "\n      %s", comment);
    if (word->does == CCODE) {
        for (size_t v = 0; v < word->versions.length; v++) {
            const Version *version = word->versions.at[v];
            add(out, "\n      given ");
            for (int k = 0; k < word->takes; k++) add(out, "%s%s", k ? ", " : "", kinds_in_words(version->given[k]));
            add(out, ", it gives ");
            for (size_t k = 0; k < version->among.length; k++)
                add(out, "%s%s", k ? " or " : "", kinds_in_words(version->among.at[k]));
            if (!version->among.length) add(out, "%s", version->gives ? kinds_in_words(version->gives) : "nothing");
        }
        return;
    }
    add(out, "\n      %s", word->line->text);
    const List *below = &word->line->below;
    for (size_t k = 0; k < below->length && k < 3; k++) add(out, "\n          %s", ((Line *)below->at[k])->text);
    if (below->length > 3) add(out, "\n          ...");
}
/* two words with the same phrase, both seen by this line: say what each does, and how to keep one */
/* a choosing statement as it would be written here: its part the words that tie, its files FILE */
static const char *chooser_written(const Chooser *chooser, const char *part, const char *file) {
    Text out = {0};
    add(&out, "%s", "");
    for (int t = 0; t < chooser->words.length; t++) {
        const Token *token = &chooser->words.at[t];
        const char *said = token->text;
        if (chooser->part && !strcmp(said, chooser->part)) said = part;
        else if (token->kind == WORD) {
            for (int n = 0; n < 8 && chooser->names[n]; n++)
                if (!strcmp(said, chooser->names[n])) said = file;
        }
        bool tight = out.length && (out.at[out.length - 1] == '(' || !strcmp(said, ")") || !strcmp(said, ":"));
        add(&out, "%s%s", out.length && !tight ? " " : "", said);
    }
    return out.at;
}
static const Program *program_of_tie; /* the program whose line ties: its choosing statements */
/* how a line takes FIRST's or SECOND's: the statements the libraries declare for it */
static void ways_to_choose(Text *out, const Line *line, const char *part, bool mine, const char *first, const char *second) {
    bool any = false;
    const char *needs = NULL; /* the file that declares them, when this one does not use it */
    for (int prefers = PREFER_WITHIN; prefers >= PREFER_AFTER; prefers--) /* the statements the libraries declare for it */
        for (size_t c = 0; c < choosers_of(program_of_tie)->length; c++) {
            const Chooser *chooser = choosers_of(program_of_tie)->at[c];
            if ((int)chooser->prefers != prefers) continue;
            static const char *const FOR[] = {"for the lines after it", "for the lines under it", "for this part of the line"};
            add(out, "\n  - %s: %s", FOR[prefers], chooser_written(chooser, part, second));
            if (!reached_by(line, chooser) && !needs) needs = library_of_source(line, chooser->home);
            any = true;
            break;
        }
    if (needs) add(out, "\n  (these need the resource `%s`)", needs);
    if (any && !mine) add(out, "\n  (or the same with %s)", first);
    else if (any) add(out, "\n  (to take yours: the same with %s)", first);
    if (!any && !mine) add(out, "\n  - use only one of %s and %s in this file", first, second);
}
static _Noreturn void two_alike(const Line *line, const Word *a, const Word *b, const char *part) {
    if (b->line->source == line->source && a->line->source != line->source) { const Word *t = a; a = b, b = t; }
    bool mine = a->line->source == line->source, both_mine = mine && b->line->source == line->source;
    const char *phrase = phrase_text(a, 0);
    Text out = {0};
    add(&out, "Two words are written `%s`, and this line could mean either:", phrase);
    tell_word(&out, line, a, mine);
    tell_word(&out, line, b, both_mine);
    const char *first = library_of(line, a), *second = library_of(line, b);
    add(&out, "\nTo fix it, choose one:");
    if (both_mine)
        add(&out, "\n  - remove one of them (line %d or line %d)\n  - or give one a phrase of its own, and write that phrase where you mean it",
            a->line->number, b->line->number);
    else {
        if (mine) add(&out, "\n  - to use %s's everywhere: remove yours (line %d), or give yours a phrase of its own", second, a->line->number);
        ways_to_choose(&out, line, part, mine, first, second);
    }
    note(out.at);
    fail(line, "`%s` is two words here", phrase);
}
/* a name of this file that a phrase reads too: what each is, and how to take one */
static _Noreturn void name_or_phrase(const Line *line, const char *name, const Word *word) {
    const Line *set = name_line(line->source, name);
    bool mine = word->line->source == line->source;
    Text out = {0};
    add(&out, "`%s` is a name here, and `%s` reads it too, so this line could mean either:", name, phrase_text(word, 0));
    add(&out, "\n  your name");
    if (set) add(&out, ", set at %s:%d:\n      %s", set->file, set->number, set->text);
    tell_word(&out, line, word, mine);
    add(&out, "\nTo fix it, choose one:\n  - call the name something else%s", set ? form(" (line %d)", set->number) : "");
    if (mine) add(&out, "\n  - or give the def another sign (line %d)", word->line->number);
    else ways_to_choose(&out, line, name, true, library_of_source(line, line->source), library_of(line, word));
    note(out.at);
    fail(line, "`%s` has two meanings here", name);
}
/* the first name where A and B differ only in what it means; NULL when they differ in something else */
static const Alt *two_meanings(const Alt *a, const Alt *b) {
    if (a->twin && !strcmp(a->twin->canon, b->canon)) return a->says ? a : b;
    if (b->twin && !strcmp(b->twin->canon, a->canon)) return b->says ? b : a;
    if (a->word != b->word || !a->word) return NULL;
    const Alt *found = NULL;
    for (int i = 0; i < a->word->takes && !found; i++)
        if (a->at[i] && b->at[i]) found = two_meanings(a->at[i], b->at[i]);
    return found;
}
/* how many places the reading leaves out: `hello` where the phrase is `hello NAME`, or to the word before them */
static int left_out(const Alt *a) {
    int count = a->word && a->word->line && !!fact_in(&a->word->line->facts, "left out");
    count += a->said_once;
    for (int i = 0; a->word && i < a->word->takes; i++) count += a->at[i] ? left_out(a->at[i]) : 0;
    return count;
}
/* a place is left out only where nothing is there for it: `hello "Ada"` gives `hello NAME` its name */
static List fewest_left_out(const List *found) {
    List kept = {0};
    for (size_t i = 0, fewest = 0; i < found->length; i++) {
        size_t count = (size_t)left_out(found->at[i]);
        if (!i || count < fewest) fewest = count, kept.length = 0;
        if (count == fewest) push(&kept, found->at[i]);
    }
    return kept;
}
/* the one reading among these; NULL for none; an error for two */
static Node *chosen(Reading *r, List *all) {
    const List kept = fewest_left_out(all), *found = &kept;
    if (!found->length) return NULL;
    if (limits_off) check_limits(r->program, r->line, found->at[0]);
    if (found->length > 1 && loose != 2) {
        Alt *a = found->at[0], *b = found->at[1];
        for (size_t i = 1; i < found->length; i++) {
            const Alt *name = two_meanings(a, found->at[i]);
            if (name) program_of_tie = r->program, name_or_phrase(r->line, name->pretty, name->says);
        }
        if (!strcmp(a->pretty, b->pretty)) unlike(&a, &b);
        if (a->each != b->each) /* one list, or what is around it for each */
            fail(r->line, "`each` may stop here or reach further out: `%s` may be one value with a list in it, or a list of one for each. Say what is "
                          "said of each by a name, `the count of cheap, where cheap is each ... in ...`, or write `for each` with a line under it", span_text(r, a->from, a->to));
        if (!strcmp(a->pretty, b->pretty) && a->word && b->word && a->word != b->word && same_shape(a->word, b->word))
            program_of_tie = r->program, two_alike(r->line, a->word, b->word, part_text(r, a->from, a->to));
        if (!strcmp(a->pretty, b->pretty) && a->word && b->word && a->word != b->word)
            fail(r->line, "two words read this equally well: %s:%d and %s:%d", a->word->line->file, a->word->line->number, b->word->line->file, b->word->line->number);
        fail(r->line, "this sentence reads two ways: %s, and %s. Say a part of it by a name, `..., where part is ...`, or close one with a comma", a->pretty, b->pretty);
    }
    return built(r, found->at[0]);
}
static Node *expression(Reading *r, int from, int to) { return chosen(r, readings(r, from, to)); }
/* the lines below a line that is not a question: a word that runs them */
static Node *phrase(Reading *r, int from, int to, bool block) {
    List found = {0};
    phrases(r, from, to, block, -1, &found);
    return chosen(r, &found);
}

/* a line of carets under TOKEN, for the note under the line */
static const char *under(const Line *line, Token token) {
    Text out = {0};
    add(&out, "    ");
    for (int i = 0; i < token.at; i++)
        if ((line->text[i] & 0xC0) != 0x80) add(&out, " "); /* one space a letter, however many bytes */
    for (int i = token.at; i < token.at + token.length; i++)
        if ((line->text[i] & 0xC0) != 0x80) add(&out, "^");
    return out.at;
}
#define FAIL_AT(line, token, ...) (note(noted() ? form("%s\n%s", under(line, token), noted()) : under(line, token)), fail(line, __VA_ARGS__))
