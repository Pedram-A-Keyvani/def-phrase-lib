/* Every phrase there is, by the words that find it: what the file has and sees, then every library's. */

/* What find knows about one phrase, worked out once: its full and trimmed text, where it is,
 * its package, and the words of its phrase and comment. */
typedef struct {
    const char *full, *phrase, *key;
    const Package *package;
    List words, places, said;
} PhraseInfo;
/* whether the last of a pattern is a place for the lines below, which is no part of the line */
static bool ends_with_block(const Word *word, const Tokens *pattern) {
    int n;
    return pattern->length && is_place(&pattern->at[pattern->length - 1], &n) && block_places(word) & 1u << n;
}
static PhraseInfo *info_of(const Word *word, size_t k) {
    static Map infos;
    const char *id = phrase_id(word, k);
    PhraseInfo *info = map_get(&infos, id);
    if (info) return info;
    info = take(sizeof *info);
    const char *full = said_phrase(word, k), *last = strrchr(full, ' ');
    info->full = info->phrase = full, info->key = key_of(word, k), info->said = said_of(word, k);
    if (last && ends_with_block(word, word->patterns.at[k])) info->phrase = copy(full, last - full);
    info->package = package_at(((const Line *)word->headers.at[k])->source->path);
    info->words = words_of(info->phrase, &info->places);
    map_put(&infos, id, info);
    return info;
}

static Asker asker_of(Program *program, const Line *asking) {
    return (Asker){program, program->version, asking ? asking->source : NULL, asking ? asking->words_of : NULL, asking && asking->sees_all, true};
}
static bool same_asker(const Asker *a, const Asker *b) {
    return a->valid && b->valid && a->program == b->program && a->version == b->version && a->source == b->source && a->words_of == b->words_of && a->sees_all == b->sees_all;
}

/* The phrases of an asker, with the words that find them and the counts that make a rare word count more */
typedef struct {
    Asker asker;
    List seeds;                 /* of Hit: the phrases before a query scores them */
    Map vocabulary;             /* word -> List of seed indexes (index + 1) */
    Map near_words, stem_words; /* signatures -> List of vocabulary words */
    Map common, told;           /* word -> how many phrases, how many comments say it */
} SeedCache;
static int told_count(const Map *counts, const char *word) { return (int)(intptr_t)map_get(counts, word); }
static void add_seeds(SeedCache *cache, const Word *word, bool in_scope, Map *shown) {
    for (size_t k = 0; k < word->patterns.length; k++) {
        const PhraseInfo *info = info_of(word, k);
        if (map_get(shown, info->key)) continue;
        map_put(shown, info->key, (void *)1);
        const Line *header = word->headers.at[k];
        Hit *seed = take(sizeof *seed);
        *seed = (Hit){.word = word, .k = k, .phrase = info->phrase, .path = header->source->path, .number = header->number, .in_scope = in_scope,
                      .index = index_for(listed_phrase(word, k), info->package)};
        push(&cache->seeds, seed);
    }
}
/* seed INDEX is found by each of WORDS, which COUNTS counts */
static void found_by(SeedCache *cache, Map *counts, const List *words, size_t index) {
    for (size_t i = 0; i < words->length; i++) {
        const char *word = words->at[i];
        List *seeds = list_in(&cache->vocabulary, word);
        const void *this = (void *)(index + 1);
        if (!seeds->length || seeds->at[seeds->length - 1] != this) push(seeds, (void *)this);
        if (!counts) continue;
        bool earlier = false;
        for (size_t e = 0; e < i && !earlier; e++) earlier = same_text(words->at[e], word);
        if (!earlier) map_put(counts, word, (void *)(intptr_t)(told_count(counts, word) + 1));
    }
}
static void found_by_its_words(SeedCache *cache, size_t index) {
    const Hit *seed = cache->seeds.at[index];
    const PhraseInfo *info = info_of(seed->word, seed->k);
    found_by(cache, &cache->common, &info->words, index);
    found_by(cache, NULL, &info->places, index);
    found_by(cache, &cache->told, &info->said, index);
    if (!seed->index) return;
    found_by(cache, NULL, &seed->index->aliases, index);
    found_by(cache, NULL, &seed->index->description, index);
    found_by(cache, NULL, &seed->index->example, index);
}
static const char *without_letter(const char *word, size_t at) { return form("%.*s%s", (int)at, word, word + at + 1); }
/* WORD of the vocabulary is found by what a query with a slip, or another ending, has too */
static void found_nearly(SeedCache *cache, const char *word) {
    const size_t length = strlen(word);
    for (size_t c = 0; length >= 4 && c < length; c++)
        if (!c || word[c] != word[c - 1]) push_once(list_in(&cache->near_words, without_letter(word, c)), word);
    push_once(list_in(&cache->stem_words, stem(word)), word);
}
static SeedCache *seeds_for(Program *program, const Line *asking) {
    static SeedCache kept;
    SeedCache fresh = {.asker = asker_of(program, asking)};
    if (same_asker(&kept.asker, &fresh.asker)) return &kept;
    Map shown = {0};
    each(Word, word, &program->words) if (!asking || sees(asking, word)) add_seeds(&fresh, word, true, &shown);
    each(Word, word, &all_of()->words) if (!kept_from(asking, word)) add_seeds(&fresh, word, false, &shown);
    for (size_t i = 0; i < fresh.seeds.length; i++) found_by_its_words(&fresh, i);
    for (size_t slot = 0; slot < fresh.vocabulary.room; slot++)
        if (fresh.vocabulary.keys[slot]) found_nearly(&fresh, fresh.vocabulary.keys[slot]);
    kept = fresh;
    return &kept;
}

/* the seeds that a word of a query finds, each once */
typedef struct { const SeedCache *cache; const char *query; List found; char *taken; } Looking;
static void look_at(Looking *l, const char *word) {
    const List *seeds = map_get(&l->cache->vocabulary, word);
    if (!seeds || alike_word(l->query, word) <= 0) return;
    for (size_t s = 0; s < seeds->length; s++) {
        const size_t index = (size_t)seeds->at[s] - 1;
        if (!l->taken[index]) l->taken[index] = 1, push(&l->found, l->cache->seeds.at[index]);
    }
}
static void look_at_all(Looking *l, const Map *signatures, const char *key) {
    const List *words = map_get(signatures, key);
    for (size_t i = 0; words && i < words->length; i++) look_at(l, words->at[i]);
}
static void look_for_word(Looking *l) {
    const char *query = l->query, *base = stem(query);
    look_at(l, query);
    look_at(l, form("%ss", query)); /* a plural */
    look_at(l, base);
    look_at_all(l, &l->cache->stem_words, base);
    look_at_all(l, &l->cache->stem_words, query); /* its base is the query */
    look_at_all(l, &l->cache->near_words, query); /* one letter more */
    for (size_t c = 0; query[c]; c++) { /* one letter less, or another letter */
        if (c && query[c] == query[c - 1]) continue;
        const char *cut = without_letter(query, c);
        look_at(l, cut);
        look_at_all(l, &l->cache->near_words, cut);
    }
}
/* the seeds that share a word with the query, through a phrase, a place, its comment or its index */
static List candidates_for(const SeedCache *cache, const List *query) {
    Looking l = {.cache = cache, .taken = take(cache->seeds.length)};
    for (size_t q = 0; q < query->length; q++) l.query = query->at[q], look_for_word(&l);
    return l.found;
}
