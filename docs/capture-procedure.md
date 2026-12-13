# Capture procedure

This document gives the procedure to record a session on a phone or a VR
headset, and to analyze it on a computer.

## 1. Equipment

| Item | Requirement |
|---|---|
| Device | Android 8.0 (API 26) or later, USB debugging on |
| Surface | Stable and level. A heavy table on a ground floor is best. |
| Computer | adb, and `imu_analyze` (see `build.md`) |
| Time | 2 min for a quick check. 30 to 60 min for the Allan curve. |

## 2. Prepare the device

CAUTION: Movement during the capture gives a wrong bias and a wrong
Allan curve. Do not touch the device or the table during the capture.

1. Install the app (`build.md`, section 5).
2. Charge the device to more than 50 %.
3. Disconnect the charger if it can move the device. A USB cable for adb
   is permitted if it does not pull on the device.
4. Put the device flat on the surface, screen up.
5. Wait 5 minutes. The sensor temperature becomes more stable.

## 3. Record from the screen (phone)

1. Open the app **IMU Bench**.
2. Read the **Sensors** section. Make sure that it shows an accelerometer
   and a gyroscope.
3. Select the rate (for example, 400 Hz).
4. Type the duration in seconds (for example, 3600).
5. Type a note (for example, "flat on desk, screen up").
6. Push **Start**.
7. Move away from the table.
8. Wait until the status shows **Stopped** and the report appears.

## 4. Record with adb (phone or headset)

Use this procedure when you cannot touch the screen, for example on a
headset.

1. Start the capture:

   ```sh
   adb shell am start -n io.github.marcejara.imubench/.MainActivity \
       --ez autostart true --ei rate_hz 400 --ei duration_s 3600 \
       --es notes "flat on desk"
   ```

2. Wait for the end of the capture:

   ```sh
   adb logcat -s imu-bench | grep -m1 CAPTURE_DONE
   ```

3. Get the files:

   ```sh
   adb pull /sdcard/Android/data/io.github.marcejara.imubench/files/sessions ./sessions
   ```

The folder contains, for each capture:

| File | Content |
|---|---|
| `<id>.imupb` | Session (protobuf) |
| `<id>.report.txt` | Report made on the device |
| `<id>.report.json` | Same report in JSON |

### 4.1 Meta Quest

1. Put the headset on the table, lenses down on a soft cloth.
2. Cover the proximity sensor between the lenses with a small piece of
   tape. If you do not, the headset can go to sleep and stop the sensors.
3. Use the adb procedure in section 4.
4. Read the **Sensors** line of the report. It shows what Horizon OS gives
   to apps. If no sensor is available, write that result in
   `results.md`. This is a valid result.

## 5. Analyze on the computer

1. Make the report and the Allan CSV:

   ```sh
   imu_analyze analyze sessions/<id>.imupb --allan-csv sessions/<id>_allan.csv
   ```

2. Read the **Warnings** section first. Each warning tells what is not
   reliable in this session.
3. Plot the Allan curve with `notebooks/allan_deviation.ipynb`.
4. Add a row to `results.md`.

## 6. Problems

| Symptom | Cause | Action |
|---|---|---|
| Rate stays at 200 Hz | Android 12+ limit; permission missing | Make sure that the manifest has `HIGH_SAMPLING_RATE_SENSORS`. Reinstall the app. |
| Many lost samples | Screen off, battery saver, other apps | Keep the screen on. Turn off battery saver. Close other apps. |
| Gravity error > 0.5 m/s² | Movement or bad calibration | Record again. Do not touch the table. |
| Overflow > 0 | Writer thread too slow (storage full or slow) | Free storage space. Record again. |
| "No accelerometer or gyroscope is available" | The device does not give the sensor to apps | Write the result in `results.md`. |
