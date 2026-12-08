// storage.h — The few settings that survive a reboot (NVS via Preferences,
// namespace "curtainbot"):
//   - morning/night schedules (written only when a value actually changes)
//   - each motor's fault latch (written only when it trips or is cleared)
// Position calibration is deliberately NOT stored — it lives in RAM only
// (one full close + full open re-learns it after a reboot).
#pragma once
#include <Preferences.h>
#include "control.h"
#include "scheduler.h"

Preferences prefs;

void loadSchedule(CurtainSchedule& s, const char* prefix) {
  char key[12];
  snprintf(key, sizeof(key), "%sH", prefix);  s.hour    = prefs.getUChar(key, s.hour);
  snprintf(key, sizeof(key), "%sM", prefix);  s.min     = prefs.getUChar(key, s.min);
  snprintf(key, sizeof(key), "%sOn", prefix); s.enabled = prefs.getBool(key, s.enabled);
}

// Persist a schedule; NVS is only touched for values that differ.
void saveSchedule(const CurtainSchedule& s, const char* prefix) {
  char key[12];
  snprintf(key, sizeof(key), "%sH", prefix);
  if (prefs.getUChar(key, 255) != s.hour) prefs.putUChar(key, s.hour);
  snprintf(key, sizeof(key), "%sM", prefix);
  if (prefs.getUChar(key, 255) != s.min) prefs.putUChar(key, s.min);
  snprintf(key, sizeof(key), "%sOn", prefix);
  if (!prefs.isKey(key) || prefs.getBool(key) != s.enabled) prefs.putBool(key, s.enabled);
}

void storageBegin() {
  prefs.begin("curtainbot", false);
  loadSchedule(morningSched, "morn");  // falls back to config.h defaults
  loadSchedule(nightSched, "night");
  motorLeft.restoreFault(prefs.getUChar("faultL", 0));
  motorRight.restoreFault(prefs.getUChar("faultR", 0));
  if (motorLeft.isFaulted())  Serial.println("Left motor is still FAULTED from before the reboot");
  if (motorRight.isFaulted()) Serial.println("Right motor is still FAULTED from before the reboot");
}

// Call every loop: saves a fault latch change (trip or "Fixed it").
void storageUpdate() {
  if (motorLeft.consumeFaultDirty())  prefs.putUChar("faultL", motorLeft.getFault());
  if (motorRight.consumeFaultDirty()) prefs.putUChar("faultR", motorRight.getFault());
}
