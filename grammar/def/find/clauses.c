/* The lines that say a clause: phrases one after another, with the words between them left out. */
static Clause clause_of(const char *text, const char *from) {
    const Line line = {.text = text};
    Tokens tokens = tokens_of(&line, text);
    if (tokens.length > LONGEST_CLAUSE) tokens.length = LONGEST_CLAUSE; /* the rest is too far to say how it groups */
    const size_t cells = (size_t)(tokens.length + 1) * (tokens.length + 1);
    bool *little = take((size_t)tokens.length * sizeof *little);
    double **likes = take((size_t)tokens.length * sizeof *likes);
    for (int t = 0; t < tokens.length; t++) little[t] = stop_token(&tokens.at[t]), likes[t] = likes_of(&tokens.at[t]);
    return (Clause){.tokens = tokens.at, .little = little, .likes = likes, .length = tokens.length, .shapes = shape_candidates(&tokens), .from = from,
                    .best = take(cells * sizeof(Fit *)), .written = take(cells * sizeof(Fit *)), .done = take(cells)};
}
/* what says a clause, its words that nothing says, and how well */
typedef struct { List lines, left; double score; } Said;
static Said said_by(Clause *c) {
    typedef struct { double score; int next; Fit *fit; } Way; /* the best from each word on */
    Way *ways = take((size_t)(c->length + 1) * sizeof *ways);
    for (int i = c->length - 1; i >= 0; i--) {
        const bool little = c->little[i] || is_mark(&c->tokens[i]);
        ways[i] = (Way){ways[i + 1].score - (little ? 0 : 0.3), i + 1, NULL}; /* this word left out */
        for (int j = i + 1; j <= c->length; j++) {
            Fit *fit = best_phrase(c, i, j);
            if (fit && fit->score >= 0.7 && fit->score + ways[j].score > ways[i].score) ways[i] = (Way){fit->score + ways[j].score, j, fit};
        }
    }
    Said said = {.score = ways[0].score};
    for (int i = 0; i < c->length; i = ways[i].next)
        if (ways[i].fit) push(&said.lines, ways[i].fit);
        else if (!c->little[i] && !is_mark(&c->tokens[i])) push(&said.left, (void *)c->tokens[i].text);
    return said;
}
/* C with its first word that says something MOVED later; false when it cannot be, and WORD is that word */
static bool move_first(Clause *c, int moved, const char **word) {
    int first = 0;
    while (first < c->length && c->little[first]) first++; /* `then`, `the`: no word to move */
    if (first + moved >= c->length || c->tokens[first].kind != WORD) return false;
    const Token token = c->tokens[first];
    memmove(&c->tokens[first], &c->tokens[first + 1], (size_t)moved * sizeof token);
    c->tokens[first + moved] = token;
    memmove(&c->little[first], &c->little[first + 1], (size_t)moved * sizeof *c->little);
    c->little[first + moved] = false;
    double *likes = c->likes[first];
    memmove(&c->likes[first], &c->likes[first + 1], (size_t)moved * sizeof *c->likes);
    c->likes[first + moved] = likes;
    *word = token.text;
    return true;
}
/* whether WORD, moved later, fills a place of a line: it is to be a word of the phrase, `lines of file read` */
static bool fills_a_place(const List *lines, const char *word) {
    each(const Fit, fit, lines)
        if (fit->shape && has_word_in(fit->text, word) && !has_word_in(phrase_text(fit->shape->word, fit->shape->k), word)) return true;
    return false;
}
/* what says a clause, its first word tried later too: `round the price` as `the price round` */
static Said clause_said(const char *text, const char *from) {
    Said best = {.score = -1e9};
    for (int moved = 0; moved <= 6; moved++) {
        Clause c = clause_of(text, from);
        const char *word;
        if (moved && !move_first(&c, moved, &word)) break;
        Said said = said_by(&c);
        if (moved) said.score -= 0.3;
        if (said.score > best.score && !(moved && fills_a_place(&said.lines, word))) best = said;
    }
    return best;
}

static void push_indented(List *lines, const List *more, int by) {
    each(const Fit, fit, more) push(lines, fit_like(fit, form("%*s%s", 4 * by, "", fit->text)));
}
/* CLAUSE, `until it equals zero` and what comes after a comma, as a line and the lines under it; none when it is not so */
static List until_lines(const char *clause, const char *from) {
    if (!opens(clause, "until it ")) return (List){0};
    const char *question = clause + strlen("until "), *comma = strchr(clause, ',');
    const List asked = clause_said(comma ? copy(question, comma - question) : question, from).lines;
    const Fit *fit = asked.length == 1 ? asked.at[0] : NULL;
    if (!fit || strncmp(fit->text, "it ", 3)) return (List){0};
    List lines = {0};
    push(&lines, fit_like(fit, form("until %s", fit->text)));
    const List then = comma ? clause_said(comma + 1, from).lines : (List){0};
    push_indented(&lines, &then, 1);
    return lines;
}
/* `if it > 10, say "big"` as a question with its lines under it; none when it is not so */
static List if_lines(const char *clause, const char *from) {
    const char *comma = strchr(clause, ',');
    if (!opens(clause, "if ") || !comma) return (List){0};
    const List asked = clause_said(copy(clause + 3, comma - clause - 3), from).lines, then = clause_said(comma + 1, from).lines;
    if (asked.length != 1 || !then.length) return (List){0};
    const Fit *fit = asked.at[0];
    List lines = {0};
    push(&lines, fit_like(fit, as_asked(fit->text)));
    push_indented(&lines, &then, 1);
    return lines;
}
/* the lines to write for a text, those of each clause */
static List lines_for(Program *program, const Line *asking, const char *text) {
    shapes_for(program, asking);
    const char *from = asking->source ? asking->source->path : program->top->path;
    List out = {0};
    const List clauses = clauses_of(text);
    each(const char, asked, &clauses) {
        const char *clause = plainly(reordered(asked)), *s = clause + strspn(clause, " \t\n");
        List lines = until_lines(s, from);
        if (!lines.length) lines = if_lines(s, from);
        if (!lines.length) lines = clause_said(s, from).lines;
        push_all(&out, &lines);
    }
    return out;
}
