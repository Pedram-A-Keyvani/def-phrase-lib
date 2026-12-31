/* The shapes to try for a clause: the words of the clause name the shapes that have one of them,
 * so a plan does not try every phrase of every library at every step. A shape of only little words
 * is always tried: its little words are all it has to match. */
typedef struct {
    Asker asker;
    List shapes, little;
    Map words;              /* kind and lower-case text -> PhraseWord */
    Map asked;              /* kind and text of a word asked -> how well it is each of WORDS, -1 until asked for */
    Map exact, near, marks; /* words that say much -> List of PhraseWord: exact, one-change/stem keys, marks */
} ShapeCache;
static ShapeCache shape_cache;

static const Tokens *part_of_pattern(const Tokens *pattern, int from, int length) {
    Tokens *part = take(sizeof *part);
    *part = *pattern, part->at += from, part->length = length;
    return part;
}
static const char *word_key(const Token *token) { return form("%d\t%s", (int)token->kind, token->kind == WORD ? lower(token->text) : token->text); }
static PhraseWord *word_in(ShapeCache *cache, const Token *wanted) {
    const char *key = word_key(wanted);
    PhraseWord *one = map_get(&cache->words, key);
    if (one) return one;
    one = take(sizeof *one);
    *one = (PhraseWord){.kind = wanted->kind, .text = strchr(key, '\t') + 1, .counts = counts(wanted), .number = cache->words.length};
    map_put(&cache->words, key, one);
    return one;
}
/* a word that says much is found by what is written nearly so too */
static void index_word(ShapeCache *cache, PhraseWord *one) {
    push_once(list_in(one->kind == WORD ? &cache->exact : &cache->marks, one->text), one);
    if (one->kind != WORD) return;
    for (size_t c = 0; one->text[c]; c++) push_once(list_in(&cache->near, without_letter(one->text, c)), one);
    if (!same_text(stem(one->text), one->text)) push_once(list_in(&cache->near, stem(one->text)), one);
}
/* the words of a shape, and the shape found by those that say much */
static void take_words(ShapeCache *cache, Shape *shape) {
    const Tokens *pattern = shape->pattern;
    shape->words = take((size_t)pattern->length * sizeof *shape->words), shape->only_little = true;
    for (int p = 0, n; p < pattern->length; p++) {
        if (is_place(&pattern->at[p], &n)) continue;
        PhraseWord *word = shape->words[p] = word_in(cache, &pattern->at[p]);
        if (!says_much(word)) continue;
        shape->only_little = false;
        if (!word->shapes.length) index_word(cache, word);
        if (!word->shapes.length || word->shapes.at[word->shapes.length - 1] != shape) push(&word->shapes, shape);
    }
    if (shape->only_little) push(&cache->little, shape);
}
/* how well ASKED is each word of phrases, as far as it was worked out */
static double *likes_of(const Token *asked) {
    const char *key = word_key(asked);
    double *likes = map_get(&shape_cache.asked, key);
    if (likes) return likes;
    likes = take(shape_cache.words.length * sizeof *likes);
    for (size_t i = 0; i < shape_cache.words.length; i++) likes[i] = -1;
    map_put(&shape_cache.asked, key, likes);
    return likes;
}
static Shape *shape_of(ShapeCache *cache, const Word *word, size_t k, bool in_scope) {
    Shape *shape = take(sizeof *shape);
    const Tokens *pattern = word->patterns.at[k];
    *shape = (Shape){.word = word, .k = k, .pattern = pattern, .in_scope = in_scope};
    if (pattern->length > 1 && ends_with_block(word, pattern)) shape->pattern = part_of_pattern(pattern, 0, pattern->length - 1), shape->block = true;
    if (asks_before(word)) shape->pattern = part_of_pattern(pattern, 1, pattern->length - 1); /* its place is the line before */
    take_words(cache, shape);
    return shape;
}
static void add_shapes(ShapeCache *cache, const Word *word, bool in_scope, Map *shown) {
    if (reads_each(word) || repeats_before(word)) return; /* `until it ...` has until_lines */
    for (size_t k = 0; k < word->patterns.length; k++) {
        const char *key = form("%s %s", key_of(word, k), ((const Line *)word->headers.at[k])->text); /* `A SIGN B` is a line for each sign */
        if (map_get(shown, key)) continue;
        map_put(shown, key, (void *)1);
        push(&cache->shapes, shape_of(cache, word, k, in_scope));
    }
}
/* the phrases a file can be shown: its own and those it sees, then every library's */
static List shapes_for(Program *program, const Line *asking) {
    ShapeCache fresh = {.asker = asker_of(program, asking)};
    if (same_asker(&shape_cache.asker, &fresh.asker)) return shape_cache.shapes;
    Map shown = {0};
    each(Word, word, &program->words) if (!asking || sees(asking, word)) add_shapes(&fresh, word, true, &shown);
    each(Word, word, &all_of()->words) if (!kept_from(asking, word)) add_shapes(&fresh, word, false, &shown);
    shape_cache = fresh;
    return shape_cache.shapes;
}

/* the shapes that a clause's words find, each once: what is found already has the STAMP of this clause */
typedef struct { const Token *asked; double *likes; List found; unsigned long long stamp; } Shaping;
static void shape_found(Shaping *s, Shape *shape) {
    if (shape->mark != s->stamp) shape->mark = s->stamp, push(&s->found, shape);
}
static void shapes_at(Shaping *s, const Map *index, const char *key) {
    const List *tokens = map_get(index, key);
    if (!tokens) return;
    each(PhraseWord, one, tokens) {
        if (one->mark == s->stamp) continue;
        one->mark = s->stamp;
        if (like_to(s->likes, s->asked, one) > 0) each(Shape, shape, &one->shapes) shape_found(s, shape);
    }
}
static void shapes_near(Shaping *s, const char *word) {
    shapes_at(s, &shape_cache.exact, word);
    shapes_at(s, &shape_cache.near, word);
}
static void shapes_with_word(Shaping *s, const char *word) {
    shapes_near(s, word);
    if (!same_text(stem(word), word)) shapes_near(s, stem(word));
    for (size_t c = 0; word[c]; c++) shapes_near(s, without_letter(word, c));
}
/* the shapes that can cover at least one word of TOKENS */
static List shape_candidates(const Tokens *tokens) {
    static unsigned long long stamp;
    Shaping s = {.stamp = ++stamp};
    for (int t = 0; t < tokens->length; t++) {
        s.asked = &tokens->at[t], s.likes = likes_of(s.asked);
        if (s.asked->kind == STRING || s.asked->kind == NUMBER) continue;
        if (s.asked->kind == WORD) shapes_with_word(&s, lower(s.asked->text));
        else shapes_at(&s, &shape_cache.marks, s.asked->text);
    }
    each(Shape, shape, &shape_cache.little) shape_found(&s, shape);
    return s.found;
}
/* the first phrase that starts with START: `if ` is `if QUESTION THEN otherwise ELSE` */
static const Shape *shape_named(List shapes, const char *start) {
    for (size_t i = 0; i < shapes.length; i++) {
        const Shape *shape = shapes.at[i];
        if (!strncmp(phrase_text(shape->word, shape->k), start, strlen(start))) return shape;
    }
    return NULL;
}
