// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
package io.github.marcejara.imubench;

import android.app.Activity;
import android.content.Intent;
import android.hardware.Sensor;
import android.hardware.SensorManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.TextUtils;
import android.util.Log;
import android.view.WindowManager;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.EditText;
import android.widget.Spinner;
import android.widget.TextView;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/**
 * The only screen of the app: select a rate and a duration, start the capture, see live
 * statistics, and read the report when the capture stops.
 *
 * <p>The capture can also start from adb, without touching the screen (useful on a headset):
 *
 * <pre>
 * adb shell am start -n io.github.marcejara.imubench/.MainActivity \
 *     --ez autostart true --ei rate_hz 400 --ei duration_s 60 --es notes "flat on desk"
 * </pre>
 *
 * When the capture ends, the app writes a log line with the tag "imu-bench" that starts with
 * "CAPTURE_DONE".
 */
public final class MainActivity extends Activity {
  private static final String TAG = "imu-bench";
  private static final long STATUS_PERIOD_MS = 500;

  /** Rates in the spinner. 0 means the fastest rate of the sensor. */
  private static final int[] RATES_HZ = {100, 200, 400, 0};

  static final String EXTRA_AUTOSTART = "autostart";
  static final String EXTRA_RATE_HZ = "rate_hz";
  static final String EXTRA_DURATION_S = "duration_s";
  static final String EXTRA_NOTES = "notes";

  private final Handler handler = new Handler(Looper.getMainLooper());

  private Spinner rateSpinner;
  private EditText durationInput;
  private EditText notesInput;
  private Button startButton;
  private Button stopButton;
  private TextView statusText;
  private TextView reportText;

  private boolean recording;
  private long stopAtElapsedMs;
  private File currentFile;

  private final Runnable statusTick =
      new Runnable() {
        @Override
        public void run() {
          if (!recording) {
            return;
          }
          statusText.setText(NativeBridge.nativeLiveStatus());
          if (stopAtElapsedMs > 0 && android.os.SystemClock.elapsedRealtime() >= stopAtElapsedMs) {
            stopCapture();
            return;
          }
          handler.postDelayed(this, STATUS_PERIOD_MS);
        }
      };

  @Override
  protected void onCreate(Bundle savedInstanceState) {
    super.onCreate(savedInstanceState);
    setContentView(R.layout.activity_main);

    rateSpinner = findViewById(R.id.rate_spinner);
    durationInput = findViewById(R.id.duration_input);
    notesInput = findViewById(R.id.notes_input);
    startButton = findViewById(R.id.start_button);
    stopButton = findViewById(R.id.stop_button);
    statusText = findViewById(R.id.status_text);
    reportText = findViewById(R.id.report_text);
    TextView sensorsText = findViewById(R.id.sensors_text);

    ArrayAdapter<CharSequence> adapter =
        ArrayAdapter.createFromResource(
            this, R.array.rate_labels, android.R.layout.simple_spinner_item);
    adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
    rateSpinner.setAdapter(adapter);
    rateSpinner.setSelection(1); // 200 Hz

    sensorsText.setText(NativeBridge.nativeListSensors(getPackageName()));
    startButton.setOnClickListener(v -> startFromUi());
    stopButton.setOnClickListener(v -> stopCapture());
    updateButtons();

    handleAutostart(getIntent());
  }

  @Override
  protected void onNewIntent(Intent intent) {
    super.onNewIntent(intent);
    handleAutostart(intent);
  }

  @Override
  protected void onDestroy() {
    if (recording) {
      stopCapture();
    }
    super.onDestroy();
  }

  private void handleAutostart(Intent intent) {
    if (intent == null || !intent.getBooleanExtra(EXTRA_AUTOSTART, false) || recording) {
      return;
    }
    int rateHz = intent.getIntExtra(EXTRA_RATE_HZ, 200);
    int durationS = intent.getIntExtra(EXTRA_DURATION_S, 60);
    String notes = intent.getStringExtra(EXTRA_NOTES);
    Log.i(TAG, "autostart: rate " + rateHz + " Hz, duration " + durationS + " s");
    startCapture(rateHz, durationS, notes == null ? "" : notes);
  }

  private void startFromUi() {
    int rateHz = RATES_HZ[rateSpinner.getSelectedItemPosition()];
    int durationS = 0;
    String durationText = durationInput.getText().toString().trim();
    if (!TextUtils.isEmpty(durationText)) {
      try {
        durationS = Integer.parseInt(durationText);
      } catch (NumberFormatException e) {
        statusText.setText(getString(R.string.error_duration));
        return;
      }
    }
    startCapture(rateHz, durationS, notesInput.getText().toString());
  }

  private void startCapture(int rateHz, int durationS, String notes) {
    File dir = getExternalFilesDir("sessions");
    if (dir == null || (!dir.isDirectory() && !dir.mkdirs())) {
      statusText.setText(getString(R.string.error_storage));
      return;
    }
    Date now = new Date();
    String sessionId =
        new SimpleDateFormat("yyyyMMdd-HHmmss", Locale.US).format(now)
            + "-"
            + Build.MODEL.replaceAll("[^A-Za-z0-9]+", "_");
    currentFile = new File(dir, sessionId + ".imupb");

    SensorManager sensorManager = (SensorManager) getSystemService(SENSOR_SERVICE);
    String error =
        NativeBridge.nativeStart(
            getPackageName(),
            currentFile.getAbsolutePath(),
            rateHz,
            Build.MANUFACTURER,
            Build.MODEL,
            Build.VERSION.RELEASE,
            Build.VERSION.SDK_INT,
            sessionId,
            now.getTime(),
            maxRange(sensorManager, Sensor.TYPE_ACCELEROMETER),
            maxRange(sensorManager, Sensor.TYPE_GYROSCOPE),
            notes);
    if (error != null) {
      Log.e(TAG, "start failed: " + error);
      statusText.setText(getString(R.string.error_start, error));
      return;
    }
    recording = true;
    stopAtElapsedMs =
        durationS > 0 ? android.os.SystemClock.elapsedRealtime() + durationS * 1000L : 0;
    getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    reportText.setText("");
    updateButtons();
    Log.i(TAG, "CAPTURE_START path=" + currentFile.getAbsolutePath());
    handler.post(statusTick);
  }

  private void stopCapture() {
    if (!recording) {
      return;
    }
    recording = false;
    handler.removeCallbacks(statusTick);
    getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    String summary = NativeBridge.nativeStop();
    statusText.setText(summary);
    updateButtons();
    analyzeInBackground(currentFile);
  }

  /** The Allan deviation of a long capture takes seconds, so it runs off the UI thread. */
  private void analyzeInBackground(File session) {
    reportText.setText(getString(R.string.analyzing));
    new Thread(
            () -> {
              String text = NativeBridge.nativeAnalyze(session.getAbsolutePath(), false);
              String json = NativeBridge.nativeAnalyze(session.getAbsolutePath(), true);
              String base = session.getAbsolutePath().replaceAll("\\.imupb$", "");
              writeText(new File(base + ".report.txt"), text);
              writeText(new File(base + ".report.json"), json);
              Log.i(TAG, "CAPTURE_DONE path=" + session.getAbsolutePath());
              runOnUiThread(() -> reportText.setText(text));
            },
            "imu-bench-analyze")
        .start();
  }

  private static void writeText(File file, String text) {
    try (FileOutputStream out = new FileOutputStream(file)) {
      out.write(text.getBytes(StandardCharsets.UTF_8));
    } catch (IOException e) {
      Log.e(TAG, "cannot write " + file, e);
    }
  }

  private static float maxRange(SensorManager manager, int type) {
    Sensor sensor = manager == null ? null : manager.getDefaultSensor(type);
    return sensor == null ? 0f : sensor.getMaximumRange();
  }

  private void updateButtons() {
    startButton.setEnabled(!recording);
    stopButton.setEnabled(recording);
    rateSpinner.setEnabled(!recording);
    durationInput.setEnabled(!recording);
    notesInput.setEnabled(!recording);
  }
}
