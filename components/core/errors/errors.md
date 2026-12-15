# errors

Error handling for the whole firmware: error chains, their severity, reporting and the wire record.

## Logic

- An error is a chain of nodes, outermost first, down to the root cause. No error means success.
- Each node has a tag (module + code) and an optional small fixed payload. Each module declares its own tags once and registers them at boot. `errors` itself never depends on module code.
- A tag has exactly one severity. The severity of a chain is the highest severity of its nodes. Wrapping only adds context: it never lowers the severity of the cause. A tag that only adds context has no severity of its own.
- Nodes come from a fixed static pool. The pool is lock-free and safe to use from tasks and ISRs.
- An expected failure, such as a probe that found nothing or an op the device does not have, is dropped where it is expected and is not reported.

## Flow

1. Code that fails creates a node. Each caller can wrap it with its own context and returns the chain upward.
2. The code that ends the chain (task loop, callback, boot, or the router for a command) reports it: the chain is logged, passed to the sink and freed.
3. The sink is set by the app. It turns every reported chain into an error record: on the errors stream and in the history.
4. An error record holds the board time, the command that caused the error (who sent it, sequence number, the request bytes, possibly cut) and the chain. Severity is not sent: the client looks it up from the tag catalog. The router sends the same bytes as its error answer, so a client can match its own errors on the errors stream.
5. A record can be parsed back into a chain. Unknown tags keep their raw payload.

## Constraints

- A failure is always returned as an error, never as success.
- Whoever ends a chain frees it. Logging only borrows a chain. A cause belongs to one chain only. A leaked node permanently reduces the pool.
- When the pool is empty, a new error becomes one shared static "pool empty" node, and wrapping keeps the cause unchanged (that level of context is lost).
- The sink must not report errors itself. Code on the reporting path only logs and frees.
- Every walk along a chain is bounded by the pool size, so a corrupted, cyclic chain cannot loop forever.
- A record has one fixed maximum size. The request is cut first, then the chain, and each carries its own "cut" flag.
- Registration happens in a linked object. A table in an unreferenced object is dropped by the linker.
