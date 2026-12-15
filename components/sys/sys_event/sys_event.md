# sys_event

Events: one publisher, any number of listeners. A source publishes what happened and does not know who listens. This is the layer below the device registry. It knows no devices, only numbers (tag, source, channel) and C functions.

## Logic

- An event has a key (tag, source, channel), a timestamp, flags and a small payload. It has no pointers, so it can be copied, queued and sent as it is.
- A tag is module plus code. Each module declares its events once in a table. The table sets the module, the payload, the "notify" flag (the event matters to the user) and the lane, so a call site cannot get them wrong.
- A listener subscribes with a filter, where each field is either exact or "any". It also picks where it runs:
  - inline, in the publisher's task
  - first, before every other listener (reserved for the stream to the app, so an action that stops the board cannot hide its cause)
  - queued, in its lane's task
- Lanes: each lane is a ring buffer and a task of its own. There is a system lane and a device lane, and the system lane runs at the higher priority. All events of one module go through one lane, so they keep their order. There is no order between lanes.
- A handle carries a generation, so a stale handle never removes a newer listener in the same slot.
- An event from another board keeps the lane that board gave it.

## Flow

1. Publish from a task: the event is stamped, the inline listeners run, and one copy is queued to the lane if a queued listener matches.
2. Deferred publish: everything is queued, and the lane's task runs the inline listeners and then the queued ones.
3. From an ISR: always deferred. The uptime is stamped and later converted to clock time. A drop is counted and reported by the lane's task.
4. Hold: a task that publishes while holding a lock holds its events. They are delivered in order when the outermost hold is released. An event that does not fit in the hold is deferred, never dropped. The device registry holds around every call.
5. A listener's failure is reported. The other listeners still run, and nothing goes back to the publisher.

## Constraints

- Inline listeners must not run while the publisher holds a lock they may take. Use a hold or a deferred publish.
- A publisher that must not wait (an op others wait for, a task with a deadline) publishes deferred.
- A queued listener runs on a single task and hears only its own lane.
- A listener's context must stay valid until it unsubscribes. Things that can go away are passed as IDs and looked up again on each delivery.
- A slow listener holds up its own lane only.
- A full lane fails the publish (or drops an ISR event). The other lanes go on.
- There is no repeat suppression and no loop guard. A listener that republishes listens to one exact source that existed before it, so chains stay finite.
