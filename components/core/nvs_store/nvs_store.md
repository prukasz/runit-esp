# nvs_store

The board's non-volatile store: named values in namespaces of a partition, and chunked files on top of them. Modules use the API; the chip's storage is behind an interface, so host tests use a RAM implementation.

## Logic
- A write is committed when the call returns. The old value stays until the new one is complete.
- Partitions: the board's own (identity, retained VM values, radio calibration) and the project's (actions, board profile). A project never takes the room of the board's identity.
- A partition the store cannot use is erased at boot and reported once.
- A file is one namespace of chunks plus an info record (length, CRC, chunk count). Content is never parsed.

## Flow
- Append: the offset must equal the file's length, so a repeated chunk is refused. The chunk is written first, then the info, so after a power cut the chunk is either missing or whole.
- Read: chunk by chunk. The reader compares length and CRC with what it sent.
- Replace: erase, then append. Nothing keeps the old content meanwhile.

## Constraints
- Partitions are initialized only at the start of the boot, once each.
- A writer keeps its chunks no larger than what one read can answer.
