/* `def-phrase find QUERY`, and the "did you mean" of a line nothing reads: look through every phrase
 * of the program and of the libraries for the ones that say what the words ask for. */
#include "def.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
} Hit;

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
static const List *file_lines(const char *path) {
    for (size_t i = 0; i < cached.length; i++)
        if (!strcmp(((Cached *)cached.at[i])->path, path)) return &((Cached *)cached.at[i])->lines;
    Cached *file = take(sizeof *file);
    file->path = path;
    FILE *in = fopen(path, "rb");
    char *buffer = NULL;
    size_t room = 0;
    ssize_t got;
    while (in && (got = getline(&buffer, &room, in)) >= 0) {
        while (got && strchr("\r\n", buffer[got - 1])) got--;
        push(&file->lines, copy(buffer, got));
    }
    if (in) fclose(in);
    free(buffer);
    push(&cached, file);
    return &file->lines;
}
static List comment_over(const Line *header) {
    const List *lines = file_lines(header->source->path);
    List comment = {0};
    for (int n = header->number - 2; n >= 0 && (size_t)n < lines->length; n--) {
        const char *text = lines->at[n];
        while (*text == ' ') text++;
        if (strncmp(text, "//", 2)) break;
        text += 2;
        if (*text == ' ') text++;
        List shifted = {0};
        push(&shifted, (void *)text);
        for (size_t i = 0; i < comment.length; i++) push(&shifted, comment.at[i]);
        comment = shifted;
    }
    return comment;
}

/* the comment over a phrase: over the first of a word's phrases, when the others have none of their own */
static List about(const Word *word, size_t k) {
    List comment = comment_over(word->headers.at[k]);
    return comment.length || !k ? comment : comment_over(word->headers.at[0]);
}
/* what the comment says the word does: its lines before the first example. `how many` is `count`, as
 * a request is read */
static List said_of(const Word *word, size_t k) {
    List comment = about(word, k), said = {0};
    for (size_t c = 0; c < comment.length && strncmp(comment.at[c], "Example:", 8); c++) {
        List more = words_of(comment.at[c], NULL);
        for (size_t m = 0; m < more.length; m++) {
            bool how = !strcmp(more.at[m], "how") && m + 1 < more.length && (!strcmp(more.at[m + 1], "many") || !strcmp(more.at[m + 1], "much"));
            push(&said, how ? "count" : more.at[m]);
            m += how;
        }
    }
    return said;
}

static const char *real(const char *path) {
    char *whole = realpath(path, NULL);
    return whole ? whole : path;
}
static const char *key_of(const Word *word, size_t k) {
    const Line *header = word->headers.at[k];
    return form("%s:%d", real(header->source->path), header->number);
}
static bool has(const List *keys, const char *key) {
    for (size_t i = 0; i < keys->length; i++)
        if (!strcmp(keys->at[i], key)) return true;
    return false;
}

static void collect(List *hits, List *keys, Program *program, bool in_scope, const Line *asking) {
    for (size_t i = 0; i < program->words.length; i++) {
        const Word *word = program->words.at[i];
        if (asking && !sees(asking, word)) continue;
        for (size_t k = 0; k < word->patterns.length; k++) {
            const char *key = key_of(word, k);
            if (has(keys, key)) continue;
            push(keys, (void *)key);
            Hit *hit = take(sizeof *hit);
            const Line *header = word->headers.at[k];
            const char *phrase = phrase_text(word, k), *last = strrchr(phrase, ' ');
            const Tokens *pattern = word->patterns.at[k];
            int tail = -1; /* a block place that ends the phrase is the lines below, not a part of the line */
            if (last && pattern->length && pattern->at[pattern->length - 1].kind != STRING && is_slot(pattern->at[pattern->length - 1].text, &tail) && block_places(word) & 1u << tail)
                phrase = copy(phrase, last - phrase);
            *hit = (Hit){word, k, phrase, header->source->path, header->number, in_scope, false, 0, 0, 0};
            push(hits, hit);
        }
    }
}

/* how many phrases have the word as one of their own words */
static int frequency(const List *hits, const char *word) {
    int count = 0;
    for (size_t i = 0; i < hits->length; i++) {
        List places = {0}, words = words_of(((Hit *)hits->at[i])->phrase, &places);
        for (size_t w = 0; w < words.length; w++)
            if (!strcmp(words.at[w], word)) { count++; break; }
    }
    return count;
}

/* Words that mean the same in a request: a request says `biggest` for `largest`, `delete` for `remove` */
static const char *const meanings[][8] = {
    {"largest", "biggest", "greatest", "highest", "maximum", "max"}, {"smallest", "lowest", "least", "minimum", "min"},
    {"remove", "delete", "drop", "erase"}, {"upper", "uppercase", "capital", "capitals"}, {"lower", "lowercase"},
    {"text", "string"}, {"letter", "character", "char"}, {"join", "combine", "concatenate", "concat", "glue"},
    {"split", "separate"}, {"write", "save", "store"}, {"read", "load"}, {"contains", "includes", "include"},
    {"count", "size", "length"}, {"average", "mean"}, {"sum", "total"}, {"table", "dictionary", "dict", "map"},
    {"list", "array"}, {"whole", "integer", "int"}, {"trimmed", "trim", "strip"}, {"replaced", "replace", "substitute"},
    {"random", "randomly"}, {"ask", "input", "prompt"}, {"say", "show", "print", "display", "output"},
};
static const char *stem(const char *word);
/* which line of `meanings` a word is on, or -1 */
static int meaning_of(const char *word) {
    const char *stemmed = stem(word);
    for (size_t m = 0; m < sizeof meanings / sizeof *meanings; m++)
        for (size_t i = 0; i < 8 && meanings[m][i]; i++)
            if (!strcmp(word, meanings[m][i]) || !strcmp(stemmed, meanings[m][i])) return (int)m;
    return -1;
}
/* how well a word of a request is a word a phrase or its comment says: as `likeness`, and 0.8 for the
 * same word with another ending (`rounding`, `rounded`) or another word for it */
static double meaning_like(const char *query, const char *word) {
    double like = likeness(query, word);
    if (like >= 0.8) return like;
    const char *sq = stem(query), *sw = stem(word);
    if ((strlen(sq) >= 3 || strlen(sw) >= 3) && (!strcmp(sq, sw) || !strcmp(sq, word) || !strcmp(query, sw))) return 0.8;
    int m = meaning_of(query);
    return m >= 0 && m == meaning_of(word) ? 0.8 : like;
}

/* how many phrases' comments say the word */
static int said_by(const List *hits, const List *saids, const char *word) {
    int count = 0;
    for (size_t i = 0; i < hits->length; i++) {
        const List *said = saids->at[i];
        for (size_t w = 0; w < said->length; w++)
            if (!strcmp(said->at[w], word)) { count++; break; }
    }
    return count;
}

/* A word of the request found in the phrase counts most, and the rarer it is among the phrases, the
 * more; one found in a place (`LIST`) or in what the comment says the word does counts less. */
static void score(List *hits, const List *query) {
    List saids = {0};
    for (size_t i = 0; i < hits->length; i++) {
        List *said = take(sizeof *said);
        *said = said_of(((Hit *)hits->at[i])->word, ((Hit *)hits->at[i])->k);
        push(&saids, said);
    }
    int *common = take((query->length + 1) * sizeof *common), *told = take((query->length + 1) * sizeof *told);
    for (size_t q = 0; q < query->length; q++) common[q] = frequency(hits, query->at[q]), told[q] = said_by(hits, &saids, query->at[q]);
    for (size_t i = 0; i < hits->length; i++) {
        Hit *hit = hits->at[i];
        List places = {0}, words = words_of(hit->phrase, &places);
        const List *said = saids.at[i];
        for (size_t q = 0; q < query->length; q++) {
            const char *wanted = query->at[q];
            double best = 0, rare = 1 / (1.0 + 0.25 * common[q]);
            for (size_t w = 0; w < words.length; w++) {
                double like = meaning_like(wanted, words.at[w]);
                if (like > best) best = like;
            }
            if (best > 0) { hit->score += best * (0.4 + rare); hit->matched++, hit->covered++, hit->literal = true; continue; }
            for (size_t p = 0; p < places.length; p++)
                if (meaning_like(wanted, places.at[p]) >= 0.8) best = 0.3;
            for (size_t c = 0; !best && c < said->length; c++)
                if (meaning_like(wanted, said->at[c]) >= 0.8) best = 0.2 + 0.2 / (1.0 + 0.1 * told[q]);
            if (best > 0) hit->covered++;
            hit->score += best;
        }
        if (hit->in_scope) hit->score *= 1.01; /* what the file can write already comes first */
    }
}

static int by_score(const void *a, const void *b) {
    const Hit *x = *(Hit *const *)a, *y = *(Hit *const *)b;
    if (x->score != y->score) return x->score < y->score ? 1 : -1;
    size_t lx = strlen(x->phrase), ly = strlen(y->phrase);
    return lx != ly ? (lx < ly ? -1 : 1) : strcmp(x->phrase, y->phrase);
}

static const char *file_of(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

/* the best hits of the program's own words and the libraries': at most `most`, those that say something */
static List best(Program *program, const Line *asking, const List *query, bool literal_only, size_t most) {
    List hits = {0}, keys = {0}, chosen = {0};
    collect(&hits, &keys, program, true, asking);
    collect(&hits, &keys, load_all(), false, NULL);
    score(&hits, query);
    qsort(hits.at, hits.length, sizeof *hits.at, by_score);
    for (size_t i = 0; i < hits.length && chosen.length < most; i++) {
        const Hit *hit = hits.at[i];
        if (hit->score > 0 && (!literal_only || hit->literal)) push(&chosen, hits.at[i]);
    }
    return chosen;
}

static void show_hit(Text *out, const Hit *hit, const char *from, bool details) {
    const char *home = hit->in_scope ? "" : form("  use %s", use_name(from, hit->path));
    add(out, "%-40s %s:%d%s\n", hit->phrase, file_of(hit->path), hit->number, home);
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
typedef struct { const Word *word; size_t k; const Tokens *pattern; bool in_scope; } Shape;
typedef struct Fit {
    double score;
    const Shape *shape;      /* NULL: the words as written */
    const char *text;        /* the line it gives */
    List uses;               /* of char: the files it needs that the asking file does not use */
} Fit;
typedef struct {
    Token *tokens;
    int length;
    List shapes;             /* of Shape */
    Fit **best;              /* [from * (length + 1) + to]: the best phrase for the words from..to, or NULL */
    char *done;
    const char *from;        /* the asking file, for `use` names */
} Clause;

static bool is_mark(const Token *token) { return token->kind == MARK; }
/* a mark that only groups or parts: `(`, `,`; `>` and `+` are words of their phrases */
static bool little_mark(const Token *token) { return is_mark(token) && strchr(",()[]:", token->text[0]); }
static const char *lower(const char *text) {
    char *out = copy(text, strlen(text));
    for (char *c = out; *c; c++) *c = (char)tolower((unsigned char)*c);
    return out;
}
/* a word without its ending: rounded, rounds and rounding are round */
static const char *stem(const char *word) {
    static const char *endings[] = {"ing", "ed", "es", "s", "d"};
    size_t length = strlen(word);
    for (size_t e = 0; e < sizeof endings / sizeof *endings; e++) {
        size_t n = strlen(endings[e]);
        if (length > n + 2 && !strcmp(word + length - n, endings[e])) return copy(word, length - n);
    }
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
    if (like < 0.8 && same && (strlen(sa) >= 3 || strlen(sb) >= 3)) like = 0.8; /* round, rounded; join, joined */
    return like;
}
static void add_use(List *uses, const char *use) {
    for (size_t i = 0; i < uses->length; i++)
        if (!strcmp(uses->at[i], use)) return;
    push(uses, (void *)use);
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
    if (joined) fit->score -= 2;
    return fit;
}
static Fit *best_phrase(Clause *c, int from, int to);
/* what fills a place from..to: another phrase, or the words as written */
static Fit *place_fit(Clause *c, int from, int to) {
    Fit *phrase = best_phrase(c, from, to), *written = as_written(c, from, to);
    return phrase && phrase->score > written->score ? phrase : written;
}
/* how well one phrase covers the words from..to: its words in order, a place taking one or more words */
typedef struct { double score; int next; Fit *fill; bool over; /* a little word of the text passed, the phrase's word still to come */ } Step;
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
            if (wanted->kind != STRING && is_slot(wanted->text, &n)) {
                double after = table[(p + 1) * width + (t - from)].score; /* a place the words do not fill keeps its name: `PATH` */
                if (after > NONE && shape->word->names[n]) {
                    Fit *blank = take(sizeof *blank);
                    blank->score = -0.7, blank->text = shape->word->names[n];
                    if (blank->score + after > here->score) *here = (Step){blank->score + after, t, blank, false};
                }
                for (int end = t + 1; end <= to; end++) {
                    double rest = table[(p + 1) * width + (end - from)].score;
                    if (rest <= NONE) continue;
                    Fit *fill = place_fit(c, t, end);
                    if (shape->word->names[n] && !strncmp(shape->word->names[n], "NAME", 4) && (fill->shape || strchr(fill->text, ' ') || strchr(fill->text, '"'))) continue; /* a name is one word */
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
            if (skipped > NONE && skipped - (content ? 1.0 : 0.8) > here->score) *here = (Step){skipped - (content ? 1.0 : 0.8), t, NULL, false};
            if (t < to) {
                double like = token_like(&c->tokens[t], wanted), rest = table[(p + 1) * width + (t + 1 - from)].score;
                if (like > 0 && rest > NONE && like * (content ? 1 : 0.3) + rest > here->score) *here = (Step){like * (content ? 1 : 0.3) + rest, t + 1, NULL, false};
            }
        }
    if (table[from - from].score <= NONE) return NULL;
    /* the line it gives, and that some word of its own was written */
    Fit *fit = take(sizeof *fit);
    fit->shape = shape, fit->score = table[0].score;
    if (!shape->in_scope) add_use(&fit->uses, form("use %s", use_name(c->from, shape->word->line->source->path)));
    Text out = {0};
    bool said = false, little = true, left_out = false; /* `NAME is VALUE` has only little words: all must be written */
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
            piece = step->fill->text;
            for (size_t u = 0; u < step->fill->uses.length; u++) add_use(&fit->uses, step->fill->uses.at[u]);
            if (step->fill->shape && p + 1 < length) piece = form("(%s)", piece); /* a phrase in the middle keeps to itself */
        } else {
            piece = wanted->kind == STRING ? form("\"%s\"", wanted->text) : wanted->text;
            said |= step->next > t && !little_mark(wanted) && (is_mark(wanted) || !is_stop(lower(wanted->text)));
            left_out |= step->next == t;
        }
        bool tight = out.length && (!strcmp(piece, ",") || !strcmp(piece, ")") || !strcmp(piece, "]") || !strcmp(piece, ":") || out.at[out.length - 1] == '(' || out.at[out.length - 1] == '[');
        add(&out, "%s%s", out.length && !tight ? " " : "", piece);
        t = step->next;
    }
    if (little ? left_out : !said) return NULL;
    fit->text = out.at;
    return fit;
}
/* whether a word of the phrase is among the words from..to: else it is not looked at there */
static bool may_fit(const Clause *c, const Shape *shape, int from, int to) {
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
/* the phrases a file can be shown: its own and those it sees, then every library's */
static List shapes_for(Program *program, const Line *asking) {
    List shapes = {0}, keys = {0};
    for (int pass = 0; pass < 2; pass++) {
        Program *from = pass ? load_all() : program;
        for (size_t i = 0; i < from->words.length; i++) {
            const Word *word = from->words.at[i];
            if (!pass && !sees(asking, word)) continue;
            for (size_t k = 0; k < word->patterns.length; k++) {
                const char *key = form("%s %s", key_of(word, k), ((const Line *)word->headers.at[k])->text); /* `A SIGN B` is a line for each sign */
                if (has(&keys, key)) continue;
                push(&keys, (void *)key);
                Shape *shape = take(sizeof *shape);
                *shape = (Shape){word, k, word->patterns.at[k], !pass};
                const Tokens *pattern = shape->pattern;
                int tail = -1; /* a block place that ends the phrase is the lines below: no part of the line fills it */
                if (pattern->length > 1 && pattern->at[pattern->length - 1].kind != STRING && is_slot(pattern->at[pattern->length - 1].text, &tail) && block_places(word) & 1u << tail) {
                    Tokens *shorter = take(sizeof *shorter);
                    *shorter = *pattern, shorter->length--;
                    shape->pattern = shorter;
                }
                push(&shapes, shape);
            }
        }
    }
    return shapes;
}
/* the steps of one clause: phrases one after another, the words between them left out */
static List steps_of(Clause *c, double *total) {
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
    *total = score[0];
    return steps;
}
/* the text, a sentence or a part of one at a time: `.`, `?`, `!`, `;` and new lines end one, and a long
 * one is cut at its commas */
static List clauses_of(const char *text) {
    List clauses = {0};
    const char *start = text;
    for (const char *s = text;; s++) {
        bool end = !*s || *s == '\n' || *s == ';' || *s == '?' || *s == '!' ||
                   (*s == '.' && !(s > text && isdigit((unsigned char)s[-1]) && isdigit((unsigned char)s[1])));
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
    return (Clause){tokens.at, tokens.length, shapes, take(cells * sizeof(Fit *)), take(cells), from};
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
        {"show", "say"}, {"print", "say"}, {"display", "say"}, {"how many", "count"}, {"how much", "count"}, {"the number of", "count of"}, {"number of", "count of"},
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
/* whether TEXT has WORD as a whole word, in any case */
static bool has_word_in(const char *text, const char *word) {
    size_t n = strlen(word);
    for (const char *s = text; (s = strcasestr(s, word)); s++)
        if ((s == text || !isalnum((unsigned char)s[-1])) && !isalnum((unsigned char)s[n])) return true;
    return false;
}
/* the steps of one clause, its first word tried later too: `round the price` as `the price round` */
static List clause_steps(const char *text, List shapes, const char *from) {
    double best = -1e9;
    List chosen = {0};
    for (int moved = 0; moved <= 6; moved++) {
        Clause c = clause_of(text, shapes, from);
        int first = 0;
        while (first < c.length && stop_token(&c.tokens[first])) first++; /* `then`, `the`: no word to move */
        if (moved && (first + moved >= c.length || c.tokens[first].kind != WORD)) break;
        Token word = c.tokens[first];
        for (int t = first; t < first + moved; t++) c.tokens[t] = c.tokens[t + 1];
        c.tokens[first + moved] = word;
        double total;
        List steps = steps_of(&c, &total);
        if (moved) total -= 0.3;
        bool taken_as_value = false; /* a word moved later is a word of the phrase, not what fills a place: `lines of file read` */
        for (size_t i = 0; moved && i < steps.length && !taken_as_value; i++) {
            const Fit *fit = steps.at[i];
            if (!fit->shape) continue;
            taken_as_value = has_word_in(fit->text, word.text) && !has_word_in(phrase_text(fit->shape->word, fit->shape->k), word.text);
        }
        if (taken_as_value) continue;
        if (total > best) best = total, chosen = steps;
    }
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
static List lines_for(Program *program, const Line *asking, const char *text) {
    List shapes = shapes_for(program, asking), out = {0}, clauses = clauses_of(text);
    const char *from = asking->source ? asking->source->path : program->top->path;
    for (size_t i = 0; i < clauses.length; i++) {
        const char *clause = plainly(clauses.at[i]), *s = clause;
        while (isspace((unsigned char)*s)) s++;
        const char *comma = strchr(s, ',');
        if (!strncasecmp(s, "if ", 3) && comma) {
            List question = clause_steps(copy(s + 3, comma - s - 3), shapes, from), then = clause_steps(comma + 1, shapes, from);
            if (question.length == 1 && then.length) {
                Fit *asked = take(sizeof *asked);
                *asked = *(Fit *)question.at[0];
                asked->text = form("%s?", asked->text);
                push(&out, asked);
                for (size_t t = 0; t < then.length; t++) push(&out, indented(then.at[t]));
                continue;
            }
        }
        List steps = clause_steps(clause, shapes, from);
        for (size_t t = 0; t < steps.length; t++) push(&out, steps.at[t]);
    }
    return out;
}
/* the best whole lines for a line that does not read, as phrases would say it: at most MOST */
List rewrites_of(Program *program, const Line *line, size_t most) {
    List shapes = shapes_for(program, line), found = {0};
    const char *plain = plainly(line->text); /* `a comma` is `", "` */
    Clause c = clause_of(plain, shapes, line->file);
    if (!c.length) return found;
    List all = {0};
    for (size_t i = 0; i < shapes.length; i++) {
        const Shape *shape = shapes.at[i];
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
        Text uses = {0};
        for (size_t u = 0; u < fit->uses.length; u++) add(&uses, "%s%s", u ? ", " : "", (char *)fit->uses.at[u]);
        *rewrite = (Rewrite){fit->text, uses.length ? uses.at : ""};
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
/* a phrase as a JSON object: where it is, the `use` it needs (null when the file has it), what it does,
 * its examples and the kinds its versions take and give */
static void json_hit(Text *out, const Hit *hit, const char *from) {
    add(out, "{\"phrase\": "), json_text(out, hit->phrase);
    add(out, ", \"file\": "), json_text(out, real(hit->path));
    add(out, ", \"line\": %d, \"use\": ", hit->number);
    if (hit->in_scope) add(out, "null");
    else json_text(out, form("use %s", use_name(from, hit->path)));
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
void find_words(Program *program, const char *text, bool json) {
    List all = words_of(text, NULL);
    if (!all.length) fail(NULL, "find needs words to look for: def-phrase find \"add to a list\"");
    Line asking = {0};
    asking.source = program->top;
    asking.file = program->top->path;
    List lines = lines_for(program, &asking, text), parts = parts_of(text);
    if (!parts.length) push(&parts, (void *)text);
    /* each part's phrases: those that have half its words, or one when it has one or two. A word of a
     * long request alone (`split` of `split between people`) is too little to go by */
    List found = {0}, shown = {0}, labels = {0};
    for (size_t p = 0; p < parts.length; p++) {
        List query = wanted_words(parts.at[p]);
        if (!query.length && parts.length == 1) query = all;
        if (!query.length) continue;
        int need = query.length <= 2 ? 1 : (int)(query.length + 1) / 2;
        List hits = best(program, &asking, &query, false, 40), chosen = {0};
        for (size_t i = 0; i < hits.length; i++) { /* a phrase that starts with the part's first word says what it does: `ask for NAME` */
            Hit *hit = hits.at[i];
            List places = {0}, words = words_of(hit->phrase, &places);
            const char *first = hit->phrase;
            while (*first == ' ') first++;
            if (words.length && isupper((unsigned char)*first) == 0 && likeness(query.at[0], words.at[0]) >= 0.9) hit->matched++;
        }
        size_t most = parts.length == 1 ? 8 : 3;
        for (size_t i = 0; i < hits.length && chosen.length < most; i++) {
            Hit *hit = hits.at[i];
            if ((hit->matched < need && hit->covered < (int)query.length) || has(&shown, hit->phrase)) continue; /* its own words, or all of them somewhere */
            push(&chosen, hit), push(&shown, (void *)hit->phrase);
        }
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
            Text uses = {0};
            for (size_t u = 0; u < fit->uses.length; u++) add(&uses, "%s%s", u ? ", " : "", (char *)fit->uses.at[u]);
            add(&out, "    %-40s %s\n", fit->text, uses.length ? uses.at : "");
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

const char *suggest(Program *program, const Line *line) {
    List query = {0}, all = words_of(line->text, NULL);
    Line asking = *line;
    for (size_t i = 0; i < all.length; i++) {
        bool known = is_stop(all.at[i]);
        for (size_t w = 0; w < program->words.length && !known; w++) {
            const Word *word = program->words.at[w];
            if (!sees(&asking, word)) continue;
            for (size_t k = 0; k < word->patterns.length && !known; k++) {
                List places = {0}, words = words_of(phrase_text(word, k), &places);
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

/* `def-phrase index`: every phrase of every library, a line each, grouped by the `use` that brings it */
void index_words(Program *program) {
    Program *all = load_all();
    const char *from = program->top->path, *group = NULL;
    Text out = {0};
    add(&out, "# Phrases\n\nEvery phrase the libraries give, by the `use` line that brings it. A place in capitals\n(`ITEM`) takes a value; `e.g.` shows a phrase at work and what it gives.\n");
    for (size_t i = 0; i < all->words.length; i++) {
        const Word *word = all->words.at[i];
        for (size_t k = 0; k < word->patterns.length; k++) {
            const Line *header = word->headers.at[k];
            const char *use = form("use %s", use_name(from, header->source->path));
            if (!group || strcmp(group, use)) add(&out, "\n## `%s`\n\n", use);
            group = use;
            List comment = about(word, k);
            size_t example = comment.length;
            for (size_t c = 0; c < comment.length; c++)
                if (!strncmp(comment.at[c], "Example:", 8)) { example = c; break; }
            add(&out, "- `%s`", phrase_text(word, k));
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
            add(&out, "\n");
        }
    }
    fputs(out.at, stdout);
}
