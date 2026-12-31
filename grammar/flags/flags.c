/* The flags that make other words of the one they are written in (grammar/flags/flags.def): each gives the lines that are read in the
 * place of the word's own. It is all done while compiling, so the app has plain words. */
#include <ctype.h>

/* TEXT with each NAME that is a word of its own written as VALUE; a text in quotes stays as it is, unless IN_TEXTS */
static const char *flag_written(const char *text, const char *name, const char *value, bool in_texts) {
    Text out = {0};
    size_t length = strlen(name);
    bool quoted = false;
    add(&out, "%s", "");
    for (const char *at = text; *at;) {
        quoted ^= *at == '"';
        bool starts = at == text || !(isalnum((unsigned char)at[-1]) || at[-1] == '_'), here = starts && !strncmp(at, name, length);
        if (here && (in_texts || !quoted) && !(isalnum((unsigned char)at[length]) || at[length] == '_')) add(&out, "%s", value), at += length;
        else add(&out, "%c", *at++);
    }
    return out.at;
}

/* `for each NAMES in [a b, c d]`: the word once for each item, with NAMES written as the words of that item, in its phrase and in all under it */
static void one_for_each(Hook *self, const char *names, const char *items) {
    size_t length = strlen(items);
    if (length < 3 || items[0] != '[' || items[length - 1] != ']') fail(self->line, "write `for each NAME in [a, b]`");
    char *name[8], *rest, *left;
    int count = 0;
    bool more = false; /* with another of these the word is one for each pair: lists of phrases show it once, as it is written (find.c) */
    for (size_t i = 0; i < self->line->about && !more; i++) more = !strncasecmp(((Line *)self->line->below.at[i])->text, "for each ", 9);
    for (char *one = strtok_r(copy(names, strlen(names)), " ", &rest); one && count < 8; one = strtok_r(NULL, " ", &rest)) name[count++] = one;
    for (char *item = strtok_r(copy(items + 1, length - 2), ",", &left); item; item = strtok_r(NULL, ",", &left)) {
        Line *made = self->line;
        char *value = strtok_r(item, " ", &rest);
        for (int n = 0; n < count; n++, value = strtok_r(NULL, " ", &rest)) {
            if (!value) fail(self->line, "each item needs one word for each name");
            made = hook_substitute(made, 0, name[n], value);
        }
        if (more && !fact_in(&made->facts, "one of")) {
            List facts = {0};
            for (size_t i = 0; i < made->facts.length; i++) push(&facts, made->facts.at[i]);
            made->facts = facts;
            keep_fact(&made->facts, "one of", self->phrase, self->line);
        }
        push(&self->replace, made);
    }
}

/* LINE and all under it with NAME written as VALUE, but not in a text in quotes */
static Line *without_place(const Line *line, const char *name, const char *value) {
    Line *made = take(sizeof *made);
    *made = *line, made->text = flag_written(line->text, name, value, false), made->below = (List){0};
    for (size_t i = 0; i < line->below.length; i++) push(&made->below, without_place(line->below.at[i], name, value));
    return made;
}
/* what is under HEADER, with PHRASE for its body: a word that has words in it is said, not copied with them */
static List said_in_full(const Line *header, const char *phrase) {
    List below = {0};
    Line *said = take(sizeof *said);
    bool body = false, over = false;
    for (size_t i = 0; i < header->below.length; i++) {
        Line *line = header->below.at[i];
        over |= i >= header->about && is_title(line->text);
        if (i < header->about || over) { push(&below, line); continue; }
        if (!body) *said = *line, said->text = phrase, said->below = said->pieces = (List){0}, said->about = 0, said->nested = false, push(&below, said);
        body = true;
    }
    return below;
}
/* `REST is 0 when left out`: the word as it is, and one whose phrase has no REST and whose lines have 0 for it */
static void left_out(Hook *self, const char *name, const char *value) {
    if (self->word->reads != BODY_WORDS) fail(self->line, "%s cannot be left out here: only a word whose body is lines of def-phrase may say what a place is then", name);
    if (!self->line->below.length) fail(self->line, "the word %s may be left out of needs its body right under it", name);
    Tokens phrase = tokens_of(self->line, self->phrase);
    Text rest = {0};
    bool there = false, nested = false;
    for (int t = 0; t < phrase.length; t++) {
        if (phrase.at[t].kind == WORD && !strcmp(phrase.at[t].text, name)) there = true;
        else add(&rest, "%s%s", rest.length ? " " : "", phrase.at[t].text);
    }
    if (!there) fail(self->line, "%s is no place of the phrase, so it cannot be left out", name);
    Line *made = without_place(self->line, name, value);
    made->text = form("%.*s%s", (int)(strlen(self->line->text) - strlen(self->phrase)), self->line->text, rest.length ? rest.at : "");
    made->facts = (List){0};
    keep_fact(&made->facts, "left out", name, self->line); /* two ways to read a sentence: the one that leaves out less is taken (read/alike.c) */
    for (size_t i = 0; i < made->below.length; i++) nested |= ((Line *)made->below.at[i])->nested;
    if (nested) made->below = said_in_full(made, flag_written(self->phrase, name, form("(%s)", value), true));
    push(&self->replace, self->line);
    push(&self->replace, made);
}
