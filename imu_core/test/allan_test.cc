// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
// Verifies: REQ-MET-004 (overlapping Allan deviation, noise density at
// tau = 1 s, bias instability).

#include "imu_core/allan.h"

#include <gtest/gtest.h>

#include <cmath>
#include <random>
#include <vector>

namespace imu_core {
namespace {

std::vector<double> WhiteNoise(std::size_t n, double sigma, std::uint64_t seed) {
  std::mt19937_64 rng(seed);
  std::normal_distribution<double> dist(0.0, sigma);
  std::vector<double> v(n);
  for (double& x : v) x = dist(rng);
  return v;
}

double LogSlope(const AllanPoint& a, const AllanPoint& b) {
  return std::log(b.adev / a.adev) / std::log(b.tau_s / a.tau_s);
}

TEST(AllanTest, RejectsBadInput) {
  EXPECT_TRUE(OverlappingAllanDeviation({}, 0.01).empty());
  EXPECT_TRUE(OverlappingAllanDeviation({1, 2}, 0.01).empty());
  EXPECT_TRUE(OverlappingAllanDeviation({1, 2, 3, 4}, 0.0).empty());
}

TEST(AllanTest, ConstantSignalHasZeroDeviation) {
  const std::vector<double> v(1000, 9.81);
  const auto curve = OverlappingAllanDeviation(v, 0.01);
  ASSERT_FALSE(curve.empty());
  for (const AllanPoint& p : curve) EXPECT_NEAR(p.adev, 0.0, 1e-9);
}

// For m = 1 the overlapping Allan variance is half the mean square of the
// first differences. Check this against a direct computation.
TEST(AllanTest, FirstPointMatchesDefinition) {
  const std::vector<double> v = {1.0, 3.0, 2.0, 5.0, 4.0, 4.0, 6.0,
                                 1.0, 0.0, 2.0, 3.0, 3.0, 1.0, 2.0};
  const auto curve = OverlappingAllanDeviation(v, 0.5, 10, 1);
  ASSERT_FALSE(curve.empty());
  double sum = 0.0;
  for (std::size_t i = 0; i + 1 < v.size(); ++i) sum += (v[i + 1] - v[i]) * (v[i + 1] - v[i]);
  const double expected = std::sqrt(sum / (2.0 * static_cast<double>(v.size() - 1)));
  EXPECT_NEAR(curve.front().tau_s, 0.5, 1e-12);
  EXPECT_NEAR(curve.front().adev, expected, 1e-12);
}

TEST(AllanTest, WhiteNoiseGivesMinusHalfSlopeAndKnownDensity) {
  const double rate_hz = 100.0;
  const double density = 0.002;  // units/sqrt(Hz)
  const double sigma = density * std::sqrt(rate_hz);
  const auto values = WhiteNoise(100 * 600, sigma, 42);  // 10 min
  const auto curve = OverlappingAllanDeviation(values, 1.0 / rate_hz);
  ASSERT_GT(curve.size(), 10U);

  // The slope over two decades must be -1/2.
  const AllanPoint* a = nullptr;
  const AllanPoint* b = nullptr;
  for (const AllanPoint& p : curve) {
    if (a == nullptr && p.tau_s >= 0.1) a = &p;
    if (b == nullptr && p.tau_s >= 10.0) b = &p;
  }
  ASSERT_NE(a, nullptr);
  ASSERT_NE(b, nullptr);
  EXPECT_NEAR(LogSlope(*a, *b), -0.5, 0.05);

  const AllanSummary s = SummarizeAllan(curve);
  EXPECT_GT(s.white_noise_points, 5);
  EXPECT_NEAR(s.noise_density, density, 0.03 * density);
  EXPECT_NEAR(s.adev_at_1s, density, 0.05 * density);
}

TEST(AllanTest, RandomWalkGivesPlusHalfSlope) {
  const double rate_hz = 100.0;
  std::mt19937_64 rng(3);
  std::normal_distribution<double> step(0.0, 0.01);
  std::vector<double> values(100 * 600);
  double walk = 0.0;
  for (double& v : values) {
    walk += step(rng);
    v = walk;
  }
  const auto curve = OverlappingAllanDeviation(values, 1.0 / rate_hz);
  const AllanPoint* a = nullptr;
  const AllanPoint* b = nullptr;
  for (const AllanPoint& p : curve) {
    if (a == nullptr && p.tau_s >= 0.1) a = &p;
    if (b == nullptr && p.tau_s >= 10.0) b = &p;
  }
  ASSERT_NE(a, nullptr);
  ASSERT_NE(b, nullptr);
  EXPECT_NEAR(LogSlope(*a, *b), 0.5, 0.1);
}

TEST(AllanTest, WhitePlusRandomWalkHasInteriorMinimum) {
  const double rate_hz = 100.0;
  std::mt19937_64 rng(11);
  std::normal_distribution<double> unit(0.0, 1.0);
  std::vector<double> values(100 * 1800);  // 30 min
  double walk = 0.0;
  for (double& v : values) {
    walk += 1e-4 * unit(rng);
    v = 0.02 * unit(rng) + walk;
  }
  const auto curve = OverlappingAllanDeviation(values, 1.0 / rate_hz);
  const AllanSummary s = SummarizeAllan(curve);
  EXPECT_FALSE(s.minimum_at_end);
  EXPECT_GT(s.bias_instability_tau_s, curve.front().tau_s);
  EXPECT_LT(s.bias_instability_tau_s, curve.back().tau_s);
  EXPECT_GT(s.bias_instability, 0.0);
}

TEST(AllanTest, TermsFollowClusterSize) {
  const auto values = WhiteNoise(1000, 1.0, 1);
  const auto curve = OverlappingAllanDeviation(values, 0.01, 10, 10);
  for (const AllanPoint& p : curve) {
    const auto m = static_cast<std::size_t>(std::llround(p.tau_s / 0.01));
    EXPECT_EQ(p.terms, 1001 - 2 * m);
    EXPECT_GE(p.terms, 10U);
  }
}

}  // namespace
}  // namespace imu_core
