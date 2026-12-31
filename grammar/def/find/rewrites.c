/* What a line that nothing reads may have meant. */
static int quotes_in(const char *text) {
    int quotes = 0;
    for (; *text; text++) quotes += *text == '"';
    return quotes;
}
/* whether TEXT has a place left as its name, which is no line to write; one that LINE has too is its own */
static bool leaves_blank(const char *text, const char *line) {
    for (const char *w = text; *w; w++) {
        if (!isupper((unsigned char)w[0]) || !isupper((unsigned char)w[1]) || (w > text && isalnum((unsigned char)w[-1]))) continue;
        if (!strstr(line, copy(w, strspn(w, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")))) return true;
    }
    return false;
}
/* the lines that phrases would say for LINE, as good as they are */
static List lines_like(Program *program, const Line *line) {
    shapes_for(program, line);
    const char *plain = plainly(line->text); /* `a comma` is `", "` */
    Clause c = clause_of(plain, line->file);
    List lines = {0};
    each(const Shape, shape, &c.shapes) {
        Fit *fit = c.length && may_fit(&c, shape, 0, c.length) ? shape_fit(&c, shape, 0, c.length) : NULL;
        if (!fit || fit->score < 0.7 || same_text(fit->text, line->text)) continue;
        /* words made a text are a guess at what the line means, not how to write it */
        if (quotes_in(fit->text) <= quotes_in(plain) && !leaves_blank(fit->text, line->text)) push(&lines, fit);
    }
    return lines;
}
static Fit *take_best(List *lines) {
    size_t top = 0;
    for (size_t i = 1; i < lines->length; i++)
        if (((Fit *)lines->at[i])->score > ((Fit *)lines->at[top])->score) top = i;
    Fit *fit = lines->at[top];
    lines->at[top] = lines->at[--lines->length];
    return fit;
}
static bool is_rewrite_in(const List *found, const char *text) {
    each(const Rewrite, one, found) if (same_text(one->text, text)) return true;
    return false;
}
/* the best whole lines for a line that does not read, as phrases would say it: at most MOST, each once */
List rewrites_of(Program *program, const Line *line, size_t most) {
    List found = {0}, lines = lines_like(program, line);
    double first = 0;
    while (found.length < most && lines.length) {
        const Fit *fit = take_best(&lines);
        if (!found.length) first = fit->score;
        if (fit->score < first - 0.5) break; /* far worse than the best: another line altogether */
        if (is_rewrite_in(&found, fit->text)) continue;
        Rewrite *rewrite = take(sizeof *rewrite);
        *rewrite = (Rewrite){fit->text, uses_said(&fit->uses)};
        push(&found, rewrite);
    }
    return found;
}

/* whether a phrase the line can say has the word: it is read already, and not what is wrong */
static bool known_word(const Program *program, const Line *asking, const char *said) {
    each(const Word, word, &program->words)
        for (size_t k = 0; k < word->patterns.length && sees(asking, word); k++) {
            List places = {0};
            const List words = words_of(said_phrase(word, k), &places);
            if (has(&words, said)) return true;
        }
    return false;
}
const char *suggest(Program *program, const Line *line) {
    List query = {0};
    const List all = words_of(line->text, NULL);
    each(const char, word, &all)
        if (!is_stop(word) && !strchr(word, '_') && !isdigit((unsigned char)*word) && !known_word(program, line, word)) push(&query, (void *)word);
    const List chosen = query.length ? best(program, line, &query, true, 3) : (List){0};
    if (!chosen.length) return "";
    Text out = {0};
    add(&out, "    did you mean one of these? (`def-phrase find \"...\"` looks for more)\n");
    each(const Hit, hit, &chosen) add(&out, "      "), show_hit(&out, hit, line->file, false);
    return out.at;
}
