# Serial ATmega JSON Host App

A lightweight Python application for sending JSON objects from a text file to a selected COM port, structured cleanly so it can grow into a `localhost` REST web service using **FastAPI**.

## Architecture

- **`app/serial_service.py`** — Reusable, thread-safe core service (`SerialJsonService`). Handles COM port discovery, JSON validation/minification, payload size checking (default `<= 127` bytes to fit `JSON_SIZE = 128` in `controller.h`), serial transmission (`9600` baud, `8N1` matching `main.c`), and reading `\r\n`-terminated responses from the ATmega.
- **`app/models.py`** — Shared dataclasses (`PortInfo`, `SendResult`).
- **`app/cli.py`** — Command-line interface for immediate use (supports interactive COM port selection or `--port`). Depends only on `pyserial`.
- **`app/api.py`** — Starter FastAPI REST service on `127.0.0.1:8000` reusing the exact same `SerialJsonService`.

## Setup

From the `host-app` directory:

```powershell
python -m venv .venv

# Option A: Use the virtual environment directly (no PowerShell ExecutionPolicy changes needed)
.\.venv\Scripts\pip.exe install -r requirements.txt

# Option B: Activate the virtual environment first
# (If PowerShell blocks Activate.ps1, run: Set-ExecutionPolicy -Scope CurrentUser RemoteSigned)
.\.venv\Scripts\Activate.ps1
pip install -e ".[web]"
```

> **Note:** Make sure your prompt shows `(.venv)` (or use `.\.venv\Scripts\pip.exe` / `.\.venv\Scripts\python.exe`) so packages are not installed into the global `C:\Python312` directory.

## Usage (CLI)

List available COM ports:

```powershell
.\.venv\Scripts\python.exe -m app.cli --list-ports
```

Send `sample.json` and pick a COM port interactively:

```powershell
.\.venv\Scripts\python.exe -m app.cli sample.json
```

Send directly to a specific COM port:

```powershell
.\.venv\Scripts\python.exe -m app.cli sample.json --port COM3
```

Useful options:
- `--baud 9600` — Override baud rate (default `9600`).
- `--wait 0.5` — Seconds to wait for ATmega reply lines (use `0` to skip reading).
- `--char-delay-ms 2` — Optional inter-byte delay if testing tight AVR RX buffers.
- `--append-newline` — Append `\r\n` after each JSON object (off by default, since the ATmega firmware detects completion on the closing `}`).
- `--no-size-limit` — Disable the 127-byte firmware buffer check.
- `--json-output` — Emit machine-readable JSON results.

Input files can contain:
- A single JSON object (`sample.json`),
- A JSON array of objects (`[{...}, {...}]`), or
- Newline-delimited JSON objects (one `{...}` per line).

Pretty-printed JSON files are automatically minified before transmission so whitespace does not waste the ATmega's 128-byte buffer.

## Expanding into a Localhost REST Service

When you are ready to expose REST endpoints on `localhost`:

```powershell
uvicorn app.api:app --host 127.0.0.1 --port 8000 --reload
```

Open `http://127.0.0.1:8000/docs` for interactive Swagger UI, or call the endpoints directly:

- `GET http://127.0.0.1:8000/ports` — List COM ports.
- `POST http://127.0.0.1:8000/send` — Send a JSON object and receive the device response:

```powershell
Invoke-RestMethod -Uri http://127.0.0.1:8000/send -Method Post -ContentType "application/json" -Body '{"port":"COM3","payload":{"port":"A","dir":"1","val":"1","pos":"0"}}'
```

## Running Tests

```powershell
python -m unittest discover -s tests -v
```
