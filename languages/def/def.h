/* def-lang: its reader, and the commands and errors that know it. Hooks of languages/def.def
 * include these files; they are written against the kernel's deflang.h. */
#ifndef DEF_H
#define DEF_H
#include "deflang.h"

/* read.c: lines of def-lang, made a tree */
List read_body(Program *program, List *lines, Scope *scope);
/* show.c: `deflang read`, and how a line was grouped, said with an error */
void show_reading(Program *program);
const char *read_as(const Program *program, const Line *line, const Node *node);
/* check.c: `deflang check`, what could be cleaner in the program's own words; 1 when there is something */
int check_program(Program *program);
/* find.c: `deflang find`, and the phrases a line that nothing reads may have meant */
void find_words(Program *program, const char *query);
void index_words(Program *program); /* every phrase of the libraries, as a page to read */
const char *suggest(Program *program, const Line *line); /* "" when nothing is close */
/* a line nothing reads, written as phrases would say it: the best first, each with the `use` lines it needs */
typedef struct { const char *text, *uses; } Rewrite;
List rewrites_of(Program *program, const Line *line, size_t most);
#endif
