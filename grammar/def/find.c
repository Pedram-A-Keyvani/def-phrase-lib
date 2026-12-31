/* `def-phrase find`, `plan` and `index`: the phrases that say what is asked for in plain words, and the lines to write.
 * Each file says one part of it; together they are one piece of C. */
#include "def.h"
#include <ctype.h>
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include "find/finding.h"
#include "find/maps.c"     /* what is looked up many times, by its text */
#include "find/words.c"    /* the words of a text, and how alike two are */
#include "find/comments.c" /* what is written over a phrase */
#include "find/index.c"    /* the find index of each library, read */
#include "find/seeds.c"    /* the phrases, by the words that find them */
#include "find/best.c"     /* the phrases that say most of what is asked */
#include "find/fits.c"     /* a clause written as a phrase */
#include "find/shapes.c"   /* the phrases worth trying for a clause */
#include "find/request.c"  /* what is asked, said more as phrases say it */
#include "find/clauses.c"  /* the lines that say a clause */
#include "find/rewrites.c" /* what a line that nothing reads may have meant */
#include "find/json.c"     /* what is found, for a tool */
#include "find/answer.c"   /* `find` */
#include "find/spoken.c"   /* a request as one says it, cut into steps */
#include "find/planning.h"
#include "find/meant.c"    /* `it`, `1 to 10`, `add 5 to the total` */
#include "find/parts.c"    /* the lines of one part of a step */
#include "find/newword.c"  /* a new word for a step no phrase says */
#include "find/steps.c"    /* a step, written */
#include "find/plan.c"     /* `plan`: the steps of a program */
#include "find/draft.c"    /* the program they make */
#include "find/pages.c"    /* `index`: the phrases as a page, and each library's index */
