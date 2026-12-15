# sys_ble

The board's BLE: a peripheral (one app client, no pairing) and a central (one outgoing link to a slave board, plus scanning for boards), with a GATT table of 16-bit services and characteristics that changes at run time. The module knows no providers. The BLE providers wrap it.

## Logic

- The module has no service of its own. Providers create services and characteristics. The board's own service is locked after setup and cannot change, because a rebuild would drop the client's subscriptions under its session.
- A characteristic is both a way out (notify or indicate, from a TX buffer) and a way in (client writes). One hook per characteristic hears its writes and the link state.
- Framed characteristics carry frames longer than one packet. Each packet has a header byte with first and last flags and a counter. A packet out of order drops the frame until the next "first". It works at any MTU. Unframed characteristics pass each write through as it is.
- Send: dropped when no client is connected. Otherwise queued in order on the characteristic's buffer, with a bounded wait. Spare sends are refused past half the buffer, so the rest stays for answers. Items go out only after the client subscribes. The buffers are emptied on disconnect.
- Table changes are staged and applied on the BLE task, with a short delay when a client is connected, so the answer to the command that asked goes out first. Changes to a live service rebuild it, and the client sees "service changed". Removals are applied first. UUIDs are unique.
- The advertising carries the board's service and name. The name follows the board identity and updates when the identity changes.
- Central: scanning without blocking, an outgoing link with automatic reconnect, discovery, subscription, and framed TX and RX.

## Flow

1. Boot: the services staged so far are added, then the stack, advertising and the BLE task start. Later provider changes are applied live.
2. Connect: the board asks only for connection parameters. MTU, PHY and packet length are left to the central, because competing requests can stall the link.
3. A central that writes nothing within a few seconds is dropped. This stops a PC that reconnects on its own from hiding the board from the app.
4. Disconnect: buffers, subscriptions and half-joined frames are dropped, advertising restarts, and the hooks hear "down".

## Constraints

- Hooks run one at a time, outside the table lock, and must not block. A released hook is never called again.
- NimBLE calls that wait on the host run without the table lock.
- Errors on the host or BLE task have no caller, so they are reported.
