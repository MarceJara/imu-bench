# Results

This document records the measured sensor quality of each tested device.
Follow `capture-procedure.md` to add a device.

## 1. Pipeline check with synthetic data

This check proves that the analyzer recovers known noise parameters. It
does not describe a real device.

Command:

```sh
imu_analyze generate synth.imupb --rate 400 --seconds 600 --seed 7
imu_analyze analyze synth.imupb
```

Result (2026-12-13, imu_analyze 0.1.0, Windows/MSVC build):

| Parameter | True value | Measured | Error |
|---|---|---|---|
| Accelerometer noise density x | 1.471e-3 m/s²/√Hz | 1.467e-3 | −0.3 % |
| Accelerometer noise density z | 1.765e-3 m/s²/√Hz | 1.761e-3 | −0.2 % |
| Gyroscope noise density x | 1.745e-4 rad/s/√Hz | 1.750e-4 | +0.3 % |
| Gyroscope ARW x | 0.600 deg/√h | 0.602 deg/√h | +0.3 % |
| Accelerometer bias x | 0.050 m/s² + random walk | 0.047 m/s² | (random walk) |
| Sample rate | 400 Hz | 400.01 Hz nominal | < 0.01 % |
| Lost samples | 0.1 % (drop probability) | 0.109 % / 0.100 % | — |

File size: 12.4 MB for 479 500 samples (26 bytes for each sample).

## 2. Devices

Status: no device capture is in this table yet. Each row needs a capture
of 30 to 60 minutes at rest.

### 2.1 Summary

| Device | Android | Rate (req. / nominal) | Accel noise density (µg/√Hz) | Gyro ARW (deg/√h) | Gyro bias instability (deg/h) | Jitter p99 (ms) | Lost (%) | Capture |
|---|---|---|---|---|---|---|---|---|
| Phone 1 | — | — | — | — | — | — | — | Pending |
| Phone 2 | — | — | — | — | — | — | — | Pending |
| Meta Quest 3S | Horizon OS (SDK 34) | — | — | — | — | — | — | Pending |

Unit conversions:

- µg/√Hz = (m/s²/√Hz) / 9.80665 × 10⁶
- ARW and bias instability in deg: the text report shows them.

### 2.2 Notes for each device

For each device, write:

1. The sensor names and vendors from the **Sensor** lines of the report.
2. The highest rate that the device gave.
3. All warnings in the report.
4. For a headset: what the platform gives to apps, and what it does not
   give.

### 2.3 Allan plot

Put the plot from `notebooks/allan_deviation.ipynb` in
`docs/img/allan_<device>.png`, and add a link here.
