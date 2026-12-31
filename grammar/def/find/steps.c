/* A step of a plan, written: `if QUESTION, STEPS` is a question with its lines under it, `otherwise,
 * STEPS` the lines when it is false; else each part one after another, and those after a phrase that
 * takes the lines below it under it. */
static List rest_of(const List *parts) { return (List){.at = parts->at + 1, .length = parts->length - 1}; }
/* the question of `if QUESTION, ...`, as a line that asks, and as one that an `otherwise` may follow */
static void plan_question(Planned *planned, const char *question) {
    const List lines = part_lines(plainly(question), planned);
    const Shape *asking = shape_named(plan->shapes, "if ");
    if (lines.length != 1 || !asking) {
        planned->found = false;
        return;
    }
    const Fit *fit = lines.at[0];
    planned->asked = fit_like(fit, as_asked(fit->text));
    planned->asked_if = fit_like(fit, form("if %s", fit->text)), planned->asked_if->uses = (List){0};
    add_uses(&planned->asked_if->uses, &fit->uses), add_use_of(&planned->asked_if->uses, asking, plan->from);
    push(&planned->lines, planned->asked);
}
/* the line that SENTENCE starts with and its parts go under, `until it ...`, `if ...` or `otherwise`; false when none does */
static bool plan_opening(Planned *planned, const char *sentence, List *parts) {
    const List until = until_lines(plainly(sentence), plan->from);
    const size_t otherwise = opens_word(sentence, "otherwise") ?: opens_word(sentence, "else");
    if (until.length) push(&planned->lines, until.at[0]);
    else if (opens(sentence, "if ") && parts->length > 1) plan_question(planned, (char *)parts->at[0] + 3);
    else if (otherwise) {
        push(&planned->lines, fit_like(NULL, "otherwise"));
        *parts = commas_of(sentence + otherwise + strspn(sentence + otherwise, ", \t\n"));
        return true;
    } else return false;
    *parts = rest_of(parts);
    return true;
}
/* a value alone, named for the steps after it: `lines is lines of file PATH` */
static Fit *with_name(const Fit *value) {
    const Tokens *pattern = value->shape->pattern;
    int n;
    const bool of = pattern->length > 1 && pattern->at[0].kind == WORD && !is_place(&pattern->at[0], &n) && same_text(pattern->at[1].text, "of");
    const char *name = of ? pattern->at[0].text : "result";
    Fit *named = fit_like(value, form("%s is %s", name, value->text));
    named->named = name, named->named_from = NULL;
    add_use_of(&named->uses, shape_named(plan->shapes, "NAME is "), plan->from);
    plan->name = name, add_use(&plan->names, lower(name));
    return named;
}
/* whether LINES is one that starts with a place left blank: `, rounded to 1 place` is of the last value named */
static bool starts_blank(const List *lines) {
    const char *line = lines->length == 1 ? ((Fit *)lines->at[0])->text : "";
    const size_t capitals = strspn(line, "ABCDEFGHIJKLMNOPQRSTUVWXYZ_");
    return capitals > 1 && !is_letter((unsigned char)line[capitals]);
}
/* writes the parts, UNDER steps in */
static void plan_parts(Planned *planned, const List *parts, int under) {
    for (size_t p = 0; p < parts->length; p++) {
        List lines = part_lines(parts->at[p], planned);
        if (p && plan->name && starts_blank(&lines)) lines = part_lines(form("%s %s", plan->name, (char *)parts->at[p]), planned);
        const bool gives = plan->of_def && p + 1 == parts->length; /* the last value of a def's body is what it gives */
        if (planned->found && lines.length == 1 && gives_value(lines.at[0]) && !gives) lines.at[0] = with_name(lines.at[0]);
        push_indented(&planned->lines, &lines, under);
        const Fit *last = lines.length ? lines.at[lines.length - 1] : NULL;
        under += last && last->shape && last->shape->block;
    }
}
/* whether TEXT has its brackets in pairs: `(a + b) squared`, not `(a + b squared` */
static bool paired(const char *text) {
    int depth = 0;
    bool quoted = false;
    for (const char *s = text; *s && depth >= 0; s++) {
        if (*s == '"') quoted = !quoted;
        if (!quoted) depth += (*s == '(') - (*s == ')');
    }
    return !depth;
}
/* a line whose brackets are not in pairs is none */
static void keep_paired(Planned *planned) {
    List kept = {0};
    each(Fit, fit, &planned->lines) if (paired(fit->text)) push(&kept, fit);
    if (planned->lines.length && !kept.length) planned->found = false;
    planned->lines = kept;
}
/* a line already is written as it is, not as the phrases would say it */
static void keep_written(Planned *planned, const char *written) {
    const bool same = planned->found && planned->lines.length == 1 && same_text(line_text(planned, 0), written);
    if (same || !reads_as_written(plan->program, written)) return;
    planned->lines = (List){0}, planned->found = true;
    push(&planned->lines, fit_like(NULL, written));
}
/* the phrases closest to a sentence: by its words, without the texts it gives, `notes.txt`, and the names of the
 * plan, `weight`, which is not `eight` */
static List closest(const char *sentence, bool found) {
    Text plain = {0};
    bool in_text = false;
    for (const char *s = planly(plainly(reordered(sentence))); *s; s++) {
        in_text ^= *s == '"';
        if (!in_text && *s != '"') add(&plain, "%c", *s);
    }
    List query = {0}, shown = {0};
    const List wanted = wanted_words(plain.at ? plain.at : "");
    each(char, word, &wanted) if (!is_name(lower(word))) push(&query, word);
    return query.length ? phrases_for(plan->program, plan->asking, query, found ? 3 : 5, &shown) : query;
}
/* a step that no phrase says: a new word for it, whose def is written at once, and what is said under it */
static void plan_missing(Planned *planned, const char *sentence) {
    new_word(planned, named_as(sentence, plan->name));
    if (planned->line_for && strstr(planned->line_for, " is ")) add_use_of(&planned->line_uses, shape_named(plan->shapes, "NAME is "), plan->from);
    if (planned->define) planned->describe = to_describe(planned->step);
    planned->said = said_of_missing(planned, sentence);
}
/* a step that gives values asks for them, and `calculate the bmi as ...` is `the bmi is ...` */
static const char *as_step(const char *sentence) {
    const char *values = given_values(sentence);
    if (values) return form("ask for %s", values);
    const char *thing = to_work_out(sentence), *as = thing ? find_letters(thing, " as ") : NULL;
    return as ? form("%.*s is %s", (int)(as - thing), thing, as + strlen(" as ")) : sentence;
}
static Planned *plan_step(const char *said, int depth) {
    said = as_asked_for(said);
    Planned *planned = planned_step(said, depth);
    if (remark(said)) {
        planned->found = false, planned->said = "this says how the values are: it stays a comment";
        return planned;
    }
    const char *written = named_as(said, plan->name), *sentence = as_step(said); /* `it` is what was named before this step */
    List parts = shared_of(commas_of(sentence));
    const bool opened = plan_opening(planned, sentence, &parts);
    plan_parts(planned, &parts, opened);
    keep_paired(planned);
    if (!opened) keep_written(planned, written);
    planned->phrases = closest(sentence, planned->found);
    if (!planned->found) plan_missing(planned, sentence);
    return planned;
}
