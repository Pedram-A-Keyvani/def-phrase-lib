/* The lines of a part in parallel (lib/parallel) run in a process of their own, so they cannot end
 * the word they are in: `finish` there is refused while compiling. */
#include "def.h"
#include <string.h>

static bool in_parallel(const Word *word) {
    const char *phrase = phrase_text(word, 0);
    return !strcmp(phrase, "for each ITEM in ITEMS in parallel BODY") || !strcmp(phrase, "find ITEM in ITEMS in parallel where QUESTION");
}

static void no_ending(const Line *line, const Node *node);
static void no_ending_in(const List *statements) {
    for (size_t i = 0; i < statements->length; i++) {
        const Statement *s = statements->at[i];
        if (s->node) no_ending(s->line, s->node);
        no_ending_in(&s->block);
    }
}
static void no_ending(const Line *line, const Node *node) {
    if (node->what == CALL && node->word->ends) fail(line, "a part in parallel cannot finish the word it is in: its lines run in a process of their own");
    for (int n = 0; n < node->length; n++) no_ending(line, node->at[n]);
    no_ending_in(&node->block);
}

static void parts_checked(const List *statements);
static void parts_in(const Line *line, const Node *node) {
    if (node->what == CALL && in_parallel(node->word))
        for (int n = 0; n < node->length; n++) no_ending(line, node->at[n]);
    for (int n = 0; n < node->length; n++) parts_in(line, node->at[n]);
    parts_checked(&node->block);
}
static void parts_checked(const List *statements) {
    for (size_t i = 0; i < statements->length; i++) {
        const Statement *s = statements->at[i];
        if (s->node) parts_in(s->line, s->node);
        parts_checked(&s->block);
    }
}
