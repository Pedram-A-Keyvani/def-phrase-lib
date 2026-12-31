/* What is asked for, said more as phrases say it, and what is written, said as a program says it. */
/* the words a request may say for a phrase's own: `more than` is `>`, `show` is `say` */
static const char *plainly(const char *clause) {
    static const char *said[][2] = {
        {"is not less than", ">="}, {"is not smaller than", ">="}, {"is no less than", ">="}, {"not less than", ">="}, {"no less than", ">="},
        {"is not more than", "<="}, {"is not greater than", "<="}, {"is no more than", "<="}, {"not more than", "<="}, {"no more than", "<="},
        {"not greater than", "<="},
        {"decimal places", "places"}, {"decimal place", "place"}, {"zero", "0"}, {"one", "1"}, {"two", "2"}, {"three", "3"},
        {"four", "4"}, {"five", "5"}, {"six", "6"}, {"seven", "7"}, {"eight", "8"}, {"nine", "9"}, {"ten", "10"},
        {"is more than", ">"}, {"is greater than", ">"}, {"is bigger than", ">"}, {"is larger than", ">"},
        {"more than", ">"}, {"greater than", ">"}, {"bigger than", ">"}, {"larger than", ">"},
        {"is less than", "<"}, {"is smaller than", "<"}, {"less than", "<"}, {"smaller than", "<"},
        {"is at least", ">="}, {"at least", ">="}, {"is at most", "<="}, {"at most", "<="},
        {"is equal to", "="}, {"equals", "="}, {"save", "write"}, {"store", "write"}, {"percentage", "percent"}, {"percentages", "percent"}, {"a comma", "\", \""}, {"commas", "\", \""}, {"a space", "\" \""}, {"spaces", "\" \""},
        {"show", "say"}, {"print", "say"}, {"display", "say"},
        {"an empty array", "an empty list"}, {"an empty collection", "an empty list"}, {"an empty string", "an empty text"},
        {"an empty object", "a new table"}, {"an empty map", "a new table"}, {"an empty dictionary", "a new table"}, {"an empty table", "a new table"},
        {"a new object", "a new table"}, {"biggest of", "largest of"}, {"highest of", "largest of"}, {"maximum of", "largest of"}, {"lowest of", "smallest of"}, {"minimum of", "smallest of"},
        {"mean of", "average of"}, {"delete", "remove"}, {"position of", "place of"}, {"uppercase", "upper case"}, {"lowercase", "lower case"},
        {"divided by", "/"}, {"multiplied by", "*"}, {"plus", "+"}, {"minus", "-"}, {"how many", "count"}, {"how much", "count"}, {"the number of", "the count of"}, {"number of", "the count of"},
    };
    return said_otherwise(clause, said, COUNT(said));
}
/* `make a new table called stock` is `stock is a new table`; NULL when CLAUSE makes nothing */
static const char *made_as(const char *clause) {
    static const char *making[] = {"make ", "create "}, *calling[] = {" called ", " named "};
    for (size_t m = 0; m < 2; m++) {
        const char *thing = clause + opens(clause, making[m]);
        for (size_t k = 0; thing > clause && k < 2; k++) {
            const char *called = find_letters(clause, calling[k]);
            if (called) return form("%s is %.*s", called + strlen(calling[k]), (int)(called - thing), thing);
        }
    }
    return NULL;
}
/* a request that says the name before the value said as phrases do: `set total to 0` is `total is 0` */
static const char *reordered(const char *clause) {
    static const char *said[][2] = {{"set ", " to "}, {"let ", " be "}};
    const char *s = clause + strspn(clause, " \t\n"), *made = made_as(s);
    if (made) return made;
    for (size_t i = 0; i < COUNT(said); i++) {
        const char *name = s + opens(s, said[i][0]), *to = name > s ? find_letters(name, said[i][1]) : NULL;
        if (!to) continue;
        name += opens(name, "the ");
        return form("%.*s is %s", (int)(to - name), name, to + strlen(said[i][1]));
    }
    return clause;
}
/* TEXT, with `until it ...` as a sentence of its own; `until it is 0` asks whether two values are the same: `until it equals 0` */
static const char *as_equals(const char *text) {
    for (const char *until = strstr(text, " until it "), *before = until; until; until = NULL) { /* a line of its own: `ask for a number. until it ...` */
        while (before > text && before[-1] == ' ') before--;
        if (before > text && !strchr(".,;:", before[-1])) text = form("%.*s. %s", (int)(before - text), text, until + 1);
    }
    const char *at = strstr(text, "until it is ");
    const char *value = at ? at + strlen("until it is ") : "";
    if (!*value || (!isdigit((unsigned char)*value) && !strchr("\"-", *value) && strncmp(value, "zero", 4))) return text;
    return form("%.*suntil it equals %s", (int)(at - text), text, value);
}
/* what is asked for as a sentence of a program, without the capital it starts with and its dot: `Say 1.` is `say 1` */
static const char *as_asked_for(const char *text) {
    size_t length = strlen(text);
    if (length > 1 && text[length - 1] == '.' && text[length - 2] != '.') length--;
    char *said = copy(text, length);
    if (isupper((unsigned char)*said) && islower((unsigned char)said[1])) *said = (char)tolower((unsigned char)*said);
    return said;
}
/* TEXT as a sentence of a program: with a capital, and its end, a `:` when what comes next is under it (DEEPER) */
static const char *as_sentence(const char *text, bool deeper) {
    if (!strncmp(text, "def ", 4)) return text; /* the header of a word */
    if (strchr(text, '(')) text = brackets_said(text);
    size_t in = strspn(text, " "), length = strlen(text);
    char *said = copy(text, length);
    if (islower((unsigned char)said[in]) && (islower((unsigned char)said[in + 1]) || said[in + 1] == '-' || !strncmp(said + in, "a ", 2))) said[in] = (char)toupper((unsigned char)said[in]);
    return length && strchr("?:.", said[length - 1]) ? said : form("%s%c", said, deeper ? ':' : '.');
}

/* whether S ends a sentence of TEXT: `.`, `?`, `!`, `;`, a new line, but no dot inside `2.5` */
static bool ends_sentence(const char *text, const char *s) {
    return !*s || strchr("\n;?!", *s) || (*s == '.' && !(s > text && isdigit((unsigned char)s[-1]) && isdigit((unsigned char)s[1])));
}
/* the text, a sentence or a part of one at a time: a long one is cut at its commas */
static List clauses_of(const char *text) {
    List clauses = {0};
    bool in_text = false; /* `"units."` ends nothing */
    for (const char *s = text, *start = text;; s++) {
        in_text ^= *s == '"';
        if (*s && *s != '\n' && (in_text || !ends_sentence(text, s))) continue;
        if (s > start) {
            const char *clause = copy(start, s - start);
            const Line line = {.text = clause};
            const List parts = tokens_of(&line, clause).length > LONGEST_CLAUSE ? cut_at(clause, ",") : (List){0};
            if (parts.length) push_all(&clauses, &parts);
            else push(&clauses, (void *)clause);
        }
        if (!*s) return clauses;
        start = s + 1;
    }
}
/* how long the joint at S is that parts what is asked: a comma, `and` or `then`; 0 when none is there */
static size_t joint_at(const char *clause, const char *s) {
    if (!*s || *s == ',') return 1;
    return s == clause || s[-1] == ' ' ? opens(s, "and ") ?: opens(s, "then ") : 0;
}
/* the parts of a request, each looked up alone: its sentences, cut at commas and at `and` and `then` */
static List parts_of(const char *text) {
    List parts = {0};
    const List clauses = clauses_of(text);
    each(const char, clause, &clauses)
        for (const char *s = clause, *start = clause;; s++) {
            const size_t joint = joint_at(clause, s);
            if (!joint) continue;
            const char *part = trimmed(start, s);
            if (part) push(&parts, (void *)plainly(part));
            if (!*s) break;
            start = s + joint, s = start - 1;
        }
    return parts;
}
