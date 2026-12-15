# Contributing to runit-esp

## Build

- Linux / macOS: `tools/idf.sh` (`-t esp32s3|esp32`, `-p <port>` to flash and monitor)
- Windows: `tools/idf.ps1` (same options)
- VS Code: the tasks in `.vscode/tasks.json`

ESP-IDF v6.1 is required. Configuration is in `config/`.

## Module docs

Every module has a `<module>.md` next to its code, for example `components/sys/sys_wifi/sys_wifi.md`. It describes the module's logic, flow and constraints: concepts only. It contains no API, no constants and no error codes.

- Update the doc in the same change whenever you change the module's logic. Changes to internal state only do not need it.
- Keep it short and simple.
