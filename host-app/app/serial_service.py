"""Core serial communication service for sending JSON objects to a COM port.

This module is intentionally decoupled from both CLI and HTTP/REST frameworks so
the same logic can power the command-line tool today and a FastAPI web service
on localhost tomorrow.
"""

from __future__ import annotations

import json
import threading
import time
from pathlib import Path
from typing import Any, Callable

import serial
from serial.tools import list_ports

from app.models import PortInfo, SendResult

# Matches ATmega firmware defaults in main.c (USART_BAUDRATE 9600) and
# controller.h (JSON_SIZE 128, leaving 1 byte for the trailing NUL terminator).
DEFAULT_BAUDRATE = 9600
DEFAULT_TIMEOUT_S = 1.0
DEFAULT_RESPONSE_WAIT_S = 0.5
ATMEGA_MAX_JSON_BYTES = 127


class SerialServiceError(Exception):
    """Base error raised by SerialJsonService."""


class JsonPayloadError(SerialServiceError):
    """Raised when input JSON is invalid or exceeds firmware constraints."""


class SerialJsonService:
    """Thread-safe service for listing COM ports and exchanging JSON over UART."""

    def __init__(
        self,
        *,
        serial_factory: Callable[..., serial.Serial] = serial.Serial,
        max_payload_bytes: int | None = ATMEGA_MAX_JSON_BYTES,
    ) -> None:
        self._serial_factory = serial_factory
        self._max_payload_bytes = max_payload_bytes
        self._lock = threading.Lock()

    @staticmethod
    def list_available_ports() -> list[PortInfo]:
        """Return all serial ports currently detected by the OS."""
        ports = sorted(list_ports.comports(), key=lambda p: p.device)
        return [
            PortInfo(
                device=p.device,
                description=p.description or "",
                hwid=p.hwid or "",
            )
            for p in ports
        ]

    def serialize_payload(self, payload: dict[str, Any]) -> bytes:
        """Validate and minify a JSON object into UTF-8 bytes for the microcontroller."""
        if not isinstance(payload, dict):
            raise JsonPayloadError(
                f"Expected a JSON object ({{...}}), got {type(payload).__name__}."
            )

        compact = json.dumps(payload, separators=(",", ":"), ensure_ascii=False)
        encoded = compact.encode("utf-8")

        if self._max_payload_bytes is not None and len(encoded) > self._max_payload_bytes:
            raise JsonPayloadError(
                f"Minified JSON is {len(encoded)} bytes, which exceeds the "
                f"limit of {self._max_payload_bytes} bytes."
            )

        return encoded

    def load_json_file(self, file_path: str | Path) -> list[dict[str, Any]]:
        """Read a text/JSON file and return a list of JSON objects to send.

        Supports:
        - A single JSON object: ``{"port": "A", ...}``
        - A JSON array of objects: ``[{...}, {...}]``
        - Newline-delimited JSON objects (NDJSON), one object per non-empty line.
        """
        path = Path(file_path)
        if not path.is_file():
            raise JsonPayloadError(f"File not found: {path}")

        raw_text = path.read_text(encoding="utf-8").strip()
        if not raw_text:
            raise JsonPayloadError(f"File is empty: {path}")

        try:
            parsed = json.loads(raw_text)
        except json.JSONDecodeError:
            return self._parse_ndjson(raw_text, path)

        if isinstance(parsed, dict):
            return [parsed]
        if isinstance(parsed, list):
            if not parsed:
                raise JsonPayloadError(f"JSON array in {path} is empty.")
            if not all(isinstance(item, dict) for item in parsed):
                raise JsonPayloadError(
                    f"All items in JSON array ({path}) must be JSON objects."
                )
            return parsed

        raise JsonPayloadError(
            f"Unsupported top-level JSON type in {path}: {type(parsed).__name__}. "
            "Expected a JSON object or array of objects."
        )

    @staticmethod
    def _parse_ndjson(raw_text: str, path: Path) -> list[dict[str, Any]]:
        objects: list[dict[str, Any]] = []
        for line_no, line in enumerate(raw_text.splitlines(), start=1):
            stripped = line.strip()
            if not stripped:
                continue
            try:
                item = json.loads(stripped)
            except json.JSONDecodeError as exc:
                raise JsonPayloadError(
                    f"Invalid JSON in {path} on line {line_no}: {exc.msg}"
                ) from exc
            if not isinstance(item, dict):
                raise JsonPayloadError(
                    f"Line {line_no} in {path} is not a JSON object."
                )
            objects.append(item)
        if not objects:
            raise JsonPayloadError(f"No JSON objects found in {path}.")
        return objects

    def send_json(
        self,
        port: str,
        payload: dict[str, Any],
        *,
        baudrate: int = DEFAULT_BAUDRATE,
        timeout: float = DEFAULT_TIMEOUT_S,
        response_wait: float = DEFAULT_RESPONSE_WAIT_S,
        append_newline: bool = False,
        char_delay_ms: float = 0.0,
    ) -> SendResult:
        """Send a single JSON object to ``port`` and collect any reply lines."""
        results = self.send_many(
            port=port,
            payloads=[payload],
            baudrate=baudrate,
            timeout=timeout,
            response_wait=response_wait,
            append_newline=append_newline,
            char_delay_ms=char_delay_ms,
        )
        return results[0]

    def send_json_file(
        self,
        port: str,
        file_path: str | Path,
        *,
        baudrate: int = DEFAULT_BAUDRATE,
        timeout: float = DEFAULT_TIMEOUT_S,
        response_wait: float = DEFAULT_RESPONSE_WAIT_S,
        append_newline: bool = False,
        char_delay_ms: float = 0.0,
        between_messages_ms: float = 50.0,
    ) -> list[SendResult]:
        """Load JSON object(s) from ``file_path`` and send them over ``port``."""
        payloads = self.load_json_file(file_path)
        return self.send_many(
            port=port,
            payloads=payloads,
            baudrate=baudrate,
            timeout=timeout,
            response_wait=response_wait,
            append_newline=append_newline,
            char_delay_ms=char_delay_ms,
            between_messages_ms=between_messages_ms,
        )

    def send_many(
        self,
        port: str,
        payloads: list[dict[str, Any]],
        *,
        baudrate: int = DEFAULT_BAUDRATE,
        timeout: float = DEFAULT_TIMEOUT_S,
        response_wait: float = DEFAULT_RESPONSE_WAIT_S,
        append_newline: bool = False,
        char_delay_ms: float = 0.0,
        between_messages_ms: float = 50.0,
    ) -> list[SendResult]:
        """Validate and transmit one or more JSON objects in a single serial session."""
        encoded_items = [self.serialize_payload(p) for p in payloads]

        with self._lock:
            try:
                with self._serial_factory(
                    port=port,
                    baudrate=baudrate,
                    bytesize=serial.EIGHTBITS,
                    parity=serial.PARITY_NONE,
                    stopbits=serial.STOPBITS_ONE,
                    timeout=min(timeout, 0.2),
                    write_timeout=timeout,
                ) as ser:
                    ser.reset_input_buffer()
                    results: list[SendResult] = []

                    for index, raw_bytes in enumerate(encoded_items):
                        wire_bytes = raw_bytes + (b"\r\n" if append_newline else b"")
                        bytes_sent = self._write_bytes(ser, wire_bytes, char_delay_ms)
                        responses = self._read_responses(ser, response_wait)
                        results.append(
                            SendResult(
                                port=port,
                                baudrate=baudrate,
                                sent_payload=raw_bytes.decode("utf-8"),
                                bytes_sent=bytes_sent,
                                responses=responses,
                            )
                        )
                        if index < len(encoded_items) - 1 and between_messages_ms > 0:
                            time.sleep(between_messages_ms / 1000.0)

                    return results
            except serial.SerialException as exc:
                raise SerialServiceError(f"Serial error on {port}: {exc}") from exc

    @staticmethod
    def _write_bytes(
        ser: serial.Serial, data: bytes, char_delay_ms: float
    ) -> int:
        if char_delay_ms <= 0:
            written = ser.write(data)
            ser.flush()
            return int(written or 0)

        total = 0
        delay_s = char_delay_ms / 1000.0
        for byte in data:
            total += int(ser.write(bytes([byte])) or 0)
            ser.flush()
            time.sleep(delay_s)
        return total

    @staticmethod
    def _read_responses(ser: serial.Serial, wait_seconds: float) -> list[str]:
        if wait_seconds <= 0:
            return []

        lines: list[str] = []
        deadline = time.monotonic() + wait_seconds
        while time.monotonic() < deadline:
            raw_line = ser.readline()
            if raw_line:
                decoded = raw_line.decode("utf-8", errors="replace").strip()
                if decoded:
                    lines.append(decoded)
            elif lines:
                # We already received at least one line and the port went quiet.
                break
        return lines
