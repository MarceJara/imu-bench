# Contributing

Thank you for your help. This document gives the rules for a change.

## Before you start

1. Read [docs/SDD.md](docs/SDD.md) and [docs/style-guide.md](docs/style-guide.md).
2. For a large change, open an issue first.

## Make a change

1. Create a branch from `main`.
2. Make the change. Keep `imu_core` free of Android code.
3. Add or change the tests. Write the requirement IDs that a test
   verifies in its first comment.
4. Format the code:

   ```sh
   git ls-files '*.cc' '*.h' | xargs clang-format -i
   ```

5. Run the tests:

   ```sh
   cmake -S . -B build && cmake --build build --parallel
   ctest --test-dir build --output-on-failure
   ```

6. If you changed `proto/imu_session.proto`, also run
   `bazel test //imu_core:protobuf_interop_test`.
7. If you changed a design decision, add an ADR in `docs/adr/`.
8. Add a line to `CHANGELOG.md` under "Unreleased".
9. Open a pull request. CI must pass.

## Add device results

1. Follow [docs/capture-procedure.md](docs/capture-procedure.md).
2. Add a row to [docs/results.md](docs/results.md).
3. Do not add the `.imupb` file to git. Attach it to the pull request, or
   give a link.
