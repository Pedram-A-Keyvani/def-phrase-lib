/* A new word for a step no phrase says: the names the plan gave values are its places, in capitals. */
static const char *capitals_of(const char *word) {
    char *out = copy(word, strlen(word));
    for (char *s = out; *s; s++) *s = (char)toupper((unsigned char)*s);
    return out;
}
/* where what is worked out ends, and what it is worked out from starts: ` from the height` */
static const char *worked_from(const char *thing, const char **from) {
    static const char *froms[] = {" from ", " of ", " for ", " using ", " with ", " given "};
    const char *end = thing + strlen(thing);
    *from = NULL;
    for (size_t f = 0; f < COUNT(froms); f++) {
        const char *at = find_letters(thing, froms[f]);
        if (at && at < end) end = at, *from = at + strlen(froms[f]);
    }
    return end;
}
static const char *without_article(const char *name) {
    static const char *articles[] = {"the ", "an ", "a "};
    for (size_t n; (n = opens_with(name, articles, COUNT(articles)));) name += n;
    return name;
}
/* the words of NAME of two capitals or more, which are words of the phrase and no places: `BMI`; NULL when none is */
static const char *words_in_capitals(const char *name) {
    Text out = {0};
    for (const char *s = name; *s;) {
        const size_t n = word_length(s);
        size_t capitals = 0;
        while (capitals < n && isupper((unsigned char)s[capitals])) capitals++;
        if (n > 1 && capitals == n) add(&out, "%s%.*s", out.length ? " " : "", (int)n, s);
        s += n ? n : 1;
    }
    return out.at;
}
/* the names that FROM says, else each name so far */
static List names_said(const char *from) {
    List names = {0};
    const List said = from ? words_of(from, &names) : (List){0};
    each(char, word, &said) if (is_name(word)) push(&names, word);
    return names.length ? names : plan->names;
}
/* `calculate the BMI`, after the height and the weight are asked for: `the bmi of HEIGHT and WEIGHT`, said
 * `bmi is the bmi of height and weight` */
static void word_worked_out(Planned *planned, const char *thing) {
    const char *from, *end = worked_from(thing, &from), *whole = copy(thing, end - thing), *name = without_article(whole);
    const List named = words_of(whole, NULL), places = names_said(from);
    if (!named.length) return;
    Text define = {0}, call = {0};
    add(&define, "%s", name), add(&call, "%s", name);
    for (size_t n = 0; n < places.length; n++) {
        const char *joint = n ? " and " : " of ", *place = lower(places.at[n]);
        add(&define, "%s%s", joint, capitals_of(place)), add(&call, "%s%s", joint, place);
    }
    planned->literal = words_in_capitals(name);
    planned->define = define.at, planned->line_for = form("%s is %s", (char *)named.at[named.length - 1], call.at);
}
/* `keep the numbers that are odd` is `keep NUMBERS that are odd` */
static void word_as_said(Planned *planned, const List *words) {
    Text define = {0}, call = {0};
    for (size_t w = 0; w < words->length; w++) {
        const char *word = words->at[w];
        if (same_text(word, "the") && !is_name(word) && w + 1 < words->length && is_name(words->at[w + 1])) continue;
        add(&define, "%s%s", define.length ? " " : "", is_name(word) ? capitals_of(word) : word);
        add(&call, "%s%s", call.length ? " " : "", word);
    }
    planned->define = define.at, planned->line_for = call.at;
}
static bool plain_words(const char *step) {
    while (is_letter((unsigned char)*step) || *step == ' ' || *step == '\'') step++;
    return !*step;
}
/* the new word for STEP, into PLANNED; none for a step of more than plain words */
static void new_word(Planned *planned, const char *step) {
    const List words = cut_at(lower(step), " ");
    if (!plain_words(step) || !words.length || words.length > 8) return;
    const char *thing = to_work_out(step);
    if (!thing) word_as_said(planned, &words);
    else if (!plan->of_def) word_worked_out(planned, thing); /* in a def's body, it is what the def gives */
}
/* what the body of a new word says until it is written: `describe how you want to calculate BMI` */
static const char *to_describe(const char *step) {
    const int verb = (int)strcspn(step, " ");
    const char *object = step + verb + (step[verb] == ' ');
    object += opens(object, "the "); /* `calculate BMI`, as its word names it */
    return form("describe how you want to %c%.*s%s%s", tolower((unsigned char)*step), verb - 1, step + 1, *object ? " " : "", object);
}
/* what is said under a step no phrase says */
static const char *said_of_missing(const Planned *planned, const char *sentence) {
    static const char *froms[] = {" from ", " of ", " using "};
    const char *thing = to_work_out(sentence), *end = thing;
    while (end && *end && (end == thing || !opens_with(end, froms, COUNT(froms)))) end++;
    return form("no phrase says this yet%s%s", thing ? form(": say how it is worked out, as `%.*s is ...`", (int)(end - thing), thing) : "",
                planned->define ? "; a new word for it, and its line:" : planned->phrases.length ? "; the closest:" : "");
}
