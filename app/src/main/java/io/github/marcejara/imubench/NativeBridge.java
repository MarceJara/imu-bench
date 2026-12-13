// Copyright (c) 2026 The imu-bench authors. SPDX-License-Identifier: MIT
package io.github.marcejara.imubench;

/**
 * Java side of the JNI bridge. The implementations are in
 * app/src/main/cpp/jni_bridge.cc.
 *
 * <p>The native code owns the sensor thread and the writer thread. Java only starts, polls and
 * stops the capture, so no sensor event goes through the Java heap.
 */
final class NativeBridge {
  static {
    System.loadLibrary("imubench_jni");
  }

  private NativeBridge() {}

  /** Returns a text description of the default accelerometer and gyroscope. */
  static native String nativeListSensors(String packageName);

  /**
   * Starts a capture.
   *
   * @param rateHz requested rate in Hz; 0 requests the fastest rate of each sensor.
   * @return null on success, or an error message.
   */
  static native String nativeStart(
      String packageName,
      String outputPath,
      int rateHz,
      String manufacturer,
      String model,
      String osVersion,
      int sdkInt,
      String sessionId,
      long startUnixMs,
      float accelMaxRange,
      float gyroMaxRange,
      String notes);

  /** Returns the live statistics as text. */
  static native String nativeLiveStatus();

  /** Stops the capture and returns a summary. An error summary starts with "ERROR". */
  static native String nativeStop();

  /** Analyzes a session file and returns the report as text or JSON. */
  static native String nativeAnalyze(String path, boolean json);
}
