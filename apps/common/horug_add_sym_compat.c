#include "horug/horug_map/horug_add_sym.h"

#include <stdlib.h>
#include <string.h>

/* v1.0.3 state creation does not initialize map.total_nodes. Initialize an
   empty map here and always terminate each linked-list node. */
horug_map_node *horug_add_sym(
    horug_map_ll *map,
    char *sym,
    bool debug)
{
    (void)debug;
    if (map == NULL || sym == NULL) {
        return NULL;
    }

    if (map->head == NULL) {
        map->head = NULL;
        map->tail = NULL;
        map->total_nodes = 0;
    } else if (map->tail == NULL || map->total_nodes <= 0) {
        return NULL;
    }

    horug_map_node *node = calloc(1, sizeof(*node));
    if (node == NULL) {
        return NULL;
    }
    size_t length = strlen(sym);
    node->sym = malloc(length + 1);
    if (node->sym == NULL) {
        free(node);
        return NULL;
    }
    memcpy(node->sym, sym, length + 1);
    node->trans = -1;

    if (map->head == NULL) {
        map->head = node;
    } else {
        map->tail->next = node;
    }
    map->tail = node;
    map->total_nodes++;
    return node;
}
