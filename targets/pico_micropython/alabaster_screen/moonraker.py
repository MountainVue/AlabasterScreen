"""One Moonraker JSON-RPC session: identify, subscribe, keep the printer state current."""

try:
    import asyncio
except ImportError:
    import uasyncio as asyncio

import json
import time

from . import __version__
from .websocket import WebSocket


# Field-scoped: subscribing to whole objects costs several times the traffic.
# Klipper skips subscribed objects that do not exist, so optional ones are safe.
BASE_SUBSCRIPTION = {
    "print_stats": ["state", "filename", "print_duration", "total_duration", "filament_used", "info"],
    "virtual_sdcard": ["progress", "file_position"],
    "display_status": ["progress", "message"],
    "heaters": ["available_heaters", "available_sensors"],
    "fan": ["speed"],
    "gcode_move": ["speed_factor", "extrude_factor"],
    "motion_report": ["live_velocity"],
    "toolhead": ["homed_axes"],
    "webhooks": ["state", "state_message"],
}
HEATER_FIELDS = ["temperature", "target", "power"]
SENSOR_FIELDS = ["temperature"]
HISTORY_LENGTH = 12

CONNECT_TIMEOUT_S = 15
REQUEST_TIMEOUT_MS = 10_000
SUPERVISE_INTERVAL_S = 1
# Moonraker broadcasts notify_proc_stat_update every second, so this long
# without any message means the link died without a TCP close.
SILENCE_LIMIT_MS = 30_000
# Moonraker announces a Klippy that becomes ready, but not one that starts
# into an error, so a Klippy that is not ready is polled.
STARTUP_POLL_MS = 5_000
METADATA_RETRY_MS = 30_000
HOST_SAMPLE_MS = 60_000


class RpcError(Exception):
    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


class _PendingRequest:
    def __init__(self):
        self.done = asyncio.Event()
        self.result = None
        self.error = None


class MoonrakerSession:
    def __init__(self, host, port, api_key, printer, clock, on_change, sample_host=False):
        self._host = host
        self._port = port
        self._api_key = api_key
        self._printer = printer
        self._clock = clock
        self._on_change = on_change
        self._sample_host = sample_host
        self._socket = None
        self._next_id = 1
        self._pending = {}
        self._tasks = []
        self._failure = None
        self._last_message_ms = 0
        self._last_host_sample_ms = None
        self._subscribing = False
        self._metadata_requested = ""
        self._metadata_failed = ""
        self._metadata_failed_ms = 0
        self.identified = False

    async def run(self):
        """Run until the connection fails; always raises."""
        self._socket = await asyncio.wait_for(
            WebSocket.connect(self._host, self._port, api_key=self._api_key),
            CONNECT_TIMEOUT_S,
        )
        self._last_message_ms = time.ticks_ms()
        receiver = asyncio.create_task(self._receive())
        try:
            await self.request("server.connection.identify", self._identity())
            self.identified = True
            self._printer.link.connected = True
            self._printer.link.ever_connected = True
            self._changed()
            await self._sync_klippy_state()
            await self._supervise()
        finally:
            receiver.cancel()
            for task in self._tasks:
                task.cancel()
            self._fail_pending("connection closed")
            self._printer.link.connected = False
            await self._socket.close()
            self._changed()

    @property
    def ready(self):
        return self._printer.link.connected and self._printer.link.klippy == "ready"

    async def request(self, method, params=None, timeout_ms=REQUEST_TIMEOUT_MS):
        if self._socket is None or self._socket.closed or self._failure is not None:
            raise RpcError(-1, "not connected")
        request_id = self._next_id
        self._next_id += 1
        pending = _PendingRequest()
        self._pending[request_id] = pending
        message = {"jsonrpc": "2.0", "method": method, "id": request_id}
        if params is not None:
            message["params"] = params
        try:
            await self._socket.send_text(json.dumps(message))
            try:
                await asyncio.wait_for(pending.done.wait(), timeout_ms / 1000)
            except asyncio.TimeoutError:
                raise RpcError(-2, method + " timed out")
        finally:
            del self._pending[request_id]
        if pending.error is not None:
            error = pending.error if isinstance(pending.error, dict) else {}
            raise RpcError(error.get("code", 0), error.get("message", method + " failed"))
        return pending.result

    # Commands. None is replayed after a reconnect: a failed command surfaces
    # as an exception to the caller and is never retried automatically.

    async def gcode(self, script):
        await self.request("printer.gcode.script", {"script": script}, timeout_ms=60_000)

    async def pause(self):
        await self.request("printer.print.pause")

    async def resume(self):
        await self.request("printer.print.resume")

    async def cancel(self):
        await self.request("printer.print.cancel")

    async def start_print(self, filename):
        await self.request("printer.print.start", {"filename": filename})

    async def start_queue(self):
        await self.request("server.job_queue.start")

    async def firmware_restart(self):
        await self.request("printer.firmware_restart")

    def _identity(self):
        identity = {
            "client_name": "AlabasterScreen",
            "version": __version__,
            "type": "display",
            "url": "https://github.com/MountainVue/AlabasterScreen",
        }
        if self._api_key:
            identity["api_key"] = self._api_key
        return identity

    async def _supervise(self):
        next_klippy_poll = time.ticks_add(time.ticks_ms(), STARTUP_POLL_MS)
        while self._failure is None:
            await asyncio.sleep(SUPERVISE_INTERVAL_S)
            now = time.ticks_ms()
            if time.ticks_diff(now, self._last_message_ms) > SILENCE_LIMIT_MS:
                raise OSError("Moonraker stopped responding")
            if (
                self._printer.link.klippy != "ready"
                and not self._subscribing
                and time.ticks_diff(now, next_klippy_poll) >= 0
            ):
                next_klippy_poll = time.ticks_add(now, STARTUP_POLL_MS)
                try:
                    await self._sync_klippy_state()
                except RpcError as error:
                    print("Klippy state poll failed:", error)
        raise self._failure

    async def _receive(self):
        try:
            while True:
                text = await self._socket.receive_text()
                self._last_message_ms = time.ticks_ms()
                self._printer.link.last_message_ms = self._last_message_ms
                self._dispatch(text)
        except Exception as error:
            # Kept for _supervise to raise: an exception left on a finished
            # task is not reliably re-raised by MicroPython's asyncio.
            self._failure = error
        finally:
            self._fail_pending("connection closed")

    def _dispatch(self, text):
        # The largest and most frequent message: parsed at most once a minute,
        # and only when the host's figures are on a screen.
        if text.find("notify_proc_stat_update", 0, 64) >= 0:
            now = time.ticks_ms()
            if not self._sample_host or (
                self._last_host_sample_ms is not None
                and time.ticks_diff(now, self._last_host_sample_ms) < HOST_SAMPLE_MS
            ):
                return
            self._last_host_sample_ms = now
        try:
            message = json.loads(text)
        except ValueError:
            return
        if not isinstance(message, dict):
            return
        request_id = message.get("id")
        if request_id is not None:
            pending = self._pending.get(request_id)
            if pending is not None:
                pending.result = message.get("result")
                pending.error = message.get("error")
                pending.done.set()
            return
        method = message.get("method")
        params = message.get("params")
        first = params[0] if isinstance(params, list) and params and isinstance(params[0], dict) else None
        printer = self._printer
        if method == "notify_status_update":
            if first is not None:
                self._apply_status(first)
        elif method == "notify_klippy_ready":
            self._spawn(self._resubscribe())
        elif method == "notify_klippy_shutdown":
            printer.link.klippy = "shutdown"
            self._changed()
            self._spawn(self._refresh_printer_info())
        elif method == "notify_klippy_disconnected":
            printer.link.klippy = "disconnected"
            self._changed()
        elif method == "notify_history_changed":
            self._spawn(self._refresh_history())
        elif method == "notify_job_queue_changed":
            if first is not None and isinstance(first.get("updated_queue"), list):
                printer.queue.apply(first["updated_queue"], first.get("queue_state"))
                self._changed()
            else:
                self._spawn(self._refresh_queue())
        elif method == "notify_active_spool_set":
            self._spawn(self._refresh_spool())
        elif method == "notify_proc_stat_update":
            if first is not None:
                printer.host.apply_proc_stats(first)
                self._changed()

    async def _sync_klippy_state(self):
        info = await self.request("server.info")
        self._printer.apply_server_info(info)
        self._changed()
        state = info.get("klippy_state") if isinstance(info, dict) else None
        if state == "ready":
            await self._subscribe()
        elif state in ("shutdown", "error"):
            await self._refresh_printer_info()

    async def _subscribe(self):
        if self._subscribing:
            return
        self._subscribing = True
        try:
            objects = dict(BASE_SUBSCRIPTION)
            listed = await self.request("printer.objects.query", {"objects": {"heaters": None}})
            heaters = (listed or {}).get("status", {}).get("heaters", {}) if isinstance(listed, dict) else {}
            for name in heaters.get("available_heaters") or ():
                objects[name] = HEATER_FIELDS
            for name in heaters.get("available_sensors") or ():
                objects.setdefault(name, SENSOR_FIELDS)
            light = self._printer.outputs.light_object
            if light:
                objects[light] = ["value"] if light.startswith("output_pin") else ["color_data"]
            result = await self.request("printer.objects.subscribe", {"objects": objects})
            if isinstance(result, dict) and isinstance(result.get("status"), dict):
                self._apply_status(result["status"])
            await self._refresh_printer_info()
            await self._refresh_history()
            await self._refresh_queue()
            if "spoolman" in self._printer.link.components:
                await self._refresh_spool()
        finally:
            self._subscribing = False

    async def _resubscribe(self):
        try:
            await self._subscribe()
        except (RpcError, OSError) as error:
            print("resubscribe failed:", error)

    async def _refresh_printer_info(self):
        try:
            self._printer.apply_printer_info(await self.request("printer.info"))
            self._changed()
        except (RpcError, OSError) as error:
            print("printer.info failed:", error)

    async def _refresh_history(self):
        try:
            result = await self.request("server.history.list", {"limit": HISTORY_LENGTH, "order": "desc"})
            if isinstance(result, dict) and isinstance(result.get("jobs"), list):
                self._printer.history.apply(result["jobs"])
                self._changed()
        except (RpcError, OSError) as error:
            print("history failed:", error)

    async def _refresh_queue(self):
        try:
            result = await self.request("server.job_queue.status")
            if isinstance(result, dict):
                self._printer.queue.apply(result.get("queued_jobs"), result.get("queue_state"))
                self._changed()
        except (RpcError, OSError) as error:
            print("job queue failed:", error)

    async def _refresh_spool(self):
        material = self._printer.material
        try:
            result = await self.request("server.spoolman.get_spool_id")
            spool_id = result.get("spool_id") if isinstance(result, dict) else None
            material.spool_id = spool_id
            spool = None
            if spool_id is not None:
                response = await self.request(
                    "server.spoolman.proxy",
                    {"request_method": "GET", "path": "/v1/spool/%d" % spool_id, "use_v2_response": True},
                )
                spool = response.get("response") if isinstance(response, dict) and "response" in response else response
            material.apply_spool(spool)
            self._changed()
        except (RpcError, OSError) as error:
            print("Spoolman failed:", error)

    def _apply_status(self, status):
        self._printer.apply_status(status, time.ticks_ms(), self._clock.now() if self._clock else None)
        self._changed()
        self._request_metadata_if_needed()

    def _request_metadata_if_needed(self):
        job = self._printer.job
        filename = job.filename
        if not job.needs_metadata() or filename == self._metadata_requested:
            return
        # Status updates arrive several times a second while printing; a file
        # Moonraker has no metadata for must not be re-requested on each one.
        if (
            filename == self._metadata_failed
            and time.ticks_diff(time.ticks_ms(), self._metadata_failed_ms) < METADATA_RETRY_MS
        ):
            return
        self._metadata_requested = filename
        self._spawn(self._fetch_metadata(filename))

    async def _fetch_metadata(self, filename):
        stored = False
        try:
            metadata = await self.request("server.files.metadata", {"filename": filename})
            stored = self._printer.job.apply_metadata(filename, metadata)
        except (RpcError, OSError) as error:
            print("metadata for", filename, "failed:", error)
        finally:
            self._metadata_requested = ""
        if stored:
            self._changed()
        elif filename == self._printer.job.filename:
            self._metadata_failed = filename
            self._metadata_failed_ms = time.ticks_ms()

    def _spawn(self, coroutine):
        self._tasks = [task for task in self._tasks if not task.done()]
        self._tasks.append(asyncio.create_task(coroutine))

    def _changed(self):
        if self._on_change:
            self._on_change()

    def _fail_pending(self, reason):
        for pending in self._pending.values():
            if not pending.done.is_set():
                pending.error = {"code": -1, "message": reason}
                pending.done.set()
