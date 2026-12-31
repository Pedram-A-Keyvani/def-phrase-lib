/* What the files of `find` and `plan` share. */

/* A string map, open addressed, for the lookups made many times: phrase keys, index entries,
 * package folders and the words of the indexes. Everything lives until def-phrase exits. */
typedef struct { const char **keys; void **values; size_t room, length; } Map;

/* a phrase as the find index of its package has it */
typedef struct IndexEntry {
    const char *phrase;
    const Package *package;
    List description, example, aliases; /* of char: their words */
    bool last; /* the index says `last`: its words are for writing other chapters, and are offered after theirs */
} IndexEntry;

/* a phrase that says something of what is asked */
typedef struct {
    const Word *word;
    size_t k; /* which of its phrases */
    const char *phrase, *path;
    int number;
    bool in_scope;
    bool literal; /* a word of the query is a word of the phrase itself, written the same, nearly, or another word for it */
    int matched;  /* how many words of the query are words of the phrase */
    int covered;  /* how many are words of the phrase, its places, or what its comment says it does */
    double score;
    const IndexEntry *index;
} Hit;

/* a word of phrases, each once however many phrases have it */
typedef struct {
    Kind kind;
    const char *text;        /* in lower case */
    bool counts;             /* it is more than a little word */
    size_t number;           /* which of them it is */
    List shapes;             /* of Shape: the phrases it finds */
    unsigned long long mark; /* the last clause that asked for it */
} PhraseWord;

/* a phrase to write a line with */
typedef struct {
    const Word *word;
    size_t k;                /* which of its phrases */
    const Tokens *pattern;
    PhraseWord **words;      /* of the pattern, NULL for a place */
    bool only_little;        /* `NAME is VALUE`: all of its little words must be written */
    bool in_scope;
    bool block;              /* the lines below it are a part of it */
    unsigned long long mark; /* the last clause that found it */
} Shape;

/* a line to write, or a part of one */
typedef struct Fit {
    double score;
    const Shape *shape;      /* NULL: the words as written */
    const char *text;        /* the line it gives */
    List uses;               /* of char: the files it needs that the asking file does not use */
    const char *named;       /* the name it gives a value, when it names one: `ask for weight` names `weight` */
    const char *named_from;  /* the words it was named from, when they were more: `tip percent` */
} Fit;

/* a clause of what is asked, and what was found for its words so far */
#define LONGEST_CLAUSE 32
typedef struct {
    Token *tokens;
    bool *little;            /* of each token: whether it is a little word */
    double **likes;          /* of each token: how well it is each word of phrases, see like_to */
    int length;
    List shapes;             /* of Shape */
    Fit **best;              /* [from * (length + 1) + to]: the best phrase for the words from..to, or NULL */
    Fit **written;           /* and those words as they are written, NULL until asked for */
    char *done;
    const char *from;        /* the asking file, for the names of resources */
} Clause;

/* who asks: what was worked out for them is kept while it is the same */
typedef struct { Program *program; long version; const Source *source, *words_of; bool sees_all, valid; } Asker;

/* what a plan says so far, while one is drafted: see plan.c */
typedef struct {
    Program *program;
    const Line *asking;
    List shapes;
    const char *from;        /* the asking file */
    const char *name;        /* the last value named: what `it` is */
    const char *recent;      /* the same, for a place the words leave out; NULL when they say it */
    List names, numbers;     /* the names it gave, and those of numbers: `total is 0` */
    List aliases;            /* the words a name was made from, then the name: `tip percent`, `percent` */
    bool of_def;             /* it is of a def's body */
    List places;             /* and that def's places, as it writes them: `WEIGHT` */
} Planning;
static Planning *plan; /* NULL when none is */
