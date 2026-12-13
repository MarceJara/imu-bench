# Documentation index

This folder contains the design, the requirements and the procedures of
imu-bench. All documents follow `style-guide.md` (ASD-STE100 Simplified
Technical English).

## Read in this order

| # | Document | Content | Reader |
|---|---|---|---|
| 1 | [requirements.md](requirements.md) | What the software must do (IDs REQ-xxx) | All |
| 2 | [SDD.md](SDD.md) | Software Design Description: modules, threads, interfaces, traceability | Developer, reviewer |
| 3 | [metrics.md](metrics.md) | Formulas of bias, noise, jitter, Allan deviation, outliers | Data user, reviewer |
| 4 | [session-format.md](session-format.md) | The `.imupb` file and how to read it with other tools | Data user |
| 5 | [build.md](build.md) | Build, test, CLI, CI | Developer |
| 6 | [capture-procedure.md](capture-procedure.md) | Record a session on a phone or a headset | Operator |
| 7 | [results.md](results.md) | Measured results for each device | All |
| 8 | [style-guide.md](style-guide.md) | Writing rules and code style | Contributor |

## Architecture Decision Records

| ADR | Decision |
|---|---|
| [0001](adr/0001-build-systems.md) | Gradle + CMake for the app, CMake + Bazel for the desktop |
| [0002](adr/0002-own-protobuf-wire-codec.md) | Own protobuf wire codec, verified against libprotobuf |
| [0003](adr/0003-native-sensor-thread.md) | Native sensor thread and lock-free SPSC ring buffer |
| [0004](adr/0004-streaming-session-format.md) | Row-oriented, append-only session format |

To add a decision, copy the structure of an existing ADR (Context,
Decision, Consequences) and use the next number.
