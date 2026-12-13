# Session file format (.imupb)

This document describes the session file. The schema of record is
`proto/imu_session.proto`.

## 1. Summary

| Item | Value |
|---|---|
| Extension | `.imupb` |
| Content | One protobuf message `imu_bench.v1.Session`, with no extra header |
| Schema version | 1 (field `schema_version`) |
| Byte order | Little-endian (protobuf wire format) |
| Size | About 26 bytes for each sample |
| Units | m/s² (accelerometer), rad/s (gyroscope), ns (timestamps) |
| Axes | Android sensor coordinate system |

## 2. Messages

```mermaid
classDiagram
  class Session {
    uint32 schema_version = 1
    string session_id = 2
    int64 start_unix_ms = 3
    DeviceInfo device = 4
    int32 requested_rate_hz = 5
    repeated ImuSample samples = 6
    string notes = 7
  }
  class DeviceInfo {
    string manufacturer = 1
    string model = 2
    string os_version = 3
    int32 sdk_int = 4
    repeated SensorInfo sensors = 5
  }
  class SensorInfo {
    SensorType type = 1
    string name = 2
    string vendor = 3
    float resolution = 4
    float max_range = 5
    int32 min_delay_us = 6
    int32 fifo_max_event_count = 7
  }
  class ImuSample {
    SensorType sensor = 1
    int64 timestamp_ns = 2
    float x = 3
    float y = 4
    float z = 5
  }
  Session --> DeviceInfo
  DeviceInfo --> SensorInfo
  Session --> ImuSample
```

## 3. Field rules

1. `samples` contains the events of all sensors in arrival order. To get
   one sensor, filter by `sensor`.
2. `timestamp_ns` is the HAL timestamp. On Android, its base is
   `CLOCK_BOOTTIME`. Use only the differences between timestamps.
3. `start_unix_ms` is the wall clock time at the start. Do not use it to
   align samples.
4. `requested_rate_hz` is the rate that the app requested. The real rate
   is in the timestamps. A value of 0 means "fastest".
5. The accelerometer values include gravity. The gyroscope values are not
   bias-corrected by the app. The HAL can apply its own calibration.

## 4. Write order

A writer can write the file in two ways. Both give a valid message.

| Writer | Order of fields | Use |
|---|---|---|
| `EncodeSession` | 1, 2, 3, 4, 5, 6 (all), 7 | Same bytes as libprotobuf |
| `SessionFileWriter` (streaming) | 1, 2, 3, 4, 5, 7, then 6 for each event | App capture |

A protobuf parser merges repeated fields in any order, so both files give
the same message.

## 5. Read the file with other tools

Decode the file to text with `protoc`:

```sh
protoc --decode=imu_bench.v1.Session proto/imu_session.proto < session.imupb | head -40
```

Read the file in Python:

```sh
protoc --python_out=. proto/imu_session.proto
```

```python
from proto import imu_session_pb2

session = imu_session_pb2.Session()
with open("session.imupb", "rb") as f:
    session.ParseFromString(f.read())
print(session.device.model, len(session.samples))
```

Get CSV without protobuf tools:

```sh
imu_analyze dump session.imupb > session.csv
```

## 6. Compatibility rules

1. Do not change or reuse a field number.
2. A new optional field does not need a new `schema_version`. Old readers
   skip unknown fields (REQ-FMT-004).
3. A change that an old reader cannot ignore (new units, new meaning)
   needs `schema_version` + 1. Old readers then reject the file with a
   clear message (REQ-FMT-003).
4. After a schema change, update `imu_core/src/session_codec.cc` and run
   `bazel test //imu_core:protobuf_interop_test`.
