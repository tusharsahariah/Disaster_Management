#pragma once
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <sys/time.h>
#include "settings.h"
#include "trusted_roots.h"

struct Reading {
  bool water;
  uint32_t sequence;
  int64_t uptimeMs;
  int64_t receivedAtMs;
  union {
    WaterData waterPacket;
    EarthquakeData quakePacket;
  };
};

static QueueHandle_t pending;
static uint32_t nextSequence;
static uint32_t dropped;
static char bootId[33];
static String idToken;
static int64_t renewAtMs;
static const size_t batchLimit = 16;

static int64_t uptimeMs() {
  return esp_timer_get_time() / 1000;
}

static int64_t utcMs() {
  timeval tv{};
  gettimeofday(&tv, nullptr);
  if (tv.tv_sec < 1704067200) return 0;  // Clock still at its startup value
  return int64_t(tv.tv_sec) * 1000 + tv.tv_usec / 1000;
}

static void enqueueReading(bool water) {
  if (!pending) return;
  Reading r{};
  r.water = water;
  r.sequence = ++nextSequence;
  r.uptimeMs = uptimeMs();
  r.receivedAtMs = utcMs();
  if (water) r.waterPacket = waterData;
  else r.quakePacket = earthquakeData;
  if (xQueueSend(pending, &r, 0) != pdTRUE) {
    ++dropped;
  }
}

static void addFields(JsonObject out, const Reading& r) {
  out["gatewayBootId"] = bootId;
  out["sequence"] = r.sequence;
  out["receiverUptimeMs"] = r.uptimeMs;
  out["clockSynced"] = r.receivedAtMs != 0;
  if (r.receivedAtMs) out["receivedAtMs"] = r.receivedAtMs;
  if (r.water) {
    const WaterData& w = r.waterPacket;
    out["nodeID"] = w.nodeID;
    out["distanceCm"] = w.distance;
    out["rateOfRiseCmPerMin"] = w.rateOfRise;
    out["trend"] = w.trend;
    out["threatLevel"] = w.threatLevel;
    out["sensorStatus"] = w.sensorStatus;
  } else {
    const EarthquakeData& e = r.quakePacket;
    out["nodeID"] = e.nodeID;
    out["vibrationG"] = e.vibration;
    out["peakVibrationG"] = e.peakVibration;
    out["frequencyHz"] = e.frequency;
    out["durationMs"] = e.duration;
    out["crossings"] = e.crossings;
    out["eventType"] = e.eventType;
  }
}

// For login, capture the response privately. Never print URLs or tokens.
static int request(const String& url, const char* method, String& body, String* reply) {
  WiFiClientSecure tls;
  tls.setCACert(TRUSTED_ROOTS);
  HTTPClient http;
  if (!http.begin(tls, url)) return -1;
  http.setConnectTimeout(7000);
  http.setTimeout(7000);
  http.addHeader("Content-Type", "application/json");
  int code = http.sendRequest(method, (uint8_t*)body.c_str(), body.length());
  if (reply && code == 200) *reply = http.getString();
  http.end();
  return code;
}

static bool signIn() {
  JsonDocument credentials;
  credentials["email"] = GATEWAY_EMAIL;
  credentials["password"] = GATEWAY_PASSWORD;
  credentials["returnSecureToken"] = true;
  String body, reply;
  serializeJson(credentials, body);
  String url = String("https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=") + FIREBASE_API_KEY;
  int code = request(url, "POST", body, &reply);
  if (code != 200) {
    reportNumber("Sign-in failed", code, true);
    return false;
  }
  JsonDocument result;
  if (deserializeJson(result, reply)) return false;
  idToken = result["idToken"] | "";
  // Firebase password sign-in issues an approximately one-hour ID token.
  renewAtMs = uptimeMs() + 50LL * 60 * 1000;
  if (idToken.length()) reportStatus("Firebase signed in");
  return idToken.length() > 0;
}

static bool uploadBatch(const Reading* batch, size_t count) {
  JsonDocument patch;
  for (size_t i = 0; i < count; ++i) {
    const Reading& r = batch[i];
    String node = r.water ? "water" : "earthquake";
    String historyPath = "history/" + node + "/" + bootId + "-" + String(r.sequence);
    addFields(patch[historyPath].to<JsonObject>(), r);
    addFields(patch["latest/" + node].to<JsonObject>(), r);
  }
  if (patch.overflowed()) return false;
  String body;
  if (serializeJson(patch, body) != measureJson(patch)) return false;
  patch.clear();
  String url = String(DATABASE_URL) + "/telemetry.json?print=silent&auth=" + idToken;
  int code = request(url, "PATCH", body, nullptr);
  if (code == 200 || code == 204) return true;
  if (code == 401) idToken = "";
  reportNumber("DB write failed", code, true);
  return false;
}

static void uploadWorker(void*) {
  Reading batch[batchLimit];
  size_t count = 0;
  unsigned retryMs = 1000;
  int64_t nextReconnectMs = 0;
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      if (uptimeMs() >= nextReconnectMs) {
        WiFi.reconnect();
        nextReconnectMs = uptimeMs() + 15000;
        reportStatus("Waiting for Wi-Fi");
      }
      delay(500);
      continue;
    }
    if (!utcMs()) {
      reportStatus("Waiting for time");
      delay(2000);
      continue;
    }
    bool authenticated = idToken.length() && uptimeMs() < renewAtMs;
    if (authenticated || signIn()) {
      if (!count) {
        xQueueReceive(pending, &batch[0], portMAX_DELAY);
        count = 1;
        delay(750);  // Combine nearby readings in a single HTTPS request
        while (count < batchLimit && xQueueReceive(pending, &batch[count], 0) == pdTRUE) ++count;
      }
      if (uploadBatch(batch, count)) {
        reportNumber("Saved packets:", count);
        count = 0;
        retryMs = 1000;
        continue;
      }
    }
    delay(retryMs);
    if (retryMs < 16000) retryMs *= 2;
  }
}

static void startCloudUpload() {
  pending = xQueueCreate(128, sizeof(Reading));
  if (!pending) {
    reportStatus("Queue alloc failed", true);
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  for (unsigned i = 0; i < 4; ++i) {
    snprintf(bootId + i * 8, 9, "%08lx", (unsigned long)esp_random());
  }
  configTime(0, 0, "time.google.com", "pool.ntp.org");
  if (xTaskCreate(uploadWorker, "Firebase", 12288, nullptr, 1, nullptr) != pdPASS) {
    vQueueDelete(pending);
    pending = nullptr;
    reportStatus("Upload task failed", true);
  }
}
