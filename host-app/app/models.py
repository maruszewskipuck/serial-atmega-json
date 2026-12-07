"""Shared data models used by both the CLI and REST API layers."""

from __future__ import annotations

from dataclasses import asdict, dataclass, field
from typing import Any


@dataclass(frozen=True)
class PortInfo:
    """Metadata for an available serial (COM) port."""

    device: str
    description: str
    hwid: str

    def to_dict(self) -> dict[str, str]:
        return asdict(self)


@dataclass(frozen=True)
class SendResult:
    """Result of sending one JSON payload to a serial port."""

    port: str
    baudrate: int
    sent_payload: str
    bytes_sent: int
    responses: list[str] = field(default_factory=list)

    def to_dict(self) -> dict[str, Any]:
        return asdict(self)
