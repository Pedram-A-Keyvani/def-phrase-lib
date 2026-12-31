/* A request said as one says it, made the steps of a plan: `i give two inputs, one is the height and the
 * other one is the weight, and i want you to calculate the BMI` is `ask for the height and the weight`,
 * then `calculate the BMI`. */
/* how much of S is one of STARTS, the first of them that it starts with; 0 when none is */
static size_t opens_with(const char *s, const char *const *starts, size_t count) {
    for (size_t i = 0; i < count; i++)
        if (opens(s, starts[i])) return strlen(starts[i]);
    return 0;
}
/* S without what a request starts with: `i want you to`, `please`, `then` */
static const char *without_lead(const char *s) {
    static const char *leads[] = {"i want you to ", "i would like you to ", "i'd like you to ", "i need you to ", "i want to ", "i need to ",
                                  "i would like to ", "i'd like to ", "you should ", "you need to ", "can you ", "could you ", "please ",
                                  "and then ", "then ", "and ", "so ", "also ", "first ", "next ", "finally ", "after that ", "lastly "};
    for (;;) {
        while (isspace((unsigned char)*s) || *s == ',') s++;
        const size_t lead = opens_with(s, leads, COUNT(leads));
        if (!lead) return s;
        s += lead;
    }
}
/* whether a clause says how the values are, not what to do: `the numbers are in SI` */
static bool remark(const char *clause) {
    static const char *about[] = {"the numbers ", "numbers ", "the values ", "values ", "the inputs ", "inputs ", "the units ", "units ", "all ", "everything ", "they "};
    static const char *ways[] = {"are in ", "are given in ", "are measured in ", "is in ", "are all in ", "are metric", "are in si"};
    for (size_t a = 0; a < COUNT(about); a++) {
        const size_t n = opens(clause, about[a]);
        if (n && opens_with(clause + n, ways, COUNT(ways))) return true;
    }
    return false;
}
/* what a step asks to be worked out, `the BMI` of `calculate the BMI`; NULL when it asks for none */
static const char *to_work_out(const char *step) {
    static const char *verbs[] = {"calculate ", "compute ", "work out ", "figure out ", "find out ", "determine "};
    const size_t n = opens_with(step, verbs, COUNT(verbs));
    return n ? step + n : NULL;
}
/* whether S starts another thing said: `i ...`, `you ...`, `then ...`, a verb a request starts with, or a remark */
static bool starts_clause(const char *s) {
    static const char *starts[] = {"i ", "i'", "you ", "it ", "they ", "then ", "also ", "finally ", "after that ", "say ", "show ", "print ", "ask ", "tell "};
    return opens_with(s, starts, COUNT(starts)) || without_lead(s) != s || to_work_out(s) || remark(s);
}
/* how long the joint at S is that parts two things said: `then`, or an `and` that starts another; else 0 */
static size_t clause_joint(const char *s) {
    static const char *thens[] = {", and then ", " and then ", ", then ", "; then "}, *ands[] = {", and ", " and "};
    const size_t then = opens_with(s, thens, COUNT(thens)), and = then ? 0 : opens_with(s, ands, COUNT(ands));
    return then ? then : and && starts_clause(s + and) ? and : 0;
}
static void push_clause(List *clauses, const char *from, const char *to) {
    const char *clause = without_lead(copy(from, to - from));
    size_t end = strlen(clause);
    while (end && (isspace((unsigned char)clause[end - 1]) || clause[end - 1] == ',')) end--;
    if (end) push(clauses, copy(clause, end));
}
/* the clauses of a sentence, each a step: cut at `then`, and at an `and` that starts another thing said,
 * `and i want ...`, `and the numbers are in SI`; not in a text, nor in a list, `the sum, the count, and the largest` */
static List clauses_said(const char *sentence) {
    List clauses = {0};
    const char *start = sentence, *s = sentence;
    bool in_text = false;
    while (*s) {
        in_text ^= *s == '"';
        const size_t joint = in_text ? 0 : clause_joint(s);
        if (joint) push_clause(&clauses, start, s), start = s + joint;
        s += joint ? joint : 1;
    }
    push_clause(&clauses, start, s);
    return clauses;
}

/* `the height and the weight` of `the height and the weight are the inputs`; NULL when CLAUSE does not end so */
static const char *before_given(const char *clause) {
    static const char *ends[] = {" are the inputs", " are inputs", " are given", " are the input", " is the input", " is given"};
    const size_t length = strlen(clause);
    for (size_t e = 0; e < COUNT(ends); e++) {
        const size_t n = strlen(ends[e]);
        if (length > n && !strcasecmp(clause + length - n, ends[e])) return copy(clause, length - n);
    }
    return NULL;
}
/* what comes after `inputs, ` or `numbers: ` at S; NULL when none is there */
static const char *after_kind(const char *s) {
    static const char *kinds[] = {"inputs", "input", "numbers", "number", "values", "value", "things"};
    for (size_t k = 0; k < COUNT(kinds); k++) {
        const size_t n = opens_word(s, kinds[k]);
        if (n) return s + n + strspn(s + n, ",: \t\n");
    }
    return NULL;
}
/* SAID without a count and what is counted, `two inputs, ` */
static const char *without_count(const char *said) {
    const char *after = after_kind(said), *word = said + strcspn(said, " \t\n");
    if (after) return after;
    word += strspn(word, " ");
    after = after_kind(word);
    return after ? after : word;
}
/* `the height and the weight` of `one is the height and the other one is the weight`; NULL when it is not said so */
static const char *one_and_other(const char *said) {
    static const char *firsts[] = {"one is ", "the first is ", "the first one is ", "first is ", "first "};
    static const char *seconds[] = {" and the other one is ", " and the other is ", " and the second one is ", " and the second is ", " and the other ", " and second is ", " and second "};
    for (size_t f = 0; f < COUNT(firsts); f++) {
        const char *one = said + opens(said, firsts[f]);
        for (size_t s = 0; one > said && s < COUNT(seconds); s++) {
            const char *other = find_letters(one, seconds[s]);
            if (other) return form("%.*s and %s", (int)(other - one), one, other + strlen(seconds[s]));
        }
    }
    return NULL;
}
/* the values a clause says are given, said as a list: `the height and the weight` of `i give two inputs,
 * one is the height and the other one is the weight`, `the inputs are ...`, `... are the inputs`; NULL when it says none */
static const char *given_values(const char *clause) {
    static const char *givers[] = {"i give ", "i'll give ", "i will give ", "i enter ", "i type ", "i input ", "i provide ", "i pass ",
                                   "the user gives ", "the user enters ", "the user types ", "it takes ", "it gets ", "the inputs are ", "the input is "};
    const size_t giver = opens_with(clause, givers, COUNT(givers));
    if (!giver) return before_given(clause);
    const char *said = clause + giver, *rest = without_count(said), *both = one_and_other(rest);
    return both ? both : *rest ? rest : *said ? said : NULL; /* `i enter a number`: a number */
}

/* the parts of a sentence: cut at its commas, but not inside brackets or a text */
static List commas_of(const char *sentence) {
    List parts = {0};
    int deep = 0;
    bool in_text = false;
    for (const char *s = sentence, *start = s;; s++) {
        in_text ^= *s == '"';
        if (!in_text && (*s == '(' || *s == '[')) deep++;
        if (!in_text && (*s == ')' || *s == ']') && deep) deep--;
        if (*s && (*s != ',' || in_text || deep)) continue;
        char *part = trimmed(start, s);
        if (part) push(&parts, part);
        if (!*s) return parts;
        start = s + 1;
    }
}
/* the parts, with `the average and the smallest of them` as two */
static List parts_at_and(const List *said) {
    List parts = {0};
    each(const char, one, said) {
        const char *part = one, *and;
        while (!strchr(part, '"') && (and = find_letters(part, " and the "))) push(&parts, copy(part, and - part)), part = and + strlen(" and ");
        push(&parts, (void *)part);
    }
    return parts;
}
static const char *last_of(const char *text, const char *said) {
    const char *last = NULL;
    for (const char *t = text; (t = find_letters(t, said)); t++) last = t;
    return last;
}
/* whether PART names a value and no more: `the count` */
static bool names_a_value(const char *part) {
    int spaces = 0;
    for (const char *s = part; *s; s++) spaces += *s == ' ';
    return opens(part, "the ") && !find_letters(part, " of ") && !strchr(part, '"') && spaces <= 2;
}
/* PARTS of a sentence that name values one after another, all of what the last says it is of, with
 * the verb of the first: `say the sum`, `the count`, `and the largest of them` are `say the sum of
 * them`, `say the count of them`, `say the largest of them`. Else SAID as it is. */
static List shared_of(List said) {
    const List parts = parts_at_and(&said);
    if (parts.length < 2 || opens(parts.at[0], "if ") || opens(parts.at[0], "otherwise")) return said;
    const char *first = parts.at[0], *the = find_letters(first, " the "), *of = last_of(parts.at[parts.length - 1], " of ");
    if (!of || !the || find_letters(first, " of ")) return said;
    List out = {0};
    for (size_t i = 0; i < parts.length; i++) {
        const char *part = i ? parts.at[i] : the + 1;
        const size_t and = opens(part, "and ");
        if (i + 1 == parts.length) part = copy(part, of - part);
        if (!names_a_value(part + and)) return said;
        push(&out, (void *)form("%.*s %s %s", (int)(the - first), first, part + and, of + 1));
    }
    return out;
}
