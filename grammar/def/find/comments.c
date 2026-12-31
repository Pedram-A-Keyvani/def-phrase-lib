/* What is written over a phrase. */
static Map abouts, saids;
static const char *phrase_id(const Word *word, size_t k) { return form("%p:%zu", (const void *)word, k); }
/* the comment over a phrase: over the first of a word's phrases, when the others have none of their own */
static List about(const Word *word, size_t k) {
    const char *key = phrase_id(word, k);
    List *seen = map_get(&abouts, key);
    if (seen) return *seen;
    const Line *header = word->headers.at[k], *first = word->headers.at[0];
    List *comment = list_in(&abouts, key);
    *comment = comment_over(header->source->path, header->number);
    if (!comment->length && k) *comment = comment_over(first->source->path, first->number);
    return *comment;
}
static bool is_example(const char *line) { return !strncmp(line, "Example:", 8); }
/* which line of a comment is its first example; its length when none is */
static size_t example_in(const List *comment) {
    size_t at = 0;
    while (at < comment->length && !is_example(comment->at[at])) at++;
    return at;
}
/* what a comment says before its first example, as one line; "" when it says nothing */
static const char *described(const List *comment) {
    Text out = {0};
    for (size_t i = 0; i < example_in(comment); i++) add(&out, "%s%s", i ? " " : "", (char *)comment->at[i]);
    return out.length ? out.at : "";
}
/* the words of what the comment says the word does. `how many` is `count`, as a request is read */
static List said_of(const Word *word, size_t k) {
    const char *key = phrase_id(word, k);
    List *seen = map_get(&saids, key);
    if (seen) return *seen;
    const List comment = about(word, k);
    List *said = list_in(&saids, key);
    for (size_t c = 0; c < example_in(&comment); c++) {
        const List more = words_of(comment.at[c], NULL);
        for (size_t m = 0; m < more.length; m++) {
            const char *next = m + 1 < more.length ? more.at[m + 1] : "";
            const bool how = same_text(more.at[m], "how") && (same_text(next, "many") || same_text(next, "much"));
            push(said, how ? "count" : more.at[m]);
            m += how;
        }
    }
    return *said;
}

/* the phrase of a word that is one for each pair, as its def writes it: `AMOUNT UNIT in OTHER` for `AMOUNT km in miles`, or NULL */
static const char *pair_phrase(const Word *word, size_t k) { return fact_in(&((const Line *)word->headers.at[k])->facts, "one of"); }
static const char *listed_phrase(const Word *word, size_t k) { return pair_phrase(word, k) ? pair_phrase(word, k) : said_phrase(word, k); }
static const char *key_of(const Word *word, size_t k) {
    const Line *header = word->headers.at[k];
    return form("%s:%d", header->source->path, header->number);
}
/* whether a list of phrases has shown WORD, one for each pair, with another pair: SHOWN is where each was written */
static bool shown_pair(Map *shown, const Word *word, size_t k) {
    if (!pair_phrase(word, k)) return false;
    const char *key = key_of(word, k);
    if (map_get(shown, key)) return true;
    map_put(shown, key, (void *)1);
    return false;
}
