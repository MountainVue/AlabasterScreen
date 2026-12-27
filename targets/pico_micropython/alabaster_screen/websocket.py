"""Minimal RFC 6455 text client for Moonraker's plain ws:// endpoint."""

try:
    import asyncio
except ImportError:
    import uasyncio as asyncio

import binascii
import hashlib
import os


_GUID = b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11"

_CONTINUATION = 0x0
_TEXT = 0x1
_CLOSE = 0x8
_PING = 0x9
_PONG = 0xA

_NORMAL_CLOSURE = b"\x03\xe8"
_CLOSE_SEND_TIMEOUT_S = 2


class WebSocketClosed(OSError):
    pass


class WebSocket:
    def __init__(self, reader, writer, max_message_bytes=32_768):
        self._reader = reader
        self._writer = writer
        self._max_message_bytes = max_message_bytes
        self._send_lock = asyncio.Lock()
        self.closed = False

    @classmethod
    async def connect(cls, host, port, path="/websocket", api_key="", max_message_bytes=32_768):
        reader, writer = await asyncio.open_connection(host, port)
        try:
            await _handshake(reader, writer, host, port, path, api_key)
        except BaseException:
            writer.close()
            raise
        return cls(reader, writer, max_message_bytes)

    async def send_text(self, text):
        await self._send(_TEXT, text.encode())

    async def receive_text(self):
        """Return the next text message, answering pings on the way."""
        fragments = None
        while not self.closed:
            header = await self._read(2)
            opcode = header[0] & 0x0F
            final = header[0] & 0x80
            masked = header[1] & 0x80
            length = header[1] & 0x7F
            if length == 126:
                length = int.from_bytes(await self._read(2), "big")
            elif length == 127:
                length = int.from_bytes(await self._read(8), "big")
            if length + (len(fragments) if fragments else 0) > self._max_message_bytes:
                raise OSError("WebSocket message larger than %d bytes" % self._max_message_bytes)
            mask = await self._read(4) if masked else None
            payload = await self._read(length)
            if mask:
                payload = _apply_mask(payload, mask)

            if opcode == _TEXT:
                if final:
                    return payload.decode()
                fragments = bytearray(payload)
            elif opcode == _CONTINUATION and fragments is not None:
                fragments.extend(payload)
                if final:
                    return fragments.decode()
            elif opcode == _PING:
                await self._send(_PONG, payload)
            elif opcode == _CLOSE:
                self.closed = True
                raise WebSocketClosed("server closed the WebSocket")
        raise WebSocketClosed("WebSocket is closed")

    async def close(self):
        if not self.closed:
            self.closed = True
            try:
                await asyncio.wait_for(self._send(_CLOSE, _NORMAL_CLOSURE), _CLOSE_SEND_TIMEOUT_S)
            except Exception:
                pass
        try:
            self._writer.close()
            await self._writer.wait_closed()
        except Exception:
            pass

    async def _send(self, opcode, payload):
        if self.closed and opcode != _CLOSE:
            raise WebSocketClosed("WebSocket is closed")
        async with self._send_lock:
            self._writer.write(encode_frame(opcode, payload))
            await self._writer.drain()

    async def _read(self, count):
        try:
            return await self._reader.readexactly(count)
        except EOFError:
            raise WebSocketClosed("connection ended")


def encode_frame(opcode, payload, mask=None):
    """Build one final, masked client frame."""
    length = len(payload)
    frame = bytearray((0x80 | opcode,))
    if length < 126:
        frame.append(0x80 | length)
    elif length <= 0xFFFF:
        frame.append(0x80 | 126)
        frame.extend(length.to_bytes(2, "big"))
    else:
        frame.append(0x80 | 127)
        frame.extend(length.to_bytes(8, "big"))
    mask = mask or os.urandom(4)
    frame.extend(mask)
    frame.extend(_apply_mask(payload, mask))
    return frame


def _apply_mask(payload, mask):
    masked = bytearray(payload)
    for index in range(len(masked)):
        masked[index] ^= mask[index & 3]
    return masked


async def _handshake(reader, writer, host, port, path, api_key):
    key = binascii.b2a_base64(os.urandom(16)).strip()
    request = (
        "GET %s HTTP/1.1\r\n"
        "Host: %s:%d\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Key: %s\r\n"
        "Sec-WebSocket-Version: 13\r\n" % (path, host, port, key.decode())
    )
    if api_key:
        request += "X-Api-Key: %s\r\n" % api_key
    writer.write((request + "\r\n").encode())
    await writer.drain()

    status = await reader.readline()
    if b" 101 " not in status:
        raise OSError("WebSocket upgrade rejected: %s" % status.decode().strip())
    accept = None
    while True:
        line = await reader.readline()
        if line in (b"", b"\r\n", b"\n"):
            break
        separator = line.find(b":")
        if line[:separator].strip().lower() == b"sec-websocket-accept":
            accept = line[separator + 1 :].strip()
    if accept != binascii.b2a_base64(hashlib.sha1(key + _GUID).digest()).strip():
        raise OSError("invalid Sec-WebSocket-Accept header")
