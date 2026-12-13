// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
//
// Text, JSON and CSV output of a SessionReport.

#ifndef IMU_CORE_REPORT_FORMAT_H_
#define IMU_CORE_REPORT_FORMAT_H_

#include <string>

#include "imu_core/analyzer.h"
#include "imu_core/types.h"

namespace imu_core {

// Human-readable report, for a terminal or the app screen.
std::string FormatReportText(const Session& session, const SessionReport& report);

// Machine-readable report. The output is one JSON object.
std::string FormatReportJson(const Session& session, const SessionReport& report);

// Allan deviation curves in CSV with the columns
// sensor,axis,tau_s,adev,terms.
std::string FormatAllanCsv(const SessionReport& report);

}  // namespace imu_core

#endif  // IMU_CORE_REPORT_FORMAT_H_
