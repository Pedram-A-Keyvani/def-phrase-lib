/* `def-phrase plan TEXT`: a program drafted from a plan in plain words. Each sentence of the plan
 * is a step, and a line indented under another is a part of it. A step is written as `find` writes it,
 * and more: `it` and `them` are the last value named, `say A and B` says both, and the steps after a
 * phrase that takes lines below it (`for each`, `repeat`) are those lines. A request said as one says it
 * is cut into its clauses, and the values it gives are asked for. A step no phrase says is left as a
 * comment, with the phrases closest to it and a new word that would say it. A plan under a def's line is
 * the def's body: its places are the def's, and its last value is what the def gives. */
/* the name a step gives a value: `bmi` of `bmi is ...`, its line or the line for its new word; else NULL */
static const char *named_by(const Planned *step) {
    const char *line = step->define ? step->line_for : step->lines.length ? ((const Fit *)step->lines.at[step->lines.length - 1])->text : NULL;
    size_t n = 0;
    while (line && is_letter((unsigned char)line[n])) n++;
    return n && !strncmp(line + n, " is ", 4) ? copy(line, n) : NULL;
}
static bool has_said(const char *text, const char *name) {
    const List words = words_of(text, NULL);
    each(const char, word, &words) if (!strcasecmp(word, name)) return true;
    return false;
}
/* whether a step says NAME, in its words or its lines */
static bool mentions(const Planned *step, const char *name) {
    if (has_said(step->step, name)) return true;
    for (size_t l = 0; l < step->lines.length; l++)
        if (has_said(line_text(step, l), name)) return true;
    return false;
}

/* the sentences of a line, but no dot inside `2.5` or `notes.txt` ends one */
static List sentences_of(const char *line) {
    List sentences = {0};
    bool in_text = false; /* `"units."` ends nothing */
    for (const char *s = line, *start = line;; s++) {
        in_text ^= *s == '"';
        const bool ends = !*s || (!in_text && (strchr(";?!", *s) || (*s == '.' && !isalnum((unsigned char)s[1]))));
        if (!ends) continue;
        const char *end = s;
        while (end > start && (isspace((unsigned char)end[-1]) || end[-1] == ':')) end--;
        char *sentence = trimmed(start, end);
        if (sentence) push(&sentences, sentence);
        if (!*s) return sentences;
        start = s + 1;
    }
}
/* how far in a line is that starts at WIDTH, by the lines it is under, whose widths are WIDTHS */
static int depth_at(List *widths, intptr_t width) {
    while (widths->length && (intptr_t)widths->at[widths->length - 1] > width) widths->length--;
    if (!widths->length || (intptr_t)widths->at[widths->length - 1] < width) push(widths, (void *)width);
    return (int)widths->length - 1;
}
static void plan_line(List *steps, const char *line, List *widths) {
    int width = 0;
    for (; *line == ' ' || *line == '\t'; line++) width += *line == '\t' ? 4 : 1;
    if (!*line) return;
    const int depth = depth_at(widths, width);
    const List sentences = sentences_of(line);
    each(const char, sentence, &sentences) {
        const List clauses = clauses_said(sentence);
        each(const char, clause, &clauses) push(steps, plan_step(clause, depth));
    }
}

/* whether the word at S is written as a place: in capitals */
static bool is_capital_word(const char *s, size_t length) {
    for (size_t c = 0; c < length; c++)
        if (islower((unsigned char)s[c])) return false;
    return length && isalpha((unsigned char)*s) && (length > 1 || isupper((unsigned char)*s));
}
/* a plan of a def's body: its line is written as it is, its places are names, and the rest of TEXT, given back, is the
 * body, its places said as those names: `the weight`, `WEIGHT` are `weight` */
static const char *plan_def(List *steps, const char *text) {
    const char *end = text + strcspn(text, "\n"), *header = copy(text, end - text);
    Planned *def = planned_step(header, 0);
    push(&def->lines, fit_like(NULL, header));
    push(steps, def);
    plan->of_def = true;
    for (const char *s = header; *s;) {
        const size_t n = word_length(s);
        if (is_capital_word(s, n)) push(&plan->places, copy(s, n)), add_use(&plan->names, lower(copy(s, n)));
        s += n ? n : 1;
    }
    Text body = {0};
    for (const char *s = end + (*end == '\n'); *s;) {
        const size_t word = word_length(s), n = word ? word : 1;
        const char *name = word ? lower(copy(s, word)) : NULL;
        add(&body, "%.*s", (int)n, name && is_name(name) ? name : s);
        s += n;
    }
    return body.at ? body.at : "";
}
/* the places in the steps of a def's body, as the def writes them */
static void write_places(const List *steps) {
    for (size_t i = 1; i < steps->length; i++) {
        Planned *step = steps->at[i];
        each(Fit, fit, &step->lines) fit->text = as_places(fit->text);
        if (step->line_for) step->line_for = as_places(step->line_for);
        step->step = as_places(step->step);
    }
}

/* the phrase `"TEXT" VALUE`: a text, then a value */
static const Shape *joining_shape(void) {
    each(const Shape, shape, &plan->shapes) {
        const Tokens *pattern = shape->pattern;
        if (pattern->length == 2 && pattern->at[0].kind == STRING && pattern->at[1].kind == WORD && is_slot(pattern->at[1].text, NULL)) return shape;
    }
    return NULL;
}
/* the step that says NAME, which STEP works out: `say "The BMI is: " bmi` */
static Planned *say_value(const Planned *step, const char *name) {
    const char *shown = name, *define = step->define; /* as it is written: `BMI` */
    if (define) shown = copy(define, (strstr(define, " of ") ?: define + strcspn(define, " ")) - define);
    Planned *say = planned_step(form("say the %s", shown), 0);
    Fit *line = fit_like(NULL, form("say \"The %s is: \" %s", shown, name));
    add_use_of(&line->uses, shape_named(plan->shapes, "say "), plan->from);
    add_use_of(&line->uses, joining_shape(), plan->from);
    push(&say->lines, line);
    return say;
}
static void insert(List *list, size_t at, void *item) {
    push(list, item);
    memmove(&list->at[at + 1], &list->at[at], (list->length - at - 1) * sizeof *list->at);
    list->at[at] = item;
}
/* the last value worked out, which no step after uses, is said: `calculate the bmi` shows it */
static void say_last(List *steps) {
    size_t i = steps->length;
    while (i && (((Planned *)steps->at[i - 1])->depth || !to_work_out(((Planned *)steps->at[i - 1])->step))) i--;
    const Planned *step = i ? steps->at[i - 1] : NULL;
    const char *name = step ? named_by(step) : NULL;
    if (!name) return;
    for (size_t after = i; after < steps->length; after++)
        if (mentions(steps->at[after], name)) return;
    insert(steps, i, say_value(step, name));
}
/* a question an `otherwise` follows is `if QUESTION` */
static void join_otherwise(const List *steps) {
    for (size_t i = 0; i + 1 < steps->length; i++) {
        const Planned *step = steps->at[i], *next = steps->at[i + 1];
        if (step->asked && next->depth == step->depth && next->lines.length && same_text(line_text(next, 0), "otherwise")) *step->asked = *step->asked_if;
    }
}
/* the steps of a plan: its lines, each cut into sentences */
static List plan_of(Program *program, const Line *asking, const char *text) {
    Planning planning = {.program = program, .asking = asking, .shapes = shapes_for(program, asking), .from = asking->source ? asking->source->path : program->top->path};
    plan = &planning;
    List steps = {0}, widths = {0};
    const char *first = text + strspn(text, " \t\n");
    if (!strncmp(first, "def ", 4)) text = plan_def(&steps, first), depth_at(&widths, 0);
    const List lines = cut_at(text, "\n");
    each(const char, line, &lines) plan_line(&steps, line, &widths);
    if (planning.of_def) write_places(&steps);
    else say_last(&steps);
    join_otherwise(&steps);
    plan = NULL;
    return steps;
}
