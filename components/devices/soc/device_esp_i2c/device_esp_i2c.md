# device_esp_i2c

The MCU's I2C controller as a bus device implementing the I2C contract. One device per controller, on two MCU pins.

## Logic
- The data and clock pins are claimed as peripheral pins: IO writes to them are refused while the bus holds them.
- An attach probes the address and adds the chip with its own clock speed.
- A probe counts an ACK only when it comes twice in a row, because the controller now and then reports a false ACK after a NACK, and a scan of an empty bus would find chips.
- Scan covers the valid 7-bit range without the device lock, so chip transfers interleave between probes.
- Recover clocks the bus until a stuck chip releases the data line.

## Flow
- Create: claim the pins, create the controller.
- Suspend and resume do nothing: a bus has no outputs to make safe, and chips still talk during their own suspend.
- Remove deletes the controller before releasing the pins.
