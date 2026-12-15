# runit-esp: rules for changing the firmware

The firmware of runIT on ESP-IDF v6.1 (ESP32-S3 and ESP32). These rules hold for every component. For what a module does, read its
`<module>.md` next to its code. Build and setup are in `CONTRIBUTING.md`.

## Language and docs

- Everything in the repository is English: code, comments, docs, descriptors and commit messages.
- A change to a module's logic updates its `<module>.md` in the same change. The doc covers logic, flow and constraints only:
  no API, no constants, no error codes. It describes the current state, with no history.
- Comments are Doxygen (`@file`, `@brief`, `@param`, `@return`, `/**< */` for fields). They match the code: a change that makes
  one stale fixes it.

## Layers

- The order is `core` → `sys` → `devices` / `providers` → `vm`, and `components/app/runit` composes them. A component depends on
  earlier layers only. Nothing depends on `app/runit`, and `main` only calls `runit_start()`.
- A lower module never names a module above it: there are no lists of modules, types, contracts or devices. Each one registers
  itself: `ROUTER_MODULE_REGISTER`, `SYS_DEVICE_TYPE_DEFINE`, `VM_BLOCK_TYPE_DEFINE`, `MODULE_ID_DECLARE` in its `<module>_id.h`,
  and its own data-matrix ports. Wiring between modules that cannot know each other goes in `app/runit/connectivity/`.
- ESP-IDF is named only behind a module's port or implementation folder (for example `esp/`, `lvgl_impl/`). The module's API
  and interface headers carry no ESP-IDF type.
- A component that self-registers keeps `WHOLE_ARCHIVE` in its `CMakeLists.txt`, because its error tags and table entries come
  from constructors and linker sets. A new `device_*` or `provider_*` goes into `PRIV_REQUIRES` of `app/runit`.

## Wire format and stored data

- These are wire format or stored data:
  - module numbers, op numbers and their sides;
  - packed frames and structs, with sizes pinned by `_Static_assert`;
  - event codes and flags;
  - enum values that the app reads;
  - error tags;
  - block type numbers, block state layouts and option bits;
  - record IDs and NVS keys.

  Never renumber or re-layout them. A new one goes at the end, with the next number.
- The firmware, the app and the wire format change together, in one change, with no backward compatibility kept. The one
  exception is `SYS_ACTIONS_FIRMWARE_VERSION`: bump it by hand when a stored frame gets another meaning.
- Everything that comes from the wire is untrusted. Check IDs, counts and lengths before using them, and fail closed.

## Descriptors

- A contract, device, provider, VM block or error map has a JSON descriptor next to its code (`schemas/`). The descriptor follows
  the code in the same change: op numbers, argument structs, field offsets and the message of every error tag.
- After changing a descriptor, a schema, a `//#ref-*` enum or define group, a `#@limit` option or an error map, run
  `tools/descriptors/sync.sh` (or `sync.ps1`). Commit the updated `errors.json`, and leave `sync --check` green.
- A new error tag gets its message and hint in the module's `errors_<module>.json`. A tag that no code raises is removed from
  both the map and the JSON.

## Concurrency and runtime

- A lock guards state only. Never call out while holding it: no send, publish, `err_report`, listener or waiting driver call.
  Locks are not recursive, unless a module's doc says otherwise. Every wait has a timeout.
- Follow the lock order of `sys_device`: a device's lock, then the locks of the devices it uses, then the table's critical
  section.
- An error with no caller (on a task, a timer or an event loop) goes to `err_report`.
- A walk along an error chain is bounded by `ERR_CHAIN_MAX`.
- Hot paths allocate nothing and never block: the VM pass, the block bodies, the data-matrix `in`, and the event and timer
  callbacks. Flash writes run on their own task.
- Timers are board timers (`board_timer_t`), never `esp_timer` or a FreeRTOS timer directly. Time comes from `board_time`.
- A context that can go away is passed as an ID with a generation, never as a pointer to a driver's state or slot.
- Sizes and limits are Kconfig options (`Kconfig.runit`, `CONFIG_*`), never literals. A product that can overflow 32 bits (for
  example, power in mW) is computed in 64 bits.
- Code builds for 4-byte pointers (the board) and 8-byte ones: use `sizeof(void*)`, never a literal 4.
- Keep modules small: no state that only guards against a caller's mistake, no counter nobody reads, no second path to the same
  result.

## Style

- C is formatted by hand: 120 columns, `#define` values aligned in a column, X-macro arguments and macro backslashes aligned.
  `.clang-format` turns formatting off, because a formatter would break the `//#ref-*` and `//@alias` markers that the generators
  read. Do not add `// clang-format` markers.
- Match the surrounding code.
