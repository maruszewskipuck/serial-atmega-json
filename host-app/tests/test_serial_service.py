"""Unit tests for SerialJsonService and CLI argument handling."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from app.serial_service import JsonPayloadError, SerialJsonService


class FakeSerial:
    """In-memory mock of pyserial.Serial for offline testing."""

    def __init__(self, responses: list[bytes] | None = None, **kwargs: object) -> None:
        self.init_kwargs = kwargs
        self.written = bytearray()
        self._responses = list(responses or [])
        self.reset_called = False
        self.closed = False

    def __enter__(self) -> FakeSerial:
        return self

    def __exit__(self, exc_type: object, exc: object, tb: object) -> None:
        self.closed = True

    def reset_input_buffer(self) -> None:
        self.reset_called = True

    def write(self, data: bytes) -> int:
        self.written.extend(data)
        return len(data)

    def flush(self) -> None:
        pass

    def readline(self) -> bytes:
        if self._responses:
            return self._responses.pop(0)
        return b""


class SerialJsonServiceTests(unittest.TestCase):
    def test_serialize_minifies_json_object(self) -> None:
        service = SerialJsonService()
        encoded = service.serialize_payload(
            {"port": "A", "dir": "1", "val": "1", "pos": "0"}
        )
        self.assertEqual(encoded, b'{"port":"A","dir":"1","val":"1","pos":"0"}')

    def test_serialize_rejects_oversized_payload(self) -> None:
        service = SerialJsonService(max_payload_bytes=20)
        with self.assertRaises(JsonPayloadError):
            service.serialize_payload({"port": "A", "dir": "1", "val": "1", "pos": "0"})

    def test_send_json_file_single_object_and_reads_reply(self) -> None:
        fake = FakeSerial(responses=[b"JSMN dziala!!!\r\n"])
        service = SerialJsonService(serial_factory=lambda **kw: fake)

        with tempfile.TemporaryDirectory() as tmp:
            file_path = Path(tmp) / "cmd.txt"
            file_path.write_text(
                '{\n  "port": "A",\n  "dir": "1",\n  "val": "1",\n  "pos": "0"\n}\n',
                encoding="utf-8",
            )
            results = service.send_json_file("COM3", file_path, response_wait=0.2)

        self.assertEqual(len(results), 1)
        self.assertEqual(
            bytes(fake.written), b'{"port":"A","dir":"1","val":"1","pos":"0"}'
        )
        self.assertEqual(results[0].responses, ["JSMN dziala!!!"])
        self.assertTrue(fake.reset_called)
        self.assertTrue(fake.closed)

    def test_send_json_file_supports_json_array(self) -> None:
        fake = FakeSerial(responses=[b"OK1\r\n", b"OK2\r\n"])
        service = SerialJsonService(serial_factory=lambda **kw: fake)

        with tempfile.TemporaryDirectory() as tmp:
            file_path = Path(tmp) / "batch.json"
            file_path.write_text(
                '[{"port":"A","pos":"0"},{"port":"B","pos":"1"}]',
                encoding="utf-8",
            )
            results = service.send_json_file(
                "COM4", file_path, response_wait=0.0, between_messages_ms=0.0
            )

        self.assertEqual(len(results), 2)
        self.assertEqual(
            bytes(fake.written),
            b'{"port":"A","pos":"0"}{"port":"B","pos":"1"}',
        )

    def test_send_json_file_supports_ndjson(self) -> None:
        fake = FakeSerial()
        service = SerialJsonService(serial_factory=lambda **kw: fake)

        with tempfile.TemporaryDirectory() as tmp:
            file_path = Path(tmp) / "lines.txt"
            file_path.write_text(
                '{"port":"A","val":"1"}\n\n{"port":"A","val":"0"}\n',
                encoding="utf-8",
            )
            results = service.send_json_file(
                "COM4", file_path, response_wait=0.0, between_messages_ms=0.0
            )

        self.assertEqual(len(results), 2)
        self.assertEqual(
            bytes(fake.written),
            b'{"port":"A","val":"1"}{"port":"A","val":"0"}',
        )

    def test_invalid_json_raises_error(self) -> None:
        service = SerialJsonService()
        with tempfile.TemporaryDirectory() as tmp:
            file_path = Path(tmp) / "broken.txt"
            file_path.write_text("{not valid json", encoding="utf-8")
            with self.assertRaises(JsonPayloadError):
                service.load_json_file(file_path)


if __name__ == "__main__":
    unittest.main()
