# device_esp_gpio

The MCU's own pins as one device on the IO contract: digital inputs and outputs, PWM, ADC, edge and threshold events, and the fast drive other drivers use from an ISR. A pin's index is its GPIO number.

## Logic
- One device per board; a second create is refused.
- Pins held by native peripherals (flash, PSRAM, USB) are locked for no device, so nobody can write them. A mode change checks this again for peripherals started later.
- PWM: pins share hardware timers by frequency, one channel per PWM pin. A duty written before any frequency uses the default frequency. Changing the frequency of a pin that shares its timer moves the pin to another timer; a pin alone on its timer is retuned in place. Which timers and channels PWM may use is configurable, so other users can keep theirs.
- ADC: one continuous conversion over the pins in ADC mode, filtered in its own task (seeded with the first average, so a fresh pin does not ramp up from zero). A threshold event fires once its condition holds for a set number of readings in a row, then not again until the reading is back past the hysteresis. Events are published deferred, after the pin lock is released. A failed conversion keeps the last good reading.
- Edge events with optional debounce.

## Flow
- Create: lock the reserved pins, install the interrupt service and start the ADC task (both once per boot; they survive a remove).
- Suspend: every PWM goes off, even on a pin another device holds (this chip generates it). Unlocked digital outputs go safe (push-pull low, open-drain released). Values are saved.
- Resume: duties and levels come back; a pin that fails stays suspended so resume can be retried.
- Remove returns every pin to unconfigured, the locked ones too (by then no device uses this one).

## Constraints
- Portable between ESP32 and ESP32-S3 through the SoC capabilities.
