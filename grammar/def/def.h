/* def-phrase: its reader, and the commands and errors that know it. Hooks of grammar/def/def.def
 * include these files; they are written against the kernel's def-phrase.h. */
#ifndef DEF_H
#define DEF_H
#include "def-phrase.h"
/* All of it is `static`: the hooks of many files are joined in one compiler, where a name is one thing. */

/* A statement whose line says which file's word to take where two words are written alike: the
 * fact `prefer` for the lines after it in its block, `prefer below` for the lines under it, and
 * `prefer within` for the words `part` takes, in brackets. `files` names them, first the one
 * taken first; it and `part` are as the hook wrote them, the names of `words` in them. The
 * statements are declared in grammar/statements/statements.def; def-phrase knows them by these facts. */
typedef enum { PREFER_AFTER, PREFER_BELOW, PREFER_WITHIN } Prefers;
typedef struct { Tokens words; const char *const *names; Prefers prefers; const char *files, *part; struct Source *home; } Chooser;

/* read.c: lines of def-phrase, made a tree */
static List read_body(Program *program, const Word *word, List *lines, Scope *scope);
static bool asks_before(const Word *word); /* a question about the line before it: `it did not work?` */
static bool repeats_before(const Word *word); /* the line before it, done again: `until it ...` */
static bool reads_each(const Word *word); /* a list of one for each: `MADE each ITEM in ITEMS` */
static const char *said_phrase(const Word *word, size_t k); /* a phrase of it, as a line says it */
/* show.c: `def-phrase read`, and how a line was grouped, said with an error */
static void show_reading(Program *program);
static const char *read_as(const Program *program, const Line *line, const Node *node);
/* check.c: `def-phrase check`, what could be cleaner in the program's own words; 1 when there is something */
static int check_program(Program *program);
/* find.c: `def-phrase find`, and the phrases a line that nothing reads may have meant */
static void find_words(Program *program, const char *query, bool json); /* json: one JSON object, for a tool */
static void index_words(Program *program, bool for_models); /* every phrase of the libraries, as a page to read; for a model, how the language reads first */
static void write_indexes(Program *program); /* `def-phrase index --write`: write each library package's standard find index */
static void plan_words(Program *program, const char *plan, bool json); /* `def-phrase plan`: a program drafted from a plan */
static void help_commands(void); /* `def-phrase help`: the commands of the language */
/* describe.c: `def-phrase describe`, a draft of the comment over the def at line AT of the program's file */
static void describe_def(Program *program, const char *at, bool json);
static const char *suggest(Program *program, const Line *line); /* "" when nothing is close */
/* a line nothing reads, written as phrases would say it: the best first, each with the resources it needs */
typedef struct { const char *text, *uses; } Rewrite;
static List rewrites_of(Program *program, const Line *line, size_t most);
/* `the`, `a` or `an` */
static bool article(const Token *token) {
    return token->kind == WORD && (!strcasecmp(token->text, "the") || !strcasecmp(token->text, "a") || !strcasecmp(token->text, "an"));
}
/* read/formulas.c: TEXT written as a formula (`√(dx² + dy²)`), with the resource it needs in USE (NULL when
 * the program has it); TEXT itself when it reads and no phrase of it is a formula; NULL when it does
 * not read */
static const char *formula_of(Program *program, const char *text, const char **use);
static bool reads_as_written(Program *program, const char *text); /* TEXT reads as a line, its names those the program sets and words no phrase has */
#endif
