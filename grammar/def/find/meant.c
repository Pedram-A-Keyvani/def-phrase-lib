/* What a plan says that a request to `find` may not mean. */
/* TEXT with `it`, `them` and `they` as NAME */
static const char *named_as(const char *text, const char *name) {
    if (!name) return text;
    const char *const pronouns[][2] = {{"it", name}, {"them", name}, {"they", name}};
    return said_otherwise(text, pronouns, COUNT(pronouns));
}
/* the words a name was made from, as that name: `the tip percent` is `percent`, as the plan named it */
static const char *with_names(const char *text) {
    for (size_t a = 0; a < plan->aliases.length; a += 2) {
        const char *const alias[][2] = {{plan->aliases.at[a], plan->aliases.at[a + 1]}};
        text = said_otherwise(text, alias, 1);
    }
    return text;
}
/* `how many words it has`, said `count words sentence has`: `the count of words of sentence` */
static const char *counted(const char *text) {
    const List words = cut_at(text, " ");
    const size_t n = words.length;
    if (n < 4 || strcasecmp(words.at[n - 4], "count") || (strcasecmp(words.at[n - 1], "has") && strcasecmp(words.at[n - 1], "have"))) return text;
    Text out = {0};
    for (size_t w = 0; w + 4 < n; w++) add(&out, "%s ", (char *)words.at[w]);
    add(&out, "the count of %s of %s", (char *)words.at[n - 3], (char *)words.at[n - 2]);
    return out.at;
}
/* how long the name of a file at S is, `notes.txt`: a word, a dot and letters; 0 when none is */
static size_t file_name_at(const char *text, const char *s) {
    size_t n = starts_word(text, s) ? word_length(s) : 0;
    if (!n || s[n] != '.' || !isalpha((unsigned char)s[n + 1])) return 0;
    for (n++; is_letter((unsigned char)s[n]) || s[n] == '.';) n++;
    return n;
}
/* how long the number at S is that `to` and another follow, `1 to 10`, with no `from` before it; else 0 */
static size_t counts_from(const char *text, const char *s) {
    const size_t n = s == text || !isalnum((unsigned char)s[-1]) ? strspn(s, "0123456789") : 0;
    const bool from = s - text >= 5 && opens(s - 5, "from ");
    return n && !from && opens(s + n, " to ") && isdigit((unsigned char)s[n + 4]) ? n : 0;
}
/* `1 to 10` counts, `the count times the number` multiplies, unless the step repeats, and `notes.txt` is a text */
static const char *with_signs(const char *text) {
    Text out = {0};
    const bool repeats = opens(text + strspn(text, " "), "repeat");
    bool in_text = false;
    for (const char *s = text; *s;) {
        in_text ^= *s == '"';
        const size_t file = in_text ? 0 : file_name_at(text, s), number = file ? 0 : counts_from(text, s), times = repeats ? 0 : opens(s, " times ");
        if (file) add(&out, "\"%.*s\"", (int)file, s), s += file;
        else if (number) add(&out, "numbers from %.*s", (int)number, s), s += number;
        else if (times && s[times]) add(&out, " * "), s += times;
        else add(&out, "%c", *s++);
    }
    return out.at ? out.at : "";
}
static const char *planly(const char *text) { return with_signs(counted(with_names(text))); }
/* `add 5 to the total`, when the plan gave `total` a number: `total is total + 5` */
static const char *added(const char *text) {
    const char *s = text + strspn(text, " "), *to = opens(s, "add ") ? last_of(s, " to ") : NULL;
    if (!to) return text;
    const char *name = to + strlen(" to ");
    name += opens(name, "the ");
    return has(&plan->numbers, lower(name)) ? form("%s is %s + %.*s", name, name, (int)(to - s - 4), s + 4) : text;
}

static const char *place_at(const char *s, size_t length) {
    each(const char, place, &plan->places) if (strlen(place) == length && !strncasecmp(s, place, length)) return place;
    return NULL;
}
/* TEXT with each place of the def a plan is of as the def writes it, but in a text: `weight / height` is `WEIGHT / HEIGHT` */
static const char *as_places(const char *text) {
    Text out = {0};
    bool in_text = false;
    for (const char *s = text; *s;) {
        in_text ^= *s == '"';
        const size_t word = in_text ? 0 : word_length(s), n = word ? word : 1;
        const char *place = word ? place_at(s, word) : NULL;
        if (place) add(&out, "%s", place);
        else add(&out, "%.*s", (int)n, s);
        s += n;
    }
    return out.at ? out.at : "";
}
