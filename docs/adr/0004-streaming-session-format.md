# ADR 0004: Row-oriented, append-only session format

| Item | Value |
|---|---|
| Status | Accepted |
| Date | 2026-12-13 |

## Context

An Allan capture lasts up to 60 minutes. At 400 Hz with two sensors, it
has 2.9 million samples. The app must not hold all of them in memory, and
a crash must not lose the full capture.

Options:

| Option | Memory | File size (60 min, 400 Hz) | Crash safety |
|---|---|---|---|
| Columnar (packed arrays per axis) | Full session, or one file per column | ~35 MB | Lost if not finished |
| Row-oriented, one `samples` field per event | 64 KiB buffer | ~75 MB | All flushed data is valid |
| CSV | 64 KiB buffer | ~150 MB | Good, but no schema or types |

## Decision

1. Each sample is one `ImuSample` message in the repeated field
   `samples` (field 6).
2. The writer writes the header fields first. It then appends one
   `samples` record per event, through a 64 KiB buffer.
3. Protobuf merges repeated fields, so a parser reads this order as a
   normal `Session` message.

## Consequences

Good:

- Constant memory during a capture.
- The file is valid after each buffer flush. After a crash, the file
  contains all samples up to the last flush. The v0.1 decoder rejects a
  file that ends in a partial record. A future `--salvage` option can
  keep the valid part.
- One stream for all sensors keeps the arrival order, which is useful to
  study the HAL delivery.

Bad:

- The file is about 2 times larger than a columnar format. This is
  acceptable for phone storage. Compress with zstd to share files.
