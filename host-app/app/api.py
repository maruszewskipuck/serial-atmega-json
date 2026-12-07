"""FastAPI localhost REST service built on top of SerialJsonService.

Run locally when you are ready to expose the serial bridge over HTTP:
    uvicorn app.api:app --host 127.0.0.1 --port 8000 --reload

Interactive Swagger documentation is automatically served at:
    http://127.0.0.1:8000/docs
"""

from __future__ import annotations

from typing import Any

from fastapi import FastAPI, HTTPException
from pydantic import BaseModel, Field

from app.serial_service import (
    DEFAULT_BAUDRATE,
    DEFAULT_RESPONSE_WAIT_S,
    JsonPayloadError,
    SerialJsonService,
    SerialServiceError,
)

app = FastAPI(
    title="Serial ATmega JSON Bridge",
    version="0.1.0",
    description="Localhost REST API for sending and receiving JSON objects over a COM port.",
)

service = SerialJsonService()


class SendJsonRequest(BaseModel):
    port: str = Field(..., examples=["COM3"], description="Target serial COM port.")
    payload: dict[str, Any] = Field(
        ...,
        examples=[{"port": "A", "dir": "1", "val": "1", "pos": "0"}],
        description="JSON object to minify and transmit to the microcontroller.",
    )
    baudrate: int = Field(default=DEFAULT_BAUDRATE, gt=0)
    response_wait: float = Field(default=DEFAULT_RESPONSE_WAIT_S, ge=0.0, le=10.0)
    append_newline: bool = False
    char_delay_ms: float = Field(default=0.0, ge=0.0, le=500.0)


@app.get("/health")
def health() -> dict[str, str]:
    return {"status": "ok"}


@app.get("/ports")
def list_ports() -> list[dict[str, str]]:
    """Return available COM ports detected on this machine."""
    return [p.to_dict() for p in service.list_available_ports()]


@app.post("/send")
def send_json(request: SendJsonRequest) -> dict[str, Any]:
    """Send a JSON object to the selected COM port and return the device reply."""
    try:
        result = service.send_json(
            port=request.port,
            payload=request.payload,
            baudrate=request.baudrate,
            response_wait=request.response_wait,
            append_newline=request.append_newline,
            char_delay_ms=request.char_delay_ms,
        )
    except JsonPayloadError as exc:
        raise HTTPException(status_code=400, detail=str(exc)) from exc
    except SerialServiceError as exc:
        raise HTTPException(status_code=502, detail=str(exc)) from exc

    return result.to_dict()
