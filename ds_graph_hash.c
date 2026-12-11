#include "ds_graph_hash.h"
#include "ds_linear.h"

static void copy_str(char *dst, size_t sz, const char *src) {
    if (!dst || sz == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    strncpy(dst, src, sz - 1);
    dst[sz - 1] = '\0';
}

/* =========================================================================
 * HASHING
 * ========================================================================= */

unsigned int hash_string_primary(const char *str, int mod) {
    unsigned long hash = 5381;
    int c;
    while (str && (c = (unsigned char)*str++) != 0) {
        hash = ((hash << 5) + hash) + (unsigned long)toupper(c); /* djb2 */
    }
    return (unsigned int)(hash % (unsigned long)mod);
}

unsigned int hash_string_secondary(const char *str, int mod) {
    unsigned long hash = 0;
    int c;
    while (str && (c = (unsigned char)*str++) != 0) {
        hash = (hash * 31u) + (unsigned long)toupper(c);
    }
    int step_mod = mod > 2 ? mod - 2 : 1;
    return (unsigned int)(1u + (hash % (unsigned long)step_mod));
}

ChainHashTable *cht_create(void) {
    ChainHashTable *ht = (ChainHashTable *)calloc(1, sizeof(ChainHashTable));
    return ht;
}

void cht_clear(ChainHashTable *ht) {
    if (!ht) return;
    for (int i = 0; i < CHAIN_HASH_BUCKETS; i++) {
        ChainNode *cur = ht->buckets[i];
        while (cur) {
            ChainNode *nxt = cur->next;
            free(cur);
            cur = nxt;
        }
        ht->buckets[i] = NULL;
    }
    ht->count = 0;
    ht->collision_count = 0;
}

void cht_free(ChainHashTable *ht) {
    if (!ht) return;
    cht_clear(ht);
    free(ht);
}

bool cht_put(ChainHashTable *ht, const char *key, const char *label, int item_index) {
    if (!ht || !key || !*key) return false;
    unsigned int b = hash_string_primary(key, CHAIN_HASH_BUCKETS);
    ChainNode *cur = ht->buckets[b];
    while (cur) {
        if (strcmp(cur->key, key) == 0) {
            cur->item_index = item_index;
            copy_str(cur->label, sizeof(cur->label), label);
            return true;
        }
        cur = cur->next;
    }

    ChainNode *n = (ChainNode *)malloc(sizeof(ChainNode));
    if (!n) return false;
    copy_str(n->key, sizeof(n->key), key);
    copy_str(n->label, sizeof(n->label), label);
    n->item_index = item_index;
    if (ht->buckets[b] != NULL) {
        ht->collision_count++;
    }
    n->next = ht->buckets[b];
    ht->buckets[b] = n;
    ht->count++;
    return true;
}

int cht_get(const ChainHashTable *ht, const char *key, int *probe_steps) {
    if (probe_steps) *probe_steps = 0;
    if (!ht || !key || !*key) return -1;
    unsigned int b = hash_string_primary(key, CHAIN_HASH_BUCKETS);
    ChainNode *cur = ht->buckets[b];
    int steps = 0;
    while (cur) {
        steps++;
        if (strcmp(cur->key, key) == 0) {
            if (probe_steps) *probe_steps = steps;
            return cur->item_index;
        }
        cur = cur->next;
    }
    if (probe_steps) *probe_steps = steps;
    return -1;
}

bool cht_remove(ChainHashTable *ht, const char *key) {
    if (!ht || !key) return false;
    unsigned int b = hash_string_primary(key, CHAIN_HASH_BUCKETS);
    ChainNode *cur = ht->buckets[b];
    ChainNode *prev = NULL;
    while (cur) {
        if (strcmp(cur->key, key) == 0) {
            if (prev) prev->next = cur->next;
            else ht->buckets[b] = cur->next;
            free(cur);
            ht->count--;
            return true;
        }
        prev = cur;
        cur = cur->next;
    }
    return false;
}

void oht_init(OpenHashTable *ht, ProbeMode mode) {
    if (!ht) return;
    memset(ht, 0, sizeof(OpenHashTable));
    ht->mode = mode;
}

static int oht_probe_index(const OpenHashTable *ht, const char *key, int i) {
    unsigned int h1 = hash_string_primary(key, OPEN_HASH_SIZE);
    if (ht->mode == PROBE_LINEAR) {
        return (int)((h1 + (unsigned int)i) % OPEN_HASH_SIZE);
    } else if (ht->mode == PROBE_QUADRATIC) {
        return (int)((h1 + (unsigned int)(i * i)) % OPEN_HASH_SIZE);
    } else {
        unsigned int h2 = hash_string_secondary(key, OPEN_HASH_SIZE);
        return (int)((h1 + (unsigned int)i * h2) % OPEN_HASH_SIZE);
    }
}

bool oht_insert(OpenHashTable *ht, const char *key, const char *label, int item_index) {
    if (!ht || !key || !*key || ht->count >= OPEN_HASH_SIZE) return false;
    int home = (int)hash_string_primary(key, OPEN_HASH_SIZE);
    int first_deleted = -1;

    for (int i = 0; i < OPEN_HASH_SIZE; i++) {
        int idx = oht_probe_index(ht, key, i);
        ht->total_probes++;
        if (ht->slots[idx].state == SLOT_OCCUPIED) {
            if (strcmp(ht->slots[idx].key, key) == 0) {
                ht->slots[idx].item_index = item_index;
                copy_str(ht->slots[idx].label, sizeof(ht->slots[idx].label), label);
                return true;
            }
            ht->total_collisions++;
        } else if (ht->slots[idx].state == SLOT_DELETED) {
            if (first_deleted == -1) first_deleted = idx;
        } else {
            int target = (first_deleted != -1) ? first_deleted : idx;
            ht->slots[target].state = SLOT_OCCUPIED;
            copy_str(ht->slots[target].key, sizeof(ht->slots[target].key), key);
            copy_str(ht->slots[target].label, sizeof(ht->slots[target].label), label);
            ht->slots[target].item_index = item_index;
            ht->slots[target].home_bucket = home;
            ht->count++;
            return true;
        }
    }
    if (first_deleted != -1) {
        ht->slots[first_deleted].state = SLOT_OCCUPIED;
        copy_str(ht->slots[first_deleted].key, sizeof(ht->slots[first_deleted].key), key);
        copy_str(ht->slots[first_deleted].label, sizeof(ht->slots[first_deleted].label), label);
        ht->slots[first_deleted].item_index = item_index;
        ht->slots[first_deleted].home_bucket = home;
        ht->count++;
        return true;
    }
    return false;
}

int oht_search(const OpenHashTable *ht, const char *key, int *probe_seq, int max_seq, int *seq_len) {
    if (seq_len) *seq_len = 0;
    if (!ht || !key || !*key) return -1;
    for (int i = 0; i < OPEN_HASH_SIZE; i++) {
        int idx = oht_probe_index(ht, key, i);
        if (probe_seq && seq_len && *seq_len < max_seq) {
            probe_seq[(*seq_len)++] = idx;
        }
        if (ht->slots[idx].state == SLOT_EMPTY) return -1;
        if (ht->slots[idx].state == SLOT_OCCUPIED && strcmp(ht->slots[idx].key, key) == 0) {
            return ht->slots[idx].item_index;
        }
    }
    return -1;
}

/* =========================================================================
 * GRAPHS (Adjacency Matrix + Adjacency List)
 * ========================================================================= */

InventoryGraph *graph_create(void) {
    InventoryGraph *g = (InventoryGraph *)calloc(1, sizeof(InventoryGraph));
    return g;
}

void graph_clear(InventoryGraph *g) {
    if (!g) return;
    for (int i = 0; i < MAX_GRAPH_NODES; i++) {
        GraphAdjNode *cur = g->adj_list[i];
        while (cur) {
            GraphAdjNode *nxt = cur->next;
            free(cur);
            cur = nxt;
        }
        g->adj_list[i] = NULL;
    }
    memset(g->adj_matrix, 0, sizeof(g->adj_matrix));
    g->num_vertices = 0;
    g->edge_count = 0;
}

void graph_free(InventoryGraph *g) {
    if (!g) return;
    graph_clear(g);
    free(g);
}

int graph_find_vertex(const InventoryGraph *g, const char *id) {
    if (!g || !id) return -1;
    for (int i = 0; i < g->num_vertices; i++) {
        if (strcmp(g->vertices[i].id, id) == 0) return i;
    }
    return -1;
}

int graph_add_vertex(InventoryGraph *g, const char *id, const char *name, const char *category) {
    if (!g || !id || !*id) return -1;
    int existing = graph_find_vertex(g, id);
    if (existing != -1) {
        copy_str(g->vertices[existing].name, MAX_NAME_LEN, name);
        copy_str(g->vertices[existing].category, MAX_CATEGORY_LEN, category);
        return existing;
    }
    if (g->num_vertices >= MAX_GRAPH_NODES) return -1;
    int idx = g->num_vertices++;
    copy_str(g->vertices[idx].id, ID_LEN, id);
    copy_str(g->vertices[idx].name, MAX_NAME_LEN, name);
    copy_str(g->vertices[idx].category, MAX_CATEGORY_LEN, category);
    return idx;
}

static void add_adj_node(InventoryGraph *g, int u, int v, const char *rel) {
    GraphAdjNode *n = (GraphAdjNode *)malloc(sizeof(GraphAdjNode));
    if (!n) return;
    n->dest = v;
    copy_str(n->relation, sizeof(n->relation), rel && *rel ? rel : "Paired");
    n->next = g->adj_list[u];
    g->adj_list[u] = n;
}

static void remove_adj_node(InventoryGraph *g, int u, int v) {
    GraphAdjNode *cur = g->adj_list[u];
    GraphAdjNode *prev = NULL;
    while (cur) {
        if (cur->dest == v) {
            if (prev) prev->next = cur->next;
            else g->adj_list[u] = cur->next;
            free(cur);
            return;
        }
        prev = cur;
        cur = cur->next;
    }
}

bool graph_add_edge(InventoryGraph *g, const char *id1, const char *id2, const char *relation) {
    if (!g || !id1 || !id2) return false;
    int u = graph_find_vertex(g, id1);
    int v = graph_find_vertex(g, id2);
    if (u == -1 || v == -1 || u == v) return false;
    if (g->adj_matrix[u][v] != 0) return false; /* Already exists */

    g->adj_matrix[u][v] = 1;
    g->adj_matrix[v][u] = 1;
    add_adj_node(g, u, v, relation);
    add_adj_node(g, v, u, relation);
    g->edge_count++;
    return true;
}

bool graph_remove_edge(InventoryGraph *g, const char *id1, const char *id2) {
    if (!g || !id1 || !id2) return false;
    int u = graph_find_vertex(g, id1);
    int v = graph_find_vertex(g, id2);
    if (u == -1 || v == -1 || g->adj_matrix[u][v] == 0) return false;

    g->adj_matrix[u][v] = 0;
    g->adj_matrix[v][u] = 0;
    remove_adj_node(g, u, v);
    remove_adj_node(g, v, u);
    g->edge_count--;
    return true;
}

int graph_bfs(const InventoryGraph *g, const char *start_id, int *order_out, int *dist_out, int max_out) {
    if (!g || g->num_vertices == 0 || max_out <= 0) return 0;
    int start = graph_find_vertex(g, start_id);
    if (start == -1) start = 0;

    bool visited[MAX_GRAPH_NODES] = {false};
    int dist[MAX_GRAPH_NODES];
    for (int i = 0; i < MAX_GRAPH_NODES; i++) dist[i] = -1;

    LinkedQueue *q = lq_create();
    visited[start] = true;
    dist[start] = 0;
    lq_enqueue(q, start, g->vertices[start].id, g->vertices[start].name);

    int count = 0;
    while (!lq_is_empty(q) && count < max_out) {
        int u = 0;
        lq_dequeue(q, &u, NULL, 0, NULL, 0);
        order_out[count] = u;
        if (dist_out) dist_out[count] = dist[u];
        count++;

        /* Traverse in deterministic index order using Adjacency Matrix */
        for (int v = 0; v < g->num_vertices; v++) {
            if (g->adj_matrix[u][v] && !visited[v]) {
                visited[v] = true;
                dist[v] = dist[u] + 1;
                lq_enqueue(q, v, g->vertices[v].id, g->vertices[v].name);
            }
        }
    }
    lq_free(q);
    return count;
}

static void dfs_rec(const InventoryGraph *g, int u, bool *visited, int *order_out, int *count, int max_out) {
    if (*count >= max_out) return;
    visited[u] = true;
    order_out[(*count)++] = u;
    for (int v = 0; v < g->num_vertices; v++) {
        if (g->adj_matrix[u][v] && !visited[v]) {
            dfs_rec(g, v, visited, order_out, count, max_out);
        }
    }
}

int graph_dfs(const InventoryGraph *g, const char *start_id, int *order_out, int max_out) {
    if (!g || g->num_vertices == 0 || max_out <= 0) return 0;
    int start = graph_find_vertex(g, start_id);
    if (start == -1) start = 0;
    bool visited[MAX_GRAPH_NODES] = {false};
    int count = 0;
    dfs_rec(g, start, visited, order_out, &count, max_out);
    return count;
}

int graph_shortest_path(const InventoryGraph *g, const char *src_id, const char *dst_id, int *path_out, int max_out) {
    if (!g || g->num_vertices == 0 || max_out <= 0) return 0;
    int src = graph_find_vertex(g, src_id);
    int dst = graph_find_vertex(g, dst_id);
    if (src == -1 || dst == -1) return 0;
    if (src == dst) {
        path_out[0] = src;
        return 1;
    }

    bool visited[MAX_GRAPH_NODES] = {false};
    int parent[MAX_GRAPH_NODES];
    for (int i = 0; i < MAX_GRAPH_NODES; i++) parent[i] = -1;

    LinkedQueue *q = lq_create();
    visited[src] = true;
    lq_enqueue(q, src, "", "");
    bool found = false;

    while (!lq_is_empty(q) && !found) {
        int u = 0;
        lq_dequeue(q, &u, NULL, 0, NULL, 0);
        for (int v = 0; v < g->num_vertices; v++) {
            if (g->adj_matrix[u][v] && !visited[v]) {
                visited[v] = true;
                parent[v] = u;
                if (v == dst) {
                    found = true;
                    break;
                }
                lq_enqueue(q, v, "", "");
            }
        }
    }
    lq_free(q);

    if (!found) return 0;

    int rev[MAX_GRAPH_NODES];
    int len = 0;
    for (int cur = dst; cur != -1 && len < MAX_GRAPH_NODES; cur = parent[cur]) {
        rev[len++] = cur;
    }
    int out_len = len < max_out ? len : max_out;
    for (int i = 0; i < out_len; i++) {
        path_out[i] = rev[len - 1 - i];
    }
    return out_len;
}

static bool dfs_cycle_check(const InventoryGraph *g, int u, int parent, bool *visited, char *desc, size_t desc_sz) {
    visited[u] = true;
    for (int v = 0; v < g->num_vertices; v++) {
        if (g->adj_matrix[u][v]) {
            if (!visited[v]) {
                if (dfs_cycle_check(g, v, u, visited, desc, desc_sz)) return true;
            } else if (v != parent) {
                if (desc && desc_sz > 0) {
                    snprintf(desc, desc_sz, "Back-edge detected between %s and %s", g->vertices[u].id, g->vertices[v].id);
                }
                return true;
            }
        }
    }
    return false;
}

bool graph_has_cycle(const InventoryGraph *g, char *cycle_desc, size_t desc_sz) {
    if (cycle_desc && desc_sz > 0) copy_str(cycle_desc, desc_sz, "No cycles (Acyclic)");
    if (!g || g->num_vertices == 0) return false;
    bool visited[MAX_GRAPH_NODES] = {false};
    for (int i = 0; i < g->num_vertices; i++) {
        if (!visited[i]) {
            if (dfs_cycle_check(g, i, -1, visited, cycle_desc, desc_sz)) return true;
        }
    }
    return false;
}

static void comp_dfs(const InventoryGraph *g, int u, int comp_id, int *comp_ids) {
    comp_ids[u] = comp_id;
    for (int v = 0; v < g->num_vertices; v++) {
        if (g->adj_matrix[u][v] && comp_ids[v] == -1) {
            comp_dfs(g, v, comp_id, comp_ids);
        }
    }
}

int graph_connected_components(const InventoryGraph *g, int *comp_ids_out) {
    if (!g || !comp_ids_out || g->num_vertices == 0) return 0;
    for (int i = 0; i < g->num_vertices; i++) comp_ids_out[i] = -1;
    int comps = 0;
    for (int i = 0; i < g->num_vertices; i++) {
        if (comp_ids_out[i] == -1) {
            comp_dfs(g, i, comps++, comp_ids_out);
        }
    }
    return comps;
}
