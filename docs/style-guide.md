# Documentation and code style

This guide gives the rules for all text in this repository: documents,
code comments, log messages and UI strings.

## 1. Writing rules (ASD-STE100)

The documentation follows the main rules of ASD-STE100 Simplified
Technical English (Issue 9). STE makes technical text clear for readers
whose first language is not English, and for machine translation.

| Rule | Example: do | Example: do not |
|---|---|---|
| Write procedural sentences of 20 words or fewer. | "Connect the phone to the computer." | "You will then want to go ahead and connect the phone, which must be unlocked, to the computer." |
| Write descriptive sentences of 25 words or fewer. | "The writer thread drains the ring buffer every 2 ms." | Long sentences with many clauses. |
| Write one instruction in one sentence. | "Start the capture. Do not touch the device." | "Start the capture and then do not touch the device while it runs." |
| Use the imperative for instructions. | "Run the tests." | "The tests should be run." |
| Use the active voice. | "The analyzer reports the outliers." | "The outliers are reported by the analyzer." |
| Write warnings and cautions before the step, with the risk first. | "CAUTION: A capture with movement gives a wrong bias. Put the device on a stable surface." | A warning after the step. |
| Use one word for one meaning. | Always "capture" for a recording action. | "capture", "recording", "acquisition" for the same thing. |
| Use the simple tenses (present, past, future). | "The app writes the file." | "The app will have been writing the file." |
| Do not use idioms or slang. | "The test fails." | "The test blows up." |
| Use articles ("the", "a"). | "Open the file." | "Open file." |
| Use a vertical list for a sequence of three or more items. | Numbered steps. | A long sentence with commas. |

Technical names are permitted terms, even when STE does not list them:
"Allan deviation", "ring buffer", "JNI", "protobuf", "jitter", "bias
instability", file names and code identifiers.

### Fixed terms

| Term | Meaning |
|---|---|
| capture | The action that records sensor events to a session file. |
| session | One capture and its data: one `.imupb` file. |
| sample | One sensor event: sensor type, timestamp, x, y, z. |
| sensor thread | The native thread that reads events from the sensor queue. |
| writer thread | The native thread that writes samples to the file. |
| report | The output of the analyzer for one session. |
| lost sample | A sample that the timestamps show as missing (gap). |
| overflow | A sample that did not fit in the ring buffer. |

## 2. Document structure

1. Each document starts with one `#` title and one paragraph that states
   its purpose.
2. Procedures use numbered steps. Each step has one action.
3. Each requirement has an identifier (for example, `REQ-MET-004`). Tests
   name the identifiers that they verify in their first comment.
4. Diagrams use Mermaid, so GitHub shows them without image files.
5. Decisions go in `docs/adr/`, one file for each decision.

## 3. Code style

| Language | Style | Tool |
|---|---|---|
| C++17 | Google C++ Style Guide, 100 columns | `.clang-format`, `.clang-tidy` |
| Java | Google Java Style | Android lint |
| Bazel | Buildifier defaults | `buildifier` |
| CMake | 2-space indent, lowercase commands | Review |

Code rules that apply to this project:

1. Comments explain why. The code shows what.
2. Each public header starts with a comment that tells what the file
   contains and the rules for its use.
3. Do not allocate memory, lock a mutex or do I/O on the sensor thread.
4. Use SI units in code and in files. Convert units only for display.
5. Do not ignore an error. Return it, log it or count it.
