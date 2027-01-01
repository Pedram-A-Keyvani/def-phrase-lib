/* The draft of a plan: the lines of each step, which say what they do, then the resources they need; a step no
 * phrase says, as a comment with the closest phrases, which is what is left to write. */
/* the resources the steps need, each once, in the order they are first needed */
static List plan_uses(const List *steps) {
    List uses = {0};
    each(const Planned, step, steps) {
        for (size_t l = 0; step->found && l < step->lines.length; l++) add_uses(&uses, &((const Fit *)step->lines.at[l])->uses);
        add_uses(&uses, &step->line_uses); /* for when its new word is defined */
    }
    return uses;
}
/* how many letters TEXT has, not bytes */
static size_t letters_in(const char *text) {
    size_t letters = 0;
    for (const unsigned char *s = (const unsigned char *)text; *s; s++) letters += (*s & 0xC0) != 0x80;
    return letters;
}
/* the lines over the body of a new word: its words in capitals that are no places, each said by a flag */
static List over_body(const Program *program, const Planned *step) {
    List over = {0};
    for (const char *word = step->literal; word && *word;) {
        size_t n = strcspn(word, " ");
        const char *flag = literal_flag(program, NULL, copy(word, n));
        if (flag) push(&over, (void *)flag);
        word += n + strspn(word + n, " ");
    }
    return over;
}
/* how far in the line after line L of step I is written, or 0 at the end */
static size_t in_after(const List *steps, size_t i, size_t l) {
    const Planned *step = steps->at[i];
    if (l + 1 < step->lines.length) return 4 * step->depth + strspn(((Fit *)step->lines.at[l + 1])->text, " ");
    return i + 1 < steps->length ? 4 * ((Planned *)steps->at[i + 1])->depth : 0;
}
/* line L of step I as a sentence */
static const char *told(const List *steps, size_t i, size_t l) {
    const Planned *step = steps->at[i];
    const char *text = ((Fit *)step->lines.at[l])->text;
    return as_sentence(text, in_after(steps, i, l) > 4 * step->depth + strspn(text, " "));
}
static void add_rule(Text *out, size_t length) {
    while (length--) add(out, "-");
    add(out, "\n\n");
}
/* a new word, its body saying what to describe */
static void draft_word(Text *out, const Program *program, const Planned *step) {
    const List over = over_body(program, step);
    add(out, "def %s\n", step->define);
    each(const char, line, &over) add(out, "        %s\n", as_sentence(line, false));
    add(out, "    %s\n    ", step->describe);
    add_rule(out, letters_in(step->describe));
}
/* a step no phrase says, as a comment */
static void draft_missing(Text *out, const Planned *step, const char *from) {
    List said = {0};
    push(&said, (void *)step->step), push(&said, (void *)step->said);
    each(const Hit, hit, &step->phrases) push(&said, (void *)(hit->in_scope ? form("    %s", hit->phrase) : form("    %-32s resource %s", hit->phrase, use_name(from, hit->path))));
    const int in = 4 * step->depth;
    size_t widest = 3;
    if (out->length && !text_ends(out, "\n\n") && text_ends(out, "\n")) add(out, "\n");
    each(const char, line, &said) {
        const size_t letters = letters_in(line);
        add(out, "%*s%s\n", in, "", line);
        if (letters > widest) widest = letters;
    }
    add(out, "%*s", in, ""), add_rule(out, widest);
}
static const char *draft_of(const Program *program, const List *steps, const List *uses, const char *from) {
    Text out = {0};
    for (size_t i = 0; i < steps->length; i++) {
        const Planned *step = steps->at[i];
        const int in = 4 * step->depth;
        if (step->define) add(&out, "%*s%s\n", in, "", as_sentence(step->line_for, false));
        else if (!step->found) draft_missing(&out, step, from);
        else for (size_t l = 0; l < step->lines.length; l++) add(&out, "%*s%s\n", in, "", told(steps, i, l));
    }
    each(const Planned, step, steps) { /* the story is first, and its words come under it */
        if (!step->define) continue;
        if (out.length && !text_ends(&out, "\n\n")) add(&out, "\n");
        draft_word(&out, program, step);
    }
    if (text_ends(&out, "\n\n")) out.at[--out.length] = 0;
    if (uses->length) add(&out, "%sresources\n", out.length ? "\n" : "");
    each(const char, use, uses) add(&out, "    %s\n", use);
    return out.at ? out.at : "";
}
static void json_step(Text *out, const Program *program, const List *steps, size_t i, const char *from) {
    const Planned *step = steps->at[i];
    json_next(out), add(out, "{");
    json_said(out, "step", step->step);
    json_key(out, "depth"), add(out, "%d", step->depth);
    json_key(out, "found"), add(out, step->found ? "true" : "false");
    json_key(out, "lines"), add(out, "[");
    for (size_t l = 0; l < step->lines.length; l++) json_line(out, told(steps, i, l), &((const Fit *)step->lines.at[l])->uses);
    add(out, "]"), json_texts(out, "left", &step->left);
    if (step->said) json_said(out, "said", step->said);
    if (step->define) json_said(out, "define", step->define), json_said(out, "line_for", as_sentence(step->line_for, false)), json_texts(out, "line_uses", &step->line_uses);
    List over = over_body(program, step);
    for (size_t l = 0; l < over.length; l++) over.at[l] = (void *)as_sentence(over.at[l], false);
    if (over.length) json_texts(out, "over_body", &over);
    if (step->describe) json_said(out, "describe", step->describe);
    json_hits(out, &step->phrases, from);
    add(out, "}");
}
/* {"plan", "draft", "uses", "steps": [{"step", "depth", "found", "lines": [{"line", "uses"}], "left", "said", "define", "line_for", "line_uses", "over_body", "describe", "phrases"}]} */
static const char *plan_in_json(const Program *program, const char *text, const char *draft, const List *steps, const List *uses) {
    Text out = {0};
    add(&out, "{"), json_said(&out, "plan", text), json_said(&out, "draft", draft), json_texts(&out, "uses", uses);
    json_key(&out, "steps"), add(&out, "[");
    for (size_t i = 0; i < steps->length; i++) json_step(&out, program, steps, i, program->top->path);
    add(&out, "]}\n");
    return out.at;
}
void plan_words(Program *program, const char *text, bool json) {
    text = as_equals(text);
    if (!words_of(text, NULL).length) fail(NULL, "plan needs a plan to write: def-phrase plan \"ask for a number. say it times 2\"");
    const Line asking = asking_from(program);
    const List steps = plan_of(program, &asking, text), uses = plan_uses(&steps);
    const char *draft = draft_of(program, &steps, &uses, program->top->path);
    fputs(json ? plan_in_json(program, text, draft, &steps, &uses) : draft, stdout);
}
