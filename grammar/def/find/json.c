/* What is found, as JSON: for a tool. */
/* TEXT in quotes, as JSON writes a string */
static void json_text(Text *out, const char *text) {
    add(out, "\"");
    for (const unsigned char *s = (const unsigned char *)text; *s; s++) {
        if (*s == '"' || *s == '\\') add(out, "\\%c", *s);
        else if (*s == '\n') add(out, "\\n");
        else if (*s == '\t') add(out, "\\t");
        else if (*s < 0x20) add(out, "\\u%04x", *s);
        else add(out, "%c", *s);
    }
    add(out, "\"");
}
/* `, "KEY": ` and TEXT, with no comma after a bracket */
static void json_key(Text *out, const char *key) {
    add(out, "%s\"%s\": ", strchr("{[", out->at[out->length - 1]) ? "" : ", ", key);
}
static void json_said(Text *out, const char *key, const char *text) {
    json_key(out, key);
    if (text) json_text(out, text);
    else add(out, "null");
}
/* a comma where one belongs, before another of a list */
static void json_next(Text *out) { if (out->at[out->length - 1] != '[') add(out, ", "); }
static void json_texts(Text *out, const char *key, const List *texts) {
    json_key(out, key), add(out, "[");
    each(const char, text, texts) json_next(out), json_text(out, text);
    add(out, "]");
}
static void json_line(Text *out, const char *line, const List *uses) {
    json_next(out), add(out, "{");
    json_said(out, "line", line), json_texts(out, "uses", uses);
    add(out, "}");
}
/* the example at line C of a comment, and what the line after it says it gives */
static void json_example(Text *out, const List *comment, size_t c) {
    static const char arrow[] = "→";
    const char *line = (char *)comment->at[c] + strlen("Example:"), *next = c + 1 < comment->length ? comment->at[c + 1] : "";
    next += strspn(next, " ");
    const char *gives = strncmp(next, arrow, strlen(arrow)) ? NULL : next + strlen(arrow);
    json_next(out), add(out, "{");
    json_said(out, "line", line + strspn(line, " ")), json_said(out, "gives", gives ? gives + strspn(gives, " ") : NULL);
    add(out, "}");
}
/* a phrase as a JSON object: where it is, the resource it needs (null when the file has it), what it does,
 * its examples and the kinds its versions take and give */
static void json_hit(Text *out, const Hit *hit, const char *from) {
    const List comment = about(hit->word, hit->k);
    json_next(out), add(out, "{");
    json_said(out, "phrase", hit->phrase), json_said(out, "file", hit->path);
    json_key(out, "line"), add(out, "%d", hit->number);
    json_said(out, "use", hit->in_scope ? NULL : use_name(from, hit->path)), json_said(out, "does", described(&comment));
    json_key(out, "examples"), add(out, "[");
    for (size_t c = example_in(&comment); c < comment.length; c++)
        if (is_example(comment.at[c])) json_example(out, &comment, c);
    add(out, "]"), json_key(out, "kinds"), add(out, "[");
    for (size_t v = 0; hit->word->reads == BODY_VERSIONS && v < hit->word->versions.length; v++) {
        const char *kinds = ((Version *)hit->word->versions.at[v])->line->text;
        json_next(out), json_text(out, kinds + strspn(kinds, " "));
    }
    add(out, "]}");
}
static void json_hits(Text *out, const List *hits, const char *from) {
    json_key(out, "phrases"), add(out, "[");
    each(const Hit, hit, hits) json_hit(out, hit, from);
    add(out, "]");
}
