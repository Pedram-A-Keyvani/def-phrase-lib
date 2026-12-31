static void map_grow(Map *map) {
    size_t room = map->room ? map->room * 2 : 64;
    const char **keys = take(room * sizeof *keys);
    void **values = take(room * sizeof *values);
    for (size_t i = 0; i < map->room; i++) {
        if (!map->keys[i]) continue;
        size_t at = (size_t)hash_of(map->keys[i], HASH) & (room - 1);
        while (keys[at]) at = (at + 1) & (room - 1);
        keys[at] = map->keys[i], values[at] = map->values[i];
    }
    map->keys = keys, map->values = values, map->room = room;
}
static void *map_get(const Map *map, const char *key) {
    if (!map->room) return NULL;
    size_t at = (size_t)hash_of(key, HASH) & (map->room - 1);
    while (map->keys[at]) {
        if (!strcmp(map->keys[at], key)) return map->values[at];
        at = (at + 1) & (map->room - 1);
    }
    return NULL;
}
static void map_put(Map *map, const char *key, void *value) {
    if ((map->length + 1) * 10 >= map->room * 6) map_grow(map);
    size_t at = (size_t)hash_of(key, HASH) & (map->room - 1);
    while (map->keys[at]) {
        if (!strcmp(map->keys[at], key)) { map->values[at] = value; return; }
        at = (at + 1) & (map->room - 1);
    }
    map->keys[at] = key, map->values[at] = value, map->length++;
}
/* the list MAP has for KEY, a new one the first time */
static List *list_in(Map *map, const char *key) {
    List *list = map_get(map, key);
    if (!list) list = take(sizeof *list), map_put(map, key, list);
    return list;
}
static void push_once(List *list, const void *item) {
    for (size_t i = 0; i < list->length; i++)
        if (list->at[i] == item) return;
    push(list, (void *)item);
}
static bool has(const List *keys, const char *key) {
    for (size_t i = 0; i < keys->length; i++)
        if (!strcmp(keys->at[i], key)) return true;
    return false;
}
static void push_all(List *list, const List *more) {
    for (size_t i = 0; i < more->length; i++) push(list, more->at[i]);
}
