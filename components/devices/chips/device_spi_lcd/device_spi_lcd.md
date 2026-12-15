# device_spi_lcd

Driver of SPI colour panels (MIPI DCS controllers: ST7789, ILI9341, ST7735, GC9A01, ST7796, ILI9488). One driver for all of them; the configured controller picks its init sequence and base scan direction.

## Logic
- Implements the display contract: geometry, backlight, orientation, health and flush.
- The visible glass may sit at an offset inside the controller's RAM; the offset follows the orientation.
- Orientation is applied in the panel's scan direction, with the mirroring and colour-order flags on top. It is refused while a flush is in flight.
- Flush sets the window (only the coordinates that changed) and sends the pixels in one transaction. Where the bus and the data/command pin allow it, the window and the pixels go as one queued batch.
- Health reads the panel's power mode: no answer, restarted (out of sleep or display off) or OK. Without a readable panel it is unknown.
- Backlight is PWM; an active-low backlight is inverted inside the driver, reads return the brightness as set.
- Reset runs the full init again with the current orientation and brightness; a transfer that ends after it is ignored.

## Flow
- Create: check that the glass fits the controller's RAM, claim the pins (chip select as peripheral, data/command and reset as outputs, backlight as PWM), attach to the bus, init the panel.
- Init: hardware reset (or software reset without a reset pin), wake, the controller's table, pixel format, inversion, scan direction, display on.
- Suspend: backlight off, display off, sleep. Resume: wake, display on, the default brightness.

## Constraints
- A data/command pin is required.
- One flush is at most one bus transfer in size.
