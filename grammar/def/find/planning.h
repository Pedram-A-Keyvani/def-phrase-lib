/* A step of a plan, and what was written for it. */
typedef struct {
    const char *step;   /* the sentence of the plan */
    int depth;          /* how far in its lines go */
    List lines;         /* of Fit: their text indented from the depth */
    List left;          /* of char: its words no line says */
    bool found;         /* every part of it was written as phrases */
    List phrases;       /* of Hit: those closest to it */
    Fit *asked, *asked_if; /* a question it starts with: `QUESTION?`, and `if QUESTION` when an `otherwise` follows */
    const char *said;   /* for a step no phrase says: what the comment says under it */
    const char *define, *line_for; /* and a new word that would say it, `the bmi of HEIGHT and WEIGHT`, with its line */
    List line_uses;     /* of char: the resources its def and its line need: `NAME is` for `bmi is ...`, flags for `BMI is a word` */
    const char *literal; /* the words in capitals its new word has, which are no places: `BMI` */
    const char *describe; /* what the new word's body says until it is written: `describe how you want to calculate BMI` */
} Planned;
static Planned *planned_step(const char *step, int depth) {
    Planned *planned = take(sizeof *planned);
    *planned = (Planned){.step = step, .depth = depth, .found = true};
    return planned;
}
static const char *line_text(const Planned *step, size_t l) { return ((const Fit *)step->lines.at[l])->text; }
static bool is_name(const char *word) { return has(&plan->names, word); }
