/* ---- The slope of a formula: how fast it grows as a name in it does, told as another formula, by the rules of calculus. A word says its own,
 * `Its slope is the cosine of ANGLE * the slope of ANGLE`, and a def of one line has that of its line. It is told for `d/dx`, and is
 * exact there, where a limit is near. A formula with a word that says none has none: then the limit is what there is. */
#define MOST_MADE 2000 /* nodes: one that is longer is no help */
typedef struct { Reading *r; int name, made; } Sloping;
static List slopes; /* of Ruled */
typedef struct { const Word *word; Node *node; } Ruled;

static Node *slope_of(Sloping *s, const Node *node, int deep);
static Node *made_node(Sloping *s, const Node *like, int length) {
    Node *made = node(like->what, like->text, length);
    made->variable = like->variable, made->word = like->word, made->naming = like->naming; /* it was read from no part of the line */
    s->made++;
    return made;
}
static Node *number_node(Sloping *s, const char *number) { return s->made++, node(INTEGER, number, 0); }
static bool is_number(const Node *node, const char *number) { return node->what == INTEGER && !strcmp(node->text, number); }
static Node *copied(Sloping *s, const Node *node) {
    if (node->what == BLOCK || s->made > MOST_MADE) return NULL;
    Node *made = made_node(s, node, node->length);
    for (int n = 0; n < node->length; n++) if (!(made->at[n] = copied(s, node->at[n]))) return NULL;
    return made;
}
/* NODE, without what adds 0 to it or takes it once */
static Node *shorter(Sloping *s, Node *node) {
    const char *sign = node->what == CALL ? node->word->as_c : NULL;
    if (!sign || sign[1]) return node;
    Node *a = node->at[0], *b = node->at[1];
    bool none = is_number(a, "0"), no_other = is_number(b, "0");
    if (*sign == '+') return none ? b : no_other ? a : node;
    if (*sign == '-') return no_other ? a : node;
    if (*sign == '*') return none || no_other ? number_node(s, "0") : is_number(a, "1") ? b : is_number(b, "1") ? a : node;
    if (*sign == '/') return none ? a : is_number(b, "1") ? a : node;
    return node;
}
/* LINE, one of CALL's word, with what the call has in its places; `the slope of PLACE` is the slope of that */
static Node *told_of(Sloping *s, const Node *line, const Node *call, int deep) {
    if (line->what == BLOCK || s->made > MOST_MADE) return NULL;
    if (line->what == VARIABLE) return line->variable >= 0 && line->variable < call->length ? copied(s, call->at[line->variable]) : NULL;
    if (line->what == CALL && has_fact(line->word, "is the slope")) {
        const Node *of = line->at[0];
        return of->what == VARIABLE && of->variable < call->length ? slope_of(s, call->at[of->variable], deep + 1) : NULL;
    }
    Node *made = made_node(s, line, line->length);
    for (int n = 0; n < line->length; n++) if (!(made->at[n] = told_of(s, line->at[n], call, deep))) return NULL;
    return shorter(s, made);
}
static Node *slope_line(const Sloping *s, const Word *word) { /* `Its slope is ...`, read once */
    each(Ruled, one, &slopes) if (one->word == word) return one->node;
    Ruled *ruled = take(sizeof *ruled);
    *ruled = (Ruled){word, NULL};
    push(&slopes, ruled);
    const char *said = fact_said(word, "slope");
    if (*said) ruled->node = line_alone(s->r->program, word, line_of(word->line, said));
    return ruled->node;
}
static bool has_name(const Node *node, int name) {
    if (node->what == VARIABLE) return node->variable == name;
    if (node->what == BLOCK) return true;
    for (int n = 0; n < node->length; n++) if (has_name(node->at[n], name)) return true;
    return false;
}
static Node *slope_of(Sloping *s, const Node *node, int deep) {
    if (!has_name(node, s->name)) return number_node(s, "0");
    if (node->what == VARIABLE) return number_node(s, "1");
    if (node->what != CALL || node->naming || deep > 40 || s->made > MOST_MADE) return NULL;
    const Node *rule = slope_line(s, node->word);
    if (rule) return told_of(s, rule, node, deep);
    const Node *body = body_read(s->r->program, node->word);
    const Node *line = body ? told_of(s, body, node, deep) : NULL;
    return line ? slope_of(s, line, deep + 1) : NULL;
}
/* ---- NODE, a phrase whose slope is tried first, or the word that stands in for it */
static const Word *stands_in(const Reading *r, const Word *word) {
    const List words = speaking(r->program, OWNS);
    each(Word, other, &words) if (other->line->source == word->line->source && has_fact(other, "slope there")) return other;
    return NULL;
}
static Node *with_slope(Reading *r, Node *node) {
    Word *word = node->word, *other = has_fact(word, "slope tried") ? (Word *)stands_in(r, word) : NULL;
    if (!other) return node;
    const Node *name = node->at[node->naming - 1];
    Sloping s = {r, name->variable, 0};
    Node *slope = slope_of(&s, node->at[place_of_fact(word, "slope tried")], 0);
    if (!slope) return node;
    Node *made = made_node(&s, node, other->takes);
    made->from = node->from, made->to = node->to;
    made->word = other, made->naming = place_of_fact(other, "own name") + 1;
    for (int n = 0; n < other->takes; n++) {
        if (n == place_of_fact(other, "slope there")) made->at[n] = slope;
        else if (n == place_of_fact(other, "slope else")) made->at[n] = node;
        else for (int m = 0; m < word->takes; m++) if (!strcmp(word->names[m], other->names[n])) made->at[n] = copied(&s, node->at[m]);
        if (!made->at[n]) return node;
    }
    return made;
}
