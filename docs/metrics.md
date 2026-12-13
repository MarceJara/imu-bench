# Metrics

This document gives the definition and the formula of each metric in the
report. The code is in `imu_core/src/`.

All values use SI units: m/s² for the accelerometer and rad/s for the
gyroscope. The report also shows some gyroscope values in deg/h, because
datasheets use that unit.

## 1. Bias (REQ-MET-001)

The bias of an axis is the mean of its samples:

    b = (1/N) Σ xᵢ

For a gyroscope at rest, the true rate is 0 (the rotation of the Earth,
7.3×10⁻⁵ rad/s, is much smaller than a phone gyroscope bias). The mean is
therefore the bias.

For an accelerometer at rest, the true vector is gravity. The orientation
of the device is not known, so the analyzer compares the norm:

    gravity_error = ‖(bₓ, b_y, b_z)‖ − 9.80665 m/s²

This is the bias along the gravity direction. A large value (> 0.5 m/s²)
means movement or a calibration problem, and the report gives a warning.

## 2. Noise (REQ-MET-002)

The noise of an axis is the sample standard deviation. The Welford
algorithm calculates it in one pass:

    δ = x − mean
    mean ← mean + δ / n
    M2 ← M2 + δ · (x − mean)
    σ = √(M2 / (n − 1))

The simple formula E[x²] − E[x]² loses precision when the mean is large
compared to σ. An accelerometer has a mean near 9.8 and a σ near 0.02, so
the simple formula is not safe. `running_stats_test` checks this case
with an offset of 10⁹.

## 3. Timing jitter (REQ-MET-003)

For each sensor, the analyzer calculates the intervals Δtᵢ = tᵢ − tᵢ₋₁
from the HAL timestamps.

| Value | Definition |
|---|---|
| mean, stddev, min, max | Statistics of the positive intervals |
| p50, p99 | Percentiles with linear interpolation between ranks |
| nominal rate | 1 / p50 |
| effective rate | (N − 1) / (t_last − t_first) |
| lost samples | For each Δt > 1.5 · p50: round(Δt / p50) − 1 |
| non-monotonic | Number of Δt ≤ 0. These intervals are not in the statistics. |

The median is the reference because it does not change when there are
gaps. A mean would include the gaps.

## 4. Allan deviation (REQ-MET-004)

### 4.1 Overlapping Allan variance

Let x₀ … x_{N−1} be the samples of one axis, with sample interval τ₀
(the p50 interval). The integrated signal (phase) is:

    θ₀ = 0,   θₖ = τ₀ · Σ_{i<k} (xᵢ − x̄)

The mean x̄ is removed first. This does not change the result, but it
keeps θ small and the differences precise.

For a cluster size m (τ = m·τ₀) and M = N + 1 phase points:

    σ²(τ) = 1 / (2 τ² (M − 2m)) · Σ_{j=0}^{M−2m−1} (θ_{j+2m} − 2θ_{j+m} + θ_j)²

The analyzer uses m values on a log scale (10 for each decade). It uses a
cluster size only if the sum has at least 10 terms.

The cost is O(N) for each m, so a 60-minute capture at 400 Hz (1.4 M
samples) takes less than 1 s per axis on a desktop.

### 4.2 Noise terms

On a log-log plot, each noise type has its own slope:

| Slope | Noise | Report value |
|---|---|---|
| −1/2 | White noise: angle random walk (gyroscope), velocity random walk (accelerometer) | `noise_density` |
| 0 | Bias instability (flicker noise) | `bias_instability` |
| +1/2 | Rate random walk | Not reported in v0.1 |

### 4.3 Noise density

On the −1/2 line, σ(τ) · √τ is constant and equals the value at τ = 1 s.
The analyzer:

1. Finds the minimum of the curve.
2. Before the minimum, selects each segment with a local slope between
   −0.65 and −0.35.
3. Calculates σ(τ) · √τ at each point of these segments.
4. Reports the median as `noise_density`, in units/√Hz.

This fit is better than the value at τ = 1 s when the curve is not pure
white noise at 1 s. It is also better than the first point, because the
HAL low-pass filter can lower the curve at short τ. If no segment has the
correct slope, the analyzer uses σ(τ₀)·√τ₀ and sets
`white_noise_points = 0`.

Conversions for the gyroscope:

    ARW [deg/√h] = noise_density [rad/s/√Hz] × (180/π) × 60

### 4.4 Bias instability

    bias_instability = min σ(τ) / √(2 ln 2 / π) = min σ(τ) / 0.664

If the minimum is the last point of the curve, the capture is too short.
The value is then an upper limit, and `minimum_at_end` is true.

### 4.5 Validation

`allan_test` checks these properties against synthetic signals:

| Signal | Expected result | Tolerance |
|---|---|---|
| Constant | σ = 0 | 10⁻⁹ |
| m = 1 | ½ mean square of first differences | 10⁻¹² |
| White noise, density 0.002 | Slope −0.5, noise_density = 0.002 | ±0.05 slope, ±3 % |
| Random walk | Slope +0.5 | ±0.1 |
| White + random walk | Minimum inside the curve | — |

## 5. Outliers (REQ-MET-005)

A sample is an outlier if |x − mean| > 5σ. For Gaussian noise, the chance
of this is 5.7×10⁻⁷, so a 1-hour capture at 400 Hz should have about 1.
More outliers mean spikes or movement. The analyzer reports the count and
the first 10 indices. It does not remove them, because the user must
decide if they are real events.

## 6. Warnings (REQ-MET-006)

| Condition | Warning |
|---|---|
| Fewer than 2 samples | No statistics |
| Non-monotonic timestamps | Check the capture clock |
| Lost samples > 1 % | Samples are missing |
| \|gravity_error\| > 0.5 m/s² | Device moved, or sensor not calibrated |
| Outliers > 0 | Spikes or movement |
| Duration < 30 min (Allan on) | Record 30 to 60 min for the bias instability |
| Minimum at the end of the curve | Bias instability is an upper limit |
