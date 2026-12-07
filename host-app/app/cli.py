"""Command-line interface for sending JSON text files to a selected COM port."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from app.models import PortInfo
from app.serial_service import (
    ATMEGA_MAX_JSON_BYTES,
    DEFAULT_BAUDRATE,
    DEFAULT_RESPONSE_WAIT_S,
    DEFAULT_TIMEOUT_S,
    SerialJsonService,
    SerialServiceError,
)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="serial-json",
        description=(
            "Send JSON object(s) from a text file to a selected COM port "
            "(defaults match the ATmega firmware: 9600 baud, 8N1, <= 127 bytes)."
        ),
    )
    parser.add_argument(
        "file",
        nargs="?",
        type=Path,
        help="Path to the text/JSON file to send.",
    )
    parser.add_argument(
        "-p",
        "--port",
        help="Target COM port (e.g. COM3). If omitted, you will be prompted to pick one.",
    )
    parser.add_argument(
        "-b",
        "--baud",
        type=int,
        default=DEFAULT_BAUDRATE,
        help=f"Baud rate (default: {DEFAULT_BAUDRATE}).",
    )
    parser.add_argument(
        "-l",
        "--list-ports",
        action="store_true",
        help="List available COM ports and exit.",
    )
    parser.add_argument(
        "--wait",
        type=float,
        default=DEFAULT_RESPONSE_WAIT_S,
        help=(
            "Seconds to wait for device response lines after each JSON object "
            f"(default: {DEFAULT_RESPONSE_WAIT_S}). Use 0 to skip reading."
        ),
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=DEFAULT_TIMEOUT_S,
        help=f"Serial read/write timeout in seconds (default: {DEFAULT_TIMEOUT_S}).",
    )
    parser.add_argument(
        "--char-delay-ms",
        type=float,
        default=0.0,
        help="Optional delay in milliseconds between transmitted bytes (default: 0).",
    )
    parser.add_argument(
        "--between-ms",
        type=float,
        default=50.0,
        help="Delay in milliseconds between multiple JSON objects in one file (default: 50).",
    )
    parser.add_argument(
        "--append-newline",
        action="store_true",
        help="Append CRLF after each JSON object (disabled by default for ATmega).",
    )
    parser.add_argument(
        "--no-size-limit",
        action="store_true",
        help=f"Disable the default {ATMEGA_MAX_JSON_BYTES}-byte ATmega payload size check.",
    )
    parser.add_argument(
        "--json-output",
        action="store_true",
        help="Print results as machine-readable JSON.",
    )
    return parser


def print_ports(ports: list[PortInfo]) -> None:
    if not ports:
        print("No serial (COM) ports detected.")
        return
    print("Available serial ports:")
    for idx, port in enumerate(ports, start=1):
        desc = f" — {port.description}" if port.description else ""
        print(f"  [{idx}] {port.device}{desc}")


def prompt_for_port(ports: list[PortInfo]) -> str:
    if not ports:
        raise SerialServiceError(
            "No COM ports detected. Connect the device or specify --port manually."
        )

    print_ports(ports)
    while True:
        try:
            choice = input("Select port number (or type COM name, e.g. COM3): ").strip()
        except EOFError as exc:
            raise SerialServiceError("No port selected (stdin closed).") from exc

        if not choice:
            continue
        if choice.isdigit():
            index = int(choice) - 1
            if 0 <= index < len(ports):
                return ports[index].device
            print(f"Please enter a number between 1 and {len(ports)}.")
            continue
        return choice


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    max_bytes = None if args.no_size_limit else ATMEGA_MAX_JSON_BYTES
    service = SerialJsonService(max_payload_bytes=max_bytes)

    if args.list_ports:
        ports = service.list_available_ports()
        if args.json_output:
            print(json.dumps([p.to_dict() for p in ports], indent=2))
        else:
            print_ports(ports)
        return 0

    if args.file is None:
        parser.error("Provide a JSON file path or use --list-ports.")

    try:
        target_port = args.port or prompt_for_port(service.list_available_ports())
        results = service.send_json_file(
            port=target_port,
            file_path=args.file,
            baudrate=args.baud,
            timeout=args.timeout,
            response_wait=args.wait,
            append_newline=args.append_newline,
            char_delay_ms=args.char_delay_ms,
            between_messages_ms=args.between_ms,
        )
    except SerialServiceError as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1

    if args.json_output:
        print(json.dumps([r.to_dict() for r in results], indent=2))
        return 0

    for idx, result in enumerate(results, start=1):
        prefix = f"[{idx}/{len(results)}] " if len(results) > 1 else ""
        print(
            f"{prefix}Sent {result.bytes_sent} bytes to {result.port} @ {result.baudrate} baud: "
            f"{result.sent_payload}"
        )
        if result.responses:
            print("  Device response:")
            for line in result.responses:
                print(f"    < {line}")
        elif args.wait > 0:
            print("  Device response: (none within wait window)")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
