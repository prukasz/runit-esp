# sys_device_timer

A timer owned by a device. When it expires it runs one of the driver's own ops as a step of the device.

## Logic

- The timer is a device resource, so removing the device (or a failed create) stops it before the driver struct is freed.
- The op is the driver's own local op, called with no arguments.

## Flow

1. The timer is set up in the driver's create, while the device lock is held.
2. On expiry, a device step runs. It is skipped quietly if the device is busy, suspended, held by the safe-state sweep, gone, or replaced.
3. A step's error is reported. The handler stops its own timer when it is done or keeps failing.

## Constraints

- Only periodic timers exist, because a skipped tick must not be lost for good.
- A handler that needs the elapsed time reads the clock, because steps can be skipped.
