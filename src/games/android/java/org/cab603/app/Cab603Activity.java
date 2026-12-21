// Cab603 on Android: the core's activity (android/: org.core603.GameActivity) under
// Cab603's own name, so the app's component stays org.cab603.app/.Cab603Activity
// (launchers, `adb shell am start -n org.cab603.app/.Cab603Activity --es args "..."`).
package org.cab603.app;

public class Cab603Activity extends org.core603.GameActivity {
}
