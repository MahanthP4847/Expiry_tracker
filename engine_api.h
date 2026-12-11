#ifndef ENGINE_API_H
#define ENGINE_API_H

#ifdef _WIN32
  #ifdef BUILD_DLL
    #define API_EXPORT __declspec(dllexport)
  #else
    #define API_EXPORT
  #endif
#else
  #define API_EXPORT
#endif

API_EXPORT int engine_init(const char *work_dir);
API_EXPORT void engine_shutdown(void);
API_EXPORT void engine_free_str(char *s);

API_EXPORT char *engine_get_dashboard_json(void);
API_EXPORT char *engine_get_inventory_json(const char *query, const char *status_filter, const char *sort_field, int ascending, const char *sort_algo);
API_EXPORT char *engine_autocomplete_json(const char *prefix);
API_EXPORT char *engine_get_item_detail_json(const char *id);

API_EXPORT char *engine_add_item_json(const char *json_payload, int allow_duplicate);
API_EXPORT char *engine_edit_item_json(const char *id, const char *json_payload);
API_EXPORT char *engine_delete_item_json(const char *id);
API_EXPORT char *engine_consume_item_json(const char *id, double qty);
API_EXPORT char *engine_dispatch_item_json(const char *id, double qty);
API_EXPORT char *engine_waste_item_json(const char *id, double qty);
API_EXPORT char *engine_sell_item_json(const char *id, double qty, double discount);
API_EXPORT char *engine_restock_item_json(const char *id, double add_qty, double new_cost_price);
API_EXPORT char *engine_import_csv_json(const char *csv_text);
API_EXPORT char *engine_toggle_favorite_json(const char *id);

API_EXPORT char *engine_undo_json(void);
API_EXPORT char *engine_redo_json(void);
API_EXPORT char *engine_get_logs_json(void);
API_EXPORT char *engine_set_budget_json(const char *category, double limit);
API_EXPORT char *engine_toggle_encryption_json(void);
API_EXPORT char *engine_backup_json(void);
API_EXPORT char *engine_restore_json(void);
API_EXPORT char *engine_export_report_json(const char *filepath);
API_EXPORT char *engine_export_bill_json(const char *filepath, const char *status_filter);

/* CS233AI Data Structures Explorer APIs */
API_EXPORT char *engine_ds_linear_json(const char *op, const char *arg);
API_EXPORT char *engine_ds_stack_queue_json(const char *op, const char *arg);
API_EXPORT char *engine_ds_trees_json(const char *tree_type, const char *arg);
API_EXPORT char *engine_ds_graph_json(const char *op, const char *src, const char *dst, const char *rel);
API_EXPORT char *engine_ds_hash_json(const char *mode, const char *lookup_key);
API_EXPORT char *engine_get_concepts_json(void);

#endif /* ENGINE_API_H */
