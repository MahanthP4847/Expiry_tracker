#ifndef DS_GRAPH_HASH_H
#define DS_GRAPH_HASH_H

#include "common.h"

/* =========================================================================
 * UNIT V: HASHING (Open Hashing / Chaining & Closed Hashing / Open Addressing)
 * ========================================================================= */

#define CHAIN_HASH_BUCKETS 31
#define OPEN_HASH_SIZE 29

typedef struct ChainNode {
    char key[ID_LEN];
    char label[MAX_NAME_LEN];
    int item_index;
    struct ChainNode *next;
} ChainNode;

typedef struct ChainHashTable {
    ChainNode *buckets[CHAIN_HASH_BUCKETS];
    int count;
    int collision_count;
} ChainHashTable;

unsigned int hash_string_primary(const char *str, int mod);
unsigned int hash_string_secondary(const char *str, int mod);

ChainHashTable *cht_create(void);
void cht_clear(ChainHashTable *ht);
void cht_free(ChainHashTable *ht);
bool cht_put(ChainHashTable *ht, const char *key, const char *label, int item_index);
int cht_get(const ChainHashTable *ht, const char *key, int *probe_steps);
bool cht_remove(ChainHashTable *ht, const char *key);

typedef enum {
    PROBE_LINEAR = 0,
    PROBE_QUADRATIC = 1,
    PROBE_DOUBLE_HASH = 2
} ProbeMode;

typedef enum {
    SLOT_EMPTY = 0,
    SLOT_OCCUPIED = 1,
    SLOT_DELETED = 2
} SlotState;

typedef struct {
    SlotState state;
    char key[ID_LEN];
    char label[MAX_NAME_LEN];
    int item_index;
    int home_bucket;
} OpenHashSlot;

typedef struct {
    OpenHashSlot slots[OPEN_HASH_SIZE];
    ProbeMode mode;
    int count;
    int total_collisions;
    int total_probes;
} OpenHashTable;

void oht_init(OpenHashTable *ht, ProbeMode mode);
bool oht_insert(OpenHashTable *ht, const char *key, const char *label, int item_index);
int oht_search(const OpenHashTable *ht, const char *key, int *probe_seq, int max_seq, int *seq_len);

/* =========================================================================
 * UNIT V: GRAPHS (Adjacency Matrix + Adjacency List, BFS, DFS, Shortest Path, Cycle, Components)
 * ========================================================================= */

#define MAX_GRAPH_NODES 48

typedef struct GraphAdjNode {
    int dest;
    char relation[32];
    struct GraphAdjNode *next;
} GraphAdjNode;

typedef struct {
    char id[ID_LEN];
    char name[MAX_NAME_LEN];
    char category[MAX_CATEGORY_LEN];
} GraphVertex;

typedef struct InventoryGraph {
    GraphVertex vertices[MAX_GRAPH_NODES];
    int num_vertices;
    int adj_matrix[MAX_GRAPH_NODES][MAX_GRAPH_NODES];
    GraphAdjNode *adj_list[MAX_GRAPH_NODES];
    int edge_count;
} InventoryGraph;

InventoryGraph *graph_create(void);
void graph_clear(InventoryGraph *g);
void graph_free(InventoryGraph *g);
int graph_add_vertex(InventoryGraph *g, const char *id, const char *name, const char *category);
int graph_find_vertex(const InventoryGraph *g, const char *id);
bool graph_add_edge(InventoryGraph *g, const char *id1, const char *id2, const char *relation);
bool graph_remove_edge(InventoryGraph *g, const char *id1, const char *id2);

int graph_bfs(const InventoryGraph *g, const char *start_id, int *order_out, int *dist_out, int max_out);
int graph_dfs(const InventoryGraph *g, const char *start_id, int *order_out, int max_out);
int graph_shortest_path(const InventoryGraph *g, const char *src_id, const char *dst_id, int *path_out, int max_out);
bool graph_has_cycle(const InventoryGraph *g, char *cycle_desc, size_t desc_sz);
int graph_connected_components(const InventoryGraph *g, int *comp_ids_out);

#endif /* DS_GRAPH_HASH_H */
