/* The phrases that say most of what is asked. */
static double best_like(const char *wanted, const List *words) {
    double best = 0;
    for (size_t w = 0; w < words->length; w++) {
        const double like = alike_word(wanted, words->at[w]);
        if (like > best) best = like;
    }
    return best;
}
static bool said_in(const char *wanted, const List *words) {
    for (size_t w = 0; w < words->length; w++)
        if (alike_word(wanted, words->at[w]) >= 0.8) return true;
    return false;
}
/* what a word that is in the index of the phrase counts */
static double score_in_index(Hit *hit, const char *wanted) {
    if (!hit->index) return 0;
    if (said_in(wanted, &hit->index->aliases)) return hit->matched++, 0.5; /* as good as its own word */
    return said_in(wanted, &hit->index->description) ? 0.35 : said_in(wanted, &hit->index->example) ? 0.3 : 0;
}
/* A word of the request found in the phrase counts most, and the rarer it is among the phrases, the
 * more; one found in a place (`LIST`) or in what the comment says the word does counts less. */
static void score_word(Hit *hit, const char *wanted, const SeedCache *cache) {
    const PhraseInfo *info = info_of(hit->word, hit->k);
    const double own = best_like(wanted, &info->words);
    if (own > 0) {
        hit->score += own * (0.4 + 1 / (1.0 + 0.25 * told_count(&cache->common, wanted)));
        hit->matched++, hit->covered++, hit->literal = true;
        return;
    }
    const double about = said_in(wanted, &info->places) ? 0.3 : said_in(wanted, &info->said) ? 0.2 + 0.2 / (1.0 + 0.1 * told_count(&cache->told, wanted)) : 0;
    const double in_index = score_in_index(hit, wanted), best = in_index > about ? in_index : about;
    hit->covered += best > 0, hit->score += best;
}
static void score(Hit *hit, const List *query, const SeedCache *cache) {
    for (size_t q = 0; q < query->length; q++) score_word(hit, query->at[q], cache);
    if (hit->in_scope) hit->score *= 1.01; /* what the file can write already comes first */
    if (hit->index && hit->index->last) hit->score *= 0.4;
}
static int by_score(const void *a, const void *b) {
    const Hit *x = *(Hit *const *)a, *y = *(Hit *const *)b;
    if (x->score != y->score) return x->score < y->score ? 1 : -1;
    size_t lx = strlen(x->phrase), ly = strlen(y->phrase);
    int c = lx != ly ? (lx < ly ? -1 : 1) : strcmp(x->phrase, y->phrase);
    if (!c) c = strcmp(x->path, y->path); /* the same phrase in two places: always in the same order */
    return c ? c : x->number - y->number;
}

/* the best hits of the program's own words and the libraries': at most MOST, those that say something */
static List best(Program *program, const Line *asking, const List *query, bool literal_only, size_t most) {
    load_indexes();
    const SeedCache *cache = seeds_for(program, asking);
    List hits = candidates_for(cache, query), chosen = {0};
    for (size_t i = 0; i < hits.length; i++) {
        Hit *hit = take(sizeof *hit);
        *hit = *(Hit *)hits.at[i], hits.at[i] = hit;
        score(hit, query, cache);
    }
    if (hits.length) qsort(hits.at, hits.length, sizeof *hits.at, by_score);
    for (size_t i = 0; i < hits.length && chosen.length < most; i++) {
        const Hit *hit = hits.at[i];
        if (hit->score > 0 && (!literal_only || hit->literal)) push(&chosen, hits.at[i]);
    }
    return chosen;
}
/* the phrases that say what the words of QUERY ask: those that have half of them, or one when there are
 * one or two, or that say all of them somewhere; at most MOST, and none of SHOWN, which gets them */
static List phrases_for(Program *program, const Line *asking, List query, size_t most, List *shown) {
    const int need = query.length <= 2 ? 1 : (int)(query.length + 1) / 2;
    const List hits = best(program, asking, &query, false, 40);
    List chosen = {0};
    each(Hit, hit, &hits) { /* a phrase that starts with the part's first word says what it does: `ask for NAME` */
        const List *words = &info_of(hit->word, hit->k)->words;
        size_t own = 0; /* `the count of ITEMS` starts with `count` */
        while (own + 1 < words->length && is_stop(words->at[own])) own++;
        if (words->length && !isupper((unsigned char)hit->phrase[strspn(hit->phrase, " ")]) && likeness(query.at[0], words->at[own]) >= 0.9) hit->matched++;
    }
    each(Hit, hit, &hits) {
        if (chosen.length == most) break;
        if ((hit->matched < need && hit->covered < (int)query.length) || has(shown, hit->phrase)) continue; /* its own words, or all of them somewhere */
        push(&chosen, hit), push(shown, (void *)hit->phrase);
    }
    return chosen;
}

static const char *file_of(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}
static void show_hit(Text *out, const Hit *hit, const char *from, bool details) {
    const char *home = hit->in_scope ? "" : form("  resource %s", use_name(from, hit->path)), *pair = pair_phrase(hit->word, hit->k);
    add(out, "%-40s %s:%d%s\n", pair ? pair : hit->phrase, file_of(hit->path), hit->number, home);
    if (!details) return;
    const List comment = about(hit->word, hit->k);
    const size_t example = example_in(&comment);
    if (example) add(out, "    %s\n", described(&comment));
    for (size_t i = example; i < comment.length; i++) add(out, "    %s\n", (char *)comment.at[i]);
    for (size_t v = 0; hit->word->reads == BODY_VERSIONS && v < hit->word->versions.length && v < 3; v++)
        add(out, "    %s\n", ((Version *)hit->word->versions.at[v])->line->text);
}
