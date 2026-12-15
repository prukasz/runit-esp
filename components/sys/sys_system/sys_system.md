# sys_system

The board's system commands and the two things they control: the safe state and the dead-man. It also shares the root board's clock with every other board.

## Logic

- There is exactly one way into the safe state, whoever asks for it:
  - a STOP command
  - the end of a dead-man session that has the safety flag
  - the power manager's response
  - a device's critical error, through the error policy
  Each request carries a reason and, optionally, a device.
- Entering: note the reason and the time, publish SAFE inline, then suspend every device with a sweep. SAFE listeners (the VM) run before the sweep, so whatever writes to devices stops first.
- Leaving: resume every device. Only if all of them resume, clear the note and publish SAFE_LEFT. The VM stays stopped until it is started again explicitly.
- Dead-man: each session has its own, set at attach or by command. A session with the safety flag that ends enters the safe state on the router's urgent task and broadcasts STOP to every other board. BYE is a client leaving on purpose, and it turns the dead-man off.
- Time: a board whose clock a client has set sends it to every other board session (never back to the sender, never to clients) when a board is reached and periodically. Event timestamps can then be compared across boards. Nothing is sent while the clock has never been set.
- Commands: ping (uptime), stop, restart (shortly after the answer), dead-man, bye, time, safe state query and leave, task list with stack margins.

## Constraints

- A SAFE listener only asks for a stop and never waits for it, because the writer may be inside a device op that is waiting on this task.
- The safe-state sweep takes every device's lock, so it never runs inside a device op.
- One device failing to suspend does not stop the others.
