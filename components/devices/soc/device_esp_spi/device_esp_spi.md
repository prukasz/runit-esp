# device_esp_spi

The MCU's SPI controller (SPI2 or SPI3) as a bus device implementing the SPI contract, with DMA.

## Logic
- Clock, MOSI and MISO are claimed as peripheral pins; each chip's chip select is the chip's own.
- A transfer that writes then reads goes through an intermediate buffer and only as a blocking transfer. Very short writes (window commands of a panel) are sent inline, without DMA.
- Finished queued transfers are collected to make room for new ones.
- A chip whose detach timed out loses its owner and is removed later, once its queue has drained; only then can its chip select be attached again.
- Transfer callbacks run from the SPI interrupt, which works with the cache on.

## Flow
- Create: claim the pins, initialise the bus with the configured largest transfer.
- Suspend and resume do nothing: the bus has no outputs, and its ops always run.
- Remove frees the controller; its chips were removed before.
