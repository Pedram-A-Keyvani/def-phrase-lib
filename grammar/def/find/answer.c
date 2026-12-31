/* `def-phrase find WORDS`: the lines to write, and the phrases that say something of each part. */
typedef struct { const char *part; List hits; } Found;
typedef struct { const char *text, *from; List lines, found; bool parted; } Findings;

/* TEXT as a line: as it is when it reads, or as a formula; else as the phrases say it */
static List lines_to_write(Program *program, const Line *asking, const char *text) {
    const char *use = NULL, *formula = formula_of(program, text, &use);
    if (!formula) return lines_for(program, asking, text);
    List lines = {0};
    if (same_text(formula, text)) return lines;
    Fit *fit = fit_like(NULL, formula);
    if (use) push(&fit->uses, (void *)use);
    push(&lines, fit);
    return lines;
}
static size_t indent_of(const Fit *fit) { return strspn(fit->text, " "); }
/* LINES as sentences; a value alone is a part of a sentence, and is told as it is */
static void as_sentences(Program *program, List *lines) {
    const Fit *only = lines->length == 1 ? lines->at[0] : NULL;
    if (only && (gives_value(only) || reads_as_written(program, form("x is %s", only->text)))) return;
    for (size_t i = 0; i < lines->length; i++) {
        const Fit *fit = lines->at[i];
        lines->at[i] = fit_like(fit, as_sentence(fit->text, i + 1 < lines->length && indent_of(lines->at[i + 1]) > indent_of(fit)));
    }
}
/* each part's phrases: those that have half its words, or one when it has one or two. A word of a
 * long request alone (`split` of `split between people`) is too little to go by */
static List found_for(Program *program, const Line *asking, const List *parts) {
    List all = {0}, shown = {0};
    const bool alone = parts->length == 1;
    each(const char, part, parts) {
        List query = wanted_words(part);
        if (!query.length && alone) query = words_of(part, NULL);
        const List hits = query.length ? phrases_for(program, asking, query, alone ? 8 : 3, &shown) : (List){0};
        if (!hits.length) continue;
        Found *found = take(sizeof *found);
        *found = (Found){part, hits};
        push(&all, found);
    }
    return all;
}
/* {"query", "write": [{"line", "uses"}], "parts": [{"part", "phrases": [...]}]} */
static const char *answer_in_json(const Findings *a) {
    Text out = {0};
    add(&out, "{"), json_said(&out, "query", a->text);
    json_key(&out, "write"), add(&out, "[");
    each(const Fit, fit, &a->lines) json_line(&out, fit->text, &fit->uses);
    add(&out, "]"), json_key(&out, "parts"), add(&out, "[");
    each(const Found, found, &a->found) {
        json_next(&out), add(&out, "{");
        json_said(&out, "part", found->part), json_hits(&out, &found->hits, a->from);
        add(&out, "}");
    }
    add(&out, "]}\n");
    return out.at;
}
static const char *answer_said(const Findings *a) {
    Text out = {0};
    if (!a->found.length && !a->lines.length) add(&out, "no phrase says anything like \"%s\"\n", a->text);
    if (a->lines.length) add(&out, "write:\n");
    each(const Fit, fit, &a->lines) add(&out, "    %s\n", form("%-40s %s", fit->text, uses_said(&fit->uses)));
    each(const Found, found, &a->found) {
        if (a->parted) add(&out, "%sphrases for \"%s\":\n", out.length ? "\n" : "", found->part);
        else if (a->lines.length) add(&out, "\nphrases:\n");
        each(const Hit, hit, &found->hits) show_hit(&out, hit, a->from, true);
    }
    return out.at;
}
static Line asking_from(const Program *program) { return (Line){.source = program->top, .file = program->top->path}; }
void find_words(Program *program, const char *text, bool json) {
    text = as_equals(as_asked_for(text));
    if (!words_of(text, NULL).length) fail(NULL, "find needs words to look for: def-phrase find \"add to a list\"");
    const Line asking = asking_from(program);
    List parts = parts_of(text);
    if (!parts.length) push(&parts, (void *)text);
    Findings answer = {.text = text, .from = program->top->path, .lines = lines_to_write(program, &asking, text), .parted = parts.length > 1};
    as_sentences(program, &answer.lines);
    answer.found = found_for(program, &asking, &parts);
    fputs(json ? answer_in_json(&answer) : answer_said(&answer), stdout);
}
