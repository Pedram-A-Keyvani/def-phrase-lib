/* ---- limits: a line that always holds, of one place and a number, as `REST is less than 100` or `REST is at most 99`.
 * A grouping that puts a number there of which the line does not hold is none, when the number is known while
 * compiling: one written in the line, or what a def of one line works out from such numbers. */
/* the body of each def of one line, as it reads: it is asked for again and again */
static struct { const Program *of; size_t count; Node **body; bool *looked; } bodies;
/* what WORD gives for these numbers, each known or not */
static bool number_given(Program *program, const Word *word, const double *given, const bool *known, const Node *body, int *steps, double *out) {
    if (--*steps < 0) return false;
    if (word->as_c) return known[0] && known[1] && worked_out(word->as_c, given[0], given[1], out);
    if (logic(word)) { /* a question is 1 or 0 */
        if (!known[0] || (word->takes > 1 && !known[1])) return false;
        *out = word->answers == ASKS_NOT ? !given[0] : word->answers == ASKS_AND ? given[0] && given[1] : given[0] || given[1];
        return true;
    }
    if (!body) body = body_read(program, word);
    return body && number_from(program, word, given, known, body, steps, out);
}
/* the number a part of WORD's body is, for what its places are given */
static bool number_from(Program *program, const Word *word, const double *given, const bool *known, const Node *part, int *steps, double *out) {
    if (part->what == INTEGER || part->what == REAL) return *out = atof(part->text), true;
    if (part->what == VARIABLE) return part->variable >= 0 && part->variable < word->takes && known[part->variable] && (*out = given[part->variable], true);
    if (part->what != CALL || !part->word) return false;
    double said[8] = {0};
    bool are[8] = {0};
    for (int n = 0; n < part->word->takes; n++) are[n] = part->at[n] && number_from(program, word, given, known, part->at[n], steps, &said[n]);
    return number_given(program, part->word, said, are, NULL, steps, out);
}
static bool number_of(Program *program, const Alt *alt, int *steps, double *out) {
    if (alt->what == INTEGER || alt->what == REAL) return *out = atof(alt->text), true;
    if (!alt->word || alt->made) return false;
    double said[8] = {0};
    bool are[8] = {0};
    for (int n = 0; n < alt->word->takes; n++) are[n] = alt->at[n] && number_of(program, alt->at[n], steps, &said[n]);
    return number_given(program, alt->word, said, are, NULL, steps, out);
}
enum { MOST_STEPS = 1000 }; /* past these, a number is not known while compiling */
/* the limits of each word: the lines that hold of one place, and not of a number past any limit */
typedef struct { const Line *proof; const Node *asks; int place; } Limit;
static struct { const Program *of; size_t count; List *limits; bool *looked; } limited;
/* the one place NODE is about, -1 for none so far, -2 for more */
static int about_place(const Node *node, int so_far) {
    if (node->what == VARIABLE) return so_far == -1 || so_far == node->variable ? node->variable : -2;
    for (int n = 0; so_far != -2 && node->what == CALL && n < node->word->takes; n++) if (node->at[n]) so_far = about_place(node->at[n], so_far);
    return so_far;
}
static bool holds_of(Program *program, const Word *word, const Limit *limit, double number) {
    double given[8] = {0}, answer;
    bool known[8] = {0};
    int steps = MOST_STEPS;
    given[limit->place] = number, known[limit->place] = true;
    return !number_from(program, word, given, known, limit->asks, &steps, &answer) || answer != 0;
}
static const List *limits_of(Program *program, const Word *word) {
    static const List none;
    if (!word->needs.length || word->number < 0 || (size_t)word->number >= program->words.length) return &none;
    if (limited.of != program || limited.count != program->words.length) {
        limited.of = program, limited.count = program->words.length;
        limited.limits = take(limited.count * sizeof *limited.limits), limited.looked = take(limited.count * sizeof *limited.looked);
    }
    int at = word->number;
    if (limited.looked[at]) return &limited.limits[at];
    limited.looked[at] = true; /* a line that says its own word is read without its limits */
    List found = {0};
    for (size_t p = 0; p < word->needs.length; p++) {
        Limit limit = {word->needs.at[p], line_alone(program, word, word->needs.at[p]), -1};
        if (!limit.asks || (limit.place = about_place(limit.asks, -1)) < 0 || limit.place >= word->takes || holds_of(program, word, &limit, 1e300)) continue;
        Limit *kept = take(sizeof *kept);
        *kept = limit, push(&found, kept);
    }
    if (limited.of == program && limited.count == program->words.length) limited.limits[at] = found;
    const List *kept = memcpy(take(sizeof found), &found, sizeof found);
    return kept;
}
static bool limit_at(Program *program, const Word *word, int n) {
    const List *limits = limits_of(program, word);
    for (size_t i = 0; i < limits->length; i++) if (((const Limit *)limits->at[i])->place == n) return true;
    return false;
}
/* the first limit of WORD that does not hold of the number it is given, or NULL */
static const Limit *over_limit(Program *program, const Word *word, Alt *const *args, double *number) {
    const List *limits = word->needs.length ? limits_of(program, word) : NULL;
    for (size_t i = 0; limits && i < limits->length; i++) {
        const Limit *limit = limits->at[i];
        int steps = MOST_STEPS;
        if (args[limit->place] && number_of(program, args[limit->place], &steps, number) && !holds_of(program, word, limit, *number)) return limit;
    }
    return NULL;
}
static _Noreturn void say_over(const Line *line, const Word *word, const Limit *limit, double number) {
    fail(line, "`%s` needs `%s`, and here %s is %.15g", phrase_text(word, 0), limit->proof->text, word->names[limit->place], number);
}
static void check_limits(Program *program, const Line *line, const Alt *alt) {
    double number;
    if (!alt->word) return;
    for (int i = 0; i < alt->word->takes; i++)
        if (alt->at[i]) check_limits(program, line, alt->at[i]);
    const Limit *limit = over_limit(program, alt->word, alt->at, &number);
    if (limit) say_over(line, alt->word, limit, number);
}
