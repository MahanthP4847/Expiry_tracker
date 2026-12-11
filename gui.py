import ctypes
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
from urllib.parse import parse_qs, urlparse
import webbrowser

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
DLL_PATH = os.path.join(BASE_DIR, "tracker_engine.dll")
WEB_INDEX = os.path.join(BASE_DIR, "ui_web", "index.html")


class CEngineBridge:
    """Thread-safe ctypes bridge to the C99 tracker_engine.dll."""

    def __init__(self, work_dir: str):
        if not os.path.exists(DLL_PATH):
            self._compile_dll(work_dir)
        if hasattr(os, "add_dll_directory"):
            os.add_dll_directory(work_dir)
        self.lib = ctypes.CDLL(DLL_PATH)
        self.lock = threading.Lock()
        self._bind_signatures()
        if not self.lib.engine_init(work_dir.encode("utf-8")):
            raise RuntimeError("Failed to initialize C99 tracker_engine.dll")

    def _compile_dll(self, work_dir: str):
        srcs = [
            "date_utils.c", "item.c", "ds_linear.c", "ds_trees.c",
            "ds_graph_hash.c", "inventory.c", "analytics.c", "storage.c", "engine_api.c",
        ]
        cmd = [
            "gcc", "-Wall", "-Wextra", "-std=c99", "-O2",
            "-DBUILD_DLL", "-shared", "-static-libgcc", "-o", DLL_PATH,
        ] + srcs + ["-lm"]
        subprocess.run(cmd, cwd=work_dir, check=True)

    def _bind_signatures(self):
        vp = ctypes.c_void_p
        cp = ctypes.c_char_p
        ci = ctypes.c_int
        cd = ctypes.c_double

        self.lib.engine_init.argtypes = [cp]
        self.lib.engine_init.restype = ci
        self.lib.engine_shutdown.argtypes = []
        self.lib.engine_shutdown.restype = None
        self.lib.engine_free_str.argtypes = [vp]
        self.lib.engine_free_str.restype = None

        for fn in [
            "engine_get_dashboard_json", "engine_undo_json", "engine_redo_json",
            "engine_get_logs_json", "engine_toggle_encryption_json",
            "engine_backup_json", "engine_restore_json", "engine_get_concepts_json",
        ]:
            f = getattr(self.lib, fn)
            f.argtypes = []
            f.restype = vp

        self.lib.engine_get_inventory_json.argtypes = [cp, cp, cp, ci, cp]
        self.lib.engine_get_inventory_json.restype = vp
        self.lib.engine_autocomplete_json.argtypes = [cp]
        self.lib.engine_autocomplete_json.restype = vp
        self.lib.engine_get_item_detail_json.argtypes = [cp]
        self.lib.engine_get_item_detail_json.restype = vp

        self.lib.engine_add_item_json.argtypes = [cp, ci]
        self.lib.engine_add_item_json.restype = vp
        self.lib.engine_edit_item_json.argtypes = [cp, cp]
        self.lib.engine_edit_item_json.restype = vp
        self.lib.engine_delete_item_json.argtypes = [cp]
        self.lib.engine_delete_item_json.restype = vp
        self.lib.engine_consume_item_json.argtypes = [cp, cd]
        self.lib.engine_consume_item_json.restype = vp
        self.lib.engine_dispatch_item_json.argtypes = [cp, cd]
        self.lib.engine_dispatch_item_json.restype = vp
        self.lib.engine_waste_item_json.argtypes = [cp, cd]
        self.lib.engine_waste_item_json.restype = vp
        self.lib.engine_sell_item_json.argtypes = [cp, cd, cd]
        self.lib.engine_sell_item_json.restype = vp
        self.lib.engine_restock_item_json.argtypes = [cp, cd, cd]
        self.lib.engine_restock_item_json.restype = vp
        self.lib.engine_import_csv_json.argtypes = [cp]
        self.lib.engine_import_csv_json.restype = vp
        self.lib.engine_toggle_favorite_json.argtypes = [cp]
        self.lib.engine_toggle_favorite_json.restype = vp

        self.lib.engine_set_budget_json.argtypes = [cp, cd]
        self.lib.engine_set_budget_json.restype = vp
        self.lib.engine_ds_graph_json.argtypes = [cp, cp, cp, cp]
        self.lib.engine_ds_graph_json.restype = vp
        self.lib.engine_export_report_json.argtypes = [cp]
        self.lib.engine_export_report_json.restype = vp
        self.lib.engine_export_bill_json.argtypes = [cp, cp]
        self.lib.engine_export_bill_json.restype = vp

    def call_raw(self, func_name: str, *args) -> bytes:
        with self.lock:
            fn = getattr(self.lib, func_name)
            enc = [a.encode("utf-8") if isinstance(a, str) else a for a in args]
            ptr = fn(*enc)
            if not ptr:
                return b'{"ok":false,"message":"Null response from C engine"}'
            try:
                return ctypes.cast(ptr, ctypes.c_char_p).value
            finally:
                self.lib.engine_free_str(ptr)

    def shutdown(self):
        with self.lock:
            self.lib.engine_shutdown()


def make_handler(engine: CEngineBridge):
    class AppHandler(BaseHTTPRequestHandler):
        def log_message(self, format, *args):
            pass  # Keep console clean

        def _send_bytes(self, data: bytes, content_type: str, status: int = 200):
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(data)

        def _read_json(self) -> dict:
            length = int(self.headers.get("Content-Length", 0))
            if length <= 0:
                return {}
            raw = self.rfile.read(length).decode("utf-8", errors="replace")
            return json.loads(raw) if raw.strip() else {}

        def do_GET(self):
            parsed = urlparse(self.path)
            qs = parse_qs(parsed.query)

            if parsed.path in ("/", "/index.html"):
                with open(WEB_INDEX, "rb") as f:
                    return self._send_bytes(f.read(), "text/html; charset=utf-8")

            if parsed.path == "/api/dashboard":
                return self._send_bytes(engine.call_raw("engine_get_dashboard_json"), "application/json")

            if parsed.path == "/api/inventory":
                q = qs.get("q", [""])[0]
                st = qs.get("status", ["All"])[0]
                sf = qs.get("sort", ["ExpiryDate"])[0]
                asc = int(qs.get("asc", ["1"])[0])
                return self._send_bytes(
                    engine.call_raw("engine_get_inventory_json", q, st, sf, asc, "heapsort"),
                    "application/json",
                )

            if parsed.path == "/api/autocomplete":
                pref = qs.get("prefix", [""])[0]
                return self._send_bytes(engine.call_raw("engine_autocomplete_json", pref), "application/json")

            if parsed.path == "/api/item":
                iid = qs.get("id", [""])[0]
                return self._send_bytes(engine.call_raw("engine_get_item_detail_json", iid), "application/json")

            if parsed.path == "/api/logs":
                return self._send_bytes(engine.call_raw("engine_get_logs_json"), "application/json")

            if parsed.path == "/api/concepts":
                return self._send_bytes(engine.call_raw("engine_get_concepts_json"), "application/json")

            self._send_bytes(b'{"ok":false,"message":"Not found"}', "application/json", 404)

        def do_POST(self):
            parsed = urlparse(self.path)
            body = self._read_json()

            if parsed.path == "/api/add":
                item_str = json.dumps(body.get("item", {}))
                allow_dup = int(body.get("allow_duplicate", 0))
                return self._send_bytes(engine.call_raw("engine_add_item_json", item_str, allow_dup), "application/json")

            if parsed.path == "/api/edit":
                iid = str(body.get("id", ""))
                item_str = json.dumps(body.get("item", {}))
                return self._send_bytes(engine.call_raw("engine_edit_item_json", iid, item_str), "application/json")

            if parsed.path == "/api/delete":
                return self._send_bytes(engine.call_raw("engine_delete_item_json", str(body.get("id", ""))), "application/json")

            if parsed.path == "/api/consume":
                return self._send_bytes(engine.call_raw("engine_consume_item_json", str(body.get("id", "")), float(body.get("qty", 0))), "application/json")

            if parsed.path == "/api/dispatch":
                return self._send_bytes(engine.call_raw("engine_dispatch_item_json", str(body.get("id", "")), float(body.get("qty", 0))), "application/json")

            if parsed.path == "/api/waste":
                return self._send_bytes(engine.call_raw("engine_waste_item_json", str(body.get("id", "")), float(body.get("qty", 0))), "application/json")

            if parsed.path == "/api/sell":
                return self._send_bytes(
                    engine.call_raw("engine_sell_item_json", str(body.get("id", "")), float(body.get("qty", 0)), float(body.get("discount", 0))),
                    "application/json",
                )

            if parsed.path == "/api/restock":
                return self._send_bytes(
                    engine.call_raw("engine_restock_item_json", str(body.get("id", "")), float(body.get("qty", 0)), float(body.get("cost_price", -1))),
                    "application/json",
                )

            if parsed.path == "/api/import_csv":
                return self._send_bytes(engine.call_raw("engine_import_csv_json", str(body.get("csv", ""))), "application/json")

            if parsed.path == "/api/favorite":
                return self._send_bytes(engine.call_raw("engine_toggle_favorite_json", str(body.get("id", ""))), "application/json")

            if parsed.path == "/api/undo":
                return self._send_bytes(engine.call_raw("engine_undo_json"), "application/json")

            if parsed.path == "/api/redo":
                return self._send_bytes(engine.call_raw("engine_redo_json"), "application/json")

            if parsed.path == "/api/toggle_encryption":
                return self._send_bytes(engine.call_raw("engine_toggle_encryption_json"), "application/json")

            if parsed.path == "/api/backup":
                return self._send_bytes(engine.call_raw("engine_backup_json"), "application/json")

            if parsed.path == "/api/restore":
                return self._send_bytes(engine.call_raw("engine_restore_json"), "application/json")

            if parsed.path == "/api/set_budget":
                return self._send_bytes(
                    engine.call_raw("engine_set_budget_json", str(body.get("category", "")), float(body.get("limit", 0))),
                    "application/json",
                )

            if parsed.path == "/api/export_report":
                out_p = os.path.join(BASE_DIR, "inventory_report.csv")
                return self._send_bytes(engine.call_raw("engine_export_report_json", out_p), "application/json")

            if parsed.path == "/api/export_bill":
                out_p = os.path.join(BASE_DIR, "Project_Bill.md")
                st = str(body.get("status_filter", "All"))
                return self._send_bytes(engine.call_raw("engine_export_bill_json", out_p, st), "application/json")

            if parsed.path == "/api/pair_item":
                op = "remove_edge" if body.get("remove") else "add_edge"
                src = str(body.get("src", ""))
                dst = str(body.get("dst", ""))
                rel = str(body.get("rel", "Paired"))
                return self._send_bytes(engine.call_raw("engine_ds_graph_json", op, src, dst, rel), "application/json")

            self._send_bytes(b'{"ok":false,"message":"Not found"}', "application/json", 404)

    return AppHandler


def find_app_browser():
    candidates = [
        r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
        r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
        r"C:\Program Files\Google\Chrome\Application\chrome.exe",
    ]
    for c in candidates:
        if os.path.exists(c):
            return c
    return None


def main():
    engine = CEngineBridge(BASE_DIR)
    server = ThreadingHTTPServer(("127.0.0.1", 0), make_handler(engine))
    port = server.server_address[1]
    url = f"http://127.0.0.1:{port}/"

    srv_thread = threading.Thread(target=server.serve_forever, daemon=True)
    srv_thread.start()

    browser = find_app_browser()
    profile_dir = None
    try:
        if browser and sys.platform == "win32":
            profile_dir = tempfile.mkdtemp(prefix="expiry_tracker_ui_")
            proc = subprocess.Popen([
                browser,
                f"--app={url}",
                f"--user-data-dir={profile_dir}",
                "--window-size=1280,820",
                "--no-first-run",
                "--no-default-browser-check",
            ])
            proc.wait()
        else:
            webbrowser.open(url)
            print(f"Expiry Tracker UI running at {url}. Press Ctrl+C to quit.")
            srv_thread.join()
    except KeyboardInterrupt:
        pass
    finally:
        server.shutdown()
        engine.shutdown()
        if profile_dir:
            shutil.rmtree(profile_dir, ignore_errors=True)


if __name__ == "__main__":
    main()
