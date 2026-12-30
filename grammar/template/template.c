/* The body of a `template` as C (grammar/template/template.def), and of `html`, `css` and `javascript`. The parts of the text are known while compiling, and how long they are,
 * so the word measures the values, takes room once and copies: no text is made on the way to another. */
#include <ctype.h>

typedef struct { List lines; const Line *at; Text text; size_t length; int uses[8]; } Filled; /* text: the part being written; length: of all of them */

static void c_line(Filled *filled, const char *text) { push(&filled->lines, line_of(filled->at, text)); }
static void part_done(Filled *filled) {
    if (!filled->text.length) return;
    Text c = {0};
    for (const unsigned char *s = (const unsigned char *)filled->text.at; *s; s++) /* a number for what a text of C cannot have as it is */
        if (*s < ' ' || *s > '~' || strchr("\"\\?", *s)) add(&c, "\\%03o", *s);
        else add(&c, "%c", *s);
    c_line(filled, form("memcpy(at, \"%s\", %zu), at += %zu;", c.at, filled->text.length, filled->text.length));
    filled->length += filled->text.length, filled->text = (Text){0};
}
/* which place the text at S names, or -1. `NUMBERth` names NUMBER; `NAMES` does not name NAME */
static int place_named(const Word *word, const char *start, const char *s) {
    #define IN_A_NAME(c) (isupper((unsigned char)(c)) || isdigit((unsigned char)(c)) || (c) == '_')
    if (s > start && (IN_A_NAME(s[-1]) || islower((unsigned char)s[-1]))) return -1;
    for (int n = 0; n < word->takes; n++) {
        size_t length = strlen(word->names[n]);
        if (!strncmp(s, word->names[n], length) && !IN_A_NAME(s[length])) return n;
    }
    return -1;
}
static void lines_as_c(Filled *filled, const Word *word, const List *lines, int margin, int *last) {
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        for (; *last && *last < line->number; ++*last) add(&filled->text, "\n"); /* a blank line too */
        *last = line->number;
        add(&filled->text, "%*s", line->indent - margin, "");
        for (const char *s = line->text; *s;) {
            int n = place_named(word, line->text, s);
            if (n < 0) { add(&filled->text, "%c", *s++); continue; }
            part_done(filled);
            c_line(filled, form("memcpy(at, value%d->at, value%d->length), at += value%d->length;", n, n, n));
            filled->uses[n]++, s += strlen(word->names[n]);
        }
        lines_as_c(filled, word, &line->below, margin, last);
    }
}
static void written_as_c(Word *word, const Line *header) {
    Filled copies = {.at = header}, all = {.at = header};
    const List *body = &word->line->below;
    int margin = ((const Line *)body->at[0])->indent, last = 0;
    lines_as_c(&copies, word, body, margin, &last), part_done(&copies);
    Text given = {0}, length = {0};
    add(&length, "size_t length = %zu", copies.length);
    for (int n = 0; n < word->takes; n++) {
        add(&given, "value, ");
        if (!copies.uses[n]) continue;
        c_line(&all, form("dl_text value%d = dl_shown(%s);", n, word->names[n]));
        add(&length, " + %d * value%d->length", copies.uses[n], n);
    }
    c_line(&all, form("%s;", length.at));
    c_line(&all, "dl_text text = dl_allocate(0, 1, sizeof *text + length);");
    c_line(&all, "*text = (struct dl_text_object){1, length, text->data, 0};");
    c_line(&all, "dl_live++;");
    c_line(&all, "char *at = text->data;");
    for (size_t i = 0; i < copies.lines.length; i++) push(&all.lines, copies.lines.at[i]);
    for (int n = 0; n < word->takes; n++) if (copies.uses[n]) c_line(&all, form("dl_drop(dl_of_text(value%d));", n));
    c_line(&all, "return text;");
    Line *version = line_of(header, form("given %sgives text", word->takes ? given.at : "nothing, "));
    version->below = all.lines;
    word->line->below = (List){0};
    push(&word->line->below, version);
    word->does = CCODE, word->reads = BODY_VERSIONS;
    Version *only = version_added(word, version);
    for (int n = 0; n < word->takes; n++) only->given[n] = "value";
    only->gives = kind_named("text"), push(&only->among, (void *)only->gives);
}
