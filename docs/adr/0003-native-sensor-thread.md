# ADR 0003: Native sensor thread and lock-free SPSC ring buffer

| Item | Value |
|---|---|
| Status | Accepted |
| Date | 2026-12-13 |

## Context

The jitter metric must show the timing of the sensor, not the timing of
the app. Three things in the app can add delay to the delivery of
events:

1. The Java `SensorManager` delivers events on a Java thread. Garbage
   collection can pause that thread.
2. A file write can block for milliseconds (storage flush).
3. A mutex between the sensor path and the UI can make the sensor path
   wait.

The timestamps come from the HAL, so a delay does not change them. But a
long delay fills the sensor FIFO, and the HAL then drops events. This
gives lost samples that the device did not cause.

## Decision

1. Read the events in C++ with `ASensorEventQueue` on a dedicated thread
   with its own `ALooper`. Register each sensor with
   `maxBatchReportLatencyUs = 0` (no batching).
2. The sensor thread only converts the event and calls
   `SpscRingBuffer::TryPush`. It does not lock, allocate, write files or
   call JNI.
3. A writer thread drains the ring buffer, writes the file and updates the
   statistics.
4. If the ring buffer is full, drop the sample and count it as
   `overflow`. Never block the sensor thread.

The ring buffer:

- Has a power-of-two size (2¹⁶ slots: about 80 s at 800 events/s).
- Uses acquire/release atomics only.
- Puts the head and the tail on separate cache lines.
- Keeps a cached copy of the other index on each side, to reduce
  cross-core traffic.

## Consequences

Good:

- The sensor path has a bounded and short execution time.
- An overload is visible in the data (`overflow`). It is not hidden as
  jitter.
- `capture/` is testable on a desktop (`SessionRecorder` has no NDK
  dependency). TSan checks the memory order in CI.

Bad:

- More code than the Java API.
- The writer thread polls every 2 ms when the buffer is empty. The cost
  is small. A futex or eventfd wake-up would remove it, but it would add
  a system call on the sensor thread.
