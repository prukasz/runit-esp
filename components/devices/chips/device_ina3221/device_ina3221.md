# device_ina3221

Driver of the INA3221: a three-channel shunt and bus voltage monitor on I2C with critical and warning alert pins.

## Logic
- Implements the power monitor contract: voltage, current, power and an over-current alert per channel, published as a warning or a critical event depending on the pin.
- A reversed shunt reads negative; its alert is armed at the negative threshold and takes its pin for that one channel.
- Both edges of an alert pin are watched: the rise is the event, then the limit drops by the hysteresis; the fall re-arms the threshold. One event per excursion.
- Own op: an edge of an alert pin.

## Flow
- Create: attach to the bus, reset the chip, claim the alert pins (optional).
- Suspend powers the chip down; reads return the last conversion. Resume starts measuring again.
