# router_queue

Runs this board's commands: queues them, routes them on one of two tasks and hands back every answer. Also sends this board's own calls to other boards.

## Logic
- Commands come from two places: the router's port in the data matrix (a frame from a link) or this board's code (inject). An answer goes back the way the command came: to the port, or to the callback.
- The router keeps nothing about senders: no registry of links, no state per peer. The port or the callback holds that.
- Two rings and two tasks, urgent and normal. The client decides what is urgent; the firmware has no fixed list.
- No-reply commands get no answer, but every failure is still reported with its command.
- A refused frame (queue full, bad size) is answered with an error at once.

## Flow: a call to another board
1. The request goes out to a session's port under a new sequence number and takes a call slot.
2. The call ends exactly once: by its answer, its timeout, its link going down, or the waiter giving up. Whoever ends it takes it out of its slot first; a late answer finds nothing and is dropped.
3. The callback gets the data, the remote board's error chain marked as remote, or a local timeout/down error. Every call is answered.
4. A waiting caller has its own limit (the timeout plus a margin), so a wait never hangs, even on a task the answer would need.

## Constraints
- Inject never blocks: it queues the command or returns why it cannot.
- After a timeout only reads are retried; a write without an answer is reported, and the caller reads the state back.
- Urgent work can be run once on the urgent task, for things that must not wait behind commands (the safe state).
- A router task waiting for another board holds up the commands behind it.
