/* ---- Reading a part of a line: every grouping of it is listed, and the one that fits is kept.
 * A grouping fits when each place gets what it takes and the words keep their shape:
 *  - a truth goes where a question is asked or to a step, unless it is one word or in brackets;
 *  - a choice (`if ... otherwise`) takes whole sides, and `both`, `either` and `not` whole questions;
 *  - a sign (`+ - * /`, a def over one of them, or a comparison) joins whole phrases: `* /` before `+ -`, from the left;
 *    a phrase `A is ... B` compares whole phrases too: `a / b is more than 25`;
 *  - a phrase that starts with a word takes all that follows it; one with places at both ends
 *    reads from the left;
 *  - a comma closes all that came before it, as far as it can;
 *  - a number known while compiling is under the limit of its place (`REST is less than 100`).
 * One grouping left is the reading; two are an error that shows both. */

/* the shape of the words: see the top of this part */
static bool shaped(Reading *r, const Word *word, const Tokens *pattern, Alt **args, char role) {
    int first = -1, last = -1, n;
    if (open_place(pattern->at[0], &n)) first = n;
    if (open_place(pattern->at[pattern->length - 1], &n)) last = n;
    bool phrase = role == 'p' || role == 'q';
    char sign = sign_of(r->program, word);
    const Token *end = &pattern->at[pattern->length - 1];
    bool after = pattern->length == 2 && first >= 0 && (end->kind == SIGN || (end->kind == MARK && strcmp(end->text, "."))); /* `x²`, `n!` */
    for (int i = 0; i < word->takes; i++) {
        const Alt *a = args[i];
        if (after && i == first && a && a->word && !a->paren && a->open_right) return false; /* it takes the value next to it: `"area: " x²` */
        if (a && a->each && !a->paren && (sign || (role == 'p' && (a->bare || !takes_many(word, i))))) return false; /* `each` reaches past what takes one */
        if (!a || a->paren || !a->word) continue;
        if (a->role == 'c' && !(word->ends || (decides_place(word) >= 0 && !word->ends && i == last) || role == 'o' || role == 'l')) return false;
        if (a->role == 'l' && (phrase || role == 's')) return false;
        if (role == 'p' && a->role == 's' && (i == first || i == last)) return false;
        if ((sign || role == 'p') && a->role == 'q' && says_is(a->word)) return false;
        if (sign && ((sign == '*' && i == 0 && a->sign == '+') || (i == 1 && a->sign && (sign == '*' || a->sign == '+')))) return false;
        /* where one of the two has a limit, the limit says how far a phrase reaches */
        int inner = -1, outer = i;
        const Tokens *in = a->word->patterns.at[0];
        if (!is_slot(in->at[i == first ? in->length - 1 : 0].text, &inner)) inner = -1;
        if (limit_at(r->program, word, outer) || (inner >= 0 && limit_at(r->program, a->word, inner))) continue;
        if (!ends_near && phrase && i == first && a->role == 'p' && a->open_right && !a->open_left) return false;
        if (phrase && first >= 0 && last >= 0 && first != last && i == last && (a->role == 'p' || a->role == 'q') && a->open_left && a->open_right) return false;
    }
    return true;
}

/* every way pattern[p..] covers tokens[t..to): where each place is; `group` ends a first place that a comma closed */
typedef struct { int from[8], to[8]; bool special[8]; int split, said_once; } Places; /* said_once: how many places are left to the word before them */
/* The place at P of PATTERN may be left to the word before it when both have the same name: of `a bet with odds ODDS and
 * chips CHIPS`, a sentence may say `with odds and chips`, and ODDS is `odds`. */
static bool named_before(const Word *word, const Tokens *pattern, int p) {
    int n, next;
    if (p < 1 || pattern->at[p].kind != WORD || !is_slot(pattern->at[p].text, &n) || is_slot(pattern->at[p - 1].text, &next)) return false;
    if (p + 1 < pattern->length && is_slot(pattern->at[p + 1].text, &next)) return false; /* nothing would tell the next place from it */
    return n != word->naming - 1 && !(word->written & 1u << n) && !word->sign[n] && word->names[n] && !strcasecmp(pattern->at[p - 1].text, word->names[n]);
}
/* How place I of what NODE says is written: 1 when the word before it stands for it, `with bet`, 2 when the same is said twice, `with bet bet` */
static int times_said(const Word *word, Tokens tokens, const Node *node, int i) {
    const Node *value = node->at[i];
    if (!word || !value || value->what != VARIABLE || value->to != value->from + 1 || value->from < 1 || value->to > tokens.length) return 0;
    const char *said = tokens.at[value->from].text, *before = tokens.at[value->from - 1].text;
    for (size_t k = 0; k < word->patterns.length; k++) {
        const Tokens *pattern = word->patterns.at[k];
        for (int p = 1, n; p < pattern->length; p++)
            if (named_before(word, pattern, p) && is_slot(pattern->at[p].text, &n) && n == i && !strcmp(pattern->at[p - 1].text, said))
                return !strcmp(before, said) ? 2 : strcmp(before, "(") ? 1 : 0;
    }
    return 0;
}
static void places_of(Reading *r, Word *word, const Tokens *pattern, int p, int t, int to, int group, Places *s, List *found) {
    if (++r->steps > 4000000) fail(r->line, "the sentence is too tangled to read: say a part of it by a name, `..., where part is ...`");
    if (p == pattern->length) {
        if (t == to) { Places *copy = take(sizeof *copy); *copy = *s; push(found, copy); }
        return;
    }
    int n;
    if (named_before(word, pattern, p) && t > 0 && variable_of(r, r->tokens.at[t - 1].text) >= 0) {
        is_slot(pattern->at[p].text, &n);
        s->from[n] = t - 1, s->to[n] = t, s->special[n] = false;
        s->said_once++;
        places_of(r, word, pattern, p + 1, t, to, -1, s, found);
        s->said_once--;
    }
    if (t >= to) return;
    Token wanted = pattern->at[p], here = r->tokens.at[t];
    if (!is_slot(wanted.text, &n)) {
        if (!is(here, wanted.text)) return;
        if (pattern->length == 3 && p == 1 && wanted.kind == MARK && symbol(word) && !spaced_symbol(r, t)) return;
        int split = s->split;
        if (split < 0) s->split = t;
        places_of(r, word, pattern, p + 1, t + 1, to, -1, s, found);
        s->split = split;
        return;
    }
    if (p == 0 && group >= 0) { /* NAME, ...: the place before the comma */
        s->from[n] = t, s->to[n] = group, s->special[n] = false;
        places_of(r, word, pattern, p + 1, group + 1, to, -1, s, found);
        return;
    }
    if (n == word->naming - 1) {
        int end;
        const char *name = one_word(r->line, r->tokens, t, to, &end);
        if (!name || variable_of(r, name) < 0) return;
        s->from[n] = t, s->to[n] = end, s->special[n] = true;
        places_of(r, word, pattern, p + 1, end, to, -1, s, found);
        return;
    }
    bool one = (word->written & 1u << n) || wanted.kind == STRING || wanted.kind == SIGN;
    if (one) {
        int end = t + 1;
        if (wanted.kind == WORD && (here.kind == WORD || here.kind == SIGN)) end = spelled_to(&r->tokens, t, to);
        else if (here.kind != wanted.kind || (wanted.kind == SIGN && strcmp(here.text, word->sign[n]))) return;
        s->from[n] = t, s->to[n] = end, s->special[n] = wanted.kind != STRING;
        int split = s->split;
        if (wanted.kind == STRING && split < 0) s->split = t;
        places_of(r, word, pattern, p + 1, end, to, -1, s, found);
        s->split = split;
        return;
    }
    s->special[n] = false;
    if (p + 1 == pattern->length) {
        if (balanced(r, t, to)) s->from[n] = t, s->to[n] = to, places_of(r, word, pattern, p + 1, to, to, -1, s, found);
        return;
    }
    int next;
    const Token *then = &pattern->at[p + 1]; /* a word of the phrase's own: the place ends where the line has it */
    bool own = !is_slot(then->text, &next);
    for (int k = t + 1, depth = 0; k < to; k++) {
        if ((depth += step(r->tokens.at[k - 1])) < 0) return; /* past the bracket the place is in */
        if (depth || (own && !is(r->tokens.at[k], then->text))) continue;
        s->from[n] = t, s->to[n] = k;
        places_of(r, word, pattern, p + 1, k, to, -1, s, found);
    }
}
/* What a sign that is a place says in a line: with `ⁿ is N`, `ⁿ` is the place N of the def the line is in, or
 * else the name `n`; NULL when neither is set. */
static const char *named_by_sign(Reading *r, const char *name) {
    each(Brought, own, &r->own) if (!strcasecmp(own->name, name)) return own->thing;
    if (variable_of(r, name) >= 0) return name;
    char *small = (char *)copy(name, strlen(name));
    for (char *c = small; *c; c++) *c = (char)tolower((unsigned char)*c);
    return variable_of(r, small) >= 0 ? small : NULL;
}
static Alt *simple_alt(Reading *r, int from, int to, What what, Kinds gives) {
    Alt *alt = take(sizeof *alt);
    alt->what = what, alt->from = from, alt->to = to, alt->split = -1, alt->gives = gives;
    alt->text = r->tokens.at[from].text;
    alt->canon = alt->pretty = span_text(r, from, to);
    return alt;
}
/* whether WORD is a question about the line before it, `STEP it did not work`: its one place, first in
 * its phrase, is worked out later, and it gives a truth. No line says it with that place in it. */
static bool asks_before(const Word *word) {
    if (word->does != CCODE || word->takes != 1 || later_places(word) != 1 || block_places(word) || word->ends) return false;
    for (size_t v = 0; v < word->versions.length; v++) {
        const Version *version = word->versions.at[v];
        if (!version->gives || strcmp(version->gives, "bool") || strcmp(version->given[0], "nothing")) return false; /* a step, and a yes or no */
    }
    return true;
}
/* whether WORD does the line before it again and again, `STEP until QUESTION BODY`: a step worked out
 * later, first in its phrase, then a question about what that line names, then the lines under it */
static bool repeats_before(const Word *word) {
    int n;
    const Tokens *pattern = word->patterns.length ? word->patterns.at[0] : NULL;
    if (word->does != CCODE || word->takes != 3 || later_places(word) != 7 || block_places(word) != 4 || !pattern || pattern->length < 4) return false;
    return is_slot(pattern->at[0].text, &n) && !n && is_slot(pattern->at[pattern->length - 2].text, &n) && n == 1 && is_slot(pattern->at[pattern->length - 1].text, &n) && n == 2;
}
/* the words that make a list of one for each, `MADE of each ITEM in ITEMS`: a line says them with `each` (one_for_each) */
static bool reads_each(const Word *word) {
    const Tokens *p = word->patterns.length ? word->patterns.at[0] : NULL;
    return p && p->length > 3 && is(p->at[1], "of") && is(p->at[2], "each") && word->does == CCODE;
}
/* What a line asks of every word there is, kept for each: the letters its phrases have, `asks_before`, `repeats_before` and `owns_name`. */
typedef struct { size_t phrases, versions; unsigned long long *own; bool asks, repeats, owns; } Met;
static struct {
    const Program *of;
    List words;              /* of Met */
    size_t settled;          /* the words before this one are read, and stay as they are */
    List asking, repeating;  /* of Word: those of them that speak of the line before */
    List owning;             /* and those with a name of their own */
} met;
static void meet(const Program *program) { if (met.of != program) memset(&met, 0, sizeof met), met.of = program; }
/* a bit for a word as written: a text without the bit has not the word */
static unsigned long long bit_of(const char *text) {
    unsigned hash = 0;
    for (; *text; text++) hash = hash * 31 + (unsigned char)*text;
    return 1ull << ((hash ^ hash >> 6 ^ hash >> 12) & 63);
}
static const Met *met_word(const Program *program, size_t number) {
    meet(program);
    while (met.words.length <= number) push(&met.words, take(sizeof(Met)));
    Met *known = met.words.at[number];
    const Word *word = program->words.at[number];
    if (known->own && known->phrases == word->patterns.length && known->versions == word->versions.length) return known;
    known->phrases = word->patterns.length, known->versions = word->versions.length;
    known->asks = asks_before(word), known->repeats = repeats_before(word), known->owns = has_fact(word, "own name");
    known->own = take(known->phrases * sizeof *known->own);
    for (size_t k = 0; k < known->phrases; k++) {
        const Tokens *pattern = word->patterns.at[k];
        for (int p = 0, n; p < pattern->length; p++) if (!is_slot(pattern->at[p].text, &n)) known->own[k] |= bit_of(pattern->at[p].text);
    }
    return known;
}
typedef enum { ASKS, REPEATS, OWNS } Speaks;
static bool speaks(const Met *known, Speaks how) { return how == ASKS ? known->asks : how == REPEATS ? known->repeats : known->owns; }
/* the words that ask about the line before, or do it again, or have a name of their own: a line has few of them to try */
static List speaking(const Program *program, Speaks how) {
    const List *words = &program->words;
    meet(program);
    for (; met.settled < words->length && !((Word *)words->at[met.settled])->unwritten; met.settled++) {
        const Met *known = met_word(program, met.settled);
        if (known->asks) push(&met.asking, words->at[met.settled]);
        if (known->repeats) push(&met.repeating, words->at[met.settled]);
        if (known->owns) push(&met.owning, words->at[met.settled]);
    }
    const List *kept = how == ASKS ? &met.asking : how == REPEATS ? &met.repeating : &met.owning;
    if (met.settled == words->length) return *kept;
    List all = {0};
    each(Word, word, kept) push(&all, word);
    for (size_t w = met.settled; w < words->length; w++) if (speaks(met_word(program, w), how)) push(&all, words->at[w]);
    return all;
}
/* a phrase of WORD as a line says it: `it did not work?`, without the place that is the line before */
static const char *said_phrase(const Word *word, size_t k) {
    const char *phrase = phrase_text(word, k);
    if (asks_before(word)) return form("%s?", strchr(phrase, ' ') + 1);
    if (repeats_before(word)) { /* `STEP until QUESTION BODY`: `until it QUESTION BODY` */
        const char *said = strchr(phrase, ' ') + 1, *question = strrchr(said, ' ');
        while (question > said && question[-1] != ' ') question--;
        return form("%.*sit %s", (int)(question - said), said, question);
    }
    const char *of = reads_each(word) ? strstr(phrase, " of each ") : NULL; /* `MADE each ITEM in ITEMS` */
    return of ? form("%.*s%s", (int)(of - phrase), phrase, of + 3) : phrase;
}
/* two things have a part of the same name, `the odds of RESULT` and `the odds of HORSE`: one word reads both */
static bool said_before(const Reading *r, size_t number) {
    const List *words = &r->program->words;
    if (!is_part(words->at[number])) return false;
    for (size_t i = 0; i < number; i++)
        if (is_part(words->at[i]) && sees(r->line, words->at[i]) && same_shape(words->at[i], words->at[number])) return true;
    return false;
}
/* A word of one question may say how it is said inside that question, `not` in `A is not known`: facts `within`,
 * each `SAID → OTHER` (the flag of that name). SAID is a word of the question's phrase, and OTHER the words a line
 * has in its place. Capitals in SAID stand for the rest of a word right after a place: with `VERBs → does not VERB`,
 * `TEXT contains PART` is said `TEXT does not contain PART`. */
#define ARROW " → "
typedef struct { Word *word; const char *said; Tokens other; } Within;
/* whether the line has each word of OTHER that is no part of a place: most lines say nothing so */
static bool may_say(const Reading *r, const Within *within) {
    size_t place = capitals(within->said);
    for (int o = 0; o < within->other.length; o++) {
        const char *text = within->other.at[o].text;
        if (place && capitals(text) == place && !strncmp(text, within->said, place)) continue;
        bool has = false;
        for (int t = 0; t < r->tokens.length && !has; t++) has = is(r->tokens.at[t], text);
        if (!has) return false;
    }
    return true;
}
/* those the line sees, and may say */
static List withins(const Reading *r) {
    List found = {0};
    for (size_t i = 0; i < r->program->words.length; i++) {
        Word *word = r->program->words.at[i];
        if (!word->facts.length || word->takes != 1 || !sees(r->line, word)) continue;
        for (size_t f = 0; f < word->facts.length; f++) {
            const FactKept *fact = word->facts.at[f];
            const char *arrow = strcmp(fact->name, "within") ? NULL : strstr(fact->value, ARROW);
            if (!arrow) continue;
            Within *within = take(sizeof *within);
            *within = (Within){word, copy(fact->value, arrow - fact->value), tokens_of(fact->line, arrow + strlen(ARROW))};
            if (may_say(r, within)) push(&found, within);
        }
    }
    return found;
}
/* the letters of TEXT that are its place, the capitals it starts with; 0 when it has none */
static size_t capitals(const char *text) {
    size_t length = 0;
    while (isupper((unsigned char)text[length])) length++;
    return length;
}
/* The phrase PATTERN of a question with OTHER for SAID, as tokens[from..to) have it, or NULL when they do not. */
static const Tokens *said_within(const Reading *r, const Within *within, const Tokens *pattern, int from, int to) {
    const Tokens *other = &within->other;
    size_t place = capitals(within->said);
    const char *ending = within->said + place;
    int n;
    for (int p = 1; p < pattern->length; p++) {
        const Token *token = &pattern->at[p];
        if (token->kind != WORD || is_slot(token->text, &n)) continue;
        size_t stem = strlen(token->text), end = strlen(ending);
        if (place ? token[-1].kind == STRING || !is_slot(token[-1].text, &n) || stem <= end || strcmp(token->text + stem - end, ending) : strcmp(token->text, within->said) != 0) continue;
        const char **said = take(other->length * sizeof *said);
        for (int o = 0; o < other->length; o++) {
            const char *text = other->at[o].text;
            said[o] = place && capitals(text) == place && !strncmp(text, within->said, place) ? form("%.*s%s", (int)(stem - end), token->text, text + place) : text;
        }
        /* the phrase may say it so already: `A is not B` */
        bool already = p + other->length <= pattern->length;
        for (int o = 0; o < other->length && already; o++) already = !strcmp(pattern->at[p + o].text, said[o]);
        for (int t = from + 1; t + other->length <= to && !already; t++) {
            bool here = true;
            for (int o = 0; o < other->length && here; o++) here = is(r->tokens.at[t + o], said[o]);
            if (!here) continue;
            Tokens *made = take(sizeof *made);
            int more = other->length - 1;
            made->at = take((pattern->length + more) * sizeof(Token)), made->length = pattern->length + more;
            for (int k = 0; k < p; k++) made->at[k] = pattern->at[k];
            for (int o = 0; o < other->length; o++) made->at[p + o] = r->tokens.at[t + o];
            for (int k = p + 1; k < pattern->length; k++) made->at[k + more] = pattern->at[k];
            return made;
        }
        if (!place) return NULL;
    }
    return NULL;
}
/* a place that is changed is given a name: `x²` is no phrase there */
static List *names_only(List *all) {
    List *kept = take(sizeof *kept);
    for (size_t i = 0; i < all->length; i++)
        if (!((Alt *)all->at[i])->says) push(kept, all->at[i]);
    return kept;
}
/* Whether the line has the words of PATTERN that are its own, all but MISSED of them. */
static bool has_words(const Reading *r, const Tokens *pattern, int missed) {
    for (int p = 0, n; p < pattern->length; p++) {
        if (is_slot(pattern->at[p].text, &n)) continue;
        bool has = false;
        for (int t = 0; t < r->tokens.length && !has; t++) has = is(r->tokens.at[t], pattern->at[p].text);
        if (!has && --missed < 0) return false;
    }
    return true;
}
/* The words a line may say: those it sees that have a phrase whose own words are all in it. A line says few of
 * the words there are, and each part of it is read by these alone. */
typedef struct { Word *word; size_t number; int naming; } Sayable; /* naming: as the line's file sees it */
static void look(Reading *r) {
    r->withins = withins(r), r->sayable = (List){0}, r->looked = true;
    int missed = r->withins.length > 0; /* a word inside a question is said for one of the question's own */
    const List *words = &r->program->words;
    unsigned long long said = 0;
    for (int t = 0; t < r->tokens.length; t++) said |= bit_of(r->tokens.at[t].text);
    for (size_t i = 0; i < words->length; i++) {
        Word *word = words->at[i];
        const Met *known = met_word(r->program, i);
        bool may = false;
        for (size_t k = 0; k < known->phrases && !may; k++) {
            unsigned long long lacks = known->own[k] & ~said;
            if (!lacks || (missed && !(lacks & (lacks - 1)))) may = has_words(r, word->patterns.at[k], missed); /* a bit it lacks is a word or more */
        }
        if (!may || !sees(r->line, word) || known->asks || known->repeats || known->owns || said_before(r, i) || reads_each(word)) continue;
        const char *clash;
        Sayable *sayable = take(sizeof *sayable);
        *sayable = (Sayable){word, i, as_seen(r->line->source, word, &clash).naming};
        push(&r->sayable, sayable);
    }
}
/* A phrase as a part of the line may say it: one of its word's phrases, or one said inside a question. */
typedef struct {
    Reading *r;
    Word *word, shape;    /* shape: the word, with its name's place as the line's file has it */
    const Within *within;
    Tokens pattern;
    int from, to, group;  /* the part of the line; group: where a comma closed what the phrase starts with, or -1 */
    unsigned under;       /* the places that are lines, not tokens */
} Saying;

/* each block in the middle is where a line ends; the last, if it is one, is the lines below */
static Tokens with_ends_marked(const Tokens *pattern, unsigned blocks, int tail) {
    Tokens marked = {take(pattern->length * sizeof(Token)), 0};
    for (int t = 0, n; t < pattern->length; t++) {
        const Token *token = &pattern->at[t];
        if (token->kind == STRING || !is_slot(token->text, &n) || !(blocks & 1u << n)) marked.at[marked.length++] = *token;
        else if (n != tail) marked.at[marked.length++] = (Token){MARK, "\n", 0, 0};
    }
    return marked;
}
/* the tokens that say the phrase, without the lines under it; false when it is not said so here */
static bool said_here(Saying *say, const Tokens *phrase, bool block) {
    unsigned blocks = block_places(say->word);
    int first, tail = -1; /* tail: a block place that ends the phrase */
    if (!block && blocks) return false; /* its blocks are lines below */
    const Tokens *said = say->within ? said_within(say->r, say->within, phrase, say->from, say->to) : phrase;
    if (!said || !said->length) return false;
    const Token *last = &said->at[said->length - 1];
    if (last->kind == STRING || !is_slot(last->text, &tail) || !(blocks & 1u << tail)) tail = -1;
    say->pattern = *said, say->under = block ? blocks : 0;
    if (block && joined) {
        if (!blocks || (tail >= 0) != (say->r->line->below.length > 0)) return false;
        say->pattern = with_ends_marked(said, blocks, tail);
    } else if (block) {
        if (tail < 0 || blocks != 1u << tail) return false; /* a line's lines below are its last place */
        say->pattern.length--;
    }
    if (!say->pattern.length) return false;
    return say->group < 0 || (say->pattern.at[0].kind != STRING && is_slot(say->pattern.at[0].text, &first));
}

static List *only(Alt *alt) {
    List *one = take(sizeof *one);
    push(one, alt);
    return one;
}
static List *in_brackets(const List *inner) {
    List *all = take(sizeof *all);
    each(Alt, alt, inner) {
        Alt *closed = take(sizeof *closed);
        *closed = *alt, closed->paren = true, closed->pretty = form("(%s)", alt->pretty);
        push(all, closed);
    }
    return all;
}
/* the name at a place, or a word taken as written */
static Alt *as_written_at(const Saying *say, const Places *at, int place) {
    Reading *r = say->r;
    int from = at->from[place], to = at->to[place], after;
    bool written = say->word->written & 1u << place;
    Alt *alt = simple_alt(r, from, to, written ? STRING_VALUE : VARIABLE, written ? TEXT : ANY);
    const char *whole = one_word(r->line, r->tokens, from, to, &after);
    if (whole && after == to && (!written || to > from + 1)) alt->text = alt->canon = alt->pretty = whole;
    return alt;
}
/* the groupings of what is at PLACE; none when nothing reads there */
static List *readings_at(const Saying *say, const Places *at, int place) {
    Reading *r = say->r;
    const Word *word = say->word;
    int from = at->from[place], to = at->to[place];
    if (word->around & 1u << place) { /* a place of the word that both are in */
        Alt *alt = simple_alt(r, say->from, say->from, VARIABLE, ANY);
        alt->text = alt->canon = alt->pretty = word->names[place];
        return only(alt);
    }
    if (word->sign[place]) {
        static List none;
        const char *name = named_by_sign(r, word->names[place]);
        if (!name) return &none;
        Alt *alt = simple_alt(r, from, to, VARIABLE, ANY);
        alt->text = name;
        return only(alt);
    }
    if (at->special[place]) return only(as_written_at(say, at, place));
    List *all = readings(r, from, to);
    if (!place && say->group >= 0) all = in_brackets(all); /* closed by the comma: as in brackets */
    return changed_places(word) & 1u << place ? names_only(all) : all;
}

/* The phrase with ARGS in its places: `canon` tells two groupings apart, and `pretty` is for a person. */
static void said_with(const Saying *say, Alt *const *args, bool join, Alt *alt) {
    Text canon = {0}, pretty = {0};
    const char *comma = "";
    add(&canon, join ? "J{" : "w%d{", say->word->number);
    for (int t = 0, place; t < say->pattern.length; t++) {
        const char *own = say->pattern.at[t].text, *between = pretty.length ? " " : "";
        if (!is_slot(own, &place)) { add(&pretty, "%s%s", between, own); continue; }
        const Alt *arg = args[place];
        if (!arg) continue;
        const char *inner = join && arg->join && !arg->paren ? form("%.*s", (int)strlen(arg->canon) - 3, arg->canon + 2) : arg->canon;
        add(&canon, "%s%s", comma, inner), comma = ",";
        add(&pretty, arg->word && !arg->paren ? "%s(%s)" : "%s%s", between, arg->pretty);
    }
    add(&canon, "}");
    alt->canon = canon.at, alt->pretty = pretty.at;
}
/* a place at an end that takes what comes; one that takes a word as written takes nothing past it: `x of item_a of point` */
static bool is_open(const Saying *say, Token end) {
    int place;
    return open_place(end, &place) && !(say->word->written & 1u << place);
}
/* the grouping with ARGS in the places, or NULL when they do not fit the word */
static Alt *grouping(const Saying *say, const Places *at, Alt **args) {
    Reading *r = say->r;
    Word *word = say->word;
    Alt made = {0};
    double number;
    if (!fits(r->program, (Word *)&say->shape, args, at->special, &made)) return NULL;
    if (say->within && (made.step || !(made.gives & BOOL))) return NULL;
    made.role = role_of(word, &made);
    if (!shaped(r, word, &say->pattern, args, made.role)) return NULL;
    if (!limits_off && over_limit(r->program, word, args, &number)) return NULL;
    Alt *alt = take(sizeof *alt);
    *alt = made, alt->what = CALL, alt->word = word, alt->naming = say->shape.naming;
    alt->from = say->from, alt->to = say->to, alt->split = at->split, alt->said_once = at->said_once;
    alt->join = joins(word), alt->sign = sign_of(r->program, word);
    alt->open_left = is_open(say, say->pattern.at[0]), alt->open_right = is_open(say, say->pattern.at[say->pattern.length - 1]);
    memcpy(alt->at, args, sizeof alt->at);
    said_with(say, args, alt->join, alt);
    if (!say->within) return alt;
    Alt *whole = take(sizeof *whole); /* the word of the question, shaped as the question is */
    *whole = *alt, memset(whole->at, 0, sizeof whole->at);
    whole->word = say->within->word, whole->naming = 0, whole->gives = BOOL, whole->at[0] = alt;
    whole->canon = form("w%d{%s}", whole->word->number, alt->canon);
    return whole;
}
/* every grouping of the phrase with its places where AT has them: each choice of what is at one with each of the others */
static void groupings(const Saying *say, const Places *at, List *out) {
    List *all[8] = {0};
    int pick[8] = {0}, places = say->word->takes, turn;
    for (int n = 0; n < places; n++)
        if (!(say->under & 1u << n) && !(all[n] = readings_at(say, at, n))->length) return;
    for (long tried = 0;; tried++) {
        if (tried > 100000) fail(say->r->line, "the sentence is too tangled to read: say a part of it by a name, `..., where part is ...`");
        Alt *args[8] = {0};
        for (int n = 0; n < places; n++) if (all[n]) args[n] = all[n]->at[pick[n]];
        Alt *alt = grouping(say, at, args);
        if (alt) keep(say->r, out, alt);
        for (turn = 0; turn < places && (!all[turn] || ++pick[turn] == (int)all[turn]->length); turn++) pick[turn] = 0;
        if (turn == places) return;
    }
}
/* the groupings of tokens[from..to) by the words of the line (only those with lines below, for `block`) */
static void phrases(Reading *r, int from, int to, bool block, int group, List *out) {
    if (!r->looked) look(r);
    each(Sayable, sayable, &r->sayable) {
        Word *word = sayable->word;
        if (hidden(r, sayable->number, from, to)) continue;
        Saying say = {.r = r, .word = word, .shape = *word, .from = from, .to = to, .group = group};
        say.shape.naming = sayable->naming;
        size_t withins = block || sayable->naming ? 0 : r->withins.length;
        for (size_t w = 0; w <= withins; w++) {
            say.within = w ? r->withins.at[w - 1] : NULL;
            each(Tokens, phrase, &word->patterns) {
                if (!said_here(&say, phrase, block)) continue;
                List found = {0};
                Places start = {.split = -1};
                places_of(r, &say.shape, &say.pattern, 0, from, to, group, &start, &found);
                each(Places, at, &found) groupings(&say, at, out);
            }
        }
    }
}
/* The other meaning of a name with a sign in it, `x²` where `x` is a name too: what the phrases read in it. The
 * choice around it takes one of the two by its file, as it does for two words written alike; without one, both
 * are kept, and a line that can mean either is an error (see `chosen`). NAME is NULL when no such name is set here. */
static void both_meanings(Reading *r, const char *whole, Alt *name, int from, int to, List *out) {
    List found = {0};
    bool sign = false;
    for (const char *c = whole; *c; c++) sign |= (unsigned char)*c >= 0x80;
    if (sign && r->line->source && !r->line->sees_all) {
        Line *line = take(sizeof *line);
        line->taken_apart = whole;
        Reading sub = apart(r, line, whole);
        sub.choice = choice_for(r, from, to);
        if (sub.tokens.length > 1) phrases(&sub, 0, sub.tokens.length, false, -1, &found);
        for (size_t i = 0; i < found.length; i++) {
            Alt *phrase = found.at[i], *alt = simple_alt(r, from, to, CALL, phrase->gives);
            int mine = rank_of(sub.choice, r->line->source), its = rank_of(sub.choice, phrase->word->line->source);
            if (name && mine < its) continue;
            alt->made = built(&sub, phrase), placed(alt->made, from, 0, from, to);
            alt->says = phrase->word, alt->paren = true;
            alt->canon = form("{%s}", phrase->canon), alt->pretty = whole;
            if (name && its < mine) name = NULL;
            else if (name) alt->twin = name, name->twin = alt;
            push(out, alt);
        }
    }
    if (name) push(out, name);
}
/* a literal, a name, NAME[K]..., (...) or [...]: or nothing */
static void simple(Reading *r, int from, int to, List *out) {
    Token *token = &r->tokens.at[from];
    int after;
    const char *whole = one_word(r->line, r->tokens, from, to, &after);
    if (whole && after == to && variable_of(r, whole) >= 0) {
        Alt *name = simple_alt(r, from, to, VARIABLE, ANY);
        name->text = name->canon = name->pretty = whole;
        both_meanings(r, whole, name, from, to, out);
        return;
    }
    if (to - from == 1 && token->kind == WORD) {
        both_meanings(r, token->text, NULL, from, to, out); /* a name of another body of the file */
        if (out->length) return;
    }
    if (to - from == 1) {
        if (token->kind == NUMBER) push(out, simple_alt(r, from, to, strchr(token->text, '.') ? REAL : INTEGER, strchr(token->text, '.') ? FLOAT : INT));
        if (token->kind == STRING) push(out, simple_alt(r, from, to, STRING_VALUE, TEXT));
        if (out->length) return;
    }
    if (to - from >= 4 && is(r->tokens.at[from + 1], "[") && is(r->tokens.at[to - 1], "]")) {
        Node *n = indexed(r, from, to);
        if (n) {
            Alt *alt = simple_alt(r, from, to, CALL, ANY);
            alt->made = n;
            push(out, alt);
            return;
        }
    }
    if (to - from >= 2 && is(*token, "(") && is(r->tokens.at[to - 1], ")") && balanced(r, from + 1, to - 1)) {
        int start = from + 1, end = to - 1; /* a bracket that chooses: only its part is read */
        for (int c = 0; c < r->chosen_count; c++)
            if (r->chosen[c].open == from && to - 1 >= r->chosen[c].end) start = r->chosen[c].start, end = r->chosen[c].end;
        List *inner = readings(r, start, end);
        for (size_t i = 0; i < inner->length; i++) {
            Alt *alt = take(sizeof *alt);
            *alt = *(Alt *)inner->at[i];
            alt->paren = true;
            alt->pretty = form("(%s)", alt->pretty);
            push(out, alt);
        }
        return;
    }
    if (to - from >= 2 && is(*token, "[") && is(r->tokens.at[to - 1], "]") && balanced(r, from + 1, to - 1)) {
        Alt *list = simple_alt(r, from, to, LIST_VALUE, LIST);
        Text canon = {0}, pretty = {0};
        add(&canon, "["), add(&pretty, "[");
        for (int start = from + 1, at = start, depth = 0; to - from > 2 && at < to; at++) {
            depth += step(r->tokens.at[at]);
            if (at < to - 1 && (depth || !is(r->tokens.at[at], ","))) continue;
            Node *item = at > start ? value_from(r, start, at) : NULL; /* each item is read alone */
            if (!item) return;
            Alt *one = simple_alt(r, start, at, CALL, ANY);
            one->made = item;
            push(&list->items, one);
            add(&canon, "%s%s", start > from + 1 ? "," : "", span_text(r, start, at));
            add(&pretty, "%s%s", start > from + 1 ? ", " : "", span_text(r, start, at));
            start = at + 1;
        }
        add(&canon, "]"), add(&pretty, "]");
        list->canon = canon.at, list->pretty = pretty.at;
        push(out, list);
    }
}
static List *readings(Reading *r, int from, int to) {
    size_t key = (size_t)from * (r->tokens.length + 1) + to;
    if (r->done[key]) return r->memo[key];
    r->done[key] = 1;
    List *out = r->memo[key] = take(sizeof(List));
    if (from >= to) return out;
    simple(r, from, to, out);
    if (out->length) return out;
    /* a comma closes all that came before it, as far as it can: the last one at the top of this part */
    int comma = -1;
    for (int i = from, depth = 0; i < to; i++) {
        depth += step(r->tokens.at[i]);
        if (!depth && is(r->tokens.at[i], ",")) comma = i;
    }
    if (comma > from) phrases(r, from, to, false, comma, out);
    if (!out->length) phrases(r, from, to, false, -1, out);
    one_for_each(r, from, to, out);
    if (comma <= from || !out->length) with_own_name(r, from, to, out);
    return out;
}
static Node *built(Reading *r, Alt *alt) {
    if (alt->made) {
        if (!alt->made->to) alt->made->from = alt->from, alt->made->to = alt->to;
        return alt->made;
    }
    Node *n;
    if (!alt->word) {
        if (alt->what == LIST_VALUE) {
            n = node(LIST_VALUE, NULL, alt->items.length);
            for (size_t i = 0; i < alt->items.length; i++) n->at[i] = built(r, alt->items.at[i]);
        } else {
            n = node(alt->what, alt->text, 0);
            if (alt->what == VARIABLE) {
                n->variable = variable_of(r, alt->text);
                if (n->variable >= 0) n->text = name_written(r->scope, n->variable);
            }
        }
    } else {
        n = node(alt->what, NULL, alt->word->takes);
        for (int i = 0; i < alt->word->takes; i++) n->at[i] = alt->at[i] ? built(r, alt->at[i]) : NULL;
        const char *clash;
        as_seen(r->line->source, alt->word, &clash);
        if (clash) fail(r->line, "%s change a word of this line differently (%s:%d): change it in this file to choose", clash, strrchr(alt->word->line->file, '/') ? strrchr(alt->word->line->file, '/') + 1 : alt->word->line->file, alt->word->line->number);
        n->word = alt->word->written ? made_for(r, alt->word, n->at) : alt->word;
        n->naming = alt->naming;
    }
    n->from = alt->from, n->to = alt->to;
    return n->naming && has_fact(n->word, "slope tried") ? with_slope(r, n) : n;
}
/* the first words where two readings of the same grouping differ */
static bool unlike(Alt **a, Alt **b) {
    if ((*a)->word != (*b)->word) return true;
    if (!(*a)->word) return false;
    for (int i = 0; i < (*a)->word->takes; i++) {
        Alt *x = (*a)->at[i], *y = (*b)->at[i];
        if (x && y && unlike(&x, &y)) { *a = x, *b = y; return true; }
    }
    return false;
}
/* whether two words have the same first phrase, but for what they call their places */
static bool same_shape(const Word *a, const Word *b) {
    const Tokens *x = a->patterns.at[0], *y = b->patterns.at[0];
    if (x->length != y->length) return false;
    for (int t = 0, n, m; t < x->length; t++) {
        bool slot = is_slot(x->at[t].text, &n);
        if (slot != is_slot(y->at[t].text, &m) || (slot ? n != m : strcmp(x->at[t].text, y->at[t].text) != 0)) return false;
    }
    return true;
}
