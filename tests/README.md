# Unit Tests & Checks (Separate Host Build)

This directory contains a standalone CMake project for compiling and testing the ATmega16A C firmware modules natively on the host machine (GCC + Ninja + CTest), completely isolated from the MPLAB X / XC8 cross-compilation build in `cmake/serial-atmega-json/default/`.

- **Build tree:** `_build/tests` (ignored by Git and excluded from MPLAB's `fileSets` in `.vscode/serial-atmega-json.mplab.json`).
- **Hardware isolation:** `tests/mocks/` provides host-side replacements for `<xc.h>`, `<avr/io.h>`, `<avr/eeprom.h>`, `<avr/interrupt.h>`, and `usart.h` so production firmware files compile unchanged.

## Quick Start

From the `tests` directory:

```powershell
# Configure, build, and run ALL unit tests and checks (firmware C tests + static analysis + host-app Python checks)
cmake --workflow --preset checks

# Configure, build, and run ONLY the C firmware unit & integration tests
cmake --workflow --preset unit
```

Or step by step from the repository root:

```powershell
cmake -S tests --preset host-tests
cmake --build _build/tests
ctest --test-dir _build/tests --output-on-failure
```

You can also trigger these workflows from VS Code via **Terminal → Run Task**:
- `Checks: Run All Tests & Static Checks`
- `Tests: Build & Run Firmware Unit Tests`
- `Checks: Run GCC Static Analyzer`

## What Is Included

| Test / Check | Labels | Scope |
| --- | --- | --- |
| `test_model` | `unit`, `firmware` | `model.c` pin state, observer callbacks, and simulated EEPROM persistence |
| `test_view` | `unit`, `firmware` | `view.c` register bit logic (`DDRx`, `PORTx`, `PINx`) and port/pin bounds |
| `test_usart` | `unit`, `firmware` | `usart.c` UART transmit register handling |
| `test_controller` | `unit`, `firmware` | `controller.c` JSON framing, JSMN parsing, validation errors, and processing |
| `test_integration` | `integration`, `firmware` | End-to-end MVC pipeline (`controller.c` → `model.c` → `view.c` → fake AVR registers) |
| `check_gcc_analyzer` | `check`, `static-analysis` | GCC `-fanalyzer` + `-Wall -Wextra` static analysis across all firmware `.c` files |
| `check_cppcheck` | `check`, `static-analysis` | Optional `cppcheck` static analysis (auto-enabled when a working installation is on `PATH`) |
| `check_host_app_syntax` | `check`, `host-app` | Python bytecode compilation check (`compileall`) for `host-app/` |
| `test_host_app` | `unit`, `host-app` | Python `unittest` suite in `host-app/tests/` |

## Filtering with CTest

```powershell
ctest --test-dir _build/tests -L unit --output-on-failure
ctest --test-dir _build/tests -L check --output-on-failure
ctest --test-dir _build/tests -R test_controller -V
```
