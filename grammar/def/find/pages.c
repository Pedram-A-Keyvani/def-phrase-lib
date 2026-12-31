/* What a library tells of itself: its find index, and its phrases as a page to read. */
typedef struct { const Word *word; size_t k; } PhraseAt;
/* the first line of the example of a comment, and what comes after it, as one line */
static const char *example_said(const List *comment) {
    Text out = {0};
    for (size_t c = example_in(comment), first = c; c < comment->length; c++) {
        const char *said = (const char *)comment->at[c] + (c == first ? strlen("Example:") : 0);
        said += strspn(said, " \t");
        if (*said) add(&out, "%s%s", out.length ? " " : "", said);
    }
    return out.at;
}
/* the phrases of each package that programs find, by its folder, in the order of its files */
static Map phrases_by_package(void) {
    Map pairs = {0}, by_package = {0};
    each(Word, word, &all_of()->words)
        for (size_t k = 0; k < word->patterns.length && !word->own; k++) { /* its own is a step of its package's words */
            if (shown_pair(&pairs, word, k)) continue;
            PhraseAt *one = take(sizeof *one);
            *one = (PhraseAt){word, k};
            push(list_in(&by_package, package_at(((const Line *)word->headers.at[k])->source->path)->folder), one);
        }
    return by_package;
}
static void add_entry(Text *out, const PhraseAt *at, const Map *before) {
    const char *phrase = listed_phrase(at->word, at->k), *defined = phrase_text(at->word, at->k);
    const List comment = about(at->word, at->k);
    const char *does = described(&comment), *example = example_said(&comment);
    add(out, "\nphrase %s\n", phrase);
    if (!same_text(phrase, defined)) add(out, "defined %s\n", defined); /* a line says it otherwise */
    if (*does) add(out, "description %s\n", does);
    if (example) add(out, "example %s\n", example);
    const IndexEntry *old = map_get(before, phrase);
    if (!old || !old->aliases.length) return;
    add(out, "alias");
    each(const char, alias, &old->aliases) add(out, " %s", alias);
    add(out, "\n");
}
/* writes the find index of PACKAGE from its PHRASES, keeping `last` and the alias lines it had before */
static void write_index(const Package *package, const List *phrases) {
    const char *path = form("%s/find.index", package->folder);
    struct stat there;
    const IndexRead old = !stat(path, &there) ? index_read(package, path) : (IndexRead){0};
    Map before = {0};
    each(IndexEntry, entry, &old.entries) if (!map_get(&before, entry->phrase)) map_put(&before, entry->phrase, entry);
    Text out = {0};
    add(&out, "def-phrase index v1\n%s", old.last ? "last\n" : "");
    if (phrases) each(const PhraseAt, at, phrases) add_entry(&out, at, &before);
    FILE *file = fopen(path, "wb");
    if (!file) fail(NULL, "cannot write %s", path);
    fwrite(out.at, 1, out.length, file);
    if (fclose(file)) fail(NULL, "cannot write %s", path);
    printf("wrote %s (%zu phrases)\n", path, phrases ? phrases->length : 0);
}
/* `def-phrase index --write`: the find index of each library package, from its own words and comments */
void write_indexes(Program *program) {
    (void)program;
    const List packages = package_list();
    const Map phrases = phrases_by_package();
    for (size_t p = 1; p < packages.length; p++) write_index(packages.at[p], map_get(&phrases, ((const Package *)packages.at[p])->folder));
}

/* the file at PATH, and an empty line, added to OUT: nothing when there is none */
static void page_into(Text *out, const char *path) {
    const char *page = contents(path);
    if (*page) add(out, "%s\n", page);
}
/* how a library adds to the language: the compiler's own page, KERNEL.md */
void kernel_page(void) {
    fputs(contents(form("%s/KERNEL.md", kernel_home())), stdout);
}
/* the page that says how a program is written, MODELS.md, beside the language `def` */
static void models_page(Text *out, const Program *program) {
    each(const Declared, entry, &program->declared) {
        if (!same_text(entry->kind, "language") || !same_text(entry->name, "def") || !entry->home) continue;
        const char *path = entry->home->path;
        page_into(out, form("%.*sMODELS.md", (int)(file_of(path) - path), path));
        return;
    }
}
/* a phrase on the page: the first sentence of what it does, its example, and the kinds it takes when KINDS */
static void phrase_on_page(Text *out, const Word *word, size_t k, bool kinds) {
    const List comment = about(word, k);
    const size_t example = example_in(&comment);
    const char *does = described(&comment), *stop = strstr(does, ". ");
    add(out, "- `%s`", listed_phrase(word, k));
    if (*does) add(out, " — %.*s", stop ? (int)(stop + 1 - does) : (int)strlen(does), does);
    if (example < comment.length) {
        const char *shown = (const char *)comment.at[example] + strlen("Example:");
        add(out, "\n  e.g. `%s`", shown + strspn(shown, " "));
        if (example + 1 < comment.length) add(out, " %s", (const char *)comment.at[example + 1] + strspn(comment.at[example + 1], " "));
    }
    for (size_t v = 0; kinds && word->reads == BODY_VERSIONS && v < word->versions.length; v++) { /* `given number, gives text` */
        const char *given = ((Version *)word->versions.at[v])->line->text;
        add(out, "\n  %s", given + strspn(given, " "));
    }
    add(out, "\n");
}
/* `def-phrase index`: every phrase of every library, a line each, by the resource that brings it. For a model, how a
 * program is written comes first, and each phrase says the kinds it takes */
void index_words(Program *program, bool for_models) {
    const char *from = program->top->path, *group = "";
    Text out = {0};
    Map pairs = {0};
    if (for_models) models_page(&out, program);
    add(&out, "# Phrases\n\nEvery phrase the libraries give, by the resource that brings it. A place in capitals\n(`ITEM`) takes a value; `e.g.` shows a phrase at work and what it gives.\n");
    each(const Word, word, &all_of()->words) {
        if (word->own && package_at(word->line->source->path) != package_at(from)) continue;
        for (size_t k = 0; k < word->patterns.length; k++) {
            if (shown_pair(&pairs, word, k)) continue;
            const char *use = use_name(from, ((const Line *)word->headers.at[k])->source->path);
            if (!same_text(group, use)) add(&out, "\n## `%s`\n\n", use);
            group = use;
            phrase_on_page(&out, word, k, for_models);
        }
    }
    fputs(out.at, stdout);
}

/* `def-phrase help`: the commands of def-phrase, the first to start with */
void help_commands(void) {
    static const char *commands[][2] = {
        {"plan [--json] \"PLAN\" [PROGRAM]", "writes a program from what it does, in plain words: start here"},
        {"find [--json] \"WORDS\" [PROGRAM]", "writes one line, and lists the phrases that say or do something like it"},
        {"describe [--json] LINE [PROGRAM]", "says what the def at LINE does, as a comment to write over it"},
        {"index [--models|--kernel|--write] [PROGRAM]", "every phrase of every library, a line each, as a page to read; --models: how a program is written first; --kernel: how a library adds to the language, and no phrases; --write: write each library's find index"},
        {"read PROGRAM", "how each line is grouped"},
        {"check PROGRAM", "what could be cleaner in the program's own words"},
    };
    puts("def-phrase, the language, has these commands:");
    for (size_t i = 0; i < sizeof commands / sizeof *commands; i++) printf("  def-phrase %-34s %s\n", commands[i][0], commands[i][1]);
    puts("For example: def-phrase plan \"ask for the height and the weight. say the weight divided by the height squared\"");
}
