// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// imu_analyze: desktop command line tool for imu-bench session files.
// Run `imu_analyze --help` for the commands.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "imu_core/analyzer.h"
#include "imu_core/report_format.h"
#include "imu_core/session_file.h"
#include "imu_core/synthetic.h"

namespace {

constexpr const char* kVersion = "0.1.0";

constexpr const char* kUsage =
    "imu_analyze - analyze imu-bench session files (.imupb)\n"
    "\n"
    "Usage:\n"
    "  imu_analyze analyze <file.imupb> [--json] [--allan-csv <out.csv>]\n"
    "                      [--no-allan] [--outlier-sigma <k>]\n"
    "      Print the quality report of a session.\n"
    "  imu_analyze generate <out.imupb> [--rate <hz>] [--seconds <s>] [--seed <n>]\n"
    "      Write a synthetic session with typical phone noise.\n"
    "  imu_analyze dump <file.imupb> [--limit <n>]\n"
    "      Print the samples as CSV: sensor,timestamp_ns,x,y,z.\n"
    "  imu_analyze --help | --version\n"
    "\n"
    "Exit status: 0 on success, 1 on a data or file error, 2 on a usage error.\n";

int UsageError(const std::string& message) {
  std::fprintf(stderr, "imu_analyze: %s\n\n%s", message.c_str(), kUsage);
  return 2;
}

// Small argument parser: positional arguments and --flag [value] pairs.
class Args {
 public:
  Args(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) items_.emplace_back(argv[i]);
  }

  bool HasFlag(const char* name) {
    for (std::size_t i = 0; i < items_.size(); ++i) {
      if (items_[i] == name) {
        items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(i));
        return true;
      }
    }
    return false;
  }

  // Removes "--name value" and returns the value. Returns false if the flag
  // is absent. Sets missing_value if the flag has no value.
  bool TakeValue(const char* name, std::string* value) {
    for (std::size_t i = 0; i < items_.size(); ++i) {
      if (items_[i] != name) continue;
      if (i + 1 >= items_.size()) {
        missing_value_ = name;
        items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(i));
        return false;
      }
      *value = items_[i + 1];
      items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(i),
                   items_.begin() + static_cast<std::ptrdiff_t>(i + 2));
      return true;
    }
    return false;
  }

  const std::vector<std::string>& rest() const { return items_; }
  const std::string& missing_value() const { return missing_value_; }

 private:
  std::vector<std::string> items_;
  std::string missing_value_;
};

bool ParseDouble(const std::string& text, double* value) {
  char* end = nullptr;
  *value = std::strtod(text.c_str(), &end);
  return end != text.c_str() && *end == '\0';
}

bool WriteText(const std::string& path, const std::string& text) {
  std::FILE* file = std::fopen(path.c_str(), "wb");
  if (file == nullptr) return false;
  const bool ok = std::fwrite(text.data(), 1, text.size(), file) == text.size();
  return std::fclose(file) == 0 && ok;
}

int RunAnalyze(Args& args) {
  const bool json = args.HasFlag("--json");
  imu_core::AnalyzerOptions options;
  options.compute_allan = !args.HasFlag("--no-allan");
  std::string csv_path;
  const bool want_csv = args.TakeValue("--allan-csv", &csv_path);
  std::string sigma_text;
  if (args.TakeValue("--outlier-sigma", &sigma_text) &&
      (!ParseDouble(sigma_text, &options.outlier_sigma) || options.outlier_sigma <= 0.0)) {
    return UsageError("--outlier-sigma needs a positive number");
  }
  if (!args.missing_value().empty()) return UsageError(args.missing_value() + " needs a value");
  if (args.rest().size() != 1) return UsageError("analyze needs exactly one input file");
  if (want_csv && !options.compute_allan) {
    return UsageError("--allan-csv and --no-allan cannot be used together");
  }

  imu_core::Session session;
  std::string error;
  if (!imu_core::ReadSessionFile(args.rest()[0], &session, &error)) {
    std::fprintf(stderr, "imu_analyze: %s\n", error.c_str());
    return 1;
  }
  const imu_core::SessionReport report = imu_core::AnalyzeSession(session, options);
  const std::string out = json ? imu_core::FormatReportJson(session, report)
                               : imu_core::FormatReportText(session, report);
  std::fputs(out.c_str(), stdout);

  if (want_csv && !WriteText(csv_path, imu_core::FormatAllanCsv(report))) {
    std::fprintf(stderr, "imu_analyze: cannot write '%s'\n", csv_path.c_str());
    return 1;
  }
  return 0;
}

int RunGenerate(Args& args) {
  imu_core::SyntheticConfig config = imu_core::TypicalPhoneConfig();
  std::string text;
  if (args.TakeValue("--rate", &text) &&
      (!ParseDouble(text, &config.rate_hz) || config.rate_hz <= 0.0)) {
    return UsageError("--rate needs a positive number");
  }
  if (args.TakeValue("--seconds", &text) &&
      (!ParseDouble(text, &config.duration_s) || config.duration_s <= 0.0)) {
    return UsageError("--seconds needs a positive number");
  }
  if (args.TakeValue("--seed", &text)) {
    double seed = 0.0;
    if (!ParseDouble(text, &seed) || seed < 0.0) return UsageError("--seed needs a number >= 0");
    config.seed = static_cast<std::uint64_t>(seed);
  }
  if (!args.missing_value().empty()) return UsageError(args.missing_value() + " needs a value");
  if (args.rest().size() != 1) return UsageError("generate needs exactly one output file");

  const imu_core::Session session = imu_core::GenerateSyntheticSession(config);
  std::string error;
  if (!imu_core::WriteSessionFile(args.rest()[0], session, &error)) {
    std::fprintf(stderr, "imu_analyze: %s\n", error.c_str());
    return 1;
  }
  std::fprintf(stderr, "Wrote %zu samples to %s\n", session.samples.size(), args.rest()[0].c_str());
  return 0;
}

int RunDump(Args& args) {
  std::string text;
  double limit = -1.0;
  if (args.TakeValue("--limit", &text) && (!ParseDouble(text, &limit) || limit < 0.0)) {
    return UsageError("--limit needs a number >= 0");
  }
  if (!args.missing_value().empty()) return UsageError(args.missing_value() + " needs a value");
  if (args.rest().size() != 1) return UsageError("dump needs exactly one input file");

  imu_core::Session session;
  std::string error;
  if (!imu_core::ReadSessionFile(args.rest()[0], &session, &error)) {
    std::fprintf(stderr, "imu_analyze: %s\n", error.c_str());
    return 1;
  }
  std::printf("sensor,timestamp_ns,x,y,z\n");
  std::size_t printed = 0;
  for (const imu_core::ImuSample& s : session.samples) {
    if (limit >= 0.0 && static_cast<double>(printed) >= limit) break;
    std::printf("%s,%lld,%.9g,%.9g,%.9g\n", imu_core::SensorTypeName(s.sensor),
                static_cast<long long>(s.timestamp_ns), static_cast<double>(s.x),
                static_cast<double>(s.y), static_cast<double>(s.z));
    ++printed;
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return UsageError("no command");
  const std::string command = argv[1];
  if (command == "--help" || command == "-h" || command == "help") {
    std::fputs(kUsage, stdout);
    return 0;
  }
  if (command == "--version") {
    std::printf("imu_analyze %s (session schema v%u)\n", kVersion, imu_core::kSchemaVersion);
    return 0;
  }
  Args args(argc - 1, argv + 1);
  if (command == "analyze") return RunAnalyze(args);
  if (command == "generate") return RunGenerate(args);
  if (command == "dump") return RunDump(args);
  return UsageError("unknown command '" + command + "'");
}
