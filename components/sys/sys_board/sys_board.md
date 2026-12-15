# sys_board

The board's profile, kept on the board: a record of frames that create its buses, ports and devices and set it up, plus a JSON the app reads back.

## Logic

- The app writes both parts of the profile and checks them. The firmware only runs the frames. It never parses the JSON and checks nothing in it.
- When the board connects, the app compares the length and CRC of the JSON with its own copy. If they differ, the app takes the board's JSON. If the board has no profile, the app writes one and restarts the board.
- The board's own GPIO is the only device the profile does not create: the app layer creates it before the profile runs.
- A device marked as system in its CREATE cannot be removed and is skipped by the remove sweep. It goes away only when a profile without it is stored and the board restarts.

## Flow

1. Boot: once the router runs and the GPIO exists, the profile record is queued as RUN_ALL.
2. Project boot comes next: Wi-Fi, MQTT, links, then the project. Each one runs as RUN_ALL, so a failing frame is reported and the following frames still run.
3. With no profile, the board has only its GPIO, the console and BLE.

## Constraints

- A profile stored by another firmware version does not run. It must be written again.
- The JSON is written by erasing and appending from offset 0. The app then confirms the write by comparing the length and CRC.
