# time

The board's clock: the one place that sets and reads the time.

## Logic
- There is no battery clock. A client gives the time; it survives a software restart and is lost with the power.
- Until it is set, the clock counts from the start and is "not set". A stamp that always needs a value uses the time since the start instead.
- Uptime is monotonic and does not move when the clock is set. It can be read in an ISR; the clock cannot.
- A stamp taken in an ISR as uptime is converted to clock time later, in a task.

## Constraints
- The VM keeps its own program time: it stands still when the program is paused, which this clock never does.
