/* Where a program starts: at the top of its file. What happens is told first, and the words it is told in come under it. */
#include "def.h"
#include <string.h>

/* the first word written in FILE, as `def half of N` is; not one that a sentence makes, as `A horse has name and odds.` does */
static const Line *first_word_of(const Program *program, const Source *file) {
    const Line *first = NULL;
    for (size_t i = 0; i < program->words.length; i++) {
        const Word *word = program->words.at[i];
        const Line *header = word->line;
        if (!header || header->source != file || header->indent || header->also || word->within) continue;
        size_t language = word->language ? strlen(word->language) : 0;
        bool declared = language && !strncmp(header->text, word->language, language) && header->text[language] == ' ';
        if (declared && (!first || header->number < first->number)) first = header;
    }
    return first;
}
/* LINES are the program's own when they are `main`: the kernel has other lines read too, as what a word proves. What runs while
 * compiling is no story: a hook's lines, with those of other files around them; nor is `Shared visits is 0`, a name for the whole file. */
static void story_first(const Program *program, const List *lines) {
    if (lines != &program->main || program->reached_only) return;
    const Line *word = first_word_of(program, program->top);
    if (!word) return;
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        if (line->source == program->top && line->number > word->number && !fact_in(&line->facts, "for the whole file"))
            fail(line, "a program starts at the top of its file, and its words come under it: move this above `%s`, line %d", word->text, word->number);
    }
}
