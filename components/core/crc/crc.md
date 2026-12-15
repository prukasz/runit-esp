# crc

The firmware's one CRC-32 (zlib/IEEE), with the chip's implementation behind it.

## Logic
- It can continue a running CRC, so data can be checked chunk by chunk.
- Used by the store (files), the actions' records and the watches' change detection.
