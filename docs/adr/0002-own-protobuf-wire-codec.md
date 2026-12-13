# ADR 0002: Own protobuf wire codec, verified against libprotobuf

| Item | Value |
|---|---|
| Status | Accepted |
| Date | 2026-12-13 |

## Context

The session format is protobuf (`proto/imu_session.proto`). The app must
write it on four Android ABIs. The CLI must read it on three desktop
platforms.

Options:

| Option | Cost |
|---|---|
| libprotobuf (full) in the app | Cross-compile protobuf and protoc for each ABI. Large binary (several MB). Long build. |
| protobuf-lite in the app | Same build problem, smaller binary. |
| Own codec for this schema | About 400 lines. Risk: bytes that are not compatible. |

## Decision

1. `imu_core/session_codec.cc` encodes and decodes the five messages of
   the schema. It has no dependency.
2. The `.proto` file stays the schema of record.
3. Three tests control the compatibility risk:
   - Golden bytes, checked by hand against the encoding rules
     (`session_codec_test`).
   - `protobuf_interop_test` (Bazel): libprotobuf parses our bytes, we
     parse libprotobuf bytes, and our full encoding is **byte-for-byte
     equal** to `SerializeToString`.
   - Unknown fields of all wire types are skipped.

## Consequences

Good:

- The APK native library is small and builds in seconds.
- The writer can append one sample at a time (ADR 0004). A generated
  message class would need the full message in memory.
- Any protobuf tool can read the files (`protoc --decode`, Python).

Bad:

- A schema change needs a change in two places. Mitigation: comments in
  both files, and the interop test fails if they differ.
