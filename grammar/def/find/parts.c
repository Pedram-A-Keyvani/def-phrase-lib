/* The lines of one part of a step. */
/* whether a line made words of the plan a text in its middle: a guess at the values, not a step */
static bool guessed(const char *line) {
    const char *open = strchr(line, '"');
    if (!open) return false;
    const char *close = strchr(open + 1, '"');
    return close && close[1];
}
static bool guesses(const List *lines) {
    each(const Fit, fit, lines) if (guessed(fit->text)) return true;
    return false;
}
/* the words of a phrase before its first place: `say` of `say VALUE`; NULL when it starts with a place */
static const char *verb_of(const Shape *shape) {
    Text out = {0};
    for (int p = 0, n; p < shape->pattern->length; p++) {
        const Token *token = &shape->pattern->at[p];
        if (token->kind == STRING || is_place(token, &n)) break;
        add(&out, "%s%s", out.length ? " " : "", token->text);
    }
    return out.at;
}
/* what says TEXT, where a place it leaves out may be the value just named */
static Said said_after(const char *text, const char *beside) {
    plan->recent = plan->name && !has_word_in(beside, plan->name) ? plan->name : NULL;
    const Said said = clause_said(text, plan->from);
    plan->recent = NULL;
    return said;
}
/* `say the largest and the average`: the phrase said first goes with each value after `and`, when that says it as well as WHOLE */
static Said said_with_verb(const char *text, Said whole) {
    const char *and = find_letters(text, " and "), *next = and ? and + strlen(" and ") : NULL;
    if (!and || opens(next, "then ")) return whole;
    const char *before = copy(text, and - text);
    Said first = said_after(before, before);
    const Shape *shape = first.lines.length == 1 ? ((Fit *)first.lines.at[0])->shape : NULL;
    const char *verb = shape ? verb_of(shape) : NULL;
    if (!verb) return whole;
    const Said then = said_after(form("%s %s", verb, next), next);
    if (!then.lines.length || first.score + then.score < whole.score) return whole;
    push_all(&first.lines, &then.lines), push_all(&first.left, &then.left);
    return first;
}
/* whether the comment of a line's phrase says WORD: `read` of `lines of file` */
static bool told_by(const List *lines, const char *word) {
    each(const Fit, fit, lines) {
        const List said = fit->shape ? said_of(fit->shape->word, fit->shape->k) : (List){0};
        if (said_in(lower(word), &said)) return true;
    }
    return false;
}
static List untold(const Said *said) {
    List left = {0};
    each(char, word, &said->left) if (!told_by(&said->lines, word)) push(&left, word);
    return left;
}
/* what a line names, for the steps after it */
static void take_name(const Fit *fit) {
    if (!fit->named) return;
    plan->name = fit->named;
    add_use(&plan->names, lower(fit->named));
    if (fit->named_from) push(&plan->aliases, (void *)fit->named_from), push(&plan->aliases, (void *)fit->named);
    const char *is = strstr(fit->text, " is "), *value = is ? is + strlen(" is ") : NULL;
    if (value && !value[strspn(value, "0123456789.-")]) add_use(&plan->numbers, lower(fit->named));
}
/* the lines of a part, with what it names now named; a guess names nothing the steps after it may use */
static List part_lines(const char *part, Planned *planned) {
    const char *text = planly(plainly(added(reordered(named_as(part, plan->name)))));
    const Said said = said_with_verb(text, said_after(text, text));
    const List left = untold(&said);
    push_all(&planned->left, &left);
    if (!said.lines.length || left.length || guesses(&said.lines)) planned->found = false;
    else each(const Fit, fit, &said.lines) take_name(fit);
    return said.lines;
}
