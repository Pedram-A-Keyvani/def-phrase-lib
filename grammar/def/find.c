/* `def-phrase find QUERY`, and the "did you mean" of a line nothing reads: look through every phrase
 * of the program and of the libraries for the ones that say what the words ask for. */
#include "def.h"
#include <ctype.h>
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

typedef struct IndexEntry {
    const char *phrase;
    const Package *package;
    List description, example, aliases; /* of char: words of the standard find index */
    bool last; /* the index says `last`: its words are for writing other chapters, and are offered after theirs */
} IndexEntry;

typedef struct {
    const Word *word;
    size_t k; /* which of its phrases */
    const char *phrase, *path;
    int number;
    bool in_scope;
    bool literal; /* a word of the query is a word of the phrase itself, written the same, nearly, or another word for it */
    int matched;  /* how many words of the query are words of the phrase */
    int covered;  /* how many are words of the phrase, its places, or what its comment says it does */
    double score;
    const IndexEntry *index;
} Hit;

static List index_entries; /* of IndexEntry: every package's standard find index */
static bool indexes_loaded;
static Program *all_loaded;

/* A string map, open addressed, for the lookups find makes many times: phrase keys, index entries,
 * package folders and the words of the loaded indexes. Everything lives until def-phrase exits. */
typedef struct { const char **keys; void **values; size_t room, length; } Map;
static void map_grow(Map *map) {
    size_t room = map->room ? map->room * 2 : 64;
    const char **keys = take(room * sizeof *keys);
    void **values = take(room * sizeof *values);
    for (size_t i = 0; i < map->room; i++) {
        if (!map->keys[i]) continue;
        size_t at = (size_t)hash_of(map->keys[i], HASH) & (room - 1);
        while (keys[at]) at = (at + 1) & (room - 1);
        keys[at] = map->keys[i], values[at] = map->values[i];
    }
    map->keys = keys, map->values = values, map->room = room;
}
static void *map_get(const Map *map, const char *key) {
    if (!map->room) return NULL;
    size_t at = (size_t)hash_of(key, HASH) & (map->room - 1);
    while (map->keys[at]) {
        if (!strcmp(map->keys[at], key)) return map->values[at];
        at = (at + 1) & (map->room - 1);
    }
    return NULL;
}
static void map_put(Map *map, const char *key, void *value) {
    if ((map->length + 1) * 10 >= map->room * 6) map_grow(map);
    size_t at = (size_t)hash_of(key, HASH) & (map->room - 1);
    while (map->keys[at]) {
        if (!strcmp(map->keys[at], key)) { map->values[at] = value; return; }
        at = (at + 1) & (map->room - 1);
    }
    map->keys[at] = key, map->values[at] = value, map->length++;
}

/* where PART is in TEXT, large and small letters alike; NULL when it is not */
static char *find_letters(const char *text, const char *part) {
    size_t length = strlen(part);
    for (; *text; text++) if (!strncasecmp(text, part, length)) return (char *)text;
    return NULL;
}
static bool is_letter(unsigned char c) { return c == '_' || c >= 0x80 || isalnum(c); }

/* the words of a text, in lower case; a word in capitals is a place of a phrase, and is kept apart in `places` */
static List words_of(const char *text, List *places) {
    List words = {0};
    for (const char *s = text; *s;) {
        if (!is_letter((unsigned char)*s)) { s++; continue; }
        const char *start = s;
        bool capitals = true, letters = false;
        while (is_letter((unsigned char)*s)) {
            if (islower((unsigned char)*s)) capitals = false;
            if (isalpha((unsigned char)*s)) letters = true;
            s++;
        }
        char *word = copy(start, s - start);
        for (char *c = word; *c; c++) *c = (char)tolower((unsigned char)*c);
        bool place = places && capitals && letters && s - start > 1;
        push(place ? places : &words, word);
    }
    return words;
}

static bool is_stop(const char *word) {
    static const char *stops[] = {"the", "a", "an", "of", "to", "in", "is", "for", "and", "with", "by", "from", "on", "at", "as", "it", "its", "or"};
    for (size_t i = 0; i < sizeof stops / sizeof *stops; i++)
        if (!strcmp(word, stops[i])) return true;
    return false;
}

/* whether two words differ by one letter more, less or other, or swapped */
static bool near(const char *a, const char *b) {
    size_t la = strlen(a), lb = strlen(b);
    if ((la > lb ? la : lb) < 4 || la > lb + 1 || lb > la + 1) return false;
    size_t i = 0;
    while (a[i] && a[i] == b[i]) i++;
    if (!a[i] && !b[i]) return true;
    if (la == lb) {
        if (!strcmp(a + i + 1, b + i + 1)) return true;
        return a[i + 1] && a[i] == b[i + 1] && a[i + 1] == b[i] && !strcmp(a + i + 2, b + i + 2);
    }
    return la > lb ? !strcmp(a + i + 1, b + i) : !strcmp(a + i, b + i + 1);
}

/* how well a word of the query is a word of a phrase: 1 the same, 0.7 the same but for a plural or a slip */
static double likeness(const char *query, const char *word) {
    if (!strcmp(query, word)) return 1;
    size_t lq = strlen(query), lw = strlen(word);
    if ((lq == lw + 1 && query[lq - 1] == 's' && !strncmp(query, word, lw)) || (lw == lq + 1 && word[lw - 1] == 's' && !strncmp(query, word, lq))) return 0.9;
    return near(query, word) ? 0.7 : 0;
}

/* the comment lines over a header, without their slashes */
typedef struct { const char *path; List lines; } Cached;
static List cached;
static Map cached_about, cached_said;
/* the next line of a text, without what ends it, and *AT past it; NULL after the last */
static char *line_at(const char **at) {
    const char *line = *at;
    if (!*line) return NULL;
    size_t length = strcspn(line, "\n");
    *at += length + (line[length] == '\n');
    while (length && line[length - 1] == '\r') length--;
    return copy(line, length);
}
static const List *file_lines(const char *path) {
    for (size_t i = 0; i < cached.length; i++)
        if (!strcmp(((Cached *)cached.at[i])->path, path)) return &((Cached *)cached.at[i])->lines;
    Cached *file = take(sizeof *file);
    file->path = path;
    const char *text = contents(path);
    for (char *line; (line = line_at(&text));) push(&file->lines, line);
    push(&cached, file);
    return &file->lines;
}
static const char *phrase_id(const Word *word, size_t k) { return form("%p:%zu", (const void *)word, k); }
/* the comment over a phrase: over the first of a word's phrases, when the others have none of their own */
static List about(const Word *word, size_t k) {
    const char *key = phrase_id(word, k);
    List *seen = map_get(&cached_about, key);
    if (seen) return *seen;
    const Line *header = word->headers.at[k], *first = word->headers.at[0];
    List comment = comment_over(header->source->path, header->number);
    if (!comment.length && k) comment = comment_over(first->source->path, first->number);
    List *kept = take(sizeof *kept);
    *kept = comment;
    map_put(&cached_about, key, kept);
    return comment;
}
/* what the comment says the word does: its lines before the first example. `how many` is `count`, as
 * a request is read */
static List said_of(const Word *word, size_t k) {
    const char *key = phrase_id(word, k);
    List *seen = map_get(&cached_said, key);
    if (seen) return *seen;
    List comment = about(word, k), said = {0};
    for (size_t c = 0; c < comment.length && strncmp(comment.at[c], "Example:", 8); c++) {
        List more = words_of(comment.at[c], NULL);
        for (size_t m = 0; m < more.length; m++) {
            bool how = !strcmp(more.at[m], "how") && m + 1 < more.length && (!strcmp(more.at[m + 1], "many") || !strcmp(more.at[m + 1], "much"));
            push(&said, how ? "count" : more.at[m]);
            m += how;
        }
    }
    List *kept = take(sizeof *kept);
    *kept = said;
    map_put(&cached_said, key, kept);
    return said;
}

/* the phrase of a word that is one for each pair, as its def writes it: `AMOUNT UNIT in OTHER` for `AMOUNT km in miles`, or NULL */
static const char *pair_phrase(const Word *word, size_t k) { return fact_in(&((const Line *)word->headers.at[k])->facts, "one of"); }
/* whether a list of phrases has shown WORD, one for each pair, with another pair: SHOWN is where each was written */
static bool shown_pair(Map *shown, const Word *word, size_t k) {
    if (!pair_phrase(word, k)) return false;
    const Line *header = word->headers.at[k];
    const char *key = form("%s:%d", header->source->path, header->number);
    if (map_get(shown, key)) return true;
    map_put(shown, key, (void *)1);
    return false;
}

/* every loaded word, once, for the find index and the phrase list */
static Program *all_of(void) { return all_loaded ? all_loaded : (all_loaded = formula_all_program()); }
static void index_words_into(List *words, const char *text) {
    List more = words_of(text, NULL);
    for (size_t i = 0; i < more.length; i++) push(words, more.at[i]);
}
static void strip_newline(char *text) {
    size_t n = strlen(text);
    while (n && (text[n - 1] == '\n' || text[n - 1] == '\r' || text[n - 1] == ' ' || text[n - 1] == '\t')) text[--n] = 0;
}
static Map index_by_phrase, defined_phrases, path_packages;
static const char *phrase_key(const Package *package, const char *phrase) {
    return form("%s\t%s", package ? package->folder : "", phrase);
}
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
/* the newest `.def` under a package folder, for telling a stale index */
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

/* every phrase any library package defines, for validating an index in one lookup per entry */
static void define_phrases(void) {
    Program *all = all_of();
    for (size_t w = 0; w < all->words.length; w++) {
        const Word *word = all->words.at[w];
        if (word->own) continue;
        for (size_t k = 0; k < word->patterns.length; k++) {
            const Line *header = word->headers.at[k];
            const Package *package = package_at(header->source->path);
            const char *key = phrase_key(package, pair_phrase(word, k) ? pair_phrase(word, k) : said_phrase(word, k));
            if (!map_get(&defined_phrases, key)) map_put(&defined_phrases, key, (void *)1);
        }
    }
}
/* the standard find index of every library package: `def-phrase index v1`, then a `phrase` line
 * and its description, example and alias words. Every phrase must be one the package defines. */
static void load_indexes(void) {
    if (indexes_loaded) return;
    indexes_loaded = true;
    define_phrases();
    List packages = package_list();
    for (size_t p = 1; p < packages.length; p++) {
        const Package *package = packages.at[p];
        const char *path = form("%s/find.index", package->folder);
        struct stat index_stat;
        bool none = stat(path, &index_stat) != 0;
        /* a chapter of an app beside this one, or one the app does not list, is found without it */
        if ((none || newest_def(package->folder) > index_stat.st_mtime + 1) && (package->shelf || *package->book == '.')) continue;
        if (none) fail(NULL, "`%s` has no find index: run `def-phrase index --write PROGRAM` to write %s", package->path, path);
        if (newest_def(package->folder) > index_stat.st_mtime + 1)
            fail(NULL, "%s is older than a .def file of `%s`: run `def-phrase index --write PROGRAM` to write it again", path, package->path);
        const char *text = contents(path);
        char *buffer = line_at(&text);
        if (!buffer) fail(NULL, "%s: a find index starts with `def-phrase index v1`", path);
        strip_newline(buffer);
        char *first = buffer;
        while (*first == ' ' || *first == '\t') first++;
        if (strcmp(first, "def-phrase index v1")) fail(NULL, "%s, line 1: a find index starts with `def-phrase index v1`", path);
        IndexEntry *entry = NULL;
        int number = 1;
        bool last = false;
        size_t before = index_entries.length;
        while ((buffer = line_at(&text))) {
            number++;
            strip_newline(buffer);
            char *line = buffer;
            while (*line == ' ' || *line == '\t') line++;
            if (!*line || *line == '#') continue;
            if (!strncmp(line, "phrase ", 7)) {
                if (!line[7]) fail(NULL, "%s, line %d: a `phrase` line needs a phrase", path, number);
                entry = take(sizeof *entry);
                *entry = (IndexEntry){copy(line + 7, strlen(line + 7)), package, {0}, {0}, {0}, last};
                const char *key = phrase_key(package, entry->phrase);
                if (!map_get(&index_by_phrase, key)) map_put(&index_by_phrase, key, entry);
                push(&index_entries, entry);
            } else if (!entry && !strcmp(line, "last")) {
                last = true;
            } else if (!entry) {
                fail(NULL, "%s, line %d: before a `phrase` line, a find index has only the version line and `last`", path, number);
            } else if (!strncmp(line, "description ", 12)) index_words_into(&entry->description, line + 12);
            else if (!strncmp(line, "example ", 8)) index_words_into(&entry->example, line + 8);
            else if (!strncmp(line, "alias ", 6)) index_words_into(&entry->aliases, line + 6);
            else if (!strncmp(line, "defined ", 8)) continue; /* how its header has it: for the editor */
            else fail(NULL, "%s, line %d: a find index line is `phrase WORDS`, `defined WORDS`, `description WORDS`, `example WORDS` or `alias WORDS`", path, number);
        }
        for (size_t e = before; e < index_entries.length; e++) {
            const IndexEntry *one = index_entries.at[e];
            if (map_get(&defined_phrases, phrase_key(package, one->phrase))) continue;
            fail(NULL, "%s: the find index of `%s` lists `%s`, which is not a phrase of that package", path, package->path, one->phrase);
        }
    }
}

static const char *key_of(const Word *word, size_t k) {
    const Line *header = word->headers.at[k];
    return form("%s:%d", header->source->path, header->number);
}
static bool has(const List *keys, const char *key) {
    for (size_t i = 0; i < keys->length; i++)
        if (!strcmp(keys->at[i], key)) return true;
    return false;
}

/* What find knows about one phrase, worked out once: its full and trimmed text, where it is,
 * its package and index entry, and the words of its phrase and comment. */
typedef struct {
    const Word *word;
    size_t k;
    const char *full, *phrase, *key;
    const Package *package;
    List words, places, said, about;
} PhraseInfo;
static Map phrase_infos;
static PhraseInfo *info_of(const Word *word, size_t k) {
    const char *id = phrase_id(word, k);
    PhraseInfo *info = map_get(&phrase_infos, id);
    if (info) return info;
    info = take(sizeof *info);
    const Line *header = word->headers.at[k];
    const char *full = said_phrase(word, k), *phrase = full, *last = strrchr(full, ' ');
    const Tokens *pattern = word->patterns.at[k];
    int tail = -1; /* a block place that ends the phrase is the lines below, not a part of the line */
    if (last && pattern->length && pattern->at[pattern->length - 1].kind != STRING && is_slot(pattern->at[pattern->length - 1].text, &tail) && block_places(word) & 1u << tail)
        phrase = copy(full, last - full);
    *info = (PhraseInfo){word, k, full, phrase, key_of(word, k), package_at(header->source->path), {0}, {0}, {0}, {0}};
    info->words = words_of(phrase, &info->places);
    info->said = said_of(word, k);
    info->about = about(word, k);
    map_put(&phrase_infos, id, info);
    return info;
}

static const char *stem(const char *word);
/* how well a word of a request is a word a phrase or its comment says: as `likeness`, and 0.8 for the
 * same word with another ending (`rounding`, `rounded`) */
static double alike_word(const char *query, const char *word) {
    double like = likeness(query, word);
    if (like >= 0.8) return like;
    const char *sq = stem(query), *sw = stem(word);
    if ((strlen(sq) >= 3 || strlen(sw) >= 3) && (!strcmp(sq, sw) || !strcmp(sq, word) || !strcmp(query, sw))) return 0.8;
    return like;
}

/* how many phrases, and how many comments, have the word: the rarity counts for every query */
static int told_count(const Map *counts, const char *word) {
    return (int)(intptr_t)map_get(counts, word);
}
static bool earlier_in(const List *list, size_t at) {
    for (size_t i = 0; i < at; i++)
        if (!strcmp(list->at[i], list->at[at])) return true;
    return false;
}
static void bump(Map *counts, const char *word) {
    map_put(counts, word, (void *)((intptr_t)map_get(counts, word) + 1));
}
static void posting(Map *vocabulary, const char *word, size_t index) {
    List *postings = map_get(vocabulary, word);
    if (!postings) {
        postings = take(sizeof *postings);
        map_put(vocabulary, word, postings);
    }
    push(postings, (void *)(index + 1));
}
static void add_word_to(Map *index, const char *key, const char *word) {
    List *words = map_get(index, key);
    if (!words) {
        words = take(sizeof *words);
        *words = (List){0};
        map_put(index, key, words);
    }
    for (size_t i = 0; i < words->length; i++)
        if (words->at[i] == word) return;
    push(words, (void *)word);
}
/* one cached set of the program's and libraries' phrases, with the words that find them and the
 * counts that make a rare word count more */
typedef struct {
    Program *program;
    long version;
    const Source *source;
    bool sees_all;
    const Source *words_of;
    bool valid;
    List seeds;      /* of Hit: the phrases before a query scores them */
    Map vocabulary;  /* word -> List of seed indexes (index + 1) */
    Map near_words, stem_words; /* signatures -> List of vocabulary words */
    Map common, told; /* word -> how many phrases, how many comments say it */
} SeedCache;
static SeedCache seed_cache;

static bool seeds_for_asking(Program *program, const Line *asking) {
    return seed_cache.valid && seed_cache.program == program && seed_cache.version == program->version &&
           seed_cache.source == (asking ? asking->source : NULL) && seed_cache.sees_all == (asking && asking->sees_all) &&
           seed_cache.words_of == (asking ? asking->words_of : NULL);
}
static void add_posting_tokens(Map *vocabulary, Map *counts, const List *tokens, size_t index) {
    for (size_t i = 0; i < tokens->length; i++) {
        if (earlier_in(tokens, i)) continue;
        posting(vocabulary, tokens->at[i], index);
        if (counts) bump(counts, tokens->at[i]);
    }
}
static SeedCache *seeds_for(Program *program, const Line *asking) {
    if (seeds_for_asking(program, asking)) return &seed_cache;
    SeedCache fresh = {0};
    fresh.program = program, fresh.version = program->version, fresh.valid = true;
    fresh.source = asking ? asking->source : NULL, fresh.sees_all = asking && asking->sees_all;
    fresh.words_of = asking ? asking->words_of : NULL;
    Map keys = {0};
    for (int pass = 0; pass < 2; pass++) {
        Program *from = pass ? all_of() : program;
        for (size_t i = 0; i < from->words.length; i++) {
            const Word *word = from->words.at[i];
            if ((!pass && asking && !sees(asking, word)) || (pass && kept_from(asking, word))) continue;
            for (size_t k = 0; k < word->patterns.length; k++) {
                PhraseInfo *info = info_of(word, k);
                if (map_get(&keys, info->key)) continue;
                map_put(&keys, info->key, (void *)1);
                const Line *header = word->headers.at[k];
                Hit *seed = take(sizeof *seed);
                *seed = (Hit){word, k, info->phrase, header->source->path, header->number, !pass, false, 0, 0, 0, NULL};
                seed->index = index_for(pair_phrase(word, k) ? pair_phrase(word, k) : info->full, info->package);
                push(&fresh.seeds, seed);
            }
        }
    }
    for (size_t i = 0; i < fresh.seeds.length; i++) {
        const Hit *seed = fresh.seeds.at[i];
        PhraseInfo *info = info_of(seed->word, seed->k);
        add_posting_tokens(&fresh.vocabulary, &fresh.common, &info->words, i);
        add_posting_tokens(&fresh.vocabulary, NULL, &info->places, i);
        add_posting_tokens(&fresh.vocabulary, &fresh.told, &info->said, i);
        if (seed->index) {
            add_posting_tokens(&fresh.vocabulary, NULL, &seed->index->aliases, i);
            add_posting_tokens(&fresh.vocabulary, NULL, &seed->index->description, i);
            add_posting_tokens(&fresh.vocabulary, NULL, &seed->index->example, i);
        }
    }
    for (size_t slot = 0; slot < fresh.vocabulary.room; slot++) { /* signatures the query can hash to */
        const char *word = fresh.vocabulary.keys[slot];
        if (!word) continue;
        size_t length = strlen(word);
        if (length >= 4) for (size_t c = 0; c < length; c++) {
            if (c && word[c] == word[c - 1]) continue;
            add_word_to(&fresh.near_words, form("%.*s%s", (int)c, word, word + c + 1), word);
        }
        const char *base = stem(word);
        add_word_to(&fresh.stem_words, base, word);
    }
    seed_cache = fresh;
    return &seed_cache;
}
static void visit_exact_word(const SeedCache *cache, const char *word, const char *query, List *found, char *taken) {
    const List *postings = map_get(&cache->vocabulary, word);
    if (!postings || alike_word(query, word) <= 0) return;
    for (size_t p = 0; p < postings->length; p++) {
        size_t index = (size_t)postings->at[p] - 1;
        if (taken[index]) continue;
        taken[index] = 1;
        push(found, cache->seeds.at[index]);
    }
}
static void visit_indexed_words(const SeedCache *cache, const Map *index, const char *key, const char *query, List *found, char *taken) {
    const List *words = map_get(index, key);
    if (!words) return;
    for (size_t i = 0; i < words->length; i++) visit_exact_word(cache, words->at[i], query, found, taken);
}
static void candidates_for_word(const SeedCache *cache, const char *query, List *found, char *taken) {
    const char *base = stem(query);
    visit_exact_word(cache, query, query, found, taken); /* the same word */
    visit_exact_word(cache, form("%ss", query), query, found, taken); /* a plural */
    visit_exact_word(cache, base, query, found, taken); /* a word that is its base */
    visit_indexed_words(cache, &cache->stem_words, base, query, found, taken); /* same base */
    if (strcmp(base, query)) visit_indexed_words(cache, &cache->stem_words, query, query, found, taken); /* its base is the query */
    visit_indexed_words(cache, &cache->near_words, query, query, found, taken); /* one letter more */
    size_t length = strlen(query);
    for (size_t c = 0; c < length; c++) { /* one letter less, or another letter */
        if (c && query[c] == query[c - 1]) continue;
        const char *cut = form("%.*s%s", (int)c, query, query + c + 1);
        visit_exact_word(cache, cut, query, found, taken);
        visit_indexed_words(cache, &cache->near_words, cut, query, found, taken);
    }
}
/* the seeds that share a word with the query, through a phrase, a place, its comment or its index */
static List candidates_for(const SeedCache *cache, const List *query) {
    char *taken = take(cache->seeds.length ? cache->seeds.length : 1);
    List found = {0};
    for (size_t q = 0; q < query->length; q++) candidates_for_word(cache, query->at[q], &found, taken);
    return found;
}

/* A word of the request found in the phrase counts most, and the rarer it is among the phrases, the
 * more; one found in a place (`LIST`) or in what the comment says the word does counts less. */
static void score(List *hits, const List *query, const Map *common, const Map *told) {
    for (size_t i = 0; i < hits->length; i++) {
        Hit *hit = hits->at[i];
        PhraseInfo *info = info_of(hit->word, hit->k);
        const List *words = &info->words, *places = &info->places, *said = &info->said;
        for (size_t q = 0; q < query->length; q++) {
            const char *wanted = query->at[q];
            double best = 0, rare = 1 / (1.0 + 0.25 * told_count(common, wanted));
            for (size_t w = 0; w < words->length; w++) {
                double like = alike_word(wanted, words->at[w]);
                if (like > best) best = like;
            }
            if (best > 0) { hit->score += best * (0.4 + rare); hit->matched++, hit->covered++, hit->literal = true; continue; }
            for (size_t p = 0; p < places->length; p++)
                if (alike_word(wanted, places->at[p]) >= 0.8) best = 0.3;
            for (size_t c = 0; !best && c < said->length; c++)
                if (alike_word(wanted, said->at[c]) >= 0.8) best = 0.2 + 0.2 / (1.0 + 0.1 * told_count(told, wanted));
            if (hit->index) {
                double more = 0;
                const IndexEntry *entry = hit->index;
                for (size_t a = 0; a < entry->aliases.length; a++)
                    if (!more && alike_word(wanted, entry->aliases.at[a]) >= 0.8) more = 0.5, hit->matched++; /* as good as its own word */
                for (size_t d = 0; !more && d < entry->description.length; d++)
                    if (alike_word(wanted, entry->description.at[d]) >= 0.8) more = 0.35;
                for (size_t e = 0; !more && e < entry->example.length; e++)
                    if (alike_word(wanted, entry->example.at[e]) >= 0.8) more = 0.3;
                if (more > best) best = more;
            }
            if (best > 0) hit->covered++;
            hit->score += best;
        }
        if (hit->in_scope) hit->score *= 1.01; /* what the file can write already comes first */
        if (hit->index && hit->index->last) hit->score *= 0.4;
    }
}

static int by_score(const void *a, const void *b) {
    const Hit *x = *(Hit *const *)a, *y = *(Hit *const *)b;
    if (x->score != y->score) return x->score < y->score ? 1 : -1;
    size_t lx = strlen(x->phrase), ly = strlen(y->phrase);
    int c = lx != ly ? (lx < ly ? -1 : 1) : strcmp(x->phrase, y->phrase);
    if (!c) c = strcmp(x->path, y->path); /* the same phrase in two places: always in the same order */
    return c ? c : x->number - y->number;
}

static const char *file_of(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

/* the best hits of the program's own words and the libraries': at most `most`, those that say something */
static List best(Program *program, const Line *asking, const List *query, bool literal_only, size_t most) {
    load_indexes();
    SeedCache *cache = seeds_for(program, asking);
    List picked = candidates_for(cache, query), hits = {0}, chosen = {0};
    for (size_t i = 0; i < picked.length; i++) {
        Hit *hit = take(sizeof *hit);
        *hit = *(Hit *)picked.at[i];
        push(&hits, hit);
    }
    score(&hits, query, &cache->common, &cache->told);
    qsort(hits.at, hits.length, sizeof *hits.at, by_score);
    for (size_t i = 0; i < hits.length && chosen.length < most; i++) {
        const Hit *hit = hits.at[i];
        if (hit->score > 0 && (!literal_only || hit->literal)) push(&chosen, hits.at[i]);
    }
    return chosen;
}

static void show_hit(Text *out, const Hit *hit, const char *from, bool details) {
    const char *home = hit->in_scope ? "" : form("  resource %s", use_name(from, hit->path));
    const char *pair = hit->word ? pair_phrase(hit->word, hit->k) : NULL;
    add(out, "%-40s %s:%d%s\n", pair ? pair : hit->phrase, file_of(hit->path), hit->number, home);
    if (!details) return;
    List comment = about(hit->word, hit->k);
    size_t example = comment.length;
    for (size_t i = 0; i < comment.length; i++)
        if (!strncmp(comment.at[i], "Example:", 8)) { example = i; break; }
    if (example) {
        add(out, "    ");
        for (size_t i = 0; i < example; i++) add(out, "%s%s", i ? " " : "", (char *)comment.at[i]);
        add(out, "\n");
    }
    for (size_t i = example; i < comment.length; i++) add(out, "    %s\n", (char *)comment.at[i]);
    if (hit->word->reads == BODY_VERSIONS)
        for (size_t v = 0; v < hit->word->versions.length && v < 3; v++) add(out, "    %s\n", ((Version *)hit->word->versions.at[v])->line->text);
}

/* ---- Finding the line to write: the words asked for, shaped as phrases. A clause of the text is
 * matched against every phrase: its words in order (a plural or a slip will do, and a word left out
 * costs a little), each place taking the words written there or another phrase. A clause that holds
 * more than one step gives a line for each, with the words between left out. */

#define LONGEST_CLAUSE 32
/* in a plan, the value named last: what a place the words leave out is likely about; and every name
 * the plan gave so far, each a value where it is written */
static const char *recent;
static List *plan_names, *plan_numbers; /* plan_numbers: the names it gave a number: `total is 0` */
static List *plan_places; /* a plan of a def's body: the places of the def, as it writes them, `WEIGHT` */
static List *plan_aliases; /* the words a name was made from, then the name: `tip percent`, `percent` */
typedef struct { const Word *word; size_t k; const Tokens *pattern; bool in_scope, block; /* block: the lines below it are a part of it */ unsigned long long mark; } Shape;
typedef struct Fit {
    double score;
    const Shape *shape;      /* NULL: the words as written */
    const char *text;        /* the line it gives */
    List uses;               /* of char: the files it needs that the asking file does not use */
    const char *named;       /* the name it gives a value, when it names one: `ask for weight` names `weight` */
    const char *named_from;  /* the words it was named from, when they were more: `tip percent` */
} Fit;
typedef struct {
    Token *tokens;
    int length;
    List shapes;             /* of Shape */
    Fit **best;              /* [from * (length + 1) + to]: the best phrase for the words from..to, or NULL */
    char *done;
    const char *from;        /* the asking file, for the names of resources */
} Clause;

static bool is_mark(const Token *token) { return is_symbol(*token); }
/* a mark that only groups or parts: `(`, `,`; `>` and `+` are words of their phrases */
static bool little_mark(const Token *token) { return is_mark(token) && strchr(",()[]:", token->text[0]); }
static Map lowered, stemmed;
static const char *lower(const char *text) {
    const char *seen = map_get(&lowered, text);
    if (seen) return seen;
    char *out = copy(text, strlen(text));
    for (char *c = out; *c; c++) *c = (char)tolower((unsigned char)*c);
    map_put(&lowered, text, out);
    return out;
}
/* a word without its ending: rounded, rounds and rounding are round */
static const char *stem(const char *word) {
    const char *seen = map_get(&stemmed, word);
    if (seen) return seen;
    static const char *endings[] = {"ing", "ed", "es", "s", "d"};
    size_t length = strlen(word);
    for (size_t e = 0; e < sizeof endings / sizeof *endings; e++) {
        size_t n = strlen(endings[e]);
        if (length > n + 2 && !strcmp(word + length - n, endings[e])) {
            const char *out = copy(word, length - n);
            map_put(&stemmed, word, (void *)out);
            return out;
        }
    }
    map_put(&stemmed, word, (void *)word);
    return word;
}
/* the words of a request that ask, and say nothing of the line: `I want to`, `then`, `please` */
static bool asking_word(const char *word) {
    static const char *asking[] = {"i", "we", "you", "me", "us", "want", "wants", "need", "needs", "please", "then", "also", "next",
                                   "should", "will", "can", "could", "would", "let", "just", "finally", "now", "so",
                                   "what", "calculate", "compute", "work", "out", "figure", "does", "do",
                                   "make", "turn", "into", "convert", "change", "get"};
    for (size_t i = 0; i < sizeof asking / sizeof *asking; i++)
        if (!strcmp(word, asking[i])) return true;
    return false;
}
static bool stop_token(const Token *token) {
    if (token->kind != WORD) return false;
    const char *word = lower(token->text);
    return is_stop(word) || asking_word(word);
}
/* how well a word of the clause is a word of a phrase */
static double token_like(const Token *asked, const Token *wanted) {
    if (asked->kind == STRING || asked->kind == NUMBER) return 0;
    if (is_mark(wanted) || is_mark(asked)) return !strcmp(asked->text, wanted->text);
    const char *a = lower(asked->text), *b = lower(wanted->text);
    double like = likeness(a, b);
    if (like < 0.9 && (strlen(a) < 5 || strlen(b) < 5)) like = 0; /* a slip between short words is another word: then, ten */
    const char *sa = stem(a), *sb = stem(b);
    bool same = !strcmp(sa, sb) || !strcmp(sa, b) || !strcmp(a, sb);
    if (like < 0.8 && same && (strlen(sa) >= 4 || strlen(sb) >= 4)) like = 0.8; /* round, rounded; join, joined; not notes, not */
    return like;
}
static void add_use(List *uses, const char *use) {
    for (size_t i = 0; i < uses->length; i++)
        if (!strcmp(uses->at[i], use)) return;
    push(uses, (void *)use);
}
/* `resource lib/math`, `resources lib/math, lib/lists`; "" when there are none */
static const char *uses_said(const List *uses) {
    Text out = {0};
    for (size_t u = 0; u < uses->length; u++) add(&out, "%s%s", u ? ", " : uses->length > 1 ? "resources " : "resource ", (char *)uses->at[u]);
    return out.length ? out.at : "";
}
/* the words from..to as they are written, without the little words in front: `the list` is `list` */
static Fit *as_written(Clause *c, int from, int to) {
    bool joined = !strcasecmp(c->tokens[from].text, "and") || !strcasecmp(c->tokens[from].text, "then"); /* `and read it` starts another step */
    while (from < to - 1 && stop_token(&c->tokens[from])) from++;
    Text out = {0};
    for (int t = from; t < to; t++) {
        const Token *token = &c->tokens[t];
        bool tight = t > from && (!strcmp(token->text, ",") || !strcmp(token->text, ")") || !strcmp(token->text, "]") || !strcmp(c->tokens[t - 1].text, "(") || !strcmp(c->tokens[t - 1].text, "["));
        add(&out, "%s%s", t > from && !tight ? " " : "", token->kind == STRING ? form("\"%s\"", token->text) : token->text);
    }
    Fit *fit = take(sizeof *fit);
    int content = 0;
    for (int t = from; t < to; t++) content += (!stop_token(&c->tokens[t]) || !strcasecmp(c->tokens[t].text, "it")) && !is_mark(&c->tokens[t]); /* `say it` says the value before */
    fit->score = -0.5 * (content > 1 ? content - 1 : 0) /* a value is a word: more are likely phrases */ - (is_mark(&c->tokens[from]) && strcmp(c->tokens[from].text, "(") ? 1 : 0)
               - (content ? 0 : 1.5); /* only little words: `the` is no value */
    fit->text = out.at ? out.at : "";
    bool plain = content > 1;
    for (int t = from; t < to; t++) plain &= c->tokens[t].kind == WORD && strcasecmp(c->tokens[t].text, "and") && strcasecmp(c->tokens[t].text, "then"); /* `a and b` is two things */
    if (plain) fit->score = -0.2, fit->text = form("\"%s\"", fit->text); /* `say too big` says a text */
    if (content == 1 && plan_names && to - from == 1 && c->tokens[from].kind == WORD) { /* in a plan */
        if (has(plan_names, lower(c->tokens[from].text))) fit->score = 0.8; /* `count` the plan named, not `count of` */
        else if (strcasecmp(c->tokens[from].text, "it")) fit->text = form("\"%s\"", fit->text); /* `say fine`, `at apples`: a word it never named is a text */
    }
    if (joined) fit->score -= 2;
    return fit;
}
static Fit *best_phrase(Clause *c, int from, int to);
/* the name in the words from..to, which are words only: the last of them, as `a list of numbers` names `numbers` */
static Fit *name_in(Clause *c, int from, int to) {
    int last = -1, content = 0;
    if (to - from > 5) return NULL; /* a name is said in a few words */
    for (int t = from; t < to; t++) {
        if (c->tokens[t].kind != WORD || !strcasecmp(c->tokens[t].text, "and") || !strcasecmp(c->tokens[t].text, "then")) return NULL;
        if (!stop_token(&c->tokens[t])) last = t, content++;
    }
    if (last < 0) return NULL;
    Fit *fit = take(sizeof *fit);
    fit->score = -0.1 - 0.1 * (content - 1), fit->text = c->tokens[last].text; /* less than a word left out */
    Text from_words = {0};
    for (int t = from; t < to && content > 1; t++)
        if (!stop_token(&c->tokens[t])) add(&from_words, "%s%s", from_words.length ? " " : "", c->tokens[t].text);
    fit->named_from = from_words.at;
    return fit;
}
/* whether the brackets in the words from..to match, and in WHOLE whether they are all in one */
static bool brackets(const Clause *c, int from, int to, bool *whole) {
    int deep = 0;
    *whole = !strcmp(c->tokens[from].text, "(");
    for (int t = from; t < to; t++) {
        if (c->tokens[t].kind == STRING) continue;
        deep += !strcmp(c->tokens[t].text, "(") ? 1 : !strcmp(c->tokens[t].text, ")") ? -1 : 0;
        if (deep < 0) return false;
        if (!deep && t + 1 < to) *whole = false; /* `(a) + (b)` is not one bracket */
    }
    return !deep;
}
/* what fills a place from..to: another phrase, or the words as written */
static Fit *place_fit(Clause *c, int from, int to) {
    bool whole;
    if (!brackets(c, from, to, &whole)) return NULL;
    if (whole && to - from > 2) { /* `(dx squared + dy squared)`: what is in the brackets, in them */
        const Fit *inside = place_fit(c, from + 1, to - 1);
        if (inside && inside->shape) {
            Fit *fit = take(sizeof *fit);
            *fit = *inside, fit->text = form("(%s)", inside->text), fit->shape = NULL;
            return fit;
        }
    }
    Fit *phrase = best_phrase(c, from, to), *written = as_written(c, from, to);
    if (phrase && phrase->shape->word->naming) phrase = NULL; /* a name is not set in the middle of a sentence */
    return phrase && phrase->score > written->score ? phrase : written;
}
/* how well one phrase covers the words from..to: its words in order, a place taking one or more words */
typedef struct { double score; int next; Fit *fill; bool over; /* a little word of the text passed, the phrase's word still to come */ } Step;
/* whether place N of a word takes a name: the place that has its name (`NAME is VALUE`), or one called NAME */
static bool name_place(const Word *word, int n) { return n == word->naming - 1 || (word->names[n] && !strncmp(word->names[n], "NAME", 4)); }
/* TEXT asked, with its `?` */
static const char *as_asked(const char *text) { return *text && text[strlen(text) - 1] == '?' ? text : form("%s?", text); }
static Fit *shape_fit(Clause *c, const Shape *shape, int from, int to) {
    const Tokens *pattern = shape->pattern;
    int length = pattern->length, width = to - from + 1;
    Step *table = take((size_t)(length + 1) * width * sizeof *table); /* [p * width + (t - from)] */
    const double NONE = -1e9;
    for (int p = length; p >= 0; p--)
        for (int t = to; t >= from; t--) {
            Step *here = &table[p * width + (t - from)];
            here->score = NONE;
            if (p == length) { if (t == to) here->score = 0; continue; }
            const Token *wanted = &pattern->at[p];
            int n;
            if (wanted->kind == SIGN && is_slot(wanted->text, &n)) { /* `ⁿ`, a sign that is a place: itself, and nothing else */
                double rest = t < to && c->tokens[t].kind == SIGN && !strcmp(c->tokens[t].text, shape->word->sign[n]) ? table[(p + 1) * width + (t + 1 - from)].score : NONE;
                if (rest <= NONE) continue;
                Fit *fill = take(sizeof *fill);
                fill->score = 1, fill->text = c->tokens[t].text;
                *here = (Step){fill->score + rest, t + 1, fill, false};
                continue;
            }
            if (wanted->kind != STRING && is_slot(wanted->text, &n)) {
                double after = table[(p + 1) * width + (t - from)].score; /* a place the words do not fill keeps its name: `PATH` */
                if (after > NONE && shape->word->names[n]) {
                    Fit *blank = take(sizeof *blank);
                    blank->score = -0.7, blank->text = shape->word->names[n];
                    bool then = t >= c->length || is_mark(&c->tokens[t]) || stop_token(&c->tokens[t]); /* no words that fill it come next */
                    if (recent && then && !name_place(shape->word, n)) blank->score = 0.2, blank->text = recent; /* `the average` of the numbers just named */
                    if (blank->score + after > here->score) *here = (Step){blank->score + after, t, blank, false};
                }
                for (int end = t + 1; end <= to; end++) {
                    /* a little word between the phrase's words is passed, not swallowed into the place:
                     * `number in a list` says a place is `number`, then `in ...` fits the words after */
                    if (end < to && stop_token(&c->tokens[end - 1]) && strcasecmp(c->tokens[end - 1].text, "it")) continue;
                    double rest = table[(p + 1) * width + (end - from)].score;
                    if (rest <= NONE) continue;
                    Fit *fill = place_fit(c, t, end);
                    if (!fill) continue;
                    if (name_place(shape->word, n) && (fill->shape || strchr(fill->text, ' ') || strchr(fill->text, '"')) && !(fill = name_in(c, t, end))) continue; /* a name is one word */
                    if (fill->score + rest > here->score) *here = (Step){fill->score + rest, end, fill, false};
                }
                continue;
            }
            bool content = !little_mark(wanted) && (is_mark(wanted) || !is_stop(lower(wanted->text)));
            if (t < to && stop_token(&c->tokens[t])) { /* a little word between the phrase's words: `to a file` is `to file` */
                double over = table[p * width + (t + 1 - from)].score;
                if (over > NONE && over - 0.1 > here->score) *here = (Step){over - 0.1, t + 1, NULL, true};
            }
            double skipped = table[(p + 1) * width + (t - from)].score; /* a word of the phrase left out */
            double missed = content ? 1.0 : !p && article(wanted) ? 0.1 : 0.8; /* `sum of numbers` is `the sum of numbers` */
            if (skipped > NONE && skipped - missed > here->score) *here = (Step){skipped - missed, t, NULL, false};
            if (t < to) {
                double like = token_like(&c->tokens[t], wanted), rest = table[(p + 1) * width + (t + 1 - from)].score;
                if (like > 0 && rest > NONE && like * (content ? 1 : 0.3) + rest > here->score) *here = (Step){like * (content ? 1 : 0.3) + rest, t + 1, NULL, false};
            }
        }
    if (table[from - from].score <= NONE) return NULL;
    /* the line it gives, and that some word of its own was written */
    Fit *fit = take(sizeof *fit);
    fit->shape = shape, fit->score = table[0].score;
    if (!shape->in_scope) add_use(&fit->uses, use_name(c->from, shape->word->line->source->path));
    Text out = {0};
    bool said = false, little = true, left_out = false; /* `NAME is VALUE` has only little words: all must be written */
    bool places = false, slip = false; /* a phrase with no places is a word of its own: `eight` is no slip of `height` */
    for (int p = 0; p < length; p++) {
        const Token *wanted = &pattern->at[p];
        int n;
        if (wanted->kind != STRING && !is_slot(wanted->text, &n) && !little_mark(wanted) && (is_mark(wanted) || !is_stop(lower(wanted->text)))) little = false;
    }
    for (int p = 0, t = from; p < length; p++) {
        const Step *step = &table[p * width + (t - from)];
        if (step->over) { t = step->next, p--; continue; }
        const Token *wanted = &pattern->at[p];
        int n;
        const char *piece;
        if (wanted->kind != STRING && is_slot(wanted->text, &n)) {
            piece = step->fill->text, places = true;
            if (name_place(shape->word, n) && !fit->named) fit->named = piece, fit->named_from = step->fill->named_from;
            for (size_t u = 0; u < step->fill->uses.length; u++) add_use(&fit->uses, step->fill->uses.at[u]);
            if (step->fill->shape && p + 1 < length) piece = form("(%s)", piece), fit->score -= 0.05; /* a phrase in the middle keeps to itself, and is harder to read */
        } else {
            piece = wanted->kind == STRING ? form("\"%s\"", wanted->text) : wanted->text;
            said |= step->next > t && !little_mark(wanted) && (is_mark(wanted) || !is_stop(lower(wanted->text)));
            left_out |= step->next == t;
            slip |= step->next > t && wanted->kind == WORD && token_like(&c->tokens[t], wanted) < 0.9;
        }
        bool tight = out.length && (!strcmp(piece, ",") || !strcmp(piece, ")") || !strcmp(piece, "]") || !strcmp(piece, ":") || out.at[out.length - 1] == '(' || out.at[out.length - 1] == '[');
        add(&out, "%s%s", out.length && !tight ? " " : "", piece);
        t = step->next;
    }
    if ((little ? left_out : !said) || (slip && !places)) return NULL;
    if (little && shape->word->naming) fit->score += 0.5; /* `total is 0`: its little words are all it has */
    fit->text = asks_before(shape->word) ? as_asked(out.at) : out.at;
    return fit;
}
/* whether a word of the phrase is among the words from..to: else it is not looked at there */
static bool may_fit(const Clause *c, const Shape *shape, int from, int to) {
    for (int p = 0; p < shape->pattern->length; p++) {
        if (shape->pattern->at[p].kind != SIGN) continue;
        bool up = false;
        for (int t = from; t < to && !up; t++) up = c->tokens[t].kind == SIGN;
        if (!up) return false;
    }
    bool little = true; /* `NAME is VALUE`: its little words are looked for */
    for (int p = 0; p < shape->pattern->length; p++) {
        const Token *wanted = &shape->pattern->at[p];
        int n;
        if (wanted->kind == STRING || is_slot(wanted->text, &n) || little_mark(wanted) || (!is_mark(wanted) && is_stop(lower(wanted->text)))) continue;
        little = false;
        for (int t = from; t < to; t++)
            if (token_like(&c->tokens[t], wanted) > 0) return true;
    }
    for (int p = 0; little && p < shape->pattern->length; p++) {
        const Token *wanted = &shape->pattern->at[p];
        int n;
        if (wanted->kind == STRING || is_slot(wanted->text, &n)) continue;
        bool found = false;
        for (int t = from; t < to && !found; t++) found = !strcasecmp(c->tokens[t].text, wanted->text);
        if (!found) return false;
    }
    return little;
}
static Fit *best_phrase(Clause *c, int from, int to) {
    size_t key = (size_t)from * (c->length + 1) + to;
    if (c->done[key]) return c->best[key];
    c->done[key] = 1; /* while it is worked out, a place inside it takes no phrase of the same words */
    Fit *best = NULL;
    for (size_t i = 0; i < c->shapes.length; i++) {
        const Shape *shape = c->shapes.at[i];
        if (!may_fit(c, shape, from, to)) continue;
        Fit *fit = shape_fit(c, shape, from, to);
        if (fit && (!best || fit->score > best->score || (fit->score == best->score && fit->shape->in_scope && !best->shape->in_scope))) best = fit;
    }
    if (from + 1 < to && stop_token(&c->tokens[from])) { /* `the sum of the list` is `sum of list` */
        Fit *later = best_phrase(c, from + 1, to);
        if (later && (!best || later->score - 0.05 > best->score)) {
            best = take(sizeof *best);
            *best = *later;
            best->score -= 0.05;
        }
    }
    return c->best[key] = best;
}
/* The shapes to try for a clause: the words of the clause name the shapes that have one of them,
 * so a plan does not try every phrase of every library at every step. A shape of only little words
 * is always tried: its little words are all it has to match. */
typedef struct { Kind kind; const char *text; List shapes; unsigned long long mark; } ShapeToken;
static struct {
    Program *program;
    long version;
    const Source *source;
    bool sees_all;
    const Source *words_of;
    bool valid;
    List shapes, little;
    Map tokens;          /* kind and lower-case text -> ShapeToken */
    Map exact, near, marks; /* content words -> List of ShapeToken: exact, one-change/stem keys, marks */
} shape_cache;
static unsigned long long shape_stamp;
static bool shapes_for_asking(Program *program, const Line *asking) {
    return shape_cache.valid && shape_cache.program == program && shape_cache.version == program->version &&
           shape_cache.source == (asking ? asking->source : NULL) && shape_cache.sees_all == (asking && asking->sees_all) &&
           shape_cache.words_of == (asking ? asking->words_of : NULL);
}
static void index_shape_token(Map *index, const char *key, ShapeToken *one) {
    List *tokens = map_get(index, key);
    if (!tokens) {
        tokens = take(sizeof *tokens);
        *tokens = (List){0};
        map_put(index, key, tokens);
    }
    for (size_t i = 0; i < tokens->length; i++)
        if (tokens->at[i] == one) return;
    push(tokens, one);
}
/* the phrases a file can be shown: its own and those it sees, then every library's */
static List shapes_for(Program *program, const Line *asking) {
    if (shapes_for_asking(program, asking)) return shape_cache.shapes;
    List shapes = {0};
    Map keys = {0};
    for (int pass = 0; pass < 2; pass++) {
        Program *from = pass ? all_of() : program;
        for (size_t i = 0; i < from->words.length; i++) {
            const Word *word = from->words.at[i];
            if ((!pass && asking && !sees(asking, word)) || (pass && kept_from(asking, word)) || reads_each(word) || repeats_before(word)) continue; /* `until it ...` has until_line */
            for (size_t k = 0; k < word->patterns.length; k++) {
                const char *key = form("%s %s", key_of(word, k), ((const Line *)word->headers.at[k])->text); /* `A SIGN B` is a line for each sign */
                if (map_get(&keys, key)) continue;
                map_put(&keys, key, (void *)1);
                Shape *shape = take(sizeof *shape);
                *shape = (Shape){word, k, word->patterns.at[k], !pass, false, 0};
                const Tokens *pattern = shape->pattern;
                int tail = -1; /* a block place that ends the phrase is the lines below: no part of the line fills it */
                if (pattern->length > 1 && pattern->at[pattern->length - 1].kind != STRING && is_slot(pattern->at[pattern->length - 1].text, &tail) && block_places(word) & 1u << tail) {
                    Tokens *shorter = take(sizeof *shorter);
                    *shorter = *pattern, shorter->length--;
                    shape->pattern = shorter, shape->block = true;
                }
                if (asks_before(word)) { /* its place is the line before */
                    Tokens *rest = take(sizeof *rest);
                    *rest = *pattern, rest->at++, rest->length--;
                    shape->pattern = rest;
                }
                push(&shapes, shape);
            }
        }
    }
    List little = {0};
    Map tokens = {0}, exact = {0}, near = {0}, marks = {0};
    for (size_t i = 0; i < shapes.length; i++) {
        Shape *shape = shapes.at[i];
        bool only_little = true;
        for (int p = 0; p < shape->pattern->length; p++) {
            const Token *wanted = &shape->pattern->at[p];
            int n;
            if (wanted->kind == STRING || is_slot(wanted->text, &n) || little_mark(wanted) || (!is_mark(wanted) && is_stop(lower(wanted->text)))) continue;
            only_little = false;
            const char *text = wanted->kind == WORD ? lower(wanted->text) : wanted->text;
            bool repeated = false;
            for (int q = 0; q < p && !repeated; q++) {
                const Token *before = &shape->pattern->at[q];
                if (before->kind != wanted->kind) continue;
                const char *other = before->kind == WORD ? lower(before->text) : before->text;
                repeated = !strcmp(other, text);
            }
            if (repeated) continue;
            const char *key = form("%d\t%s", (int)wanted->kind, text);
            ShapeToken *one = map_get(&tokens, key);
            if (!one) {
                one = take(sizeof *one);
                *one = (ShapeToken){wanted->kind, text, {0}, 0};
                map_put(&tokens, key, one);
            }
            push(&one->shapes, shape);
            if (one->kind == WORD) {
                index_shape_token(&exact, one->text, one);
                size_t length = strlen(one->text);
                for (size_t c = 0; c < length; c++)
                    index_shape_token(&near, form("%.*s%s", (int)c, one->text, one->text + c + 1), one);
                const char *base = stem(one->text);
                if (strcmp(base, one->text)) index_shape_token(&near, base, one);
            } else index_shape_token(&marks, one->text, one);
        }
        if (only_little) push(&little, shape);
    }
    shape_cache.program = program, shape_cache.version = program->version, shape_cache.source = asking ? asking->source : NULL;
    shape_cache.sees_all = asking && asking->sees_all, shape_cache.words_of = asking ? asking->words_of : NULL;
    shape_cache.valid = true, shape_cache.shapes = shapes, shape_cache.little = little;
    shape_cache.tokens = tokens, shape_cache.exact = exact, shape_cache.near = near, shape_cache.marks = marks;
    return shape_cache.shapes;
}
/* add the shapes of the content tokens at KEY in INDEX that really can cover ASKED */
static void shape_in_index(const Map *index, const char *key, const Token *asked, List *found, unsigned long long stamp) {
    const List *tokens = map_get(index, key);
    if (!tokens) return;
    for (size_t i = 0; i < tokens->length; i++) {
        ShapeToken *one = tokens->at[i];
        if (one->mark == stamp) continue;
        one->mark = stamp;
        Token wanted = {one->kind, one->text, 0, 0};
        if (token_like(asked, &wanted) <= 0) continue;
        for (size_t s = 0; s < one->shapes.length; s++) {
            Shape *shape = one->shapes.at[s];
            if (shape->mark == stamp) continue;
            shape->mark = stamp;
            push(found, shape);
        }
    }
}
static void shape_word_in_index(const char *word, const Token *asked, List *found, unsigned long long stamp) {
    shape_in_index(&shape_cache.exact, word, asked, found, stamp);
    shape_in_index(&shape_cache.near, word, asked, found, stamp);
    const char *base = stem(word);
    if (strcmp(base, word)) {
        shape_in_index(&shape_cache.exact, base, asked, found, stamp);
        shape_in_index(&shape_cache.near, base, asked, found, stamp);
    }
    size_t length = strlen(word);
    for (size_t c = 0; c < length; c++) {
        const char *cut = form("%.*s%s", (int)c, word, word + c + 1);
        shape_in_index(&shape_cache.exact, cut, asked, found, stamp);
        shape_in_index(&shape_cache.near, cut, asked, found, stamp);
    }
}
/* the shapes that can cover at least one word of TOKENS; all of them when SHAPES is not the cached list */
static List shape_candidates(const Tokens *tokens, const List *shapes) {
    if (!shape_cache.valid || shape_cache.shapes.length != shapes->length || shape_cache.shapes.at != shapes->at) return *shapes;
    unsigned long long stamp = ++shape_stamp;
    if (!stamp) {
        for (size_t i = 0; i < shapes->length; i++) ((Shape *)shapes->at[i])->mark = 0;
        for (size_t slot = 0; slot < shape_cache.tokens.room; slot++) {
            ShapeToken *one = shape_cache.tokens.values[slot];
            if (one) one->mark = 0;
        }
        stamp = shape_stamp = 1;
    }
    List found = {0};
    for (int t = 0; t < tokens->length; t++) {
        const Token *asked = &tokens->at[t];
        if (asked->kind == STRING || asked->kind == NUMBER) continue;
        if (asked->kind == WORD) shape_word_in_index(lower(asked->text), asked, &found, stamp);
        else shape_in_index(&shape_cache.marks, asked->text, asked, &found, stamp);
    }
    for (size_t s = 0; s < shape_cache.little.length; s++) {
        Shape *shape = shape_cache.little.at[s];
        if (shape->mark == stamp) continue;
        shape->mark = stamp;
        push(&found, shape);
    }
    return found;
}
/* the steps of one clause: phrases one after another, the words between them left out, and put in LEFT */
static List steps_of(Clause *c, double *total, List *left) {
    double *score = take((size_t)(c->length + 1) * sizeof *score);
    int *next = take((size_t)(c->length + 1) * sizeof *next);
    Fit **taken = take((size_t)(c->length + 1) * sizeof *taken);
    for (int i = c->length - 1; i >= 0; i--) {
        bool little = stop_token(&c->tokens[i]) || is_mark(&c->tokens[i]);
        score[i] = score[i + 1] - (little ? 0 : 0.3), next[i] = i + 1, taken[i] = NULL; /* this word left out */
        for (int j = i + 1; j <= c->length; j++) {
            Fit *fit = best_phrase(c, i, j);
            if (fit && fit->score >= 0.7 && fit->score + score[j] > score[i]) score[i] = fit->score + score[j], next[i] = j, taken[i] = fit;
        }
    }
    List steps = {0};
    for (int i = 0; i < c->length; i = next[i])
        if (taken[i]) push(&steps, taken[i]);
        else if (!stop_token(&c->tokens[i]) && !is_mark(&c->tokens[i])) push(left, (void *)c->tokens[i].text);
    *total = score[0];
    return steps;
}
/* the text, a sentence or a part of one at a time: `.`, `?`, `!`, `;` and new lines end one, and a long
 * one is cut at its commas */
static List clauses_of(const char *text) {
    List clauses = {0};
    const char *start = text;
    bool quoted = false; /* in a text: `"units."` ends nothing */
    for (const char *s = text;; s++) {
        if (*s == '"') quoted = !quoted;
        bool end = !*s || *s == '\n' || (!quoted && (*s == ';' || *s == '?' || *s == '!' ||
                   (*s == '.' && !(s > text && isdigit((unsigned char)s[-1]) && isdigit((unsigned char)s[1])))));
        if (!end) continue;
        if (s > start) push(&clauses, copy(start, s - start));
        if (!*s) break;
        start = s + 1;
    }
    List cut = {0};
    for (size_t i = 0; i < clauses.length; i++) {
        const char *clause = clauses.at[i];
        Line line = {0};
        line.text = clause;
        if (tokens_of(&line, clause).length <= LONGEST_CLAUSE || !strchr(clause, ',')) { push(&cut, (void *)clause); continue; }
        char *parts = copy(clause, strlen(clause)), *rest;
        for (char *part = strtok_r(parts, ",", &rest); part; part = strtok_r(NULL, ",", &rest)) push(&cut, part);
    }
    return cut;
}
static Clause clause_of(const char *text, List shapes, const char *from) {
    Line line = {0};
    line.text = text;
    Tokens tokens = tokens_of(&line, text);
    if (tokens.length > LONGEST_CLAUSE) tokens.length = LONGEST_CLAUSE; /* the rest is too far to say how it groups */
    size_t cells = (size_t)(tokens.length + 1) * (tokens.length + 1);
    List candidates = shape_candidates(&tokens, &shapes);
    return (Clause){tokens.at, tokens.length, candidates, take(cells * sizeof(Fit *)), take(cells), from};
}
/* the words a request may say for a phrase's own: `more than` is `>`, `show` is `say` */
static const char *plainly(const char *clause) {
    static const char *said[][2] = {
        {"is not less than", ">="}, {"is not smaller than", ">="}, {"is no less than", ">="}, {"not less than", ">="}, {"no less than", ">="},
        {"is not more than", "<="}, {"is not greater than", "<="}, {"is no more than", "<="}, {"not more than", "<="}, {"no more than", "<="},
        {"not greater than", "<="},
        {"decimal places", "places"}, {"decimal place", "place"}, {"zero", "0"}, {"one", "1"}, {"two", "2"}, {"three", "3"},
        {"four", "4"}, {"five", "5"}, {"six", "6"}, {"seven", "7"}, {"eight", "8"}, {"nine", "9"}, {"ten", "10"},
        {"is more than", ">"}, {"is greater than", ">"}, {"is bigger than", ">"}, {"is larger than", ">"},
        {"more than", ">"}, {"greater than", ">"}, {"bigger than", ">"}, {"larger than", ">"},
        {"is less than", "<"}, {"is smaller than", "<"}, {"less than", "<"}, {"smaller than", "<"},
        {"is at least", ">="}, {"at least", ">="}, {"is at most", "<="}, {"at most", "<="},
        {"is equal to", "="}, {"equals", "="}, {"save", "write"}, {"store", "write"}, {"percentage", "percent"}, {"percentages", "percent"}, {"a comma", "\", \""}, {"commas", "\", \""}, {"a space", "\" \""}, {"spaces", "\" \""},
        {"show", "say"}, {"print", "say"}, {"display", "say"},
        {"an empty array", "an empty list"}, {"an empty collection", "an empty list"}, {"an empty string", "an empty text"},
        {"an empty object", "a new table"}, {"an empty map", "a new table"}, {"an empty dictionary", "a new table"}, {"an empty table", "a new table"},
        {"a new object", "a new table"}, {"biggest of", "largest of"}, {"highest of", "largest of"}, {"maximum of", "largest of"}, {"lowest of", "smallest of"}, {"minimum of", "smallest of"},
        {"mean of", "average of"}, {"delete", "remove"}, {"position of", "place of"}, {"uppercase", "upper case"}, {"lowercase", "lower case"},
        {"divided by", "/"}, {"multiplied by", "*"}, {"plus", "+"}, {"minus", "-"}, {"how many", "count"}, {"how much", "count"}, {"the number of", "the count of"}, {"number of", "the count of"},
    };
    Text out = {0};
    for (const char *s = clause; *s;) {
        bool start = s == clause || !isalnum((unsigned char)s[-1]), done = false;
        for (size_t i = 0; start && i < sizeof said / sizeof *said; i++) {
            size_t n = strlen(said[i][0]);
            if (strncasecmp(s, said[i][0], n) || isalnum((unsigned char)s[n])) continue;
            add(&out, "%s", said[i][1]), s += n, done = true;
            break;
        }
        if (!done) add(&out, "%c", *s++);
    }
    return out.at ? out.at : "";
}
/* a request that says the name before the value said as phrases do: `set total to 0` is `total is 0` */
static const char *reordered(const char *clause) {
    static const char *said[][2] = {{"set ", " to "}, {"let ", " be "}};
    const char *s = clause;
    while (isspace((unsigned char)*s)) s++;
    static const char *making[] = {"make ", "create "}, *calling[] = {" called ", " named "};
    for (size_t m = 0; m < 2; m++) /* `make a new table called stock` is `stock is a new table` */
        for (size_t k = 0; !strncasecmp(s, making[m], strlen(making[m])) && k < 2; k++) {
            const char *called = find_letters(s, calling[k]);
            if (called) return form("%s is %.*s", called + strlen(calling[k]), (int)(called - s - strlen(making[m])), s + strlen(making[m]));
        }
    for (size_t i = 0; i < sizeof said / sizeof *said; i++) {
        if (strncasecmp(s, said[i][0], strlen(said[i][0]))) continue;
        const char *name = s + strlen(said[i][0]), *to = find_letters(name, said[i][1]);
        if (!to) continue;
        if (!strncasecmp(name, "the ", 4)) name += 4;
        return form("%.*s is %s", (int)(to - name), name, to + strlen(said[i][1]));
    }
    return clause;
}
/* whether TEXT has WORD as a whole word, in any case */
static bool has_word_in(const char *text, const char *word) {
    size_t n = strlen(word);
    for (const char *s = text; (s = find_letters(s, word)); s++)
        if ((s == text || !isalnum((unsigned char)s[-1])) && !isalnum((unsigned char)s[n])) return true;
    return false;
}
/* the steps of one clause, its first word tried later too: `round the price` as `the price round` */
static List clause_steps(const char *text, List shapes, const char *from, double *score, List *left) {
    double best = -1e9;
    List chosen = {0}, unused = {0};
    for (int moved = 0; moved <= 6; moved++) {
        Clause c = clause_of(text, shapes, from);
        int first = 0;
        while (first < c.length && stop_token(&c.tokens[first])) first++; /* `then`, `the`: no word to move */
        if (moved && (first + moved >= c.length || c.tokens[first].kind != WORD)) break;
        Token word = c.tokens[first];
        for (int t = first; t < first + moved; t++) c.tokens[t] = c.tokens[t + 1];
        c.tokens[first + moved] = word;
        double total;
        List out = {0}, steps = steps_of(&c, &total, &out);
        if (moved) total -= 0.3;
        bool taken_as_value = false; /* a word moved later is a word of the phrase, not what fills a place: `lines of file read` */
        for (size_t i = 0; moved && i < steps.length && !taken_as_value; i++) {
            const Fit *fit = steps.at[i];
            if (!fit->shape) continue;
            taken_as_value = has_word_in(fit->text, word.text) && !has_word_in(phrase_text(fit->shape->word, fit->shape->k), word.text);
        }
        if (taken_as_value) continue;
        if (total > best) best = total, chosen = steps, unused = out;
    }
    if (score) *score = best;
    if (left) for (size_t i = 0; i < unused.length; i++) push(left, unused.at[i]);
    return chosen;
}
static Fit *indented(const Fit *fit) {
    Fit *in = take(sizeof *in);
    *in = *fit;
    in->text = form("    %s", fit->text);
    return in;
}
/* the lines to write for a text, one list of steps for each clause; `if it > 10, say "big"` is a question
 * with its lines under it */
/* CLAUSE, `until it equals zero` and what comes after a comma, as a line and the lines under it; none when it is not so */
static List until_lines(const char *clause, List shapes, const char *from) {
    List out = {0};
    if (strncasecmp(clause, "until it ", 9)) return out;
    const char *comma = strchr(clause, ','), *end = comma ? comma : clause + strlen(clause);
    List question = clause_steps(copy(clause + 6, end - clause - 6), shapes, from, NULL, NULL);
    if (question.length != 1) return out;
    Fit *again = take(sizeof *again);
    *again = *(Fit *)question.at[0];
    if (strncmp(again->text, "it ", 3)) return out;
    again->text = form("until %s", again->text);
    push(&out, again);
    List then = comma ? clause_steps(comma + 1, shapes, from, NULL, NULL) : (List){0};
    for (size_t t = 0; t < then.length; t++) push(&out, indented(then.at[t]));
    return out;
}
static List lines_for(Program *program, const Line *asking, const char *text) {
    List shapes = shapes_for(program, asking), out = {0}, clauses = clauses_of(text);
    const char *from = asking->source ? asking->source->path : program->top->path;
    for (size_t i = 0; i < clauses.length; i++) {
        const char *clause = plainly(reordered(clauses.at[i])), *s = clause;
        while (isspace((unsigned char)*s)) s++;
        const char *comma = strchr(s, ',');
        List until = until_lines(s, shapes, from);
        for (size_t t = 0; t < until.length; t++) push(&out, until.at[t]);
        if (until.length) continue;
        if (!strncasecmp(s, "if ", 3) && comma) {
            List question = clause_steps(copy(s + 3, comma - s - 3), shapes, from, NULL, NULL), then = clause_steps(comma + 1, shapes, from, NULL, NULL);
            if (question.length == 1 && then.length) {
                Fit *asked = take(sizeof *asked);
                *asked = *(Fit *)question.at[0];
                asked->text = as_asked(asked->text);
                push(&out, asked);
                for (size_t t = 0; t < then.length; t++) push(&out, indented(then.at[t]));
                continue;
            }
        }
        List steps = clause_steps(clause, shapes, from, NULL, NULL);
        for (size_t t = 0; t < steps.length; t++) push(&out, steps.at[t]);
    }
    return out;
}
static bool gives_value(const Fit *fit);
/* TEXT as a sentence of a program: with a capital, and its end, a `:` when what comes next is under it (DEEPER) */
static const char *as_sentence(const char *text, bool deeper) {
    if (!strncmp(text, "def ", 4)) return text; /* the header of a word */
    if (strchr(text, '(')) text = brackets_said(text);
    size_t in = strspn(text, " "), length = strlen(text);
    char *said = copy(text, length);
    if (islower((unsigned char)said[in]) && (islower((unsigned char)said[in + 1]) || said[in + 1] == '-' || !strncmp(said + in, "a ", 2))) said[in] = (char)toupper((unsigned char)said[in]);
    return length && strchr("?:.", said[length - 1]) ? said : form("%s%c", said, deeper ? ':' : '.');
}
/* what is asked for as a sentence of a program, without the capital it starts with and its dot: `Say 1.` is `say 1` */
static const char *as_asked_for(const char *text) {
    size_t length = strlen(text);
    if (length > 1 && text[length - 1] == '.' && text[length - 2] != '.') length--;
    char *said = copy(text, length);
    if (isupper((unsigned char)*said) && islower((unsigned char)said[1])) *said = (char)tolower((unsigned char)*said);
    return said;
}
/* the best whole lines for a line that does not read, as phrases would say it: at most MOST */
List rewrites_of(Program *program, const Line *line, size_t most) {
    List shapes = shapes_for(program, line), found = {0};
    const char *plain = plainly(line->text); /* `a comma` is `", "` */
    Clause c = clause_of(plain, shapes, line->file);
    if (!c.length) return found;
    List all = {0};
    for (size_t i = 0; i < c.shapes.length; i++) {
        const Shape *shape = c.shapes.at[i];
        if (!may_fit(&c, shape, 0, c.length)) continue;
        Fit *fit = shape_fit(&c, shape, 0, c.length);
        if (!fit || fit->score < 0.7 || !strcmp(fit->text, line->text)) continue;
        int quotes = 0;
        for (const char *q = plain; *q; q++) quotes -= *q == '"';
        for (const char *q = fit->text; *q; q++) quotes += *q == '"';
        bool blank = false; /* a place left as its name is no line to write */
        for (const char *w = fit->text; *w && !blank; w++)
            if (isupper((unsigned char)w[0]) && isupper((unsigned char)w[1]) && (w == fit->text || !isalnum((unsigned char)w[-1]))) {
                size_t n = 0;
                while (isupper((unsigned char)w[n]) || isdigit((unsigned char)w[n]) || w[n] == '_') n++;
                blank = !strstr(line->text, copy(w, n));
            }
        if (quotes <= 0 && !blank) push(&all, fit); /* words made a text are a guess at what the line means, not how to write it */
    }
    double first = 0;
    while (found.length < most && all.length) { /* the best first, each line once */
        size_t top = 0;
        for (size_t i = 1; i < all.length; i++)
            if (((Fit *)all.at[i])->score > ((Fit *)all.at[top])->score) top = i;
        Fit *fit = all.at[top];
        all.at[top] = all.at[--all.length];
        if (found.length && fit->score < first - 0.5) break; /* far worse than the best: another line altogether */
        if (!found.length) first = fit->score;
        bool again = false;
        for (size_t i = 0; i < found.length; i++) again |= !strcmp(((Rewrite *)found.at[i])->text, fit->text);
        if (again) continue;
        Rewrite *rewrite = take(sizeof *rewrite);
        *rewrite = (Rewrite){fit->text, uses_said(&fit->uses)};
        push(&found, rewrite);
    }
    return found;
}

/* the parts of a request, each looked up alone: its sentences, cut at commas and at `and` and `then` */
static List parts_of(const char *text) {
    List parts = {0}, clauses = clauses_of(text);
    for (size_t c = 0; c < clauses.length; c++) {
        const char *clause = clauses.at[c], *start = clause;
        for (const char *s = clause;; s++) {
            size_t cut = !*s || *s == ',' ? 1 : 0;
            static const char *joints[] = {"and ", "then "};
            for (size_t k = 0; !cut && (s == clause || s[-1] == ' ') && k < sizeof joints / sizeof *joints; k++)
                if (!strncasecmp(s, joints[k], strlen(joints[k]))) cut = strlen(joints[k]);
            if (!cut) continue;
            const char *from = start, *to = s;
            while (from < to && isspace((unsigned char)*from)) from++;
            while (to > from && isspace((unsigned char)to[-1])) to--;
            if (to > from) push(&parts, (void *)plainly(copy(from, to - from)));
            if (!*s) break;
            start = s + cut, s += cut - 1;
        }
    }
    return parts;
}
/* the words of a part that say what it wants: not the little ones, nor `I want to` */
static List wanted_words(const char *part) {
    List query = {0}, all = words_of(part, NULL);
    for (size_t i = 0; i < all.length; i++)
        if (!is_stop(all.at[i]) && !asking_word(all.at[i])) push(&query, all.at[i]);
    return query;
}
/* TEXT in quotes, as JSON writes a string */
static void json_text(Text *out, const char *text) {
    add(out, "\"");
    for (const unsigned char *s = (const unsigned char *)text; *s; s++) {
        if (*s == '"' || *s == '\\') add(out, "\\%c", *s);
        else if (*s == '\n') add(out, "\\n");
        else if (*s == '\t') add(out, "\\t");
        else if (*s < 0x20) add(out, "\\u%04x", *s);
        else add(out, "%c", *s);
    }
    add(out, "\"");
}
static void json_uses(Text *out, const List *uses) {
    add(out, "[");
    for (size_t u = 0; u < uses->length; u++) add(out, "%s", u ? ", " : ""), json_text(out, uses->at[u]);
    add(out, "]");
}
/* a phrase as a JSON object: where it is, the resource it needs (null when the file has it), what it does,
 * its examples and the kinds its versions take and give */
static void json_hit(Text *out, const Hit *hit, const char *from) {
    add(out, "{\"phrase\": "), json_text(out, hit->phrase);
    add(out, ", \"file\": "), json_text(out, hit->path);
    add(out, ", \"line\": %d, \"use\": ", hit->number);
    if (hit->in_scope) add(out, "null");
    else json_text(out, use_name(from, hit->path));
    List comment = about(hit->word, hit->k);
    Text what = {0};
    size_t c = 0;
    for (; c < comment.length && strncmp(comment.at[c], "Example:", 8); c++) add(&what, "%s%s", c ? " " : "", (char *)comment.at[c]);
    add(out, ", \"does\": "), json_text(out, what.length ? what.at : "");
    add(out, ", \"examples\": [");
    for (bool first = true; c < comment.length; c++) {
        if (strncmp(comment.at[c], "Example:", 8)) continue;
        const char *line = (char *)comment.at[c] + 8, *gives = NULL;
        while (*line == ' ') line++;
        if (c + 1 < comment.length) {
            const char *next = (char *)comment.at[c + 1] + strspn(comment.at[c + 1], " ");
            if (!strncmp(next, "→", strlen("→"))) gives = next + strlen("→") + strspn(next + strlen("→"), " ");
        }
        add(out, "%s{\"line\": ", first ? "" : ", "), json_text(out, line);
        add(out, ", \"gives\": ");
        if (gives) json_text(out, gives);
        else add(out, "null");
        add(out, "}");
        first = false;
    }
    add(out, "], \"kinds\": [");
    for (size_t v = 0; hit->word->reads == BODY_VERSIONS && v < hit->word->versions.length; v++)
        add(out, "%s", v ? ", " : ""), json_text(out, ((Version *)hit->word->versions.at[v])->line->text + strspn(((Version *)hit->word->versions.at[v])->line->text, " "));
    add(out, "]}");
}
/* the phrases that say what the words of QUERY ask: those that have half of them, or one when there are
 * one or two, or that say all of them somewhere; at most MOST, and none of SHOWN, which gets them */
static List phrases_for(Program *program, const Line *asking, List query, size_t most, List *shown) {
    int need = query.length <= 2 ? 1 : (int)(query.length + 1) / 2;
    List hits = best(program, asking, &query, false, 40), chosen = {0};
    for (size_t i = 0; i < hits.length; i++) { /* a phrase that starts with the part's first word says what it does: `ask for NAME` */
        Hit *hit = hits.at[i];
        List places = {0}, words = words_of(hit->phrase, &places);
        const char *first = hit->phrase;
        while (*first == ' ') first++;
        size_t own = 0; /* `the count of ITEMS` starts with `count` */
        while (own + 1 < words.length && is_stop(words.at[own])) own++;
        if (words.length && isupper((unsigned char)*first) == 0 && likeness(query.at[0], words.at[own]) >= 0.9) hit->matched++;
    }
    for (size_t i = 0; i < hits.length && chosen.length < most; i++) {
        Hit *hit = hits.at[i];
        if ((hit->matched < need && hit->covered < (int)query.length) || has(shown, hit->phrase)) continue; /* its own words, or all of them somewhere */
        push(&chosen, hit), push(shown, (void *)hit->phrase);
    }
    return chosen;
}
/* TEXT, with `until it ...` as a sentence of its own; `until it is 0` asks whether two values are the same: `until it equals 0` */
static const char *as_equals(const char *text) {
    for (const char *until = strstr(text, " until it "), *before = until; until; until = NULL) { /* a line of its own: `ask for a number. until it ...` */
        while (before > text && before[-1] == ' ') before--;
        if (before > text && !strchr(".,;:", before[-1])) text = form("%.*s. %s", (int)(before - text), text, until + 1);
    }
    const char *at = strstr(text, "until it is ");
    const char *value = at ? at + strlen("until it is ") : "";
    if (!*value || (!isdigit((unsigned char)*value) && !strchr("\"-", *value) && strncmp(value, "zero", 4))) return text;
    return form("%.*suntil it equals %s", (int)(at - text), text, value);
}
void find_words(Program *program, const char *text, bool json) {
    text = as_equals(as_asked_for(text));
    List all = words_of(text, NULL);
    if (!all.length) fail(NULL, "find needs words to look for: def-phrase find \"add to a list\"");
    Line asking = {0};
    asking.source = program->top;
    asking.file = program->top->path;
    const char *use = NULL, *formula = formula_of(program, text, &use); /* a line that reads is written as it is, or as a formula */
    List lines = {0}, parts = parts_of(text);
    if (formula && strcmp(formula, text)) {
        Fit *fit = take(sizeof *fit);
        *fit = (Fit){0};
        fit->text = formula;
        if (use) push(&fit->uses, (void *)use);
        push(&lines, fit);
    } else if (!formula) lines = lines_for(program, &asking, text);
    for (size_t i = 0; i < lines.length; i++) { /* a value alone is a part of a sentence, and is told as it is */
        Fit *said = take(sizeof *said);
        *said = *(Fit *)lines.at[i];
        const Fit *next = i + 1 < lines.length ? lines.at[i + 1] : NULL;
        if (lines.length == 1 && (gives_value(said) || reads_as_written(program, form("x is %s", said->text)))) break;
        said->text = as_sentence(said->text, next && strspn(next->text, " ") > strspn(said->text, " "));
        lines.at[i] = said;
    }
    if (!parts.length) push(&parts, (void *)text);
    /* each part's phrases: those that have half its words, or one when it has one or two. A word of a
     * long request alone (`split` of `split between people`) is too little to go by */
    List found = {0}, shown = {0}, labels = {0};
    for (size_t p = 0; p < parts.length; p++) {
        List query = wanted_words(parts.at[p]);
        if (!query.length && parts.length == 1) query = all;
        if (!query.length) continue;
        List chosen = phrases_for(program, &asking, query, parts.length == 1 ? 8 : 3, &shown);
        if (!chosen.length) continue;
        List *kept = take(sizeof *kept);
        *kept = chosen;
        push(&found, kept);
        push(&labels, parts.at[p]);
    }
    if (json) { /* {"query", "write": [{"line", "uses"}], "parts": [{"part", "phrases": [...]}]} */
        Text out = {0};
        add(&out, "{\"query\": "), json_text(&out, text);
        add(&out, ", \"write\": [");
        for (size_t i = 0; i < lines.length; i++) {
            const Fit *fit = lines.at[i];
            add(&out, "%s{\"line\": ", i ? ", " : ""), json_text(&out, fit->text);
            add(&out, ", \"uses\": "), json_uses(&out, &fit->uses), add(&out, "}");
        }
        add(&out, "], \"parts\": [");
        for (size_t f = 0; f < found.length; f++) {
            const List *chosen = found.at[f];
            add(&out, "%s{\"part\": ", f ? ", " : ""), json_text(&out, labels.at[f]);
            add(&out, ", \"phrases\": [");
            for (size_t i = 0; i < chosen->length; i++) add(&out, "%s", i ? ", " : ""), json_hit(&out, chosen->at[i], program->top->path);
            add(&out, "]}");
        }
        add(&out, "]}\n");
        fputs(out.at, stdout);
        return;
    }
    if (!found.length && !lines.length) {
        printf("no phrase says anything like \"%s\"\n", text);
        return;
    }
    Text out = {0};
    if (lines.length) { /* what to write, as the phrases say it */
        add(&out, "write:\n");
        for (size_t i = 0; i < lines.length; i++) {
            const Fit *fit = lines.at[i];
            add(&out, "    %-40s %s\n", fit->text, uses_said(&fit->uses));
        }
    }
    for (size_t f = 0; f < found.length; f++) {
        const List *chosen = found.at[f];
        if (parts.length > 1) add(&out, "%sphrases for \"%s\":\n", out.length ? "\n" : "", (char *)labels.at[f]);
        else if (lines.length) add(&out, "\nphrases:\n");
        for (size_t i = 0; i < chosen->length; i++) show_hit(&out, chosen->at[i], program->top->path, true);
    }
    fputs(out.at, stdout);
}

/* ---- `def-phrase plan TEXT`: a program drafted from a plan in plain words. Each sentence of the plan
 * is a step, and a line indented under another is a part of it. A step is written as `find` writes it,
 * and more: `it` and `them` are the last value named, `say A and B` says both, and the steps after a
 * phrase that takes lines below it (`for each`, `repeat`) are those lines. A request said as one says it
 * is cut into its clauses, and the values it gives are asked for. A step no phrase says is left as a
 * comment, with the phrases closest to it and a new word that would say it. A plan under a def's line is
 * the def's body: its places are the def's, and its last value is what the def gives. */

typedef struct {
    const char *step;   /* the sentence of the plan */
    int depth;          /* how far in its lines go */
    List lines;         /* of Fit: their text indented from the depth */
    List left;          /* of char: its words no line says */
    bool found;         /* every part of it was written as phrases */
    List phrases;       /* of Hit: those closest to it */
    Fit *asked, *asked_if; /* a question it starts with: `QUESTION?`, and `if QUESTION` when an `otherwise` follows */
    const char *said;   /* for a step no phrase says: what the comment says under it */
    const char *define, *line_for; /* and a new word that would say it, `the bmi of HEIGHT and WEIGHT`, with its line */
    List line_uses;     /* of char: the resources its def and its line need: `NAME is` for `bmi is ...`, flags for `BMI is a word` */
    const char *literal; /* the words in capitals its new word has, which are no places: `BMI` */
    const char *describe; /* what the new word's body says until it is written: `describe how you want to calculate BMI` */
} Planned;

/* TEXT with `it`, `them` and `they` as NAME */
static const char *named_as(const char *text, const char *name) {
    if (!name) return text;
    static const char *pronouns[] = {"it", "them", "they"};
    Text out = {0};
    for (const char *s = text; *s;) {
        bool start = s == text || !is_letter((unsigned char)s[-1]), done = false;
        for (size_t i = 0; start && i < sizeof pronouns / sizeof *pronouns; i++) {
            size_t n = strlen(pronouns[i]);
            if (strncasecmp(s, pronouns[i], n) || is_letter((unsigned char)s[n])) continue;
            add(&out, "%s", name), s += n, done = true;
            break;
        }
        if (!done) add(&out, "%c", *s++);
    }
    return out.at ? out.at : "";
}
/* whether a line made words of the plan a text in its middle: a guess at the values, not a step */
static bool guessed(const char *line) {
    const char *open = strchr(line, '"');
    if (!open) return false;
    const char *close = strchr(open + 1, '"');
    return close && close[1];
}
/* the words of a phrase before its first place: `say` of `say VALUE` */
static const char *verb_of(const Shape *shape) {
    Text out = {0};
    for (int p = 0, n; p < shape->pattern->length; p++) {
        const Token *token = &shape->pattern->at[p];
        if (token->kind == STRING || is_slot(token->text, &n)) break;
        add(&out, "%s%s", out.length ? " " : "", token->text);
    }
    return out.at;
}
/* what a plan says that a request to `find` may not mean: `1 to 10` counts, and `the count times the
 * number` multiplies, unless the step repeats */
static const char *planly(const char *text) {
    for (size_t a = 0; plan_aliases && a + 1 < plan_aliases->length; a += 2) { /* `the tip percent` is `percent`, as the plan named it */
        const char *words = plan_aliases->at[a], *name = plan_aliases->at[a + 1];
        size_t n = strlen(words);
        Text with = {0};
        for (const char *s = text; *s;) {
            if ((s == text || !is_letter((unsigned char)s[-1])) && !strncasecmp(s, words, n) && !is_letter((unsigned char)s[n])) add(&with, "%s", name), s += n;
            else add(&with, "%c", *s++);
        }
        text = with.at ? with.at : "";
    }
    { /* `how many words it has`, said `count words sentence has`: `the count of words of sentence` */
        List words = {0};
        char *rest, *copied = copy(text, strlen(text));
        for (char *w = strtok_r(copied, " ", &rest); w; w = strtok_r(NULL, " ", &rest)) push(&words, w);
        if (words.length >= 4 && (!strcasecmp(words.at[words.length - 1], "has") || !strcasecmp(words.at[words.length - 1], "have")) && !strcasecmp(words.at[words.length - 4], "count")) {
            Text counted = {0};
            for (size_t w = 0; w + 4 < words.length; w++) add(&counted, "%s ", (char *)words.at[w]);
            add(&counted, "the count of %s of %s", (char *)words.at[words.length - 3], (char *)words.at[words.length - 2]);
            text = counted.at;
        }
    }
    Text out = {0};
    bool repeats = !strncasecmp(text + strspn(text, " "), "repeat", 6), quoted = false;
    for (const char *s = text; *s;) {
        if (*s == '"') quoted = !quoted;
        size_t name = 0; /* `notes.txt` is a text: a word, a dot and letters */
        while (!quoted && (s == text || !is_letter((unsigned char)s[-1])) && is_letter((unsigned char)s[name])) name++;
        if (name && s[name] == '.' && isalpha((unsigned char)s[name + 1])) {
            size_t end = name + 1;
            while (is_letter((unsigned char)s[end]) || s[end] == '.') end++;
            add(&out, "\"%.*s\"", (int)end, s), s += end;
            continue;
        }
        const char *to = isdigit((unsigned char)*s) && (s == text || !isalnum((unsigned char)s[-1])) ? s + strspn(s, "0123456789") : NULL;
        bool from = s - text >= 5 && !strncasecmp(s - 5, "from ", 5);
        if (to && !strncasecmp(to, " to ", 4) && isdigit((unsigned char)to[4]) && !from) {
            add(&out, "numbers from %.*s", (int)(to - s), s), s = to;
            continue;
        }
        if (!repeats && !strncasecmp(s, " times ", 7) && s[7]) {
            add(&out, " * "), s += 7;
            continue;
        }
        add(&out, "%c", *s++);
    }
    return out.at ? out.at : "";
}
/* `add 5 to the total`, when the plan gave `total` a number: `total is total + 5` */
static const char *added(const char *text) {
    const char *s = text + strspn(text, " ");
    if (strncasecmp(s, "add ", 4)) return text;
    const char *to = NULL;
    for (const char *t = s; (t = find_letters(t, " to ")); t++) to = t; /* the last `to` */
    if (!to) return text;
    const char *name = to + 4;
    if (!strncasecmp(name, "the ", 4)) name += 4;
    if (!has(plan_numbers, lower(name))) return text;
    return form("%s is %s + %.*s", name, name, (int)(to - s - 4), s + 4);
}
/* the lines of one part of a step; NAME is the last value named, and becomes the one this part names */
static List part_lines(const char *part, List shapes, const char *from, const char **name, Planned *planned) {
    const char *text = planly(plainly(added(reordered(named_as(part, *name)))));
    double total;
    recent = *name && !has_word_in(text, *name) ? *name : NULL;
    List left = {0}, lines = clause_steps(text, shapes, from, &total, &left);
    /* `say the largest and the average`: the phrase said first goes with each value after `and` */
    const char *and = find_letters(text, " and ");
    if (and && strncasecmp(and + 5, "then ", 5)) {
        double first_total, then_total;
        const char *before = copy(text, and - text);
        recent = *name && !has_word_in(before, *name) ? *name : NULL;
        List first_left = {0}, then_left = {0}, first = clause_steps(before, shapes, from, &first_total, &first_left);
        const char *verb = first.length == 1 && ((Fit *)first.at[0])->shape ? verb_of(((Fit *)first.at[0])->shape) : NULL;
        if (verb) {
            recent = *name && !has_word_in(and + 5, *name) ? *name : NULL;
            List then = clause_steps(form("%s %s", verb, and + 5), shapes, from, &then_total, &then_left);
            if (then.length && first_total + then_total >= total) {
                lines = first, left = first_left;
                for (size_t i = 0; i < then.length; i++) push(&lines, then.at[i]);
                for (size_t i = 0; i < then_left.length; i++) push(&left, then_left.at[i]);
            }
        }
    }
    recent = NULL;
    for (size_t i = 0; i < left.length; i++) push(&planned->left, left.at[i]);
    bool found = lines.length && !left.length; /* a word of it no line says: `remove` of `numbers < 0` */
    for (size_t i = 0; i < lines.length; i++) found &= !guessed(((Fit *)lines.at[i])->text);
    if (lines.length && left.length) { /* a word the comment of a line's phrase says is said: `read` of `lines of file` */
        List still = {0};
        for (size_t w = 0; w < left.length; w++) {
            bool told = false;
            for (size_t i = 0; i < lines.length && !told; i++) {
                const Fit *fit = lines.at[i];
                List said = fit->shape ? said_of(fit->shape->word, fit->shape->k) : (List){0};
                for (size_t c = 0; c < said.length && !told; c++) told = alike_word(lower(left.at[w]), said.at[c]) >= 0.8;
            }
            if (!told) push(&still, left.at[w]);
        }
        planned->left.length -= left.length - still.length;
        for (size_t w = 0; w < still.length; w++) planned->left.at[planned->left.length - still.length + w] = still.at[w];
        found = !still.length;
        for (size_t i = 0; i < lines.length; i++) found &= !guessed(((Fit *)lines.at[i])->text);
    }
    if (!found) { /* a guess names nothing the steps after it may use */
        planned->found = false;
        return lines;
    }
    for (size_t i = 0; i < lines.length; i++) {
        Fit *fit = lines.at[i];
        if (fit->named) *name = fit->named, add_use(plan_names, lower(fit->named));
        if (fit->named && fit->named_from) push(plan_aliases, (void *)fit->named_from), push(plan_aliases, (void *)fit->named);
        const char *is = fit->named ? strstr(fit->text, " is ") : NULL;
        if (is && strspn(is + 4, "0123456789.-") == strlen(is + 4)) add_use(plan_numbers, lower(fit->named));
    }
    return lines;
}
/* whether a line is a value only: a phrase of C that gives one, and names nothing */
static bool gives_value(const Fit *fit) {
    if (!fit->shape || fit->shape->block || fit->shape->word->naming || fit->shape->word->reads != BODY_VERSIONS) return false;
    for (size_t v = 0; v < fit->shape->word->versions.length; v++)
        if (((Version *)fit->shape->word->versions.at[v])->gives) return true;
    return false;
}
/* the first phrase that starts with START: `if ` is `if QUESTION THEN otherwise ELSE` */
static const Shape *shape_named(List shapes, const char *start) {
    for (size_t i = 0; i < shapes.length; i++) {
        const Shape *shape = shapes.at[i];
        if (!strncmp(phrase_text(shape->word, shape->k), start, strlen(start))) return shape;
    }
    return NULL;
}
/* the parts of a sentence: cut at its commas, but not inside brackets or a text */
static List commas_of(const char *sentence) {
    List parts = {0};
    int deep = 0;
    bool quoted = false;
    const char *start = sentence;
    for (const char *s = sentence;; s++) {
        if (*s == '"') quoted = !quoted;
        else if (!quoted && (*s == '(' || *s == '[')) deep++;
        else if (!quoted && (*s == ')' || *s == ']') && deep) deep--;
        if (*s && (*s != ',' || quoted || deep)) continue;
        const char *a = start, *b = s;
        while (a < b && isspace((unsigned char)*a)) a++;
        while (b > a && isspace((unsigned char)b[-1])) b--;
        if (b > a) push(&parts, copy(a, b - a));
        if (!*s) break;
        start = s + 1;
    }
    return parts;
}
/* PARTS of a sentence that name values one after another, all of what the last says it is of, with
 * the verb of the first: `say the sum`, `the count`, `and the largest of them` are `say the sum of
 * them`, `say the count of them`, `say the largest of them`. Else PARTS as they are. */
static List shared_of(List said) {
    List parts = {0}; /* `the average and the smallest of them` is two parts too */
    for (size_t i = 0; i < said.length; i++) {
        const char *part = said.at[i], *and;
        while (!strchr(part, '"') && (and = find_letters(part, " and the ")))
            push(&parts, (void *)copy(part, and - part)), part = and + 5;
        push(&parts, (void *)part);
    }
    if (parts.length < 2 || !strncasecmp(parts.at[0], "if ", 3) || !strncasecmp(parts.at[0], "otherwise", 9)) return said;
    const char *last = parts.at[parts.length - 1], *of = NULL;
    if (!strncasecmp(last, "and ", 4)) last += 4;
    for (const char *t = last; (t = find_letters(t, " of ")); t++) of = t;
    const char *first = parts.at[0], *the = find_letters(first, " the ");
    if (!of || !the || find_letters(first, " of ")) return said;
    List out = {0};
    const char *verb = copy(first, the - first), *what = of + 1;
    for (size_t i = 0; i < parts.length; i++) {
        const char *part = i ? parts.at[i] : the + 1;
        if (!strncasecmp(part, "and ", 4)) part += 4;
        if (i + 1 == parts.length) part = copy(part, of - last);
        if (strncasecmp(part, "the ", 4) || find_letters(part, " of ") || strchr(part, '"')) return said; /* each names a value: `the count` */
        int words = 0;
        for (const char *w = part; *w; w++) words += *w == ' ';
        if (words > 2) return said;
        push(&out, (void *)form("%s %s %s", verb, part, what));
    }
    return out;
}
static void indent_into(List *lines, const List *more, int by) {
    for (size_t i = 0; i < more->length; i++) {
        Fit *in = take(sizeof *in);
        *in = *(Fit *)more->at[i];
        in->text = form("%*s%s", 4 * by, "", in->text);
        push(lines, in);
    }
}
/* one sentence of the plan: `if QUESTION, STEPS` is a question with its lines under it, `otherwise,
 * STEPS` the lines when it is false; else each part one after another, and those after a phrase that
 * takes the lines below it under it */
/* A request said as one says it, made the steps of a plan: `i give two inputs, one is the height and the
 * other one is the weight, and i want you to calculate the BMI` is `ask for the height and the weight`,
 * then `calculate the BMI`. */
static size_t opens(const char *s, const char *with) { size_t n = strlen(with); return !strncasecmp(s, with, n) ? n : 0; }
/* S without what a request starts with: `i want you to`, `please`, `then` */
static const char *without_lead(const char *s) {
    static const char *leads[] = {"i want you to ", "i would like you to ", "i'd like you to ", "i need you to ", "i want to ", "i need to ",
                                  "i would like to ", "i'd like to ", "you should ", "you need to ", "can you ", "could you ", "please ",
                                  "and then ", "then ", "and ", "so ", "also ", "first ", "next ", "finally ", "after that ", "lastly "};
    for (bool again = true; again;) {
        again = false;
        while (isspace((unsigned char)*s) || *s == ',') s++;
        for (size_t l = 0; l < sizeof leads / sizeof *leads && !again; l++)
            if (opens(s, leads[l])) s += strlen(leads[l]), again = true;
    }
    return s;
}
static bool remark(const char *clause);
static bool works_out(const char *step, const char **thing);
/* whether S starts another thing said: `i ...`, `you ...`, `then ...`, a verb a request starts with, or a remark */
static bool starts_clause(const char *s) {
    static const char *starts[] = {"i ", "i'", "you ", "it ", "they ", "then ", "also ", "finally ", "after that ", "say ", "show ", "print ", "ask ", "tell "};
    const char *thing;
    for (size_t i = 0; i < sizeof starts / sizeof *starts; i++)
        if (opens(s, starts[i])) return true;
    return without_lead(s) != s || works_out(s, &thing) || remark(s);
}
/* the clauses of a sentence, each a step: cut at `then`, and at an `and` that starts another thing said,
 * `and i want ...`, `and the numbers are in SI`; not in a text, nor in a list, `the sum, the count, and the largest` */
static List clauses_said(const char *sentence) {
    List clauses = {0};
    const char *start = sentence;
    bool quoted = false;
    for (const char *s = sentence; *s; s++) {
        if (*s == '"') quoted = !quoted;
        if (quoted) continue;
        size_t n = opens(s, ", and then ") ?: opens(s, " and then ") ?: opens(s, ", then ") ?: opens(s, "; then ");
        size_t and = n ? 0 : opens(s, ", and ") ?: opens(s, " and ");
        if (!n && !(and && starts_clause(s + and))) continue;
        push(&clauses, copy(start, s - start));
        start = s + (n ? n : and), s = (char *)start - 1;
    }
    push(&clauses, (void *)start);
    List steps = {0};
    for (size_t c = 0; c < clauses.length; c++) {
        const char *clause = without_lead(clauses.at[c]);
        size_t end = strlen(clause);
        while (end && (isspace((unsigned char)clause[end - 1]) || clause[end - 1] == ',')) end--;
        if (end) push(&steps, copy(clause, end));
    }
    return steps;
}
/* the values a clause says are given, said as a list: `the height and the weight` of `i give two inputs,
 * one is the height and the other one is the weight`, `the inputs are ...`, `... are the inputs`; NULL when it says none */
static const char *given_values(const char *clause) {
    static const char *givers[] = {"i give ", "i'll give ", "i will give ", "i enter ", "i type ", "i input ", "i provide ", "i pass ",
                                   "the user gives ", "the user enters ", "the user types ", "it takes ", "it gets ", "the inputs are ", "the input is "};
    static const char *kinds[] = {"inputs", "input", "numbers", "number", "values", "value", "things"};
    const char *rest = NULL;
    for (size_t g = 0; g < sizeof givers / sizeof *givers && !rest; g++)
        if (opens(clause, givers[g])) rest = clause + strlen(givers[g]);
    if (!rest) { /* `the height and the weight are the inputs` */
        static const char *ends[] = {" are the inputs", " are inputs", " are given", " are the input", " is the input", " is given"};
        size_t length = strlen(clause);
        for (size_t e = 0; e < sizeof ends / sizeof *ends; e++)
            if (length > strlen(ends[e]) && !strcasecmp(clause + length - strlen(ends[e]), ends[e])) return copy(clause, length - strlen(ends[e]));
        return NULL;
    }
    const char *said = rest, *after = rest; /* `two inputs, `: a count, and what they are */
    while (*after && !isspace((unsigned char)*after)) after++;
    for (int skip = 0; skip < 2; skip++) {
        for (size_t k = 0; k < sizeof kinds / sizeof *kinds; k++) {
            size_t n = opens(rest, kinds[k]);
            if (n && !is_letter((unsigned char)rest[n])) {
                rest += n;
                while (*rest == ',' || *rest == ':' || isspace((unsigned char)*rest)) rest++;
                skip = 2;
                break;
            }
        }
        if (skip < 2 && after > rest) rest = after + strspn(after, " "); /* past the count */
        else break;
    }
    /* `one is the height and the other one is the weight`, `the first is ... and the second is ...` */
    static const char *firsts[] = {"one is ", "the first is ", "the first one is ", "first is ", "first "};
    static const char *seconds[] = {" and the other one is ", " and the other is ", " and the second one is ", " and the second is ", " and the other ", " and second is ", " and second "};
    for (size_t f = 0; f < sizeof firsts / sizeof *firsts; f++) {
        if (!opens(rest, firsts[f])) continue;
        const char *one = rest + strlen(firsts[f]);
        for (size_t s = 0; s < sizeof seconds / sizeof *seconds; s++) {
            const char *other = find_letters(one, seconds[s]);
            if (other) return form("%.*s and %s", (int)(other - one), one, other + strlen(seconds[s]));
        }
    }
    return *rest ? rest : *said ? said : NULL; /* `i enter a number`: a number */
}
/* whether a clause says how the values are, not what to do: `the numbers are in SI` */
static bool remark(const char *clause) {
    static const char *about[] = {"the numbers ", "numbers ", "the values ", "values ", "the inputs ", "inputs ", "the units ", "units ", "all ", "everything ", "they "};
    static const char *ways[] = {"are in ", "are given in ", "are measured in ", "is in ", "are all in ", "are metric", "are in si"};
    for (size_t a = 0; a < sizeof about / sizeof *about; a++) {
        size_t n = opens(clause, about[a]);
        for (size_t w = 0; n && w < sizeof ways / sizeof *ways; w++)
            if (opens(clause + n, ways[w])) return true;
    }
    return false;
}
/* whether a step asks for a value to be worked out: `calculate the BMI`; THING is what it names */
static bool works_out(const char *step, const char **thing) {
    static const char *verbs[] = {"calculate ", "compute ", "work out ", "figure out ", "find out ", "determine "};
    for (size_t v = 0; v < sizeof verbs / sizeof *verbs; v++)
        if (opens(step, verbs[v])) return *thing = step + strlen(verbs[v]), true;
    return false;
}
/* a new word for a step no phrase says, into PLANNED: the names the plan gave values are its places, in
 * capitals; `calculate the BMI`, after the height and the weight are asked for, is `the bmi of HEIGHT and
 * WEIGHT`, said `bmi is the bmi of height and weight`; `keep the numbers that are odd` is `keep NUMBERS that
 * are odd`. None for a step of more than plain words. */
static void new_word(Planned *planned, const char *step) {
    const char *thing;
    for (const char *s = step; *s; s++)
        if (!is_letter((unsigned char)*s) && *s != ' ' && *s != '\'') return;
    List words = {0};
    char *rest, *copied = copy(step, strlen(step));
    for (char *w = strtok_r(copied, " ", &rest); w; w = strtok_r(NULL, " ", &rest)) push(&words, (char *)lower(w));
    if (!words.length || words.length > 8) return;
    Text define = {0}, call = {0};
    if (works_out(step, &thing) && plan_places) return; /* in a def's body: what the def gives */
    if (works_out(step, &thing)) { /* `the bmi` of the names it is worked out from, else of each name so far */
        static const char *froms[] = {" from ", " of ", " for ", " using ", " with ", " given "};
        const char *tail = NULL;
        size_t head = strlen(thing);
        for (size_t f = 0; f < sizeof froms / sizeof *froms; f++) {
            const char *at = find_letters(thing, froms[f]);
            if (at && (size_t)(at - thing) < head) head = at - thing, tail = at + strlen(froms[f]);
        }
        List named = words_of(copy(thing, head), NULL), places = {0};
        if (!named.length) return;
        List said = tail ? words_of(tail, &places) : (List){0};
        for (size_t w = 0; w < said.length; w++)
            if (plan_names && has(plan_names, said.at[w])) push(&places, (void *)said.at[w]);
        bool any = places.length;
        for (size_t n = 0; !any && plan_names && n < plan_names->length; n++) push(&places, plan_names->at[n]);
        const char *name = copy(thing, head); /* as it is written, without `the`: `BMI` */
        for (const char *article = NULL; (article = !strncasecmp(name, "the ", 4) ? "the " : !strncasecmp(name, "an ", 3) ? "an " : !strncasecmp(name, "a ", 2) ? "a " : NULL);) name += strlen(article);
        Text literal = {0};
        for (const char *s = name; *s;) { /* a word of two capitals or more is a word of the phrase, said so */
            size_t n = 0, capitals = 0;
            while (is_letter((unsigned char)s[n])) capitals += isupper((unsigned char)s[n]) != 0, n++;
            if (n > 1 && capitals == n) add(&literal, "%s%.*s", literal.length ? " " : "", (int)n, s);
            s += n ? n : 1;
        }
        planned->literal = literal.at;
        add(&define, "%s", name), add(&call, "%s", name);
        for (size_t n = 0; n < places.length; n++) {
            const char *place = lower(places.at[n]);
            Text capitals = {0};
            for (const char *c = place; *c; c++) add(&capitals, "%c", toupper((unsigned char)*c));
            add(&define, "%s%s", n ? " and " : " of ", capitals.at), add(&call, "%s%s", n ? " and " : " of ", place);
        }
        planned->define = define.at, planned->line_for = form("%s is %s", (char *)named.at[named.length - 1], call.at);
        return;
    }
    for (size_t w = 0; w < words.length; w++) { /* each name the plan gave a value, a place */
        const char *word = words.at[w];
        bool place = plan_names && has(plan_names, word);
        if (!place && !strcmp(word, "the") && w + 1 < words.length && plan_names && has(plan_names, words.at[w + 1])) continue;
        Text capitals = {0};
        for (const char *c = word; *c; c++) add(&capitals, "%c", place ? toupper((unsigned char)*c) : *c);
        add(&define, "%s%s", define.length ? " " : "", capitals.at), add(&call, "%s%s", call.length ? " " : "", word);
    }
    planned->define = define.at, planned->line_for = call.at;
}
/* whether TEXT has its brackets in pairs: `(a + b) squared`, not `(a + b squared` */
static bool paired(const char *text) {
    int depth = 0;
    bool quoted = false;
    for (const char *s = text; *s && depth >= 0; s++) {
        if (*s == '"') quoted = !quoted;
        if (!quoted) depth += (*s == '(') - (*s == ')');
    }
    return !depth;
}
static Planned *plan_step(Program *program, const Line *asking, List shapes, const char *sentence, int depth, const char **name) {
    sentence = as_asked_for(sentence);
    Planned *planned = take(sizeof *planned);
    *planned = (Planned){sentence, depth, {0}, {0}, true, {0}, NULL, NULL, NULL, NULL, NULL};
    if (remark(sentence)) { /* kept as a comment: it says how the values are */
        planned->found = false, planned->said = "this says how the values are: it stays a comment";
        return planned;
    }
    const char *written = named_as(sentence, *name); /* as written, with `it` and `them` as what the plan named last */
    const char *values = given_values(sentence), *thing;
    if (values) sentence = form("ask for %s", values);
    const char *as = works_out(sentence, &thing) ? find_letters(thing, " as ") : NULL;
    if (as) sentence = form("%.*s is %s", (int)(as - thing), thing, as + 4); /* `calculate the bmi as ...` */
    const char *from = asking->source ? asking->source->path : program->top->path, *s = sentence;
    List parts = shared_of(commas_of(sentence));
    int under = 0;
    List until = until_lines(plainly(s), shapes, from);
    if (until.length) {
        push(&planned->lines, until.at[0]);
        under = 1, parts.at++, parts.length--;
    } else if (!strncasecmp(s, "if ", 3) && parts.length > 1) {
        List question = part_lines(plainly((char *)parts.at[0] + 3), shapes, from, name, planned);
        const Shape *asking_if = shape_named(shapes, "if ");
        if (question.length == 1 && asking_if) {
            Fit *asked = take(sizeof *asked), *asked_if = take(sizeof *asked_if);
            *asked = *(Fit *)question.at[0];
            asked->text = as_asked(asked->text);
            *asked_if = *(Fit *)question.at[0];
            asked_if->text = form("if %s", asked_if->text), asked_if->uses = (List){0};
            for (size_t u = 0; u < asked->uses.length; u++) add_use(&asked_if->uses, asked->uses.at[u]);
            if (!asking_if->in_scope) add_use(&asked_if->uses, use_name(from, asking_if->word->line->source->path));
            push(&planned->lines, asked);
            planned->asked = asked, planned->asked_if = asked_if;
        } else planned->found = false;
        under = 1, parts.at++, parts.length--;
    } else {
        size_t n = !strncasecmp(s, "otherwise", 9) ? 9 : !strncasecmp(s, "else", 4) ? 4 : 0;
        if (n && !is_letter((unsigned char)s[n])) {
            Fit *otherwise = take(sizeof *otherwise);
            otherwise->text = "otherwise";
            push(&planned->lines, otherwise);
            const char *rest = s + n;
            while (*rest == ',' || isspace((unsigned char)*rest)) rest++;
            parts = commas_of(rest), under = 1;
        }
    }
    for (size_t p = 0; p < parts.length; p++) {
        List lines = part_lines(parts.at[p], shapes, from, name, planned);
        const char *line = lines.length == 1 ? ((Fit *)lines.at[0])->text : NULL;
        size_t capitals = line ? strspn(line, "ABCDEFGHIJKLMNOPQRSTUVWXYZ_") : 0;
        if (p && *name && capitals > 1 && !is_letter((unsigned char)line[capitals])) /* `, rounded to 1 place`: the last value named, rounded */
            lines = part_lines(form("%s %s", *name, (char *)parts.at[p]), shapes, from, name, planned);
        if (planned->found && lines.length == 1 && gives_value(lines.at[0]) && (!plan_places || p + 1 < parts.length)) { /* a value alone is named, for the steps after it: `lines is lines of file PATH` */
            Fit *named = take(sizeof *named);
            *named = *(Fit *)lines.at[0];
            const Tokens *pattern = named->shape->pattern;
            int slot;
            bool of = pattern->length > 1 && pattern->at[0].kind == WORD && !is_slot(pattern->at[0].text, &slot) && !strcmp(pattern->at[1].text, "of");
            named->named = of ? pattern->at[0].text : "result", named->named_from = NULL;
            named->text = form("%s is %s", named->named, named->text);
            const Shape *naming = shape_named(shapes, "NAME is ");
            if (naming && !naming->in_scope) add_use(&named->uses, use_name(from, naming->word->line->source->path));
            lines.at[0] = named, *name = named->named;
            add_use(plan_names, lower(named->named));
        }
        indent_into(&planned->lines, &lines, under);
        if (lines.length && ((Fit *)lines.at[lines.length - 1])->shape && ((Fit *)lines.at[lines.length - 1])->shape->block) under++;
    }
    List kept = {0}; /* a line whose brackets are not in pairs is none */
    for (size_t l = 0; l < planned->lines.length; l++)
        if (paired(((const Fit *)planned->lines.at[l])->text)) push(&kept, planned->lines.at[l]);
    if (kept.length < planned->lines.length && !(planned->lines = kept).length) planned->found = false;
    bool same = planned->found && planned->lines.length == 1 && !strcmp(((const Fit *)planned->lines.at[0])->text, written);
    if (!same && !under && reads_as_written(program, written)) { /* a line already: written as it is, not as the phrases would say it */
        Fit *fit = take(sizeof *fit);
        *fit = (Fit){0};
        fit->text = written;
        planned->lines = (List){0};
        push(&planned->lines, fit);
        planned->found = true;
    }
    Text plain = {0}; /* what it asks, without the texts it gives: `notes.txt` */
    bool quoted = false;
    for (const char *q = planly(plainly(reordered(sentence))); *q; q++)
        if (*q == '"') quoted = !quoted;
        else if (!quoted) add(&plain, "%c", *q);
    List query = {0}, shown = {0}, wanted = wanted_words(plain.at ? plain.at : "");
    for (size_t w = 0; w < wanted.length; w++) /* a name the plan gave a value is no phrase to look for: `weight` is not `eight` */
        if (!plan_names || !has(plan_names, lower(wanted.at[w]))) push(&query, wanted.at[w]);
    if (query.length) planned->phrases = phrases_for(program, asking, query, planned->found ? 3 : 5, &shown);
    if (planned->found) return planned;
    new_word(planned, named_as(sentence, *name));
    const Shape *naming = shape_named(shapes, "NAME is ");
    if (planned->line_for && strstr(planned->line_for, " is ") && naming && !naming->in_scope)
        add_use(&planned->line_uses, use_name(from, naming->word->line->source->path));
    if (planned->define) { /* its def is written at once, its body saying what to describe */
        int verb = (int)strcspn(planned->step, " ");
        const char *object = planned->step + verb + (planned->step[verb] == ' ');
        if (!strncasecmp(object, "the ", 4)) object += 4; /* `calculate BMI`, as its word names it */
        planned->describe = form("describe how you want to %c%.*s%s%s", tolower((unsigned char)*planned->step), verb - 1, planned->step + 1, *object ? " " : "", object);
    }
    bool working = works_out(sentence, &thing);
    size_t head = working ? strcspn(thing, "") : 0;
    for (const char *f = working ? thing : NULL; f && *f; f++)
        if (f > thing && (!strncasecmp(f, " from ", 6) || !strncasecmp(f, " of ", 4) || !strncasecmp(f, " using ", 7))) { head = f - thing; break; }
    planned->said = form("no phrase says this yet%s%s%s", working ? form(": say how it is worked out, as `%.*s is ...`", (int)head, thing) : "",
                         planned->define ? "; a new word for it, and its line:" : "", !planned->define && planned->phrases.length ? "; the closest:" : "");
    return planned;
}
/* TEXT with each place of the def a plan is of as the def writes it, but in a text: `weight / height` is `WEIGHT / HEIGHT` */
static const char *as_places(const char *text) {
    Text out = {0};
    bool quoted = false;
    for (const char *s = text; *s;) {
        if (*s == '"') quoted = !quoted;
        size_t n = 0;
        while (!quoted && is_letter((unsigned char)s[n]) && (s == text || !is_letter((unsigned char)s[-1]))) n++;
        const char *place = NULL;
        for (size_t p = 0; n && p < plan_places->length && !place; p++)
            if (strlen(plan_places->at[p]) == n && !strncasecmp(s, plan_places->at[p], n)) place = plan_places->at[p];
        if (place) add(&out, "%s", place), s += n;
        else add(&out, "%.*s", (int)(n ? n : 1), s), s += n ? n : 1;
    }
    return out.at ? out.at : "";
}
/* the name a step gives a value: `bmi` of `bmi is ...`, its line or the line for its new word; else NULL */
static const char *named_by(const Planned *step) {
    const char *line = step->define ? step->line_for : step->lines.length ? ((const Fit *)step->lines.at[step->lines.length - 1])->text : NULL;
    size_t n = 0;
    while (line && is_letter((unsigned char)line[n])) n++;
    return n && !strncmp(line + n, " is ", 4) ? copy(line, n) : NULL;
}
/* whether a step says NAME, in its words or its lines */
static bool mentions(const Planned *step, const char *name) {
    List words = words_of(step->step, NULL);
    for (size_t w = 0; w < words.length; w++)
        if (!strcasecmp(words.at[w], name)) return true;
    for (size_t l = 0; l < step->lines.length; l++) {
        words = words_of(((const Fit *)step->lines.at[l])->text, NULL);
        for (size_t w = 0; w < words.length; w++)
            if (!strcasecmp(words.at[w], name)) return true;
    }
    return false;
}
/* the steps of a plan: its lines, each cut into sentences, and how far each line is indented, by the
 * lines it is under */
static List plan_of(Program *program, const Line *asking, const char *text) {
    List shapes = shapes_for(program, asking), steps = {0}, widths = {0}, names = {0}, numbers = {0}, aliases = {0};
    const char *name = NULL;
    plan_names = &names, plan_numbers = &numbers, plan_aliases = &aliases;
    List places = {0};
    const char *first = text + strspn(text, " \t\n");
    if (!strncmp(first, "def ", 4)) { /* a plan of a def's body, under its line */
        const char *end = strchr(first, '\n');
        const char *header = end ? copy(first, end - first) : first;
        for (const char *s = header; *s;) { /* its places as it writes them */
            size_t n = 0;
            while (is_letter((unsigned char)s[n])) n++;
            bool capitals = n > 1 || (n == 1 && isupper((unsigned char)*s));
            for (size_t c = 0; c < n && capitals; c++) capitals = !islower((unsigned char)s[c]);
            if (capitals && isalpha((unsigned char)*s)) push(&places, copy(s, n)), add_use(&names, lower(copy(s, n)));
            s += n ? n : 1;
        }
        Planned *def = take(sizeof *def);
        Fit *line = take(sizeof *line);
        line->text = header;
        *def = (Planned){header, 0, {0}, {0}, true, {0}, NULL, NULL, NULL, NULL, NULL};
        push(&def->lines, line);
        push(&steps, def);
        push(&widths, (void *)(intptr_t)0);
        plan_places = &places;
        Text rest = {0}; /* the body, its places said as names: `the weight`, `WEIGHT` are `weight` */
        for (const char *s = end ? end + 1 : ""; *s;) {
            size_t n = 0;
            while (is_letter((unsigned char)s[n])) n++;
            const char *word = n ? lower(copy(s, n)) : NULL;
            add(&rest, "%.*s", (int)(n ? n : 1), word && has(&names, word) ? word : s);
            s += n ? n : 1;
        }
        text = rest.at ? rest.at : "";
    }
    for (const char *line = text; *line;) {
        const char *end = strchr(line, '\n');
        if (!end) end = line + strlen(line);
        int width = 0;
        const char *s = line;
        for (; s < end && (*s == ' ' || *s == '\t'); s++) width += *s == '\t' ? 4 : 1;
        if (s < end) {
            while (widths.length && (intptr_t)widths.at[widths.length - 1] > width) widths.length--;
            if (!widths.length || (intptr_t)widths.at[widths.length - 1] < width) push(&widths, (void *)(intptr_t)width);
            List sentences = {0};
            const char *start = s;
            bool quoted = false; /* in a text: `"units."` ends nothing */
            for (const char *t = s;; t++) {
                if (t < end && *t == '"') quoted = !quoted;
                bool stop = t == end || (!quoted && (*t == ';' || *t == '?' || *t == '!' ||
                            (*t == '.' && !(t + 1 < end && isalnum((unsigned char)t[1]))))); /* not `2.5` nor `notes.txt` */
                if (!stop) continue;
                const char *a = start, *b = t;
                while (a < b && isspace((unsigned char)*a)) a++;
                while (b > a && (isspace((unsigned char)b[-1]) || b[-1] == ':')) b--;
                if (b > a) push(&sentences, copy(a, b - a));
                if (t == end) break;
                start = t + 1;
            }
            for (size_t i = 0; i < sentences.length; i++) {
                List clauses = clauses_said(sentences.at[i]);
                for (size_t c = 0; c < clauses.length; c++) push(&steps, plan_step(program, asking, shapes, clauses.at[c], (int)widths.length - 1, &name));
            }
        }
        line = *end ? end + 1 : end;
    }
    for (size_t i = steps.length; !plan_places && i-- > 0;) { /* the last value worked out, which no step after uses, is said: `calculate the bmi` shows it */
        const Planned *step = steps.at[i];
        const char *thing, *named = step->depth ? NULL : named_by(step);
        if (step->depth || !works_out(step->step, &thing)) continue;
        bool used = !named;
        for (size_t j = i + 1; j < steps.length && !used; j++) used = mentions(steps.at[j], named);
        if (!used) {
            add_use(plan_names, lower(named));
            push(&steps, NULL);
            memmove(&steps.at[i + 2], &steps.at[i + 1], (steps.length - i - 2) * sizeof *steps.at);
            const char *shown = step->define ? copy(step->define, strcspn(step->define, " ")) : named; /* as it is written: `BMI` */
            if (step->define && strstr(step->define, " of ")) shown = copy(step->define, strstr(step->define, " of ") - step->define);
            Planned *say = take(sizeof *say);
            Fit *line = take(sizeof *line);
            *say = (Planned){form("say the %s", shown), 0, {0}, {0}, true, {0}, NULL, NULL, NULL, NULL, NULL};
            line->text = form("say \"The %s is: \" %s", shown, named);
            const char *from = asking->source ? asking->source->path : program->top->path;
            const Shape *saying = shape_named(shapes, "say "), *joining = NULL;
            for (size_t s = 0; s < shapes.length && !joining; s++) { /* `"TEXT" VALUE`: a text, then a value */
                const Tokens *pattern = ((const Shape *)shapes.at[s])->pattern;
                if (pattern->length == 2 && pattern->at[0].kind == STRING && pattern->at[1].kind == WORD && is_slot(pattern->at[1].text, NULL)) joining = shapes.at[s];
            }
            if (saying && !saying->in_scope) add_use(&line->uses, use_name(from, saying->word->line->source->path));
            if (joining && !joining->in_scope) add_use(&line->uses, use_name(from, joining->word->line->source->path));
            push(&say->lines, line);
            steps.at[i + 1] = say;
        }
        break;
    }
    for (size_t i = 0; plan_places && i < steps.length; i++) { /* the places as the def writes them */
        Planned *step = steps.at[i];
        for (size_t l = i ? 0 : step->lines.length; l < step->lines.length; l++) ((Fit *)step->lines.at[l])->text = as_places(((Fit *)step->lines.at[l])->text);
        if (step->line_for) step->line_for = as_places(step->line_for);
        if (i) step->step = as_places(step->step);
    }
    plan_names = plan_numbers = plan_aliases = plan_places = NULL;
    for (size_t i = 0; i + 1 < steps.length; i++) { /* a question an `otherwise` follows is `if QUESTION` */
        Planned *step = steps.at[i], *next = steps.at[i + 1];
        if (step->asked && next->depth == step->depth && next->lines.length && !strcmp(((Fit *)next->lines.at[0])->text, "otherwise"))
            *step->asked = *step->asked_if;
    }
    return steps;
}
/* the resources the steps need, each once, in the order they are first needed */
static List plan_uses(const List *steps) {
    List uses = {0};
    for (size_t i = 0; i < steps->length; i++) {
        const Planned *step = steps->at[i];
        for (size_t l = 0; step->found && l < step->lines.length; l++) {
            const Fit *fit = step->lines.at[l];
            for (size_t u = 0; u < fit->uses.length; u++) add_use(&uses, fit->uses.at[u]);
        }
        for (size_t u = 0; u < step->line_uses.length; u++) add_use(&uses, step->line_uses.at[u]); /* for when its new word is defined */
    }
    return uses;
}
/* the draft: the lines of each step, which say what they do, then the resources they need; a step no phrase
 * says, as a comment with the closest phrases, which is what is left to write */
/* how many letters TEXT has, not bytes */
static size_t letters_in(const char *text) {
    size_t letters = 0;
    for (const unsigned char *s = (const unsigned char *)text; *s; s++) letters += (*s & 0xC0) != 0x80;
    return letters;
}
/* the lines over the body of a new word: its words in capitals that are no places, each said by a flag */
static List over_body(const Program *program, const Planned *step) {
    List over = {0};
    for (const char *word = step->literal; word && *word;) {
        size_t n = strcspn(word, " ");
        const char *flag = literal_flag(program, NULL, copy(word, n));
        if (flag) push(&over, (void *)flag);
        word += n + strspn(word + n, " ");
    }
    return over;
}
/* how far in the line after line L of step I is written, or 0 at the end */
static size_t in_after(const List *steps, size_t i, size_t l) {
    const Planned *step = steps->at[i];
    if (l + 1 < step->lines.length) return 4 * step->depth + strspn(((Fit *)step->lines.at[l + 1])->text, " ");
    return i + 1 < steps->length ? 4 * ((Planned *)steps->at[i + 1])->depth : 0;
}
static const char *told(const List *steps, size_t i, size_t l) {
    const Planned *step = steps->at[i];
    const char *text = ((Fit *)step->lines.at[l])->text;
    return as_sentence(text, in_after(steps, i, l) > 4 * step->depth + strspn(text, " "));
}
static const char *draft_of(const Program *program, const List *steps, const List *uses, const char *from) {
    Text out = {0};
    for (size_t i = 0; i < steps->length; i++) { /* the new words first, their bodies saying what to describe */
        const Planned *step = steps->at[i];
        if (!step->define || !step->describe) continue;
        add(&out, "def %s\n", step->define);
        List over = over_body(program, step);
        for (size_t l = 0; l < over.length; l++) add(&out, "        %s\n", as_sentence(over.at[l], false));
        add(&out, "    %s\n    ", step->describe);
        for (size_t l = letters_in(step->describe); l; l--) add(&out, "-");
        add(&out, "\n\n");
    }
    for (size_t i = 0; i < steps->length; i++) {
        const Planned *step = steps->at[i];
        int in = 4 * step->depth;
        if (step->define && step->describe) {
            add(&out, "%*s%s\n", in, "", as_sentence(step->line_for, false));
            continue;
        }
        if (step->found) {
            for (size_t l = 0; l < step->lines.length; l++) add(&out, "%*s%s\n", in, "", told(steps, i, l));
            continue;
        }
        List said = {0};
        push(&said, (void *)step->step);
        push(&said, (void *)step->said);
        if (step->define) {
            push(&said, (void *)form("    def %s", step->define));
            push(&said, (void *)form("    %s", as_sentence(step->line_for, false)));
            if (step->phrases.length) push(&said, "or the closest:");
        }
        for (size_t p = 0; p < step->phrases.length; p++) {
            const Hit *hit = step->phrases.at[p];
            push(&said, (void *)(hit->in_scope ? form("    %s", hit->phrase) : form("    %-32s resource %s", hit->phrase, use_name(from, hit->path))));
        }
        size_t widest = 3;
        if (out.length && strcmp(out.at + out.length - 1, "\n") == 0 && (out.length < 2 || out.at[out.length - 2] != '\n')) add(&out, "\n");
        for (size_t l = 0; l < said.length; l++) {
            add(&out, "%*s%s\n", in, "", (char *)said.at[l]);
            if (letters_in(said.at[l]) > widest) widest = letters_in(said.at[l]);
        }
        add(&out, "%*s", in, "");
        for (size_t l = 0; l < widest; l++) add(&out, "-");
        add(&out, "\n\n");
    }
    if (out.length > 1 && !strcmp(out.at + out.length - 2, "\n\n")) out.at[--out.length] = 0;
    for (size_t u = 0; u < uses->length; u++) add(&out, "%s    %s\n", u ? "" : out.length ? "\nresources\n" : "resources\n", (char *)uses->at[u]);
    return out.at ? out.at : "";
}
void plan_words(Program *program, const char *text, bool json) {
    text = as_equals(text);
    if (!words_of(text, NULL).length) fail(NULL, "plan needs a plan to write: def-phrase plan \"ask for a number. say it times 2\"");
    Line asking = {0};
    asking.source = program->top;
    asking.file = program->top->path;
    List steps = plan_of(program, &asking, text), uses = plan_uses(&steps);
    const char *from = program->top->path, *draft = draft_of(program, &steps, &uses, from);
    if (!json) {
        fputs(draft, stdout);
        return;
    }
    /* {"plan", "draft", "uses", "steps": [{"step", "depth", "found", "lines": [{"line", "uses"}], "left", "said", "define", "line_for", "line_uses", "literal", "describe", "phrases"}]} */
    Text out = {0};
    add(&out, "{\"plan\": "), json_text(&out, text);
    add(&out, ", \"draft\": "), json_text(&out, draft);
    add(&out, ", \"uses\": "), json_uses(&out, &uses);
    add(&out, ", \"steps\": [");
    for (size_t i = 0; i < steps.length; i++) {
        const Planned *step = steps.at[i];
        add(&out, "%s{\"step\": ", i ? ", " : ""), json_text(&out, step->step);
        add(&out, ", \"depth\": %d, \"found\": %s, \"lines\": [", step->depth, step->found ? "true" : "false");
        for (size_t l = 0; l < step->lines.length; l++) {
            const Fit *fit = step->lines.at[l];
            add(&out, "%s{\"line\": ", l ? ", " : ""), json_text(&out, told(&steps, i, l));
            add(&out, ", \"uses\": "), json_uses(&out, &fit->uses), add(&out, "}");
        }
        add(&out, "], \"left\": "), json_uses(&out, &step->left);
        if (step->said) add(&out, ", \"said\": "), json_text(&out, step->said);
        if (step->define) add(&out, ", \"define\": "), json_text(&out, step->define), add(&out, ", \"line_for\": "), json_text(&out, as_sentence(step->line_for, false)),
                          add(&out, ", \"line_uses\": "), json_uses(&out, &step->line_uses);
        List over = over_body(program, step);
        for (size_t l = 0; l < over.length; l++) add(&out, l ? ", " : ", \"over_body\": ["), json_text(&out, as_sentence(over.at[l], false)), add(&out, l + 1 < over.length ? "" : "]");
        if (step->describe) add(&out, ", \"describe\": "), json_text(&out, step->describe);
        add(&out, ", \"phrases\": [");
        for (size_t p = 0; p < step->phrases.length; p++) add(&out, "%s", p ? ", " : ""), json_hit(&out, step->phrases.at[p], from);
        add(&out, "]}");
    }
    add(&out, "]}\n");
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

const char *suggest(Program *program, const Line *line) {
    List query = {0}, all = words_of(line->text, NULL);
    Line asking = *line;
    for (size_t i = 0; i < all.length; i++) {
        bool known = is_stop(all.at[i]);
        for (size_t w = 0; w < program->words.length && !known; w++) {
            const Word *word = program->words.at[w];
            if (!sees(&asking, word)) continue;
            for (size_t k = 0; k < word->patterns.length && !known; k++) {
                List places = {0}, words = words_of(said_phrase(word, k), &places);
                for (size_t p = 0; p < words.length; p++) known |= !strcmp(words.at[p], all.at[i]); /* read already: not what is wrong */
            }
        }
        if (!known && !strchr(all.at[i], '_') && !isdigit((unsigned char)*(char *)all.at[i])) push(&query, all.at[i]);
    }
    if (!query.length) return "";
    List chosen = best(program, &asking, &query, true, 3);
    if (!chosen.length) return "";
    Text out = {0};
    add(&out, "    did you mean one of these? (`def-phrase find \"...\"` looks for more)\n");
    for (size_t i = 0; i < chosen.length; i++) {
        add(&out, "      ");
        show_hit(&out, chosen.at[i], line->file, false);
    }
    return out.at;
}

/* `def-phrase index --write`: write each library package's standard find index from its own words
 * and comments, keeping `last` and the alias lines it had before. */
static List prior_aliases(const char *path, bool *last) {
    List prior = {0};
    const char *text = contents(path);
    IndexEntry *entry = NULL;
    for (char *buffer; (buffer = line_at(&text));) {
        strip_newline(buffer);
        char *line = buffer;
        while (*line == ' ' || *line == '\t') line++;
        if (!strncmp(line, "phrase ", 7)) {
            entry = take(sizeof *entry);
            *entry = (IndexEntry){copy(line + 7, strlen(line + 7)), NULL, {0}, {0}, {0}, false};
            push(&prior, entry);
        } else if (entry && !strncmp(line, "alias ", 6)) {
            index_words_into(&entry->aliases, line + 6);
        } else if (!entry && !strcmp(line, "last")) *last = true;
    }
    return prior;
}
typedef struct { const Word *word; size_t k; } PhraseAt;
void write_indexes(Program *program) {
    (void)program;
    Program *all = all_of();
    List packages = package_list();
    Map pairs = {0}, by_package = {0}; /* folder -> List of PhraseAt, in source order */
    for (size_t w = 0; w < all->words.length; w++) {
        const Word *word = all->words.at[w];
        if (word->own) continue; /* a step of its package's words: no program finds it */
        for (size_t k = 0; k < word->patterns.length; k++) {
            if (shown_pair(&pairs, word, k)) continue;
            const Line *header = word->headers.at[k];
            const Package *owner = package_at(header->source->path);
            List *phrases = map_get(&by_package, owner->folder);
            if (!phrases) {
                phrases = take(sizeof *phrases);
                *phrases = (List){0};
                map_put(&by_package, owner->folder, phrases);
            }
            PhraseAt *one = take(sizeof *one);
            *one = (PhraseAt){word, k};
            push(phrases, one);
        }
    }
    for (size_t p = 1; p < packages.length; p++) {
        const Package *package = packages.at[p];
        const char *path = form("%s/find.index", package->folder);
        bool last = false;
        List prior = prior_aliases(path, &last);
        Map aliases = {0}; /* first entry of each phrase, as the linear lookup did */
        for (size_t i = 0; i < prior.length; i++) {
            const IndexEntry *entry = prior.at[i];
            if (!map_get(&aliases, entry->phrase)) map_put(&aliases, entry->phrase, (void *)entry);
        }
        Text out = {0};
        add(&out, "def-phrase index v1\n%s", last ? "last\n" : "");
        size_t written = 0;
        const List *phrases = map_get(&by_package, package->folder);
        if (phrases) for (size_t i = 0; i < phrases->length; i++) {
            const PhraseAt *at = phrases->at[i];
            const Word *word = at->word;
            size_t k = at->k;
            const char *phrase = pair_phrase(word, k) ? pair_phrase(word, k) : said_phrase(word, k);
            List comment = about(word, k);
            size_t example = comment.length;
            for (size_t c = 0; c < comment.length; c++)
                if (!strncmp(comment.at[c], "Example:", 8)) { example = c; break; }
            Text description = {0}, example_text = {0};
            for (size_t c = 0; c < example; c++) add(&description, "%s%s", c ? " " : "", (char *)comment.at[c]);
            for (size_t c = example; c < comment.length; c++) {
                const char *said = (char *)comment.at[c] + (c == example ? 8 : 0);
                while (*said == ' ' || *said == '\t') said++;
                if (*said) add(&example_text, "%s%s", example_text.length ? " " : "", said);
            }
            add(&out, "\nphrase %s\n", phrase);
            if (strcmp(phrase, phrase_text(word, k))) add(&out, "defined %s\n", phrase_text(word, k)); /* a line says it otherwise */
            if (description.length) add(&out, "description %s\n", description.at);
            if (example_text.length) add(&out, "example %s\n", example_text.at);
            const IndexEntry *old = map_get(&aliases, phrase);
            if (old && old->aliases.length) {
                add(&out, "alias ");
                for (size_t a = 0; a < old->aliases.length; a++) add(&out, "%s%s", a ? " " : "", (char *)old->aliases.at[a]);
                add(&out, "\n");
            }
            written++;
        }
        FILE *file = fopen(path, "wb");
        if (!file) fail(NULL, "cannot write %s", path);
        fwrite(out.at, 1, out.length, file);
        if (fclose(file)) fail(NULL, "cannot write %s", path);
        printf("wrote %s (%zu phrases)\n", path, written);
    }
}

/* `def-phrase index`: every phrase of every library, a line each, grouped by the resource that brings it */
/* the file at PATH, and an empty line, added to OUT: nothing when there is none */
static void page_into(Text *out, const char *path) {
    const char *page = contents(path);
    if (*page) add(out, "%s\n", page);
}
/* how a library adds to the language: the compiler's own page, KERNEL.md */
void kernel_page(void) {
    fputs(contents(form("%s/KERNEL.md", kernel_home())), stdout);
}
/* every phrase of every library, a line each, as a page to read. For a model, the page that says
 * how a program is written (MODELS.md, beside this file) comes first, and each phrase says the kinds it takes */
void index_words(Program *program, bool for_models) {
    Program *all = load_all();
    const char *from = program->top->path, *group = NULL;
    Text out = {0};
    Map pairs = {0};
    for (size_t i = 0; for_models && i < program->declared.length; i++) { /* the language `def`, with its page beside it */
        const Declared *entry = program->declared.at[i];
        if (strcmp(entry->kind, "language") || strcmp(entry->name, "def") || !entry->home) continue;
        const char *path = entry->home->path, *slash = strrchr(path, '/');
        page_into(&out, form("%.*s/MODELS.md", slash ? (int)(slash - path) : 1, slash ? path : "."));
        break;
    }
    add(&out, "# Phrases\n\nEvery phrase the libraries give, by the resource that brings it. A place in capitals\n(`ITEM`) takes a value; `e.g.` shows a phrase at work and what it gives.\n");
    for (size_t i = 0; i < all->words.length; i++) {
        const Word *word = all->words.at[i];
        if (word->own && package_at(word->line->source->path) != package_at(from)) continue;
        for (size_t k = 0; k < word->patterns.length; k++) {
            if (shown_pair(&pairs, word, k)) continue;
            const Line *header = word->headers.at[k];
            const char *use = use_name(from, header->source->path);
            if (!group || strcmp(group, use)) add(&out, "\n## `%s`\n\n", use);
            group = use;
            List comment = about(word, k);
            size_t example = comment.length;
            for (size_t c = 0; c < comment.length; c++)
                if (!strncmp(comment.at[c], "Example:", 8)) { example = c; break; }
            add(&out, "- `%s`", pair_phrase(word, k) ? pair_phrase(word, k) : said_phrase(word, k));
            Text summary = {0};
            for (size_t c = 0; c < example; c++) add(&summary, "%s%s", c ? " " : "", (char *)comment.at[c]);
            if (summary.length) { /* its first sentence */
                char *stop = strstr(summary.at, ". ");
                if (stop) stop[1] = 0;
                add(&out, " — %s", summary.at);
            }
            if (example < comment.length) {
                const char *shown = (char *)comment.at[example] + 8;
                while (*shown == ' ') shown++;
                add(&out, "\n  e.g. `%s`", shown);
                if (example + 1 < comment.length) add(&out, " %s", (char *)comment.at[example + 1] + strspn(comment.at[example + 1], " "));
            }
            for (size_t v = 0; for_models && word->reads == BODY_VERSIONS && v < word->versions.length; v++) { /* `given number, gives text` */
                const char *kinds = ((Version *)word->versions.at[v])->line->text;
                add(&out, "\n  %s", kinds + strspn(kinds, " "));
            }
            add(&out, "\n");
        }
    }
    fputs(out.at, stdout);
}
