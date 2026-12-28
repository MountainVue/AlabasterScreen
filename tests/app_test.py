"""Runs the real application against a Moonraker in this process.

    python3 tests/app_test.py build/alabaster-screen
"""

import base64
import hashlib
import json
import pathlib
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest

APP = None
CUBE = pathlib.Path(__file__).resolve().parent.parent / "fixtures" / "cube.png"
KEY_SUFFIX = b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11"

STATUS = {
    "webhooks": {"state": "ready", "state_message": "Printer is ready"},
    "print_stats": {"state": "printing", "filename": "my part.gcode", "print_duration": 600},
    "virtual_sdcard": {"progress": 0.5},
    "extruder": {"temperature": 210, "target": 210},
    "heater_bed": {"temperature": 60, "target": 60},
}
ANSWERS = {
    "server.connection.identify": {"connection_id": 1},
    "server.info": {"klippy_state": "ready"},
    "printer.objects.list": {"objects": ["extruder", "heater_bed"]},
    "printer.objects.subscribe": {"status": STATUS},
    "printer.objects.query": {"status": {"configfile": {"settings": {"padding": "x" * 200000}}}},
    "machine.device_power.devices": {"devices": []},
    "printer.info": {"hostname": "fake-printer"},
    "server.temperature_store": {},
    "server.history.list": {"jobs": []},
    "server.database.get_item": {"value": "000001"},
    "machine.update.status": {"busy": False, "version_info": {}},
    "server.announcements.list": {"entries": []},
    "server.webcams.list": {"webcams": []},
    "server.spoolman.status": {"spoolman_connected": True, "spool_id": 4},
    "server.spoolman.proxy": {"response": {"id": 4, "remaining_weight": 640, "filament": {"name": "ABS"}}, "error": None},
    "server.files.list": [{"path": "my part.gcode", "modified": 1}],
    "server.files.metadata": {
        "estimated_time": 1200,
        "thumbnails": [{"width": 300, "relative_path": ".thumbs/my part.png"}],
    },
}


class FakeMoonraker:
    """Accepts connections one after another; `drop_first` closes the first one early."""

    def __init__(self, drop_first=False):
        self.listener = socket.create_server(("127.0.0.1", 0))
        self.port = self.listener.getsockname()[1]
        self.drop_first = drop_first
        self.websockets = 0
        self.methods = []
        self.paths = []
        self.pongs = 0
        self.unmasked = 0
        threading.Thread(target=self.accept, daemon=True).start()

    def accept(self):
        while True:
            try:
                connection, _ = self.listener.accept()
            except OSError:
                return
            threading.Thread(target=self.serve, args=(connection,), daemon=True).start()

    def serve(self, connection):
        with connection, connection.makefile("rb") as stream:
            try:
                path = stream.readline().split()[1].decode()
                headers = {}
                while (line := stream.readline().strip()):
                    name, value = line.split(b":", 1)
                    headers[name.lower()] = value.strip()
                self.paths.append(path)
                if path == "/websocket":
                    self.websocket(connection, stream, headers)
                else:
                    body = CUBE.read_bytes()
                    connection.sendall(b"HTTP/1.1 200 OK\r\nContent-Length: %d\r\n\r\n" % len(body) + body)
            except (OSError, ValueError, struct.error, IndexError):
                pass

    def websocket(self, connection, stream, headers):
        self.websockets += 1
        accept = base64.b64encode(hashlib.sha1(headers[b"sec-websocket-key"] + KEY_SUFFIX).digest())
        connection.sendall(b"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
                           b"Connection: Upgrade\r\nSec-WebSocket-Accept: " + accept + b"\r\n\r\n")
        connection.sendall(b"\x89\x02hi")
        while True:
            first, second = stream.read(2)
            size = second & 0x7F
            if size == 126:
                size = struct.unpack(">H", stream.read(2))[0]
            if not second & 0x80:
                self.unmasked += 1
            mask = stream.read(4)
            payload = bytes(b ^ mask[i % 4] for i, b in enumerate(stream.read(size)))
            if first & 0x0F == 10:
                self.pongs += payload == b"hi"
                continue
            if first & 0x0F != 1:
                continue
            request = json.loads(payload)
            self.methods.append(request["method"])
            if self.drop_first and self.websockets == 1 and request["method"] == "printer.objects.subscribe":
                return
            answer = json.dumps({"jsonrpc": "2.0", "id": request["id"], "result": ANSWERS[request["method"]]}).encode()
            self.send_split(connection, answer)

    @staticmethod
    def send_split(connection, payload):
        """As two fragments, each in several writes, which is how a large answer can arrive."""
        half = len(payload) // 2
        for opcode, part in ((0x01, payload[:half]), (0x80, payload[half:])):
            if len(part) < 126:
                header = struct.pack(">BB", opcode, len(part))
            elif len(part) < 65536:
                header = struct.pack(">BBH", opcode, 126, len(part))
            else:
                header = struct.pack(">BBQ", opcode, 127, len(part))
            frame = header + part
            connection.sendall(frame[:1])
            connection.sendall(frame[1:])


def run(port, seconds, extra=""):
    with tempfile.TemporaryDirectory() as folder:
        config = pathlib.Path(folder) / ".AlabasterScreen.conf"
        config.write_text(f"[main]\nlanguage: en\n[printer Test]\nmoonraker_port: {port}\n{extra}")
        image = pathlib.Path(folder) / "screen.png"
        result = subprocess.run(
            [APP, "--config", config, "--screenshot", image, "--seconds", str(seconds)],
            capture_output=True, text=True, timeout=30)
        return result, image.read_bytes() if image.exists() else b""


class AppTest(unittest.TestCase):
    def test_it_connects_and_fetches_what_the_screen_shows(self):
        moonraker = FakeMoonraker()
        result, image = run(moonraker.port, 3)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(image.startswith(b"\x89PNG"))
        self.assertEqual(set(ANSWERS) - set(moonraker.methods), set())
        self.assertIn("/server/files/gcodes/.thumbs/my%20part.png", moonraker.paths)
        self.assertEqual(moonraker.pongs, 1)
        self.assertEqual(moonraker.unmasked, 0)

        offline, blank = run(1, 2)
        self.assertEqual(offline.returncode, 0)
        self.assertNotEqual(image, blank)

    def test_it_reconnects_and_subscribes_again(self):
        moonraker = FakeMoonraker(drop_first=True)
        result, _ = run(moonraker.port, 5)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(moonraker.websockets, 2)
        self.assertEqual(moonraker.methods.count("printer.objects.subscribe"), 2)

    def test_it_shows_a_build_until_the_build_ends(self):
        with tempfile.TemporaryDirectory() as folder:
            image = pathlib.Path(folder) / "screen.png"
            app = subprocess.Popen([APP, "--build-log", "/dev/stdin", "--screenshot", image], stdin=subprocess.PIPE)
            app.stdin.write(b"[ 40%] Building CXX object main.cpp.o\n")
            app.stdin.flush()
            time.sleep(0.5)
            self.assertIsNone(app.poll())
            app.stdin.close()
            self.assertEqual(app.wait(timeout=5), 0)
            self.assertTrue(image.read_bytes().startswith(b"\x89PNG"))

    def test_an_unknown_layout_is_an_error(self):
        result, _ = run(1, 1, "[main]\nscreen: nope\n")
        self.assertEqual(result.returncode, 1)
        self.assertIn("no profile named nope", result.stderr)


if __name__ == "__main__":
    APP = str(pathlib.Path(sys.argv.pop(1)).resolve())
    unittest.main()
