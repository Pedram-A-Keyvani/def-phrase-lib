/* Reading a line: every way the words could group it is listed, and the one way that gives each
 * word what it takes, in the shape its words have, is the reading. A name the body sets is that variable.
 * Each file says one part of it, in the order a line goes through them; together they are one piece of C. */
#include "def.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "read/reading.h"
#include "read/values.c"    /* the small parts of a line: names, tables, words taken as written */
#include "read/fits.c"      /* what a place takes, and what a word gives */
#include "read/limits.c"    /* a number that no place takes: `REST is less than 100` */
#include "read/phrases.c"   /* the groupings of a line, by the words it may say */
#include "read/each.c"      /* `the value of each card in hand that is red` */
#include "read/own.c"       /* `∫ x² dx from 0 to 3`: a name that is one only in a part of its phrase */
#include "read/slopes.c"    /* how fast a formula grows, for `d/dx` */
#include "read/alike.c"     /* two words written alike, and which one is meant */
#include "read/names.c"     /* the names that lines set */
#include "read/before.c"    /* `it did not work?`, `until it ...` */
#include "read/formulas.c"  /* a line written with signs */
#include "read/why.c"       /* why a line cannot be read */
#include "read/sentences.c" /* a sentence after another */
