/* The words of what is asked and of what phrases say, and how alike two of them are. */
/* where PART is in TEXT, large and small letters alike; NULL when it is not */
static char *find_letters(const char *text, const char *part) {
    size_t length = strlen(part);
    for (; *text; text++) if (!strncasecmp(text, part, length)) return (char *)text;
    return NULL;
}
static bool is_letter(unsigned char c) { return c == '_' || c >= 0x80 || isalnum(c); }
/* how long the word at S is, 0 when none is */
static size_t word_length(const char *s) {
    size_t n = 0;
    while (is_letter((unsigned char)s[n])) n++;
    return n;
}
static bool starts_word(const char *text, const char *s) { return s == text || !is_letter((unsigned char)s[-1]); }
/* how long WITH is when S starts with it, in any case, else 0 */
static size_t opens(const char *s, const char *with) { size_t n = strlen(with); return !strncasecmp(s, with, n) ? n : 0; }
/* how long SAID is when S starts with it, in any case and as whole words, else 0 */
static size_t opens_word(const char *s, const char *said) {
    size_t n = opens(s, said);
    return n && !is_letter((unsigned char)s[n]) ? n : 0;
}
/* FROM..TO without the spaces around it, NULL when nothing is left */
static char *trimmed(const char *from, const char *to) {
    while (from < to && isspace((unsigned char)*from)) from++;
    while (to > from && isspace((unsigned char)to[-1])) to--;
    return to > from ? copy(from, to - from) : NULL;
}
/* TEXT with each first of SAID that it has, as whole words, written as its second */
static const char *said_otherwise(const char *text, const char *const (*said)[2], size_t count) {
    Text out = {0};
    for (const char *s = text; *s;) {
        size_t n = 0;
        for (size_t i = 0; !n && i < count && starts_word(text, s); i++)
            if ((n = opens_word(s, said[i][0]))) add(&out, "%s", said[i][1]);
        if (!n) add(&out, "%c", *s), n = 1;
        s += n;
    }
    return out.length ? out.at : "";
}
/* whether TEXT has WORD as a whole word, in any case */
static bool has_word_in(const char *text, const char *word) {
    size_t n = strlen(word);
    for (const char *s = text; (s = find_letters(s, word)); s++)
        if ((s == text || !isalnum((unsigned char)s[-1])) && !isalnum((unsigned char)s[n])) return true;
    return false;
}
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
/* the parts of TEXT, cut at each of MARKS */
static List cut_at(const char *text, const char *marks) {
    List parts = {0};
    char *rest, *copied = copy(text, strlen(text));
    for (char *part = strtok_r(copied, marks, &rest); part; part = strtok_r(NULL, marks, &rest)) push(&parts, part);
    return parts;
}
#define COUNT(list) (sizeof list / sizeof *list)
static bool is_among(const char *word, const char *const *words, size_t count) {
    for (size_t i = 0; i < count; i++)
        if (!strcmp(word, words[i])) return true;
    return false;
}
#define AMONG(word, words) is_among(word, words, COUNT(words))
static bool is_stop(const char *word) {
    static const char *stops[] = {"the", "a", "an", "of", "to", "in", "is", "for", "and", "with", "by", "from", "on", "at", "as", "it", "its", "or"};
    return AMONG(word, stops);
}
/* the words of a request that ask, and say nothing of the line: `I want to`, `then`, `please` */
static bool asking_word(const char *word) {
    static const char *asking[] = {"i", "we", "you", "me", "us", "want", "wants", "need", "needs", "please", "then", "also", "next",
                                   "should", "will", "can", "could", "would", "let", "just", "finally", "now", "so",
                                   "what", "calculate", "compute", "work", "out", "figure", "does", "do",
                                   "make", "turn", "into", "convert", "change", "get"};
    return AMONG(word, asking);
}
/* the words of a part that say what it wants: not the little ones, nor `I want to` */
static List wanted_words(const char *part) {
    List query = {0}, all = words_of(part, NULL);
    for (size_t i = 0; i < all.length; i++)
        if (!is_stop(all.at[i]) && !asking_word(all.at[i])) push(&query, all.at[i]);
    return query;
}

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
/* how well a word of a request is a word a phrase or its comment says: as `likeness`, and 0.8 for the
 * same word with another ending (`rounding`, `rounded`) */
static double alike_word(const char *query, const char *word) {
    double like = likeness(query, word);
    if (like >= 0.8) return like;
    const char *sq = stem(query), *sw = stem(word);
    if ((strlen(sq) >= 3 || strlen(sw) >= 3) && (!strcmp(sq, sw) || !strcmp(sq, word) || !strcmp(query, sw))) return 0.8;
    return like;
}

/* the words of a clause and of a phrase, as tokens */
static bool is_mark(const Token *token) { return is_symbol(*token); }
/* a mark that only groups or parts: `(`, `,`; `>` and `+` are words of their phrases */
static bool little_mark(const Token *token) { return is_mark(token) && strchr(",()[]:", token->text[0]); }
/* a place of a phrase, the Nth of its word */
static bool is_place(const Token *token, int *n) { return token->kind != STRING && is_slot(token->text, n); }
/* whether a token counts as more than a little word */
static bool counts(const Token *token) { return !little_mark(token) && (is_mark(token) || !is_stop(lower(token->text))); }
/* a little word of a clause: `the`, or one that asks, `please` */
static bool stop_token(const Token *token) {
    if (token->kind != WORD) return false;
    const char *word = lower(token->text);
    return is_stop(word) || asking_word(word);
}
static bool is_joint(const Token *token) { return !strcasecmp(token->text, "and") || !strcasecmp(token->text, "then"); }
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
static bool text_ends(const Text *text, const char *end) {
    const size_t n = strlen(end);
    return text->length >= n && same_text(text->at + text->length - n, end);
}
