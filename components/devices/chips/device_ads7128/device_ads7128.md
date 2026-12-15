# device_ads7128

Driver of the ADS7128: an eight-channel 12-bit ADC on I2C with a window comparator per channel and an alert pin.

## Logic
- Implements the IO contract: a channel is a pin. Reads give the voltage, scaled over the configured full scale.
- A channel can be armed as a voltage window (events on leaving or entering it) or as a digital input with a Schmitt trigger (rising above the threshold, falling below threshold minus hysteresis).
- With no window armed the chip converts on request. With one armed it samples on its own and a read returns the latest result.
- The comparator flag repeats on every sample past the threshold, so after a crossing the channel is re-armed to watch for the way back (threshold shifted by the hysteresis). The result is one event per excursion.
- Own op: the alert pin's falling edge, which reads the flags and publishes the events.

## Flow
- Create: attach to the bus, reset the chip, claim the alert pin (optional; without it there are no events).
- Suspend stops sampling. Resume puts every channel back on its entry watch.
