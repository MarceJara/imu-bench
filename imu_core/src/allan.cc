// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT

#include "imu_core/allan.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace imu_core {
namespace {

// sqrt(2 ln 2 / pi): ratio between the flat floor of the Allan deviation
// and the bias instability coefficient (IEEE Std 952-1997, annex C).
constexpr double kBiasInstabilityFactor = 0.6642824702;

// The white noise region: local log-log slope in this range.
constexpr double kWhiteSlopeLow = -0.65;
constexpr double kWhiteSlopeHigh = -0.35;

// Cluster sizes m = 1 .. max_m, spaced on a log scale, without repeats.
std::vector<std::size_t> ClusterSizes(std::size_t max_m, int points_per_decade) {
  std::vector<std::size_t> sizes;
  if (max_m < 1) return sizes;
  const int per_decade = std::max(1, points_per_decade);
  const double max_exponent = std::log10(static_cast<double>(max_m));
  const int steps = static_cast<int>(std::floor(max_exponent * per_decade)) + 1;
  for (int k = 0; k <= steps; ++k) {
    const double exponent = static_cast<double>(k) / per_decade;
    const auto m = static_cast<std::size_t>(std::llround(std::pow(10.0, exponent)));
    if (m > max_m) break;
    if (sizes.empty() || m > sizes.back()) sizes.push_back(m);
  }
  return sizes;
}

double Median(std::vector<double> values) {
  if (values.empty()) return 0.0;
  const std::size_t mid = values.size() / 2;
  std::nth_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(mid), values.end());
  double upper = values[mid];
  if (values.size() % 2 == 1) return upper;
  const double lower =
      *std::max_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(mid));
  return 0.5 * (lower + upper);
}

}  // namespace

std::vector<AllanPoint> OverlappingAllanDeviation(const std::vector<double>& values, double tau0_s,
                                                  int points_per_decade, std::size_t min_terms) {
  std::vector<AllanPoint> curve;
  const std::size_t n = values.size();
  if (n < 3 || !(tau0_s > 0.0)) return curve;

  // The Allan variance does not change when a constant is removed from
  // the data. Removing the mean keeps the cumulative sum small, which
  // keeps the differences below precise.
  const double mean = std::accumulate(values.begin(), values.end(), 0.0) / static_cast<double>(n);

  // theta[k] = tau0 * sum(values[0..k-1]): the integrated signal ("phase").
  std::vector<double> theta(n + 1, 0.0);
  for (std::size_t i = 0; i < n; ++i) {
    theta[i + 1] = theta[i] + (values[i] - mean) * tau0_s;
  }

  // With N = n + 1 phase points, cluster size m gives N - 2m terms.
  const std::size_t phase_points = n + 1;
  const std::size_t needed = std::max<std::size_t>(min_terms, 1);
  if (phase_points < 2 + needed) return curve;
  const std::size_t max_m = (phase_points - needed) / 2;

  for (const std::size_t m : ClusterSizes(max_m, points_per_decade)) {
    const std::size_t terms = phase_points - 2 * m;
    double sum = 0.0;
    for (std::size_t j = 0; j < terms; ++j) {
      const double d = theta[j + 2 * m] - 2.0 * theta[j + m] + theta[j];
      sum += d * d;
    }
    const double tau = static_cast<double>(m) * tau0_s;
    const double avar = sum / (2.0 * tau * tau * static_cast<double>(terms));
    curve.push_back(AllanPoint{tau, std::sqrt(avar), terms});
  }
  return curve;
}

AllanSummary SummarizeAllan(const std::vector<AllanPoint>& curve) {
  AllanSummary summary;
  if (curve.empty()) return summary;

  // Bias instability: the lowest point of the curve.
  std::size_t min_index = 0;
  for (std::size_t i = 1; i < curve.size(); ++i) {
    if (curve[i].adev < curve[min_index].adev) min_index = i;
  }
  summary.bias_instability = curve[min_index].adev / kBiasInstabilityFactor;
  summary.bias_instability_tau_s = curve[min_index].tau_s;
  summary.minimum_at_end = (min_index + 1 == curve.size()) && curve.size() > 1;

  // Allan deviation at tau = 1 s, by log-log interpolation.
  for (std::size_t i = 0; i + 1 < curve.size(); ++i) {
    const AllanPoint& a = curve[i];
    const AllanPoint& b = curve[i + 1];
    if (a.tau_s <= 1.0 && b.tau_s >= 1.0 && a.adev > 0.0 && b.adev > 0.0) {
      const double t =
          (std::log(1.0) - std::log(a.tau_s)) / (std::log(b.tau_s) - std::log(a.tau_s));
      summary.adev_at_1s = std::exp(std::log(a.adev) + t * (std::log(b.adev) - std::log(a.adev)));
      break;
    }
  }

  // Noise density: fit a -1/2 slope line through the white noise region
  // before the minimum. On that line adev * sqrt(tau) is constant and
  // equals the value at tau = 1 s. The median of the products is the fit.
  std::vector<double> products;
  std::vector<bool> used(curve.size(), false);
  for (std::size_t i = 0; i + 1 <= min_index && i + 1 < curve.size(); ++i) {
    const AllanPoint& a = curve[i];
    const AllanPoint& b = curve[i + 1];
    if (a.adev <= 0.0 || b.adev <= 0.0) continue;
    const double slope =
        (std::log(b.adev) - std::log(a.adev)) / (std::log(b.tau_s) - std::log(a.tau_s));
    if (slope >= kWhiteSlopeLow && slope <= kWhiteSlopeHigh) {
      used[i] = true;
      used[i + 1] = true;
    }
  }
  for (std::size_t i = 0; i < curve.size(); ++i) {
    if (used[i]) products.push_back(curve[i].adev * std::sqrt(curve[i].tau_s));
  }
  summary.white_noise_points = static_cast<int>(products.size());
  if (!products.empty()) {
    summary.noise_density = Median(products);
  } else {
    summary.noise_density = curve.front().adev * std::sqrt(curve.front().tau_s);
  }
  return summary;
}

}  // namespace imu_core
