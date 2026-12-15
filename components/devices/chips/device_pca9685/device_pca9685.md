# device_pca9685

Driver of the PCA9685: a 16-channel 12-bit PWM controller on I2C.

## Logic
- Implements the IO contract: a channel is a pin with level, toggle, PWM duty and frequency.
- The PWM frequency is shared by the whole chip.
- An optional output-enable pin (active low) switches all outputs at once.

## Flow
- Create: attach to the bus, wake the chip, claim the output-enable pin and drive it to "on".
- Suspend disables the outputs and puts the chip to sleep, every step even if one fails (also the last state before remove). Resume wakes it and enables the outputs.

## Constraints
- On remove the output-enable pin stays an output at its "off" level.
