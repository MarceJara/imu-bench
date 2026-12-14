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

Captures on 2026-12-13 with app v0.1.0. Each phone was face up on a
table, at rest, with USB power and the screen on. The app requested
400 Hz. Each sensor gave its hardware maximum.

Interactive report (charts, tables and comments):
https://claude.ai/artifact/4pQ3BHdYqcodfWFX4nnod5

### 2.1 Summary

| Device | Android | IMU | Rate (req. / measured) | Capture | Accel noise density (µg/√Hz) | Gyro ARW (deg/√h) | Gyro bias instability (deg/h) | Jitter p99 / σ | Lost (%) | Gravity error |
|---|---|---|---|---|---|---|---|---|---|---|
| Huawei Y9 2019 (JKM-LX3) | 9 (SDK 28) | ST LSM6DS3 | 400 / 251.86 Hz | 60 min | 61–67 | 0.17–0.24 | 8.8 / 27.4 / 9.2 (x/y/z) | 3.983 ms / 5.5 µs | 0 | −0.04 m/s² (−0.41 %) |
| Redmi Note 10S (M2101K7BL) | 13 (SDK 33) | TDK ICM-40607 | 400 / 201.09 Hz | 60 s | 34–41 | 0.13–0.21 | Not valid (60 s) | 4.973 ms / 0.1 µs | 0 | +0.19 m/s² (+1.97 %) |
| Meta Quest 3S | Horizon OS (SDK 34) | ICM47688 (vendor sensor) | — | Not done | — | — | — | — | — | — |

Gyroscope bias at rest (deg/h, x / y / z):

| Device | x | y | z |
|---|---|---|---|
| Huawei Y9 2019 | +71.0 | −1072.3 | +84.2 |
| Redmi Note 10S | +7.9 | +8.0 | −3.6 |

Unit conversions:

- µg/√Hz = (m/s²/√Hz) / 9.80665 × 10⁶
- ARW and bias instability in deg: the text report shows them.

### 2.2 Allan plot

![Allan deviation of the two phones](img/allan_devices.png)

The Huawei curves go to τ ≈ 1600 s (60 min capture). The Redmi curves
stop at τ ≈ 25 s (60 s capture). The dashed line has the slope −1/2 of
white noise. The plot comes from `notebooks/allan_deviation.ipynb`.

### 2.3 Analysis

1. **Capture pipeline.** The NDK capture, the ring buffer and the
   streaming file work on real hardware. The Huawei capture has 906 757
   samples in 60 min and no lost sample.
2. **Timing.** The jitter is very low on the two phones (σ 5.5 µs and
   0.1 µs). This value tells that the sensor chip (FIFO) sets the
   timestamps, not the operating system. A fusion filter needs this.
3. **White noise.** The gyroscope ARW is 0.13 to 0.24 deg/√h on the two
   phones. This is typical for a consumer MEMS IMU. The Redmi
   accelerometer has approximately half the noise of the Huawei
   accelerometer. The Redmi driver can apply a low-pass filter.
4. **Gyroscope bias.** The Huawei gives the gyroscope without bias
   correction: the y axis has a bias of −1072 deg/h (0.3 deg/s). The
   Redmi bias is less than 10 deg/h. Android 13 on the Redmi possibly
   corrects the bias in the HAL. With the Huawei, a filter must estimate
   the bias online.
5. **Drift.** On the Huawei, the gyroscope Allan curve has its minimum at
   τ = 4 to 8 s. After the minimum, the curve increases continuously. The
   y axis increases approximately ×10 at τ = 1255 s. This is bias drift
   (rate random walk). The likely cause is temperature: the phone became
   warm because it charged with the screen on.
6. **Accelerometer calibration.** The Redmi gravity error is +1.97 %,
   nearly all on the z axis. This is a scale or offset error from the
   factory. A filter must estimate it, or a six-position calibration must
   correct it.
7. **Outliers.** The Huawei has isolated spikes: 372 samples on the
   accelerometer z axis and 179 on the gyroscope y axis in 60 min
   (approximately 0.04 %). The likely cause is vibration of the table or
   of the phone.

### 2.4 What this means for tracking

Kalibr, OpenVINS and ORB-SLAM3 use four values for each IMU: the noise
density and the bias random walk of the gyroscope and of the
accelerometer. This document gives the noise density for the two phones
and the bias instability for the Huawei. Increase the values (for
example ×2 to ×10) before you use them in a filter. A capture at rest
does not show the effects of temperature and vibration.

### 2.5 Limitations

- The Redmi capture is 60 s. It is valid for white noise only, not for
  bias instability or drift.
- There is one capture for each phone. The app does not record the
  temperature, thus the temperature cause is a hypothesis.
- The Android driver can filter or correct the data before the app gets
  it. The results show the sensor as Android gives it, not the raw chip.
- The Meta Quest 3S does not give the standard accelerometer and
  gyroscope to apps. Its IMU is a vendor sensor (type 65537,
  `oculus.sensor.hmd_imu.1`, 800 Hz). The app does not read it yet.
