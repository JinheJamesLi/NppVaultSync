from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs
import hashlib
import sqlite3
import time

DB_PATH = "vault_server.db"
USERS = {"admin": "my_secret_key_123"}
DEFAULT_REPOS = ["notes", "work"]


def init_db():
    with sqlite3.connect(DB_PATH) as conn:
        conn.execute("""CREATE TABLE IF NOT EXISTS docs (
            owner TEXT, repo TEXT, rel_path TEXT, sha256 TEXT, mtime INTEGER, content BLOB,
            PRIMARY KEY (owner, repo, rel_path)
        )""")
        conn.execute("""CREATE TABLE IF NOT EXISTS history (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            owner TEXT, repo TEXT, rel_path TEXT, sha256 TEXT, mtime INTEGER, content BLOB
        )""")


class Handler(BaseHTTPRequestHandler):
    def _auth(self):
        auth = self.headers.get("Authorization", "")
        token = auth.removeprefix("Bearer ").strip()
        qs = parse_qs(urlparse(self.path).query)
        user = qs.get("user", [""])[0]
        if user and USERS.get(user) == token:
            return user
        return None

    def do_POST(self):
        if urlparse(self.path).path == "/api/repos":
            length = int(self.headers.get("Content-Length", 0))
            body = self.rfile.read(length).decode("utf-8", errors="ignore").splitlines()
            if len(body) >= 2 and USERS.get(body[0]) == body[1]:
                self.send_response(200)
                self.end_headers()
                self.wfile.write(("\n".join(DEFAULT_REPOS) + "\n").encode("utf-8"))
                return
        self.send_response(401)
        self.end_headers()

    def do_GET(self):
        user = self._auth()
        if not user:
            self.send_response(401)
            self.end_headers()
            return
        p = urlparse(self.path)
        qs = parse_qs(p.query)
        repo = qs.get("repo", [""])[0]
        with sqlite3.connect(DB_PATH) as conn:
            if p.path == "/api/docs":
                rows = conn.execute(
                    "SELECT rel_path, sha256, mtime FROM docs WHERE owner=? AND repo=?",
                    (user, repo),
                ).fetchall()
                out = "\n".join(f"{r[0]}\t{r[1]}\t{r[2]}" for r in rows)
                self.send_response(200)
                self.end_headers()
                self.wfile.write(out.encode("utf-8"))
                return
            if p.path == "/api/doc":
                rel = qs.get("path", [""])[0]
                row = conn.execute(
                    "SELECT content FROM docs WHERE owner=? AND repo=? AND rel_path=?",
                    (user, repo, rel),
                ).fetchone()
                if row:
                    self.send_response(200)
                    self.end_headers()
                    self.wfile.write(row[0])
                    return
        self.send_response(404)
        self.end_headers()

    def do_PUT(self):
        user = self._auth()
        if not user:
            self.send_response(401)
            self.end_headers()
            return
        p = urlparse(self.path)
        if p.path == "/api/doc":
            qs = parse_qs(p.query)
            repo = qs.get("repo", [""])[0]
            rel = qs.get("path", [""])[0]
            length = int(self.headers.get("Content-Length", 0))
            content = self.rfile.read(length)
            sha = hashlib.sha256(content).hexdigest()
            now = int(time.time())
            with sqlite3.connect(DB_PATH) as conn:
                conn.execute(
                    "INSERT OR REPLACE INTO docs VALUES (?, ?, ?, ?, ?, ?)",
                    (user, repo, rel, sha, now, content),
                )
                conn.execute(
                    "INSERT INTO history (owner, repo, rel_path, sha256, mtime, content) VALUES (?, ?, ?, ?, ?, ?)",
                    (user, repo, rel, sha, now, content),
                )
            self.send_response(200)
            self.end_headers()
            return
        self.send_response(404)
        self.end_headers()


if __name__ == "__main__":
    init_db()
    print("Vault server listening on port 8765")
    ThreadingHTTPServer(("0.0.0.0", 8765), Handler).serve_forever()
