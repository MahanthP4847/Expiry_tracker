# Ultimate Expiry Date Tracker & Inventory Management System
### CS233AI (Data Structures) — C99 Core Engine + Light-Theme Python UI

---

## 1. Architecture Overview

- **100% C99 Core Engine (`tracker_engine.dll` & `tracker.exe`)**: All data structures, sorting, searching, hashing, tree/graph algorithms, expiry arithmetic, XOR encryption (`0x5A`), CSV persistence, and analytics are implemented in standard C99.
- **Python Presentation UI (`gui.py`)**: Built with Python's built-in `tkinter` / `ttk` (`clam` theme) + `ctypes` calling `tracker_engine.dll` directly (zero third-party pip dependencies). Uses a **warm light editorial theme** (alabaster/stone surfaces, botanical forest green & amber/crimson accents — **no blue or purple colors**).

---

## 2. CS233AI Syllabus Concepts Used

| Unit | Data Structure / Concept | How It Is Used in Expiry Tracker | C Implementation |
|---|---|---|---|
| **Unit I** | **ADTs & Dynamic Memory** | `Inventory`, `Item`, `Date`, `CategoryBudget` ADTs; `malloc`, `calloc`, `realloc`, `free` | `common.h`, `inventory.c`, `ds_linear.c` |
| **Unit I** | **Doubly Linked List & Merge Sort** | Dynamic item traversal (forward/backward), iterative & recursive reverse, split halves, $O(N \log N)$ Merge Sort | `ds_linear.c` (`DoublyLinkedList`) |
| **Unit I** | **Singly Linked List & Floyd Cycle Detection** | Watchlist traversal, iterative/recursive reverse, Tortoise & Hare cycle detection (`sll_detect_cycle`) | `ds_linear.c` (`SinglyLinkedList`) |
| **Unit I** | **Circular Linked List & Sparse Matrix** | Round-robin inspection & Josephus audit schedule; Category × 12-Month wastage Sparse Matrix triplets | `ds_linear.c`, `analytics.c` |
| **Unit II** | **Linked Undo/Redo Stacks & Min/Max Stack** | Multi-level Undo & Redo history stacks; $O(1)$ Min/Max cost tracking stack | `ds_linear.c`, `inventory.c` |
| **Unit II** | **Parenthesis Check, Infix→Postfix & Hanoi** | Formula/Budget Expression Evaluator (LIFO stack) + Iterative Stack Tower of Hanoi crate solver | `ds_linear.c` |
| **Unit III** | **Circular Array Queue & Deque** | $O(1)$ Circular Queue audit log buffer (200 entries); Double-Ended Queue for urgent vs routine restocking | `ds_linear.c` (`CircularLogQueue`, `Deque`) |
| **Unit III** | **Linked Queue & Dual Adapters** | BFS queue, Stack using 2 Queues (`StackViaTwoQueues`), Queue using 2 Stacks (`QueueViaTwoStacks`) | `ds_linear.c` |
| **Unit IV** | **BST, Traversals, Metrics & Morris** | Expiry-keyed BST (insert/delete 0/1/2 children), Pre/In/Post/Level-Order/Morris Inorder, Height, Depth, Leaf/Internal counts, LCA | `ds_trees.c` (`BSTNode`) |
| **Unit IV** | **Expression Tree, N-ary→Binary & Threaded BST** | Arithmetic Expression Tree evaluator, N-ary Category→Item LCRS Binary Tree, Inorder Threaded BST | `ds_trees.c` |
| **Unit V** | **Binary Heap (Min/Max) & Heap Sort** | FEFO Min-Heap for soonest expiring items, Max-Heap for Top-K wastage/cost, $O(N \log N)$ Heap Sort | `ds_trees.c`, `analytics.c` |
| **Unit V** | **AVL, Splay, Trie & B+ Tree** | AVL self-balancing rotations (LL/RR/LR/RL), Splay Tree access cache, Trie prefix autocomplete, Order-4 B+ Tree range index | `ds_trees.c` |
| **Unit V** | **Graphs (Matrix + List, BFS, DFS, Shortest Path)** | Item pairing & recipe dependency graph (`graph_edges.csv`) with cycle detection & connected components | `ds_graph_hash.c`, `storage.c` |
| **Unit V** | **Open & Closed Hashing** | Separate Chaining $O(1)$ Item ID index + Linear / Quadratic / Double probing collision inspector | `ds_graph_hash.c`, `inventory.c` |

---

## 3. Build & Run

```powershell
# Compile both C console executable and C shared library
gcc -Wall -Wextra -std=c99 -O2 -o tracker.exe date_utils.c item.c ds_linear.c ds_trees.c ds_graph_hash.c inventory.c analytics.c storage.c ui.c main.c -lm
gcc -Wall -Wextra -std=c99 -O2 -DBUILD_DLL -shared -static-libgcc -o tracker_engine.dll date_utils.c item.c ds_linear.c ds_trees.c ds_graph_hash.c inventory.c analytics.c storage.c engine_api.c -lm

# Run Python Light-Theme UI (backed by tracker_engine.dll)
python gui.py

# Or run standalone C console program (includes DS Explorer + option to launch UI)
.\tracker.exe
```
