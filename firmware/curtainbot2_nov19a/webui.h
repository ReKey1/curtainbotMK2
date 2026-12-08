// webui.h — Web server: the control page (webpage.h) + JSON API.
//   GET  /         the control page
//   GET  /status   current state as JSON (shape below — tools/mock_server.py
//                  mirrors it; keep the two in step)
//   POST /command  {"cmd":"...", ...} -> dispatchCommand() (see commands.h)
//
// /status:
//   { "left":  { "state": "STOPPED|MOVING_OPEN|MOVING_CLOSED|OPEN|CLOSED|FAULT",
//                "pos": 0-100 or -1 (uncalibrated),
//                "target": 0-100 or -1 (no go-to in progress),
//                "fault": "" | "RUNAWAY" | "OVERTRAVEL",
//                "obst": true if the last stop was a suspected obstruction },
//     "right":   { ...same... },
//     "morning": { "h": 0-23, "m": 0-59, "on": bool },
//     "night":   { ...same... },
//     "timeSynced": bool, "time": "HH:MM" (only when synced) }
//
// webUpdate() serves every loop pass and drops connections that never send a
// request (they would otherwise block the one-client-at-a-time server).
#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include "config.h"
#include "control.h"
#include "scheduler.h"
#include "commands.h"
#include "webpage.h"

WebServer server(HTTP_PORT);

const char* stateToString(Motor::State s) {
  switch (s) {
    case Motor::STOPPED:       return "STOPPED";
    case Motor::MOVING_OPEN:   return "MOVING_OPEN";
    case Motor::MOVING_CLOSED: return "MOVING_CLOSED";
    case Motor::OPEN:          return "OPEN";
    case Motor::CLOSED:        return "CLOSED";
    case Motor::FAULT:         return "FAULT";
  }
  return "UNKNOWN";
}

const char* faultToString(Motor::FaultReason f) {
  switch (f) {
    case Motor::FAULT_RUNAWAY:    return "RUNAWAY";
    case Motor::FAULT_OVERTRAVEL: return "OVERTRAVEL";
    default:                      return "";
  }
}

// 0-100, or -1 for "unknown" (negative input).
int percentForJson(float p) {
  return (p < 0) ? -1 : (int)(p + 0.5f);
}

void motorToJson(JsonObject o, const Motor& m) {
  o["state"]  = stateToString(m.getState());
  o["pos"]    = percentForJson(m.positionPercent());
  o["target"] = percentForJson(m.targetPercent());
  o["fault"]  = faultToString(m.getFault());
  o["obst"]   = m.lastStopWasObstruction();
}

void scheduleToJson(JsonObject o, const CurtainSchedule& s) {
  o["h"]  = s.hour;
  o["m"]  = s.min;
  o["on"] = s.enabled;
}

void handleRoot() {
  server.send_P(200, "text/html", HTML_PAGE);
}

void handleStatus() {
  JsonDocument doc;
  motorToJson(doc["left"].to<JsonObject>(), motorLeft);
  motorToJson(doc["right"].to<JsonObject>(), motorRight);
  scheduleToJson(doc["morning"].to<JsonObject>(), morningSched);
  scheduleToJson(doc["night"].to<JsonObject>(), nightSched);

  struct tm t;
  bool synced = getTimeNow(t);
  doc["timeSynced"] = synced;
  if (synced) {
    char timeBuf[6];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", t.tm_hour, t.tm_min);
    doc["time"] = timeBuf;
  }

  char out[512];  // ~300 bytes today; the measureJson() guard catches growth
  if (measureJson(doc) >= sizeof(out)) {
    server.send(500, "application/json", "{\"error\":\"status too large\"}");
    return;
  }
  serializeJson(doc, out, sizeof(out));
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", out);
}

void handleCommand() {
  if (!server.hasArg("plain")) {
    server.send(400, "application/json", "{\"error\":\"no body\"}");
    return;
  }

  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
    server.send(400, "application/json", "{\"error\":\"bad json\"}");
    return;
  }

  const char* cmd = doc["cmd"] | "";
  CmdResult result = dispatchCommand(cmd, doc.as<JsonObjectConst>());
  Serial.print("[HTTP] ");
  Serial.println(cmd);

  switch (result) {
    case CmdResult::OK:
      server.send(200, "application/json", "{\"ok\":true}");
      break;
    case CmdResult::FAILED:
      server.send(400, "application/json", "{\"error\":\"invalid arguments\"}");
      break;
    case CmdResult::UNKNOWN:
      server.send(400, "application/json", "{\"error\":\"unknown command\"}");
      break;
  }
}

void webBegin() {
  server.on("/",        HTTP_GET,  handleRoot);
  server.on("/status",  HTTP_GET,  handleStatus);
  server.on("/command", HTTP_POST, handleCommand);
  server.begin();
}

// Call every loop (replaces server.handleClient()).
void webUpdate() {
  static unsigned long waitingSince = 0;  // when the current client started idling

  server.handleClient();

  // After handleClient() returns, a still-connected client means it hasn't
  // sent its request yet (served clients are closed). Give it a moment, then
  // drop it so it can't block everyone else for HTTP_MAX_DATA_WAIT (5 s).
  NetworkClient& c = server.client();
  if (c.connected() && !c.available()) {
    unsigned long now = millis();
    if (waitingSince == 0) {
      waitingSince = now;
    } else if (now - waitingSince > WEB_CLIENT_STALL_MS) {
      c.stop();
      waitingSince = 0;
    }
  } else {
    waitingSince = 0;
  }
}
