/* A sentence after another: each is made a tree, or is an error that says why not. */
static Reading read_whole(Program *program, Scope *scope, Line *line, Statement *statement) {
    Reading r = {program, scope, line, tokens_of(line, line->text), NULL, NULL, 0, preferred, {{0}}, 0};
    find_chosen(&r);
    size_t cells = (size_t)(r.tokens.length + 1) * (r.tokens.length + 1);
    r.memo = take(cells * sizeof *r.memo);
    r.done = take(cells);
    int to = r.tokens.length, from = 0;
    if (to && is(r.tokens.at[to - 1], "?")) {
        statement->question = true;
        to--;
        if (to > 1 && is(r.tokens.at[0], "is")) from = 1;
        statement->node = expression(&r, from, to);
    } else if (line->below.length || joined) {
        statement->node = phrase(&r, 0, to, true);
        if (statement->node) statement->node->to = to;
    } else if (!(statement->node = put_under(&r, to)) && !(statement->node = put_through(&r, to))) statement->node = expression(&r, 0, to);
    return r;
}
/* adds `the resource X` for each file whose words the reading takes and the line's file does not use */
static void missing(const Line *line, const Node *node, Text *needed) {
    if (!node) return;
    const char *path = node->word ? node->word->line->source->path : NULL;
    bool used = path && !strcmp(path, line->source->path);
    for (size_t i = 0; path && i < line->source->uses.length; i++) used |= !strcmp(((Source *)line->source->uses.at[i])->path, path);
    if (path && !used) {
        const char *use = form("the resource `%s`", use_name(line->file, path));
        if (!needed->length || !strstr(needed->at, use)) add(needed, "%s%s", needed->length ? " and " : "", use);
    }
    for (int i = 0; i < node->length; i++) missing(line, node->at[i], needed);
}

/* reads the line again with every word of `program`, and says which files it took */
static void wanted(Program *program, const Scope *scope, Line *line, Text *needed) {
    Scope more = {{0}, scope->parameters, {0}};
    for (size_t i = 0; i < scope->names.length; i++) name_it(&more, scope->names.at[i], global_of(scope, i));
    Line alone = *line;
    alone.below = (List){0};
    List one = {0};
    push(&one, &alone);
    names(program, &one, &more);
    Statement tried = {0};
    line->sees_all = true;
    read_whole(program, &more, line, &tried);
    line->sees_all = false;
    if (tried.node) missing(line, tried.node, needed);
}

/* ---- why a line cannot be read: what to say instead of "no word fits it". Each check names
 * what is wrong and where, and how it is written; the first that finds something says it. They
 * run only when a line has failed, so nothing here costs the app or a good build anything. */

/* LINE, of the word whose places it names, read by itself; NULL when it is a question with lines under it */
static Node *line_alone(Program *program, const Word *word, Line *line) {
    if (line->below.length || !line->source) return NULL;
    Choice *around = preferred;
    int was_loose = loose;
    bool was_near = ends_near;
    bool was_joined = joined, was_off = limits_off;
    preferred = NULL, loose = 0, ends_near = false, joined = false, limits_off = false;
    Scope places = {0};
    for (int n = 0; n < word->takes; n++) name_it(&places, word->names[n], NULL);
    places.parameters = word->takes;
    Statement statement = {0};
    read_whole(program, &places, line, &statement);
    preferred = around, loose = was_loose, ends_near = was_near, joined = was_joined, limits_off = was_off;
    return statement.question ? NULL : statement.node;
}
static Node *body_read(Program *program, const Word *word) {
    if (word->does != TREE || !word->line || word->line->below.length != 1 || word->number < 0 || (size_t)word->number >= program->words.length) return NULL;
    if (bodies.of != program || bodies.count != program->words.length) {
        bodies.of = program, bodies.count = program->words.length;
        bodies.body = take(bodies.count * sizeof *bodies.body), bodies.looked = take(bodies.count * sizeof *bodies.looked);
    }
    if (bodies.looked[word->number]) return bodies.body[word->number];
    bodies.looked[word->number] = true; /* a body that says its own word finds none: its number is not known */
    return bodies.body[word->number] = line_alone(program, word, word->line->below.at[0]);
}
static List names_known; /* of Source: those whose names with signs in them are known, see own_names */
/* What reading lines changes outside the compiler's memory, put back after something is tried */
static void reading_remembers(void) {
    remember(&met, sizeof met);
    remember(&names_known, sizeof names_known), remember(&known_namers, sizeof known_namers), remember(&preferred, sizeof preferred), remember(&loose, sizeof loose), remember(&ends_near, sizeof ends_near), remember(&joined, sizeof joined);
    remember(&no_lines_needed, sizeof no_lines_needed), remember(&unchosen, sizeof unchosen), remember(&program_of_tie, sizeof program_of_tie);
    remember(&once, sizeof once), remember(&givers, sizeof givers), remember(&signs, sizeof signs), remember(&bodies, sizeof bodies), remember(&slopes, sizeof slopes), remember(&limited, sizeof limited), remember(&limits_off, sizeof limits_off), remember(&choosing, sizeof choosing);
}
typedef struct { Program *program; const Scope *scope; const Line *line; const char *text; bool block; } Trying;
static const char *read_line(void *given) {
    const Trying *t = given;
    Line tried = *t->line;
    tried.text = t->text;
    tried.below = (List){0};
    if (t->block) push(&tried.below, line_of(t->line, t->text)); /* only this line is read now: any line below will do */
    Tokens tokens = tokens_of(&tried, tried.text);
    const Word *about = t->block && tokens.length && is(tokens.at[tokens.length - 1], "?") ? about_before(t->program, &tried, &tokens) : NULL;
    if (about) return shown(about);
    Scope more = {{0}, t->scope->parameters, {0}}; /* the names it would set, as a body's lines do */
    for (size_t i = 0; i < t->scope->names.length; i++) name_it(&more, t->scope->names.at[i], global_of(t->scope, i));
    List one = {0};
    push(&one, &tried);
    names(t->program, &one, &more);
    Statement statement = {0};
    Reading read = read_whole(t->program, &more, &tried, &statement);
    if (!statement.node) return NULL;
    if (statement.question) { /* it asks for a truth: not `say 1?` */
        int to = read.tokens.length - 1, from = to > 1 && is(read.tokens.at[0], "is");
        List *found = readings(&read, from, to);
        if (!found->length || ((Alt *)found->at[0])->gives != BOOL) return NULL;
    }
    in_place(&tried, statement.node, !statement.question); /* a name set inside a question is no question */
    return statement.node->word ? shown(statement.node->word) : "";
}
/* What TEXT, read as a line in LINE's place, is read as: the first phrase of its word ("" for a
 * reading without one), or NULL when it does not read. With BLOCK it has a line under it; a
 * question (`...?`) reads only when it asks for a truth. It is only tried: a line that fails there
 * does not stop this one with another error. */
static const char *reading_of(Program *program, const Scope *scope, const Line *line, const char *text, bool block) {
    reading_remembers();
    return tried(read_line, &(Trying){program, scope, line, text, block});
}
/* whether LINE goes on with a phrase whose block is the lines before it: it starts with a word that
 * follows a block place in the middle of a phrase, as `otherwise` */
static bool continues(const Program *program, const Line *line) {
    Tokens tokens = tokens_of(line, line->text);
    if (!tokens.length || tokens.at[0].kind != WORD) return false;
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        unsigned blocks = block_places(word);
        for (size_t k = 0; blocks && k < word->patterns.length; k++) {
            const Tokens *pattern = word->patterns.at[k];
            for (int t = 0, n; t + 1 < pattern->length; t++)
                if (pattern->at[t].kind != STRING && is_slot(pattern->at[t].text, &n) && blocks & 1u << n && !strcmp(pattern->at[t + 1].text, tokens.at[0].text)) return true;
        }
    }
    return false;
}
/* the lines after LINES[I] that go on with its phrase: each after one with lines below */
static int continued(const Program *program, const List *lines, size_t i) {
    int n = 0;
    while (i + n + 1 < lines->length && ((Line *)lines->at[i + n])->below.length && continues(program, lines->at[i + n + 1])) n++;
    return n;
}
/* LINES[I] and the USED lines after it read as one phrase, each block in its middle the lines below
 * one of them; NULL when they do not read so */
static Statement *read_joined(Program *program, List *lines, size_t i, int used, Scope *scope) {
    Line *line = lines->at[i], *whole = take(sizeof *whole);
    *whole = *line;
    Text text = {0};
    for (int k = 0; k <= used; k++) { /* each line without its comment, which would hide the lines after it */
        const Line *part = lines->at[i + k];
        Tokens tokens = tokens_of(part, part->text);
        int end = tokens.length ? tokens.at[tokens.length - 1].at + tokens.at[tokens.length - 1].length : 0;
        add(&text, "%s%.*s", k ? "\n" : "", end, part->text);
    }
    whole->text = text.at;
    whole->below = ((Line *)lines->at[i + used])->below;
    Statement *statement = take(sizeof *statement);
    statement->line = line;
    joined = true;
    read_whole(program, scope, whole, statement);
    joined = false;
    Node *node = statement->node;
    if (!node || node->what != CALL || !block_places(node->word)) return NULL;
    in_place(line, node, true);
    const Tokens *pattern = node->word->patterns.at[0];
    int k = 0;
    for (int t = 0, n; t < pattern->length; t++) /* the blocks in their order, each the lines below its line */
        if (pattern->at[t].kind != STRING && is_slot(pattern->at[t].text, &n) && block_places(node->word) & 1u << n) {
            Node *lines_below = take(sizeof *lines_below);
            lines_below->what = BLOCK, lines_below->id = node_numbered();
            lines_below->block = statements(program, &((Line *)lines->at[i + k++])->below, scope);
            node->at[n] = lines_below;
        }
    return statement;
}
/* where the `that` is of a line that picks one with a word such as `find ITEM in ITEMS in parallel that QUESTION`, or 0 */
static int picks_one(const Reading *r) {
    int that = said_of_each(&r->tokens, 0, r->tokens.length), n;
    if (that < 4 || that >= r->tokens.length || !is(r->tokens.at[2], "in")) return 0;
    for (size_t w = 0; w < r->program->words.length; w++) {
        const Word *word = r->program->words.at[w];
        const Tokens *p = word->patterns.length ? word->patterns.at[0] : NULL;
        if (p && p->length > 5 && is(p->at[0], r->tokens.at[0].text) && is_slot(p->at[1].text, &n) && word->naming == n + 1 && is(p->at[2], "in")
            && is(p->at[p->length - 2], "that") && is_slot(p->at[p->length - 1].text, &n) && later_places(word) & 1u << n && sees(r->line, word)) return that;
    }
    return 0;
}
/* what a line asks of THING from its `that` on */
static const char *asked_of_line(Reading *r, int that, const char *thing) {
    size_t cells = (size_t)(r->tokens.length + 1) * (r->tokens.length + 1);
    r->memo = take(cells * sizeof *r->memo), r->done = take(cells);
    const char *question = asked_of(r, that, r->tokens.length, thing).text;
    if (!question) check_each(r), fail(r->line, "say what is so of each after `%s`, as `that is red`", r->tokens.at[that].text);
    return question;
}

/* ---- the sentences of a block, one after another */

typedef struct {
    Program *program;
    Scope *scope;
    List *lines;
    size_t at;
    List read; /* of Statement */
    bool bare; /* a question here may have no lines under it */
} Told;

static void check_said(const Told *told, const Line *line) {
    if (line->wrong) note(line->wrong->help), fail(line->wrong->line, "%s", line->wrong->said);
    each(FactKept, kept, &line->facts) /* `..., where end is ...` */
        if (same_text(kept->name, "named") && find(told->scope, kept->value, NULL) >= 0) fail(line, "`%s` has a value here already: take another name after `where`", kept->value);
}
/* A line that says which word to take where two are alike: for the lines after it, or for those under it. */
static bool chooses(Told *told, Reading *said, Choice *before) {
    Line *line = said->line;
    bool below = false;
    Choice *choice = chosen_by_line(said, before, &below);
    if (!choice) return false;
    if (!below) {
        if (line->below.length) fail(line, "this takes nothing under it: it chooses for what comes after it");
        preferred = choice;
        return true;
    }
    if (!line->below.length) fail(line, "this chooses for what is under it: end it with a `:`, and say what after that");
    Choice *around = preferred;
    choice->outer = around, preferred = choice;
    List under = statements(told->program, &line->below, told->scope);
    preferred = around;
    each(Statement, statement, &under) push(&told->read, statement);
    return true;
}
/* `it did not work?`, and `until it ...` */
static bool speaks_of_before(Told *told, const Reading *said) {
    Line *line = said->line;
    int asked = 0;
    Word *about = about_before(told->program, line, &said->tokens);
    if (about) { ask_about_before(told->program, line, &said->tokens, about, &told->read, told->scope); return true; }
    Word *again = again_before(told->program, line, &said->tokens, &asked);
    if (again) repeat_before(told->program, line, &said->tokens, again, asked, &told->read, told->scope);
    return again;
}
static Line *line_like(const Line *line) {
    Line *like = take(sizeof *like);
    *like = *line;
    return like;
}
static void says_instead(Reading *said, Line *line) { said->line = line, said->tokens = tokens_of(line, line->text); }
static const char *up_to(const Reading *said, int token) { return copy(said->line->text, said->tokens.at[token - 1].at + said->tokens.at[token - 1].length); }
/* What is said of each after `that` is a question of its own: of `find card in hand in parallel that is red` it is in the
 * line, and of `for each card in hand that is red` it is over the lines under it, `card is red?`. */
static void ask_of_each(Reading *said) {
    const Tokens *tokens = &said->tokens;
    int that = picks_one(said);
    if (that) {
        const char *question = asked_of_line(said, that, tokens->at[1].text);
        Line *line = line_like(said->line);
        line->text = form("%s that (%s)", up_to(said, that), question);
        says_instead(said, line);
    }
    bool loop = said->line->below.length && tokens->length > 6 && is(tokens->at[0], "for") && is(tokens->at[1], "each") && is(tokens->at[3], "in");
    if (!loop || (that = said_of_each(tokens, 5, tokens->length)) >= tokens->length) return;
    Line *line = line_like(said->line), *asked = line_like(said->line);
    line->text = up_to(said, that);
    asked->text = form("%s?", asked_of_line(said, that, tokens->at[2].text));
    line->below = (List){0}, push(&line->below, asked);
    says_instead(said, line);
}
/* a sentence told over several lines */
static bool told_over_lines(Told *told) {
    for (int used = continued(told->program, told->lines, told->at); used > 0; used--) {
        Statement *whole = read_joined(told->program, told->lines, told->at, used, told->scope);
        if (!whole) continue;
        push(&told->read, whole), told->at += used;
        return true;
    }
    return false;
}

/* A line that nothing reads: words, or a shared name, of a file that is not used here would read it. */
static void check_resources(const Told *told, Line *line, const Reading *r) {
    Text needed = {0};
    wanted(told->program, told->scope, line, &needed);
    if (!needed.length) wanted(load_all(), told->scope, line, &needed);
    if (needed.length) {
        const char *more = more_uses(line->file, line->number, needed.at);
        fail(line, "cannot read this sentence without %s%s%s", needed.at, *more ? "; the file also needs " : "", more);
    }
    for (int t = 0; t < r->tokens.length; t++)
        each(Global, global, &told->program->globals) {
            if (!same_text(global->name, r->tokens.at[t].text) || find(told->scope, global->name, NULL) >= 0) continue;
            each(Source, used, &line->source->uses) {
                if (used != global->home) continue;
                const char *file = strrchr(global->home->path, '/') + 1;
                fail(line, "cannot read this sentence without the resource `%s from %.*s`", global->name, (int)(strlen(file) - 4), file);
            }
        }
    bool kernel = reaching(line->text, "self") || reaching(line->text, "kernel");
    each(Source, used, &line->source->uses) kernel |= reaching(line->text, used->kernel) != NULL;
    if (kernel && !line->source->kernel) fail(line, "to reach the kernel, write `kernel as NAME` under `resources`");
}
static bool ends_with(const Line *line, char sign) { return line->text[strlen(line->text) - 1] == sign; }
/* a line with lines under it, that reads without them */
static void check_nothing_under(Reading *r) {
    const Line *line = r->line;
    if (!line->below.length || !expression(r, 0, r->tokens.length)) return;
    check_question(r);
    if (ends_with(line, ';')) fail(line, "this is the last of some rules, so no other comes after it: end it with a `.`");
    fail(line, "`%s` takes nothing under it: end it with a `.`, or put a loop or a question (`...?`) over what comes after", line->text);
}
/* NOT_USED: the files the line names that are not used here, in a line that chooses, or NULL */
static _Noreturn void cannot_read(const Told *told, Reading *r, Line *line, const char *not_used) {
    if (not_used) choice_of(line, not_used, true);
    const char *rewrite = rewritten(told->program, told->scope, line); /* what it may mean, said under any error */
    if (*rewrite) note(copy(rewrite, strlen(rewrite) - 1));
    if (ends_with(line, ';'))
        fail(line, "cannot read this rule: no word fits it, or its value goes nowhere. Rules give a value only as the last sentence of a word; elsewhere each does something, as `say \"one\" when N = 1`");
    say_why(r);
    const char *close = *rewrite ? "" : suggest(told->program, line);
    if (*close) note(copy(close, strlen(close) - 1));
    else if (!*rewrite && words_in(line->text) >= 3) /* a line that says something no phrase says */
        note("    say what it does in plain words, and `def-phrase plan \"...\"` writes it as phrases");
    fail(line, "cannot read this sentence: no word fits it, or it uses a name that is never set");
}
/* The sentence as a tree. A line that does not read is read again with less asked of it, a little at a time, so that the error says
 * what is wrong, and what reads at once reads one way. */
static Statement *sentence_of(const Told *told, Line *line, const char *not_used) {
    Program *program = told->program;
    Scope *scope = told->scope;
    Statement *statement = take(sizeof *statement);
    statement->line = line;
    Reading r = read_whole(program, scope, line, statement);
    if (!statement->node) {
        ends_near = true;
        Reading near = read_whole(program, scope, line, statement);
        ends_near = false;
        if (statement->node) r = near;
    }
    if (!statement->node) limits_off = true, read_whole(program, scope, line, statement), limits_off = false, statement->node = NULL; /* over a limit? */
    if (!statement->node && !line->sees_all) check_resources(told, line, &r);
    if (!statement->node && !statement->question) check_nothing_under(&r);
    for (loose = 1; !statement->node && loose <= 2; loose++) r = read_whole(program, scope, line, statement);
    if (loose == 3 && statement->node) in_place(line, statement->node, !statement->question), statement->node = NULL; /* says where steps go */
    loose = 0;
    if (!statement->node) cannot_read(told, &r, line, not_used);
    const char *called = fact_in(&line->facts, "in brackets");
    if (called) fail(line, "brackets are for formulas, as `2 * (a + b)`. A word is said as its phrase, with a blank before `%s`", called);
    in_place(line, statement->node, !statement->question);
    return statement;
}
/* the lines under a sentence: those of a question, or of the block that ends its phrase */
static void read_under(const Told *told, Statement *statement) {
    const Line *line = statement->line;
    Node *node = statement->node;
    if (!line->below.length) {
        if (statement->question && !told->bare) fail(line, "a question needs what to do when it is true, beside it or indented under it");
        return;
    }
    List below = statements(told->program, (List *)&line->below, told->scope);
    const Tokens *pattern = node->what == CALL ? node->word->patterns.at[0] : NULL;
    int tail = -1;
    if (pattern && pattern->length && is_slot(pattern->at[pattern->length - 1].text, &tail) && block_places(node->word) & 1u << tail) {
        Node *lines = take(sizeof *lines);
        lines->what = BLOCK, lines->id = node_numbered(), lines->block = below;
        node->at[tail] = lines;
    } else if (statement->question) statement->block = below;
    else node->block = below;
}
static void check_reached(const Told *told, const Line *line) {
    const Statement *over = told->read.length ? told->read.at[told->read.length - 1] : NULL;
    const Node *end = over && !over->question ? over->node : NULL;
    if (end && end->what == CALL && end->word->ends && !end->word->decides) fail(line, "this is never reached: the sentence before it, `%s`, ends the word", over->line->text);
}
static List statements(Program *program, List *lines, Scope *scope) {
    Told told = {program, scope, lines, 0, {0}, no_lines_needed};
    no_lines_needed = false;
    Choice *before = preferred; /* a `prefer` reaches the lines after it in its block, and what is below them */
    for (; told.at < lines->length; told.at++) {
        Line *line = lines->at[told.at];
        check_said(&told, line);
        Reading said = {program, scope, line, tokens_of(line, line->text), NULL, NULL, 0, preferred, {{0}}, 0};
        check_parts(program, line, &said.tokens);
        if (chooses(&told, &said, before)) continue;
        const char *not_used = unchosen;
        if (speaks_of_before(&told, &said)) continue;
        ask_of_each(&said);
        if (!said.line->below.length && change_part(program, said.line, &said.tokens, &told.read, scope)) continue;
        if (told_over_lines(&told)) continue;
        Statement *statement = sentence_of(&told, said.line, not_used);
        read_under(&told, statement);
        check_reached(&told, said.line);
        push(&told.read, statement);
    }
    preferred = before;
    return told.read;
}

/* the names of a file that have signs in them, before any line of it is read: they are the same in all its lines */
static void own_names(Program *program, Source *source) {
    for (size_t i = 0; i < names_known.length; i++)
        if (names_known.at[i] == source) return;
    if (source->read) push(&names_known, source);
    for (size_t t = 0; t < source->takes.length; t++) {
        const char *name = ((const Take *)source->takes.at[t])->name;
        for (const char *c = name; *c; c++)
            if ((unsigned char)*c >= 0x80) { keep_name(source, name, NULL); break; }
    }
    Scope none = {0};
    List own = {0};
    for (size_t i = 0; i < program->main.length; i++)
        if (((Line *)program->main.at[i])->source == source) push(&own, program->main.at[i]);
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        for (size_t i = 0; word->does == TREE && word->line && word->line->source == source && i < word->line->below.length; i++) push(&own, word->line->below.at[i]);
    }
    names(program, &own, &none);
}
/* WORD is the one whose body they are, or NULL; what it promises (`Proofs:`) sets no name: `0 is less than 100` */
List read_body(Program *program, const Word *word, List *lines, Scope *scope) {
    reading_remembers();
    check_facts(program);
    for (size_t i = 0; i < lines->length; i++)
        if (((Line *)lines->at[i])->source) own_names(program, ((Line *)lines->at[i])->source);
    if (!word || !word->promise_of) names(program, lines, scope);
    Choice *around = preferred; /* a body is read with its own choices, not those of a line that made it */
    preferred = NULL;
    List read = statements(program, lines, scope);
    preferred = around;
    return read;
}
