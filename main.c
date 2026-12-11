#include "common.h"
#include "date_utils.h"
#include "item.h"
#include "inventory.h"
#include "analytics.h"
#include "storage.h"
#include "ui.h"
#include "ds_linear.h"
#include "ds_trees.h"
#include "ds_graph_hash.h"

static void update_string(const char *prompt, char *field, size_t max_len) {
    char buf[1024];
    printf("%s [%s]: ", prompt, field);
    if (fgets(buf, sizeof(buf), stdin)) {
        size_t len = strlen(buf);
        if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
        if (strlen(buf) > 0) {
            for (size_t i = 0; buf[i]; i++) if (buf[i] == ',') buf[i] = ' ';
            snprintf(field, max_len, "%s", buf);
        }
    }
}

static void update_int(const char *prompt, int *field, int min_val, int max_val) {
    char buf[128];
    while (true) {
        printf("%s [%d]: ", prompt, *field);
        if (fgets(buf, sizeof(buf), stdin)) {
            size_t len = strlen(buf);
            if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
            if (strlen(buf) == 0) return;
            int val;
            if (sscanf(buf, "%d", &val) == 1 && val >= min_val && val <= max_val) {
                *field = val;
                return;
            }
        }
        set_color(COLOR_CRITICAL);
        printf("Invalid input! Try again.\n");
        set_color(COLOR_DEFAULT);
    }
}

static void update_double(const char *prompt, double *field, double min_val, double max_val) {
    char buf[128];
    while (true) {
        printf("%s [%.2f]: ", prompt, *field);
        if (fgets(buf, sizeof(buf), stdin)) {
            size_t len = strlen(buf);
            if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
            if (strlen(buf) == 0) return;
            double val;
            if (sscanf(buf, "%lf", &val) == 1 && val >= min_val && val <= max_val) {
                *field = val;
                return;
            }
        }
        set_color(COLOR_CRITICAL);
        printf("Invalid input! Try again.\n");
        set_color(COLOR_DEFAULT);
    }
}

static void update_date(const char *prompt, Date *field) {
    char buf[128];
    char current_str[12];
    format_date(*field, current_str, sizeof(current_str));
    while (true) {
        printf("%s [%s]: ", prompt, current_str);
        if (fgets(buf, sizeof(buf), stdin)) {
            size_t len = strlen(buf);
            if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
            if (strlen(buf) == 0) return;
            Date d;
            if (parse_date(buf, &d)) {
                *field = d;
                return;
            }
        }
        set_color(COLOR_CRITICAL);
        printf("Invalid date! Use YYYY-MM-DD.\n");
        set_color(COLOR_DEFAULT);
    }
}

static void to_lowercase(char *dest, const char *src) {
    int i = 0;
    while (src[i]) {
        dest[i] = (char)tolower((unsigned char)src[i]);
        i++;
    }
    dest[i] = '\0';
}

static void autosave(const Inventory *inv) {
    save_inventory(inv, "inventory.csv");
    save_budgets(inv, "budgets.csv");
    save_logs(inv, "audit.log");
    save_graph_edges(inv, "graph_edges.csv");
}

static void run_ds_explorer_menu(Inventory *inv, Date today) {
    while (true) {
        clear_screen();
        print_banner("CS233AI DATA STRUCTURES & SYLLABUS EXPLORER (C99)");
        printf("   1. Unit I   : Doubly/Singly Linked List, Reverse, Floyd Cycle & Sparse Matrix\n");
        printf("   2. Unit II  : Stack Formula Evaluator, Expression Tree & Tower of Hanoi\n");
        printf("   3. Unit III : Circular Queue, Deque, Josephus Audit & Dual-Structure Adapters\n");
        printf("   4. Unit IV  : BST (All Traversals + Morris + Height/LCA), LCRS & Threaded BST\n");
        printf("   5. Unit V   : Min/Max Heaps, AVL Rotations, Splay Cache, Trie & B+ Tree\n");
        printf("   6. Unit V   : Pantry Graph (Matrix/List, BFS, DFS, Shortest Path, Cycle)\n");
        printf("   7. Unit V   : Open Hashing (Chaining) & Closed Hashing (Linear/Quad/Double)\n");
        printf("   8. View CS233AI Concepts Mapping Summary\n");
        printf("   0. Back to Main Menu\n");
        printf("--------------------------------------------------------------------------------\n");

        int sub = get_int_input("   Select module (0-8): ", 0, 8);
        if (sub == 0) break;

        clear_screen();
        if (sub == 1) {
            print_banner("UNIT I: LINKED LISTS & SPARSE MATRIX");
            if (inv->dll) {
                printf("   [Doubly Linked List] Size = %d\n   Forward: ", inv->dll->size);
                DLLNode *c = inv->dll->head;
                for (int i = 0; c && i < 8; i++, c = c->next) printf("%s -> ", c->data.id);
                printf("NULL\n");
                dll_reverse_iterative(inv->dll);
                printf("   Reversed (Iterative): ");
                c = inv->dll->head;
                for (int i = 0; c && i < 8; i++, c = c->next) printf("%s -> ", c->data.id);
                printf("NULL\n");
                dll_reverse_recursive(inv->dll);
            }

            SinglyLinkedList *sll = sll_create();
            for (int i = 0; i < inv->count && i < 5; i++) {
                sll_push_back(sll, inv->items[i].id, inv->items[i].name, get_days_remaining(&inv->items[i], today));
            }
            char loop_id[ID_LEN] = "";
            printf("\n   [Floyd's Cycle Detection on Singly Linked List]\n");
            printf("   - Normal Watchlist Cycle Detected? %s\n", sll_detect_cycle(sll, loop_id, sizeof(loop_id)) ? "YES" : "NO");
            if (sll->size >= 2) {
                SLLNode *tail = sll->head;
                while (tail->next) tail = tail->next;
                tail->next = sll->head->next;
                bool cyc = sll_detect_cycle(sll, loop_id, sizeof(loop_id));
                printf("   - After Injecting Demo Loop -> Cycle Detected? %s (Entry: %s)\n", cyc ? "YES" : "NO", loop_id);
                tail->next = NULL;
            }
            sll_free(sll);

            char cats[MAX_BUDGETS][MAX_CATEGORY_LEN];
            int nc = 0;
            SparseMatrix *sm = build_waste_sparse_matrix(inv, today, cats, &nc);
            printf("\n   [Sparse Matrix: Category x 12-Month Wastage]\n");
            printf("   Dimensions: %dx%d | Non-zero Triplets: %d\n", sm->rows, sm->cols, sm->non_zero_count);
            for (SparseNode *sn = sm->head; sn; sn = sn->next) {
                printf("   - (Row=%d [%s], Month=%d) -> Rs.%.2f\n", sn->row, sn->row_label, sn->col + 1, sn->value);
            }
            sparse_free(sm);
        } else if (sub == 2) {
            print_banner("UNIT II: STACK FORMULA EVALUATOR & TOWER OF HANOI");
            char expr[256];
            get_string_input("   Enter arithmetic expression [e.g., (12 * 65) + (4 * 45) - 50]: ", expr, sizeof(expr));
            if (strlen(expr) == 0) strcpy(expr, "(12 * 65) + (4 * 45) - 50");

            char bal[128], post[512], err[128];
            bool ok_bal = check_balanced_parentheses(expr, bal, sizeof(bal));
            printf("\n   1. Parenthesis Balance : %s (%s)\n", ok_bal ? "VALID" : "INVALID", bal);
            if (ok_bal && infix_to_postfix(expr, post, sizeof(post), err, sizeof(err))) {
                double res = 0.0;
                if (evaluate_postfix(post, &res, err, sizeof(err))) {
                    printf("   2. Postfix (Stack)     : %s\n", post);
                    printf("   3. Stack Evaluation    : %.4f\n", res);
                    ExprTreeNode *et = expr_tree_build_from_postfix(post);
                    if (et) {
                        bool tok = false;
                        double tres = expr_tree_eval(et, &tok);
                        printf("   4. Expr Tree Eval      : %.4f\n", tres);
                        expr_tree_free(et);
                    }
                } else {
                    printf("   Evaluation Error: %s\n", err);
                }
            } else {
                printf("   Conversion Error: %s\n", err);
            }

            printf("\n   [Tower of Hanoi - Cold Storage Crate Rearrangement (3 Crates)]\n");
            HanoiMove moves[32];
            int mc = 0;
            solve_tower_of_hanoi_iterative(3, 'A', 'C', 'B', moves, 32, &mc);
            for (int i = 0; i < mc; i++) {
                printf("   Step %d: Move Crate %d from Rack %c -> Rack %c\n", i + 1, moves[i].disk, moves[i].from_peg, moves[i].to_peg);
            }
        } else if (sub == 3) {
            print_banner("UNIT III: QUEUES, DEQUE, JOSEPHUS & DUAL ADAPTERS");
            if (inv->log_queue) {
                printf("   [Circular Array Queue (Audit Logs)] front=%d, rear=%d, count=%d/%d\n",
                       inv->log_queue->front, inv->log_queue->rear, inv->log_queue->count, inv->log_queue->capacity);
            }
            printf("\n   [Restock Deque (Urgent Front / Routine Rear)]\n");
            if (inv->restock_deque) {
                DequeNode *dn = inv->restock_deque->front;
                while (dn) {
                    printf("   - %-10s %-24s [%s]\n", dn->id, dn->name, dn->priority_tag ? "URGENT" : "Routine");
                    dn = dn->next;
                }
            }
            CircularLinkedList *cll = cll_create();
            for (int i = 0; i < inv->count && i < 6; i++) cll_insert(cll, inv->items[i].name);
            char tr[512] = "", win[MAX_NAME_LEN] = "";
            cll_josephus_audit(cll, 2, tr, sizeof(tr), win, sizeof(win));
            printf("\n   [Circular Linked List Josephus Audit (k=2)]\n   Order: %s\n   Final Audit Item: %s\n", tr, win);
            cll_free(cll);
        } else if (sub == 4) {
            print_banner("UNIT IV: BST, TRAVERSALS (INCL. MORRIS), METRICS, LCRS & THREADED BST");
            BSTNode *bst = NULL;
            for (int i = 0; i < inv->count; i++) {
                bst = bst_insert(bst, get_days_remaining(&inv->items[i], today), inv->items[i].id, inv->items[i].name, inv->items[i].total_cost);
            }
            char pre[1024] = "", ino[1024] = "", post[1024] = "", lvl[1024] = "", mor[1024] = "";
            bst_preorder(bst, pre, sizeof(pre));
            bst_inorder(bst, ino, sizeof(ino));
            bst_postorder(bst, post, sizeof(post));
            bst_level_order(bst, lvl, sizeof(lvl));
            bst_morris_inorder(bst, mor, sizeof(mor));
            printf("   Height: %d | Nodes: %d | Leaves: %d | Internal: %d\n",
                   bst_height(bst), bst_count_nodes(bst), bst_count_leaves(bst), bst_count_internal(bst));
            printf("   Preorder  : %s\n", pre);
            printf("   Inorder   : %s\n", ino);
            printf("   Postorder : %s\n", post);
            printf("   LevelOrder: %s\n", lvl);
            printf("   Morris In : %s\n", mor);
            if (inv->count >= 2) {
                const BSTNode *lca = bst_lca_by_ids(bst, inv->items[0].id, inv->items[inv->count - 1].id);
                printf("   LCA(%s, %s) = %s\n", inv->items[0].id, inv->items[inv->count - 1].id, lca ? lca->id : "None");
            }
            bst_free(bst);

            ThreadedNode *tbt = NULL;
            for (int i = 0; i < inv->count; i++) tbt = tbt_insert(tbt, inv->items[i].total_cost, inv->items[i].id, inv->items[i].name);
            char tseq[1024] = "";
            tbt_inorder(tbt, tseq, sizeof(tseq));
            printf("\n   [Threaded BST Inorder by Cost]: %s\n", tseq);
            tbt_free(tbt);
        } else if (sub == 5) {
            print_banner("UNIT V: HEAPS, AVL, SPLAY, TRIE & B+ TREE");
            AVLNode *avl = NULL;
            char rlog[512] = "";
            for (int i = 0; i < inv->count; i++) {
                avl = avl_insert(avl, get_days_remaining(&inv->items[i], today), inv->items[i].id, inv->items[i].name, rlog, sizeof(rlog));
            }
            printf("   [AVL Tree] Height = %d | Rotations: %s\n", avl_height(avl), strlen(rlog) ? rlog : "None");
            avl_free(avl);

            printf("   [Splay Tree Cache] Current Root = %s\n", inv->access_cache ? inv->access_cache->name : "Empty");

            BPlusTree *bp = bplus_create();
            for (int i = 0; i < inv->count; i++) bplus_insert(bp, i + 1, inv->items[i].id, inv->items[i].name);
            int rk[32]; char rids[32][ID_LEN]; char rnames[32][MAX_NAME_LEN];
            int rn = bplus_range_search(bp, 1, 5, rk, rids, rnames, 32);
            printf("   [B+ Tree Range Scan 1..5] Found %d records:\n", rn);
            for (int i = 0; i < rn; i++) printf("   - Key %d -> %s (%s)\n", rk[i], rids[i], rnames[i]);
            bplus_free(bp);

            printf("\n   [FEFO Min-Heap Top-5 Soonest Expiring]\n");
            print_soonest_expiring_items(inv, 5, today);
        } else if (sub == 6) {
            print_banner("UNIT V: INVENTORY PAIRING GRAPH (MATRIX + LIST, BFS, DFS, CYCLE)");
            InventoryGraph *g = inv->pairing_graph;
            if (g && g->num_vertices > 0) {
                int bfs_ord[MAX_GRAPH_NODES], bfs_dist[MAX_GRAPH_NODES], dfs_ord[MAX_GRAPH_NODES], comps[MAX_GRAPH_NODES];
                int bn = graph_bfs(g, g->vertices[0].id, bfs_ord, bfs_dist, MAX_GRAPH_NODES);
                int dn = graph_dfs(g, g->vertices[0].id, dfs_ord, MAX_GRAPH_NODES);
                char cdesc[128] = "";
                bool cyc = graph_has_cycle(g, cdesc, sizeof(cdesc));
                int nc = graph_connected_components(g, comps);
                printf("   Vertices: %d | Edges: %d | Connected Components: %d | Cycle: %s (%s)\n",
                       g->num_vertices, g->edge_count, nc, cyc ? "YES" : "NO", cdesc);
                printf("   BFS from %s: ", g->vertices[0].id);
                for (int i = 0; i < bn; i++) printf("%s(d=%d) ", g->vertices[bfs_ord[i]].id, bfs_dist[i]);
                printf("\n   DFS from %s: ", g->vertices[0].id);
                for (int i = 0; i < dn; i++) printf("%s ", g->vertices[dfs_ord[i]].id);
                printf("\n");
            } else {
                printf("   Graph has no vertices.\n");
            }
        } else if (sub == 7) {
            print_banner("UNIT V: OPEN HASHING (CHAINING) & CLOSED HASHING (OPEN ADDRESSING)");
            printf("   [Open Hashing (Separate Chaining)] Buckets=%d | Items=%d | Collisions=%d\n",
                   CHAIN_HASH_BUCKETS, inv->id_hash->count, inv->id_hash->collision_count);
            OpenHashTable lin, quad, dbl;
            oht_init(&lin, PROBE_LINEAR);
            oht_init(&quad, PROBE_QUADRATIC);
            oht_init(&dbl, PROBE_DOUBLE_HASH);
            for (int i = 0; i < inv->count; i++) {
                oht_insert(&lin, inv->items[i].id, inv->items[i].name, i);
                oht_insert(&quad, inv->items[i].id, inv->items[i].name, i);
                oht_insert(&dbl, inv->items[i].id, inv->items[i].name, i);
            }
            printf("   [Closed Hashing Comparison (Size=%d)]\n", OPEN_HASH_SIZE);
            printf("   - Linear Probing    : Collisions=%d, Total Probes=%d\n", lin.total_collisions, lin.total_probes);
            printf("   - Quadratic Probing : Collisions=%d, Total Probes=%d\n", quad.total_collisions, quad.total_probes);
            printf("   - Double Hashing    : Collisions=%d, Total Probes=%d\n", dbl.total_collisions, dbl.total_probes);
        } else if (sub == 8) {
            print_banner("CS233AI SYLLABUS CONCEPTS USED IN THIS PROJECT");
            printf("   Unit I   : Dynamic Memory, Singly/Doubly/Circular Linked Lists, Reverse (Iter/Rec),\n");
            printf("              Floyd Cycle Detection, Merge Sort, Split/Merge, Sparse Matrix\n");
            printf("   Unit II  : Linked Undo/Redo Stacks, Array Stack, MinMax Stack, Balanced Parens,\n");
            printf("              Infix-to-Postfix Evaluator, Iterative Tower of Hanoi\n");
            printf("   Unit III : Circular Array Queue (Audit Logs), Linked Queue, Priority Deque,\n");
            printf("              Josephus Audit Rotation, Stack-via-2-Queues, Queue-via-2-Stacks\n");
            printf("   Unit IV  : BST (Insert/Delete/Traversals/Morris Inorder/Level-Order/Height/LCA),\n");
            printf("              Expression Tree, N-ary->Binary (LCRS) Tree, Threaded BST\n");
            printf("   Unit V   : Min/Max Binary Heaps, O(N log N) Heap Sort, AVL Tree (LL/RR/LR/RL),\n");
            printf("              Splay Tree Cache, Trie Autocomplete, Order-4 B+ Tree, Graphs\n");
            printf("              (Matrix+List, BFS, DFS, Shortest Path, Cycle, Components), Open & Closed Hashing\n");
        }
        press_any_key();
    }
}

int main(void) {
    Inventory inv;
    init_inventory(&inv);

    load_inventory(&inv, "inventory.csv");
    load_budgets(&inv, "budgets.csv");
    load_logs(&inv, "audit.log");
    load_graph_edges(&inv, "graph_edges.csv");

    Date today = get_current_date();
    char today_str[12];
    format_date(today, today_str, sizeof(today_str));

    log_activity(&inv, "System started. Loaded %d items.", inv.count);
    autosave(&inv);

    while (true) {
        clear_screen();
        set_color(COLOR_HEADER);
        printf("================================================================================\n");
        printf("      ULTIMATE EXPIRY TRACKER & INVENTORY SYSTEM (CS233AI DATA STRUCTURES)\n");
        printf("================================================================================\n");
        set_color(COLOR_DEFAULT);
        printf("   Today: %s | Items: %d | Encryption: %s | Undo: %d | Redo: %d\n",
               today_str, inv.count, inv.encryption_enabled ? "ON (XOR)" : "OFF",
               inv.undo_stack ? inv.undo_stack->size : 0,
               inv.redo_stack ? inv.redo_stack->size : 0);
        printf("--------------------------------------------------------------------------------\n");

        DashboardStats quick_stats = calculate_dashboard_stats(&inv, today);
        if (quick_stats.expired_count > 0 || quick_stats.near_expiry_count > 0) {
            printf("   * ");
            set_color(COLOR_CRITICAL);
            printf("[ALERTS] ");
            if (quick_stats.expired_count > 0) printf("%d EXPIRED! ", quick_stats.expired_count);
            if (quick_stats.near_expiry_count > 0) {
                set_color(COLOR_WARNING);
                printf("%d EXPIRING SOON! ", quick_stats.near_expiry_count);
            }
            set_color(COLOR_DEFAULT);
            printf("\n--------------------------------------------------------------------------------\n");
        }

        printf("   1.  Add New Item\n");
        printf("   2.  Update Existing Item\n");
        printf("   3.  Delete Item\n");
        printf("   4.  Record Consumption (with Depletion Prediction)\n");
        printf("   5.  Record Waste\n");
        printf("   6.  View Inventory (Heap Sort / DLL Merge Sort)\n");
        printf("   7.  Search Inventory (Trie Autocomplete / Hash Lookup / Range)\n");
        printf("   8.  Analytics & Expiry Cost Dashboard (Min/Max Heap)\n");
        printf("   9.  Reports Menu\n");
        printf("   10. Backup Data (.bak)\n");
        printf("   11. Restore Data from Backup\n");
        printf("   12. Settings Menu (Budgets & XOR Encryption)\n");
        printf("   13. Undo / Redo Operations (Linked Stacks)\n");
        printf("   14. View Audit Activity Logs (Circular Array Queue)\n");
        printf("   15. Data Structures & CS233AI Syllabus Explorer (Units I-V)\n");
        printf("   16. Launch Python Light-Theme GUI Dashboard\n");
        printf("   17. Exit Program\n");
        printf("--------------------------------------------------------------------------------\n");

        int choice = get_int_input("   Select an option (1-17): ", 1, 17);

        if (choice == 17) {
            printf("\n   Saving databases and freeing C data structures...\n");
            autosave(&inv);
            free_inventory(&inv);
            break;
        }

        switch (choice) {
            case 1: {
                clear_screen();
                print_banner("ADD NEW INVENTORY ITEM");
                Item item;
                memset(&item, 0, sizeof(Item));
                generate_unique_id(&inv, item.id, sizeof(item.id));
                printf("   [System] Generated Item ID: %s\n\n", item.id);

                get_string_input("   Enter Item Name: ", item.name, sizeof(item.name));
                if (strlen(item.name) == 0) {
                    set_color(COLOR_CRITICAL);
                    printf("   Error: Item Name cannot be empty.\n");
                    set_color(COLOR_DEFAULT);
                    press_any_key();
                    break;
                }
                int dup_idx = detect_duplicate_item(&inv, item.name);
                if (dup_idx != -1) {
                    set_color(COLOR_WARNING);
                    printf("   [Warning] '%s' already exists (ID: %s).\n", inv.items[dup_idx].name, inv.items[dup_idx].id);
                    int proceed = get_int_input("   Add duplicate anyway? (1=Yes, 0=No): ", 0, 1);
                    set_color(COLOR_DEFAULT);
                    if (proceed == 0) break;
                }
                get_string_input("   Enter Category: ", item.category, sizeof(item.category));
                if (strlen(item.category) == 0) strcpy(item.category, "General");
                printf("\n   Item Type: 0=Solid, 1=Liquid, 2=Piece\n");
                item.type = (ItemType)get_int_input("   Select (0-2): ", 0, 2);
                printf("   Unit Type: 0=kg, 1=g, 2=L, 3=ml, 4=Piece\n");
                item.unit = (UnitType)get_int_input("   Select (0-4): ", 0, 4);
                item.purchase_date = get_date_input_or_default("   Purchase Date (YYYY-MM-DD) [Enter=Today]: ", today);
                item.mfg_date = get_date_input_or_default("   Mfg Date (YYYY-MM-DD) [Enter=Today]: ", today);
                item.shelf_life_val = get_int_input("   Shelf Life Value: ", 1, 3650);
                printf("   Shelf Life Unit: 1=Days, 2=Months, 3=Years\n");
                int unit_sel = get_int_input("   Select (1-3): ", 1, 3);
                if (unit_sel == 1) strcpy(item.shelf_life_unit, "Days");
                else if (unit_sel == 2) strcpy(item.shelf_life_unit, "Months");
                else strcpy(item.shelf_life_unit, "Years");
                item.expiry_date = add_shelf_life(item.mfg_date, item.shelf_life_val, item.shelf_life_unit);
                item.qty_purchased = get_double_input("   Quantity Purchased: ", 0.001, 10000.0);
                item.qty_remaining = item.qty_purchased;
                item.price_per_unit = get_double_input("   Price Per Unit (Rs.): ", 0.0, 100000.0);
                get_string_input("   Notes: ", item.notes, sizeof(item.notes));
                item.is_favorite = get_int_input("   Favorite? (1=Yes, 0=No): ", 0, 1);

                if (add_item(&inv, item)) {
                    autosave(&inv);
                    set_color(COLOR_SAFE); printf("\n   Success: Item added!\n");
                } else {
                    set_color(COLOR_CRITICAL); printf("\n   Error adding item.\n");
                }
                set_color(COLOR_DEFAULT);
                press_any_key();
                break;
            }
            case 2: {
                clear_screen();
                print_banner("UPDATE INVENTORY ITEM");
                char id_to_find[ID_LEN];
                get_string_input("   Enter Item ID to update: ", id_to_find, sizeof(id_to_find));
                int idx = find_item_index(&inv, id_to_find);
                if (idx == -1) {
                    set_color(COLOR_CRITICAL); printf("   Error: Item ID '%s' not found.\n", id_to_find);
                    set_color(COLOR_DEFAULT); press_any_key(); break;
                }
                Item item = inv.items[idx];
                update_string("   Item Name", item.name, sizeof(item.name));
                update_string("   Category", item.category, sizeof(item.category));
                int t_val = (int)item.type;
                update_int("   Item Type (0=Solid,1=Liquid,2=Piece)", &t_val, 0, 2);
                item.type = (ItemType)t_val;
                int u_val = (int)item.unit;
                update_int("   Unit (0=kg,1=g,2=L,3=ml,4=Piece)", &u_val, 0, 4);
                item.unit = (UnitType)u_val;
                update_date("   Purchase Date", &item.purchase_date);
                update_date("   Mfg Date", &item.mfg_date);
                update_int("   Shelf Life Value", &item.shelf_life_val, 1, 3650);
                printf("   Shelf Life Unit [Current: %s] (1=Days,2=Months,3=Years,0=Keep): ", item.shelf_life_unit);
                int us = get_int_input("", 0, 3);
                if (us == 1) strcpy(item.shelf_life_unit, "Days");
                else if (us == 2) strcpy(item.shelf_life_unit, "Months");
                else if (us == 3) strcpy(item.shelf_life_unit, "Years");
                item.expiry_date = add_shelf_life(item.mfg_date, item.shelf_life_val, item.shelf_life_unit);
                update_double("   Qty Purchased", &item.qty_purchased, 0.001, 10000.0);
                update_double("   Price Per Unit", &item.price_per_unit, 0.0, 100000.0);
                update_double("   Qty Consumed", &item.qty_consumed, 0.0, item.qty_purchased - item.qty_wasted);
                update_double("   Qty Wasted", &item.qty_wasted, 0.0, item.qty_purchased - item.qty_consumed);
                update_string("   Notes", item.notes, sizeof(item.notes));
                update_int("   Favorite (1=Yes,0=No)", &item.is_favorite, 0, 1);

                if (edit_item(&inv, id_to_find, item)) {
                    autosave(&inv);
                    set_color(COLOR_SAFE); printf("\n   Updated successfully!\n");
                }
                set_color(COLOR_DEFAULT);
                press_any_key();
                break;
            }
            case 3: {
                clear_screen();
                print_banner("DELETE INVENTORY ITEM");
                char id_to_find[ID_LEN];
                get_string_input("   Enter Item ID to delete: ", id_to_find, sizeof(id_to_find));
                int idx = find_item_index(&inv, id_to_find);
                if (idx == -1) {
                    set_color(COLOR_CRITICAL); printf("   Error: Item ID '%s' not found.\n", id_to_find);
                    set_color(COLOR_DEFAULT); press_any_key(); break;
                }
                printf("   Found: %s (%s)\n", inv.items[idx].name, inv.items[idx].id);
                if (get_int_input("   Confirm delete? (1=Yes, 0=No): ", 0, 1) == 1) {
                    if (delete_item(&inv, id_to_find)) {
                        autosave(&inv);
                        set_color(COLOR_SAFE); printf("   Deleted!\n");
                    }
                }
                set_color(COLOR_DEFAULT);
                press_any_key();
                break;
            }
            case 4: {
                clear_screen();
                print_banner("RECORD ITEM CONSUMPTION");
                char id_to_find[ID_LEN];
                get_string_input("   Enter Item ID: ", id_to_find, sizeof(id_to_find));
                int idx = find_item_index(&inv, id_to_find);
                if (idx == -1 || inv.items[idx].qty_remaining <= 0) {
                    printf("   Item not found or out of stock.\n");
                    press_any_key(); break;
                }
                double qty = get_double_input("   Consumed quantity: ", 0.001, inv.items[idx].qty_remaining);
                if (record_item_consumption(&inv, id_to_find, qty)) {
                    autosave(&inv);
                    set_color(COLOR_SAFE); printf("   Logged! Remaining: %.2f\n", inv.items[idx].qty_remaining);
                    Date dep; long dl;
                    if (calculate_depletion_date(&inv.items[idx], today, &dep, &dl)) {
                        char ds[12]; format_date(dep, ds, sizeof(ds));
                        printf("   Predicted Depletion Date: %s (%ld days)\n", ds, dl);
                    }
                }
                set_color(COLOR_DEFAULT);
                press_any_key();
                break;
            }
            case 5: {
                clear_screen();
                print_banner("RECORD ITEM WASTE");
                char id_to_find[ID_LEN];
                get_string_input("   Enter Item ID: ", id_to_find, sizeof(id_to_find));
                int idx = find_item_index(&inv, id_to_find);
                if (idx == -1 || inv.items[idx].qty_remaining <= 0) {
                    printf("   Item not found or out of stock.\n");
                    press_any_key(); break;
                }
                double qty = get_double_input("   Wasted quantity: ", 0.001, inv.items[idx].qty_remaining);
                if (record_item_waste(&inv, id_to_find, qty)) {
                    autosave(&inv);
                    set_color(COLOR_SAFE); printf("   Waste recorded!\n");
                }
                set_color(COLOR_DEFAULT);
                press_any_key();
                break;
            }
            case 6: {
                clear_screen();
                display_inventory(&inv, today);
                if (get_int_input("\n   Sort inventory? (1=Yes, 0=No): ", 0, 1) == 1) {
                    printf("   1. Name  2. Expiry Date  3. Category  4. Cost  5. Quantity\n");
                    int sf = get_int_input("   Field (1-5): ", 1, 5);
                    int ord = get_int_input("   Order (1=Asc, 2=Desc): ", 1, 2);
                    int algo = get_int_input("   Algorithm (1=Heap Sort O(N log N), 2=DLL Merge Sort): ", 1, 2);
                    const char *f = (sf == 2) ? "ExpiryDate" : (sf == 3) ? "Category" : (sf == 4) ? "Cost" : (sf == 5) ? "Quantity" : "Name";
                    if (algo == 2) sort_inventory_mergesort(&inv, f, ord == 1);
                    else sort_inventory(&inv, f, ord == 1);
                    clear_screen();
                    display_inventory(&inv, today);
                }
                press_any_key();
                break;
            }
            case 7: {
                clear_screen();
                print_banner("SEARCH DATABASE (TRIE / HASH TABLE / EXPIRY RANGE)");
                printf("   1. Search by Name\n   2. Search by Category\n   3. Search by Expiry Date Range\n");
                printf("   4. Exact ID Lookup (O(1) Open Hashing)\n   5. Live Prefix Autocomplete (Trie)\n");
                int s = get_int_input("   Choose (1-5): ", 1, 5);
                clear_screen();
                if (s == 5) {
                    char pref[64];
                    get_string_input("   Enter prefix for Trie Autocomplete: ", pref, sizeof(pref));
                    char o_ids[12][ID_LEN], o_names[12][MAX_NAME_LEN], o_cats[12][MAX_CATEGORY_LEN];
                    int m = trie_autocomplete(inv.name_trie, pref, o_ids, o_names, o_cats, 12);
                    printf("\n   [Trie Prefix Matches for '%s': %d found]\n", pref, m);
                    for (int i = 0; i < m; i++) printf("   - %s | %s (%s)\n", o_ids[i], o_names[i], o_cats[i]);
                } else if (s == 4) {
                    char id[16];
                    get_string_input("   Enter Item ID: ", id, sizeof(id));
                    int steps = 0;
                    int idx = inv.id_hash ? cht_get(inv.id_hash, id, &steps) : find_item_index(&inv, id);
                    printf("   Hash Lookup Probe Steps: %d\n", steps);
                    if (idx >= 0 && idx < inv.count) print_item_row(&inv.items[idx], idx + 1, today);
                    else printf("   Not found.\n");
                } else if (s == 3) {
                    Date st = get_date_input("   Start (YYYY-MM-DD): ");
                    Date en = get_date_input("   End (YYYY-MM-DD): ");
                    for (int i = 0; i < inv.count; i++) {
                        if (compare_dates(inv.items[i].expiry_date, st) >= 0 && compare_dates(inv.items[i].expiry_date, en) <= 0) {
                            print_item_row(&inv.items[i], i + 1, today);
                        }
                    }
                } else {
                    char term[64], tlow[64];
                    get_string_input("   Keyword: ", term, sizeof(term));
                    to_lowercase(tlow, term);
                    for (int i = 0; i < inv.count; i++) {
                        char hlow[64];
                        to_lowercase(hlow, s == 1 ? inv.items[i].name : inv.items[i].category);
                        if (strstr(hlow, tlow)) print_item_row(&inv.items[i], i + 1, today);
                    }
                }
                press_any_key();
                break;
            }
            case 8: {
                clear_screen();
                display_dashboard(&inv, today);
                display_expiry_cost_analysis(&inv, today);
                press_any_key();
                break;
            }
            case 9: {
                clear_screen();
                print_banner("REPORTS (MIN-HEAP FEFO / MAX-HEAP WASTAGE / CSV)");
                printf("   1. Expiring Soonest (Min-Heap FEFO)\n   2. Most Wasted (Max-Heap)\n   3. Most Expensive (Max-Heap)\n   4. Export CSV Report\n");
                int rc = get_int_input("   Select (1-4): ", 1, 4);
                if (rc == 1) print_soonest_expiring_items(&inv, 15, today);
                else if (rc == 2) print_most_wasted_items(&inv, 10);
                else if (rc == 3) print_most_expensive_items(&inv, 10);
                else {
                    char path[128];
                    get_string_input("   Export path [report.csv]: ", path, sizeof(path));
                    if (strlen(path) == 0) strcpy(path, "report.csv");
                    if (export_inventory_report(&inv, path, today)) printf("   Exported to %s\n", path);
                }
                press_any_key();
                break;
            }
            case 10: {
                clear_screen();
                print_banner("BACKUP DATA");
                if (create_backup(&inv)) printf("   Backup saved (.bak files).\n");
                press_any_key();
                break;
            }
            case 11: {
                clear_screen();
                print_banner("RESTORE DATA");
                if (get_int_input("   Overwrite active data from backup? (1=Yes,0=No): ", 0, 1) == 1) {
                    if (restore_from_backup(&inv)) printf("   Restored!\n");
                }
                press_any_key();
                break;
            }
            case 12: {
                clear_screen();
                print_banner("SETTINGS (ENCRYPTION & BUDGETS)");
                printf("   1. Toggle XOR Encryption [Currently: %s]\n   2. Set Category Budget\n   3. View Budgets\n",
                       inv.encryption_enabled ? "ON" : "OFF");
                int sc = get_int_input("   Select (1-3): ", 1, 3);
                if (sc == 1) {
                    inv.encryption_enabled = !inv.encryption_enabled;
                    log_activity(&inv, "Toggled encryption mode to %s", inv.encryption_enabled ? "ENABLED" : "DISABLED");
                    autosave(&inv);
                    printf("   Encryption is now %s.\n", inv.encryption_enabled ? "ON" : "OFF");
                } else if (sc == 2) {
                    char cat[32];
                    get_string_input("   Category: ", cat, sizeof(cat));
                    if (strlen(cat) > 0) {
                        double lim = get_double_input("   Budget Limit (Rs.): ", 0.0, 1000000.0);
                        set_category_budget(&inv, cat, lim);
                        autosave(&inv);
                    }
                } else {
                    display_category_spending(&inv);
                }
                press_any_key();
                break;
            }
            case 13: {
                clear_screen();
                print_banner("MULTI-LEVEL UNDO / REDO (LINKED STACKS)");
                printf("   Undo Stack Depth: %d | Redo Stack Depth: %d\n",
                       inv.undo_stack ? inv.undo_stack->size : 0,
                       inv.redo_stack ? inv.redo_stack->size : 0);
                printf("   1. Undo Last Action\n   2. Redo Last Undone Action\n   0. Back\n");
                int ur = get_int_input("   Select (0-2): ", 0, 2);
                if (ur == 1 && undo_last_operation(&inv)) { autosave(&inv); printf("   Undone!\n"); }
                else if (ur == 2 && redo_last_operation(&inv)) { autosave(&inv); printf("   Redone!\n"); }
                else if (ur != 0) printf("   Nothing to undo/redo.\n");
                press_any_key();
                break;
            }
            case 14: {
                clear_screen();
                display_activity_logs(&inv);
                press_any_key();
                break;
            }
            case 15: {
                run_ds_explorer_menu(&inv, today);
                break;
            }
            case 16: {
                clear_screen();
                printf("\n   Launching Light-Theme Python GUI backed by tracker_engine.dll...\n");
                autosave(&inv);
                int ret = system("python gui.py");
                if (ret != 0) {
                    set_color(COLOR_WARNING);
                    printf("   Python UI exited with code %d.\n", ret);
                    set_color(COLOR_DEFAULT);
                    press_any_key();
                }
                free_inventory(&inv);
                init_inventory(&inv);
                load_inventory(&inv, "inventory.csv");
                load_budgets(&inv, "budgets.csv");
                load_logs(&inv, "audit.log");
                load_graph_edges(&inv, "graph_edges.csv");
                break;
            }
            default:
                break;
        }
    }
    return 0;
}
