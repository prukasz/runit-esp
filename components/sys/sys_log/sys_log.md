# sys_log

Logs and error records. It controls what the ESP log prints, sends cleaned log lines out of a logs port, keeps the latest error records for history reads, and sends error records out of an errors port.

## Logic

- Logs port, outgoing only: each log line becomes one packet. ANSI codes and line ends are stripped, and over-long lines are cut. A line the driver writes in two parts is joined and sent whole.
- Errors port: this board's records go out urgently. Records from other boards come in and are passed on to every other linked port.
- Whether lines and records leave the board depends only on the port links. No option turns a port off.
- Options: log level, mirroring to the serial console (off by default, so it does not disturb a framed console on the same UART), and tracing error chains as text.
- The app's error sink hands every reported chain to this module. The module builds the record (the same bytes as the router's error answer), keeps it in the history ring and sends it out.

## Constraints

- No line is formatted or sent when the logs port has no link, before the scheduler runs, from an ISR, or while the same task is already sending a line or a record. A log inside a send would loop.
- Every send is no-wait. A line is dropped when the port is full.
- Session frames and error records never go through the ESP log, so the log level never silences them.
- A line takes no lock to read the options.
