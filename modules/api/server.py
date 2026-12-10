#!/usr/bin/env python3
"""Local web/API bridge for the AutoService SQLite database."""

import json
import sqlite3
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse

ROOT = Path(__file__).resolve().parents[2]
WEB_ROOT = ROOT / "modules" / "web"
DATABASE = ROOT / "autoservice.db"


def open_database():
    connection = sqlite3.connect(DATABASE)
    connection.execute(
        "CREATE TABLE IF NOT EXISTS web_state (id INTEGER PRIMARY KEY CHECK(id=1), payload TEXT NOT NULL)"
    )
    return connection


def initial_state(connection):
    row = connection.execute("SELECT payload FROM web_state WHERE id=1").fetchone()
    if row:
        return json.loads(row[0])
    try:
        cars = [
            {"id": row[0], "name": row[1], "plate": row[2], "km": row[3],
             "nextService": row[4], "ownerId": row[5], "date": "", "tasks": []}
            for row in connection.execute(
                "SELECT id,name,plate,mileage,next_service,owner_id FROM cars ORDER BY id"
            )
        ]
    except sqlite3.OperationalError:
        cars = []
    return {"cars": cars}


class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(WEB_ROOT), **kwargs)

    def send_json(self, status, value):
        body = json.dumps(value, ensure_ascii=False).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(body)

    def do_OPTIONS(self):
        self.send_response(204)
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, PUT, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")
        self.end_headers()

    def do_GET(self):
        if urlparse(self.path).path != "/api/state":
            return super().do_GET()
        with open_database() as connection:
            self.send_json(200, initial_state(connection))

    def do_PUT(self):
        if urlparse(self.path).path != "/api/state":
            self.send_error(404)
            return
        try:
            length = int(self.headers.get("Content-Length", "0"))
            payload = json.loads(self.rfile.read(length))
            if not isinstance(payload, dict) or not isinstance(payload.get("cars"), list):
                raise ValueError("ожидался объект с массивом cars")
            text = json.dumps(payload, ensure_ascii=False)
            with open_database() as connection:
                connection.execute(
                    "INSERT INTO web_state(id,payload) VALUES(1,?) "
                    "ON CONFLICT(id) DO UPDATE SET payload=excluded.payload",
                    (text,),
                )
            self.send_json(200, {"saved": True})
        except (ValueError, json.JSONDecodeError) as error:
            self.send_json(400, {"error": str(error)})


if __name__ == "__main__":
    server = ThreadingHTTPServer(("127.0.0.1", 8000), Handler)
    print("AutoService: http://127.0.0.1:8000")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
