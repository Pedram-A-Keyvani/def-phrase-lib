/* What the files of the reader share: a line that is being read, and its groupings. */

/* Which library's word to take where two words are written alike: `prefer A, B` for the lines after it,
 * `from A:` for the lines under it, `(... from A)` inside the brackets. The nearest choice comes first. */
typedef struct Choice {
    List sources;               /* of Source, the first preferred */
    const struct Choice *outer; /* the choice around this one */
    const Source *seen_from;    /* the file whose lines `hidden` was worked out for */
    const Word *seen_within;    /* and the word they are in, which may have words of its own */
    char *hidden;               /* for each word: another word written alike comes first */
} Choice;
typedef struct { int open, start, end; Choice *choice; } Chosen; /* a bracket that chooses: where it opens, and the part read in it */
#define MOST_CHOSEN 16
typedef struct { const char *name, *thing; const Line *line; } Brought; /* a name that is one only here, what it is read as, and the line that brought it in */
typedef struct Reading {
    Program *program; Scope *scope; Line *line; Tokens tokens; List **memo; char *done; long steps;
    Choice *choice; /* what the line's place chose */
    Chosen chosen[MOST_CHOSEN];
    int chosen_count;
    List withins; /* of Within: how words are said inside a question */
    List sayable; bool looked; /* of Sayable: the words the line may say, once looked for */
    List own; /* of Brought: the names that a phrase around this part brought in (own.c) */
} Reading;

typedef struct Alt Alt;
struct Alt {
    What what;
    const char *text;   /* a literal or a name, as written */
    Word *word;         /* the word, for a phrase */
    int naming;         /* 1 + the place that has its name, or 0 */
    Alt *at[8];
    List items;         /* of Alt: a list's */
    Node *made;         /* NAME[K]..., read as it stands */
    Alt *twin;          /* for a name that a phrase reads too, as `x²`: the phrase, and for the phrase the name */
    const Word *says;   /* the word of that phrase */
    int from, to, split, said_once;
    const char *canon, *pretty;
    Kinds gives;
    bool step, paren, join, open_left, open_right, each, bare; /* bare: `each card in hand` alone; each: `the value of each card in hand`, a list of one for each */
    char role, sign;    /* role: 'c' a choice, 'l' both/either/not, 's' a sign or comparison, 'q' a question, 'p' another phrase, 'o' a step or the kernel's */
};
#define MOST_READINGS 96

/* ---- how the lines are being read now: `reading_remembers` has each of these */
static Choice *preferred; /* the choice for the lines being read now */
/* when no reading fits a line, it is read again: 1 lets any kind into a place, and running checks it
 * with its own message; 2 lets a step into a place, and the line fails saying where steps go */
static int loose;
/* a sentence that does not read is read again, with a phrase that starts with a word ending at the nearest name:
 * `the hand of player is bust` is `(the hand of player) is bust`. So what read before reads as it did */
static bool ends_near;
static bool limits_off; /* a line that no grouping within the limits reads is read without them, to say which one it is over */
/* lines read as one, with a `\n` mark where each ends: a phrase with a block in its middle, as
 * `if Q THEN otherwise ELSE` over `if Q`, its lines, `otherwise`, and its lines */
static bool joined;
static bool no_lines_needed; /* the question being read may have no lines under it */

static Choice *choice_for(const Reading *r, int from, int to);
static Kinds def_gives(const Program *program, const Word *word, int depth);
static List *readings(Reading *r, int from, int to);
static List statements(Program *program, List *lines, Scope *scope);
static Node *body_read(Program *program, const Word *word);
static Node *built(Reading *r, Alt *alt);
static Node *expression(Reading *r, int from, int to);
static Node *line_alone(Program *program, const Word *word, Line *line);
static Reading apart(Reading *r, Line *line, const char *text);
static bool has_fact(const Word *word, const char *name);
static bool hidden(Reading *r, size_t number, int from, int to);
static bool number_from(Program *program, const Word *word, const double *given, const bool *known, const Node *body, int *steps, double *out);
static bool same_shape(const Word *a, const Word *b);
static bool steps_at(const Word *word, int n);
static const Alt *two_meanings(const Alt *a, const Alt *b);
static const char *part_text(const Reading *r, int from, int to);
static const char *shown(const Word *word);
static int rank_of(const Choice *choice, const Source *source);
static size_t capitals(const char *text);
static void args_of(const Reading *r, const Chooser *chooser, const int *ends, const char **args);
static void check_each(const Reading *r);
static void placed(Node *node, int from, int at, int up, int to);
static void one_for_each(Reading *r, int from, int to, List *out);
static Node *with_slope(Reading *r, Node *node);
static void with_own_name(Reading *r, int from, int to, List *out);
static Reading read_whole(Program *program, Scope *scope, Line *line, Statement *statement);
static const char *reading_of(Program *program, const Scope *scope, const Line *line, const char *text, bool block);
static void reading_remembers(void);
