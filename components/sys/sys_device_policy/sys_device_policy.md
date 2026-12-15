# sys_device_policy

Decides how the board reacts to errors on devices. It runs responses on a task of its own, so it adds no locking or response logic to the registry or to the reporting task.

## Logic

- Each device has an importance and one action for each severity level. An action can be none, a built-in response (suspend or reset), or a stored action.
- Admission: critical errors are always admitted. Other errors are admitted only when severity plus importance is above critical, so a more important device reacts to milder errors. Importance "none" ignores the device's errors and every cause below it.
- The policy follows the registry's events. A new device gets the default policy. A removal clears the policy only when the generation matches, so a stale event cannot erase the policy of a newer device.

## Flow

1. Reporting: the app's error sink hands every chain to the policy on the reporting task. A quick dry walk checks whether anything in the chain is admitted. If something is, the chain is serialized as a record and queued without blocking.
2. The policy task parses the record and walks it from the outermost node:
   - A critical error that belongs to no device puts the board into the safe state (the VM stops and every device is suspended), at most once per chain.
   - Each device's first node counts. Its severity is the severity of the chain from that node down. An admitted critical node enters the safe state with that device, then the device's action runs.
   - The walk stops at the boundary of a remote board's error, because device IDs below it belong to another board.
3. A response that fails is reported as a fault-response error.

## Constraints

- No loops. Chains that contain a fault-response error, and errors reported by the policy task itself, are ignored. A stored action is not run again for a failure of its own step.
- When the queue is full, the response is dropped and a fault-response error is reported.
- A record that is too small loses its innermost nodes, which can change the severity.
- The policy task runs above the event and router work tasks.
