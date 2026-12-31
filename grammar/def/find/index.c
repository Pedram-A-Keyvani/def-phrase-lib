/* The find index of each library package: `def-phrase index v1`, then a `phrase` line and its description,
 * example and alias words. Every phrase must be one the package defines. */
static Map index_by_phrase, defined_phrases, path_packages;
static Program *all_of(void) { return formula_all_program(); } /* every word there is, loaded once */
static const char *phrase_key(const Package *package, const char *phrase) { return form("%s\t%s", package ? package->folder : "", phrase); }
/* the package a file is in, looked up once for each source path */
static const Package *package_at(const char *path) {
    const Package *seen = map_get(&path_packages, path);
    if (seen) return seen;
    const Package *package = package_of(path);
    if (package) map_put(&path_packages, copy(path, strlen(path)), (void *)package);
    return package;
}
/* a word only its own package sees (`only in this chapter`), and the line, when there is one, is in another package */
static bool kept_from(const Line *asking, const Word *word) {
    return word->own && (!asking || !asking->source || package_at(asking->source->path) != package_at(word->line->source->path));
}
/* the index entry of a phrase of a package, when it has one */
static const IndexEntry *index_for(const char *phrase, const Package *package) {
    return map_get(&index_by_phrase, phrase_key(package, phrase));
}

/* when the newest `.def` under a package folder was written, for telling an old index */
static time_t newest_def(const char *folder) {
    DIR *dir = opendir(folder);
    if (!dir) return 0;
    time_t newest = 0;
    struct dirent *entry;
    while ((entry = readdir(dir))) {
        if (entry->d_name[0] == '.') continue;
        const char *path = form("%s/%s", folder, entry->d_name);
        struct stat found;
        if (stat(path, &found)) continue;
        if (S_ISDIR(found.st_mode)) {
            time_t more = newest_def(path);
            if (more > newest) newest = more;
        } else if (S_ISREG(found.st_mode)) {
            size_t n = strlen(entry->d_name);
            if (n > 4 && !strcmp(entry->d_name + n - 4, ".def") && found.st_mtime > newest) newest = found.st_mtime;
        }
    }
    closedir(dir);
    return newest;
}
/* every phrase any library package defines, for checking an index in one lookup per entry */
static void define_phrases(void) {
    const Program *all = all_of();
    each(Word, word, &all->words)
        for (size_t k = 0; k < word->patterns.length && !word->own; k++)
            map_put(&defined_phrases, phrase_key(package_at(((const Line *)word->headers.at[k])->source->path), listed_phrase(word, k)), (void *)1);
}

/* the next line of a text, without the spaces around it, and *AT past it; NULL after the last */
static const char *next_said(const char **at) {
    if (!**at) return NULL;
    const char *line = *at, *end = line + strcspn(line, "\n"), *said = trimmed(line, end);
    *at = end + (*end == '\n');
    return said ? said : "";
}
static void add_words(List *words, const char *text) {
    const List more = words_of(text, NULL);
    push_all(words, &more);
}
/* what is read of an index so far */
typedef struct { const Package *package; const char *path; int number; bool last; IndexEntry *entry; List entries; } IndexRead;
static _Noreturn void wrong_index(const IndexRead *r, const char *why) { fail(NULL, "%s, line %d: %s", r->path, r->number, why); }
static bool part_of_entry(IndexEntry *entry, const char *line) {
    if (!strncmp(line, "description ", 12)) add_words(&entry->description, line + 12);
    else if (!strncmp(line, "example ", 8)) add_words(&entry->example, line + 8);
    else if (!strncmp(line, "alias ", 6)) add_words(&entry->aliases, line + 6);
    else return !strncmp(line, "defined ", 8); /* how its header has it: for the editor */
    return true;
}
static void index_line(IndexRead *r, const char *line) {
    if (!strncmp(line, "phrase ", 7)) {
        r->entry = take(sizeof *r->entry);
        *r->entry = (IndexEntry){.phrase = line + 7, .package = r->package, .last = r->last};
        push(&r->entries, r->entry);
    } else if (r->entry) {
        if (!part_of_entry(r->entry, line)) wrong_index(r, "a find index line is `phrase WORDS`, `defined WORDS`, `description WORDS`, `example WORDS` or `alias WORDS`");
    } else if (same_text(line, "last")) r->last = true;
    else wrong_index(r, "before a `phrase` line, a find index has only the version line and `last`");
}
/* the index at PATH, of PACKAGE */
static IndexRead index_read(const Package *package, const char *path) {
    IndexRead r = {.package = package, .path = path, .number = 1};
    const char *text = contents(path), *line = next_said(&text);
    if (!line || !same_text(line, "def-phrase index v1")) wrong_index(&r, "a find index starts with `def-phrase index v1`");
    while ((line = next_said(&text))) {
        r.number++;
        if (*line && *line != '#') index_line(&r, line);
    }
    return r;
}
static void load_index(const Package *package) {
    const char *path = form("%s/find.index", package->folder);
    struct stat index;
    const bool none = stat(path, &index) != 0, old = !none && newest_def(package->folder) > index.st_mtime + 1;
    /* a chapter of an app beside this one, or one the app does not list, is found without it */
    if ((none || old) && (package->shelf || *package->book == '.')) return;
    if (none) fail(NULL, "`%s` has no find index: run `def-phrase index --write PROGRAM` to write %s", package->path, path);
    if (old) fail(NULL, "%s is older than a .def file of `%s`: run `def-phrase index --write PROGRAM` to write it again", path, package->path);
    const IndexRead read = index_read(package, path);
    each(IndexEntry, entry, &read.entries) {
        const char *key = phrase_key(package, entry->phrase);
        if (!map_get(&defined_phrases, key)) fail(NULL, "%s: the find index of `%s` lists `%s`, which is not a phrase of that package", path, package->path, entry->phrase);
        if (!map_get(&index_by_phrase, key)) map_put(&index_by_phrase, key, entry);
    }
}
static void load_indexes(void) {
    static bool loaded;
    if (loaded) return;
    loaded = true;
    define_phrases();
    const List packages = package_list();
    for (size_t p = 1; p < packages.length; p++) load_index(packages.at[p]);
}
