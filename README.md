# serial-atmega-json

ATmega16A firmware and host tooling for configuring microcontroller GPIO pins via compact JSON messages over USART (`9600` baud, `8N1`, `F_CPU = 3.6864 MHz`).

## JSON Command Format

Send a single JSON object (at most **127 bytes**, leaving 1 byte for the NUL terminator) over UART:

```json
{
  "port": "A",
  "dir": "1",
  "val": "1",
  "pos": "0"
}
```

| Field | Allowed values | Description |
| --- | --- | --- |
| `port` | `"A"`, `"B"`, `"D"` | Target AVR port (`C` is currently disabled in `view.c`; on port `D`, pins `0`–`1` are reserved for USART) |
| `dir` | `"0"`, `"1"` | Pin direction (`0` = input, `1` = output) |
| `val` | `"0"`, `"1"` | Output logic level (`0` = low, `1` = high) |
| `pos` | `"0"`–`"7"` | Pin bit position within the port |

## Serial Debug & Status Codes

To minimize SRAM usage on the ATmega16A (1 KB total SRAM) and reduce blocking UART transmission time, all firmware `println()` messages use 2-character codes of the form `!<letter>` terminated with `\r\n` (defined in [`controller.h`](controller.h)).

> **Convention:** Uppercase letters indicate success, framing, parsing, field-length, or execution status; lowercase letters indicate out-of-range field values.

| Code | Macro | Category | Meaning & Firmware Behavior |
| --- | --- | --- | --- |
| `!K` | `LOG_OK` | Success | JSON object parsed and validated successfully; passed to `model_update_pin()`. |
| `!L` | `LOG_ERR_TOO_LONG` | Framing | Incoming payload reached/exceeded `JSON_SIZE - 1` (127 bytes). The JSON buffer is cleared and ready for the next message. |
| `!J` | `LOG_ERR_JSON` | Parsing | `jsmn_parse()` failed (invalid JSON syntax, incomplete packet, or more than `JSON_MAX_TOKENS` = 32 tokens). Model is not updated. |
| `!O` | `LOG_ERR_NOT_OBJ` | Parsing | Top-level JSON element is not an object (`{...}`). Model is not updated. |
| `!P` | `LOG_ERR_PORT_LEN` | Validation | `"port"` value is missing or its length is not exactly 1 character. |
| `!D` | `LOG_ERR_DIR_LEN` | Validation | `"dir"` value is missing or its length is not exactly 1 character. |
| `!d` | `LOG_ERR_DIR_RANGE` | Validation | `"dir"` character is outside `'0'`–`'1'`. |
| `!V` | `LOG_ERR_VAL_LEN` | Validation | `"val"` value is missing or its length is not exactly 1 character. |
| `!v` | `LOG_ERR_VAL_RANGE` | Validation | `"val"` character is outside `'0'`–`'1'`. |
| `!S` | `LOG_ERR_POS_LEN` | Validation | `"pos"` value is missing or its length is not exactly 1 character. |
| `!s` | `LOG_ERR_POS_RANGE` | Validation | `"pos"` character is outside `'0'`–`'7'`. |
| `!E` | `LOG_ERR_PROCESS` | Execution | `model_update_pin()` failed (unsupported port/pin range or no view observer registered). |

### Example Exchange

```text
TX -> {"port":"A","dir":"1","val":"1","pos":"0"}
RX <- !K
```

If an invalid direction is sent:

```text
TX -> {"port":"A","dir":"2","val":"1","pos":"0"}
RX <- !d
```

## Building & Testing

### ATmega16A Firmware (MPLAB / XC8)

- Press **Ctrl + Shift + B** in VS Code (MPLAB extension), or build from the command line:

```powershell
cmake --build _build/serial-atmega-json/default
```

### Unit Tests & Static Analysis (Host)

Run the standalone C unit/integration tests, GCC `-fanalyzer`, and Python host-app tests:

```powershell
cmake -S tests --preset host-tests
cmake --build _build/tests
ctest --test-dir _build/tests --output-on-failure
```

See [`tests/README.md`](tests/README.md) for details.

### Host Serial CLI

See [`host-app/README.md`](host-app/README.md) for sending JSON files (such as [`host-app/sample.json`](host-app/sample.json)) over a COM port.

## Project Structure

- `main.c` — Application entry point, USART/Timer1 ISRs, and RX circular buffer.
- `controller.h` / `controller.c` — JSON framing buffer, JSMN tokenization, field validation, and compact status codes.
- `model.h` / `model.c` — Pin state table in RAM, observer notification, and EEPROM persistence.
- `view.h` / `view.c` — AVR `DDRx` / `PORTx` / `PINx` hardware register mapping.
- `usart.h` / `usart.c` — Synchronous USART transmit helpers (`transmit_char`, `transmit_cstr`, `println`).
- `jsmn.h` — Lightweight JSON tokenizer library.
- `host-app/` — Python CLI and REST service for sending minified JSON over serial.
- `tests/` — Host-side C unit tests, hardware mocks, and static analysis checks.
- `_build/` — CMake build tree (regenerated on build).
- `cmake/` — Generated MPLAB CMake configuration.
- `out/` — Final ATmega16A build artifacts (`default.elf`, `default.hex`, `default.lss`).
- `.vscode/serial-atmega-json.mplab.json` — MPLAB project file (do not delete).
