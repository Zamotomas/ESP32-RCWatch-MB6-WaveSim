#include <WiFi.h>
#include <HTTPClient.h>
#include <time.h>
#include "config.h"

enum SystemStatus {
  STATUS_BOOTING,
  STATUS_TRANSMITTING,
  STATUS_IDLE_SYNCED,
  STATUS_ERROR
};

SystemStatus currentStatus = STATUS_BOOTING;
String activeTzPosix = "CLT4CLST,M9.1.6/24,M4.1.6/24";
String detectedIanaZone = "";
unsigned long lastTzCheckMs = 0;
unsigned long lastLedToggleMs = 0;
unsigned long lastNtpWaitLogMs = 0;
unsigned long lastClockErrorLogMs = 0;
int lastTransmittedMinuteKey = -1; // Prevents accidental double-trigger in the same minute
bool ledPhysicalState = false;

struct TzRuleEntry {
  const char* ianaName;
  const char* posixRule;
};

// Quick reference table of POSIX DST rules for common time zones
const TzRuleEntry TZ_RULES_TABLE[] = {
 { "America/Santiago",               "CLT4CLST,M9.1.6/24,M4.1.6/24" },
  { "America/Coyhaique",              "<-03>3" },
  { "America/Punta_Arenas",           "<-03>3" },
  { "Pacific/Easter",                 "<-06><-05>,M9.1.6/22,M4.1.6/22" },
  { "America/Argentina/Buenos_Aires", "<-03>3" },
  { "America/Argentina/Cordoba",      "<-03>3" },
  { "America/Argentina/Mendoza",      "<-03>3" },
  { "America/Montevideo",             "<-03>3" },
  { "America/Asuncion",               "<-03>3" },
  { "America/Sao_Paulo",              "<-03>3" },
  { "America/Fortaleza",              "<-03>3" },
  { "America/Manaus",                 "<-04>4" },
  { "America/Cuiaba",                 "<-04>4" },
  { "America/Rio_Branco",             "<-05>5" },
  { "America/Noronha",                "<-02>2" },
  { "America/La_Paz",                 "<-04>4" },
  { "America/Caracas",                "<-04>4" },
  { "America/Bogota",                 "<-05>5" },
  { "America/Lima",                   "<-05>5" },
  { "America/Guayaquil",              "<-05>5" },
  { "America/Panama",                 "EST5" },
  { "America/Costa_Rica",             "CST6" },
  { "America/El_Salvador",            "CST6" },
  { "America/Guatemala",              "CST6" },
  { "America/Managua",                "CST6" },
  { "America/Tegucigalpa",            "CST6" },
  { "America/Havana",                 "CST5CDT,M3.2.0/0,M11.1.0/1" },
  { "America/Santo_Domingo",          "AST4" },
  { "America/Puerto_Rico",            "AST4" },
  { "America/Jamaica",                "EST5" },
  { "America/Mexico_City",            "CST6" },
  { "America/Monterrey",              "CST6" },
  { "America/Cancun",                 "EST5" },
  { "America/Merida",                 "CST6" },
  { "America/Mazatlan",               "MST7" },
  { "America/Hermosillo",             "MST7" },
  { "America/Tijuana",                "PST8PDT,M3.2.0,M11.1.0" },
  { "America/New_York",               "EST5EDT,M3.2.0,M11.1.0" },
  { "America/Detroit",                "EST5EDT,M3.2.0,M11.1.0" },
  { "America/Toronto",                "EST5EDT,M3.2.0,M11.1.0" },
  { "America/Chicago",                "CST6CDT,M3.2.0,M11.1.0" },
  { "America/Winnipeg",               "CST6CDT,M3.2.0,M11.1.0" },
  { "America/Regina",                 "CST6" },
  { "America/Denver",                 "MST7MDT,M3.2.0,M11.1.0" },
  { "America/Edmonton",               "MST7" },
  { "America/Phoenix",                "MST7" },
  { "America/Los_Angeles",            "PST8PDT,M3.2.0,M11.1.0" },
  { "America/Vancouver",              "PST7" },
  { "America/Anchorage",              "AKST9AKDT,M3.2.0,M11.1.0" },
  { "Pacific/Honolulu",               "HST10" },
  { "Europe/London",                  "GMT0BST,M3.5.0/1,M10.5.0" },
  { "Europe/Madrid",                  "CET-1CEST,M3.5.0,M10.5.0/3" },
  { "Europe/Berlin",                  "CET-1CEST,M3.5.0,M10.5.0/3" },
  { "Europe/Paris",                   "CET-1CEST,M3.5.0,M10.5.0/3" },
  { "Asia/Tokyo",                     "JST-9" },
  { "UTC",                            "UTC0" },
  { "Etc/UTC",                        "UTC0" }
};

const size_t TZ_RULES_COUNT = sizeof(TZ_RULES_TABLE) / sizeof(TZ_RULES_TABLE[0]);

const char* statusToString(SystemStatus s) {
  switch (s) {
    case STATUS_BOOTING:      return "BOOTING_OR_SYNCING";
    case STATUS_TRANSMITTING: return "TRANSMITTING_WWVB_60KHZ";
    case STATUS_IDLE_SYNCED:  return "CLOCK_SYNCED_READY_FOR_WWVB";
    case STATUS_ERROR:        return "ERROR_STATE";
    default:                  return "UNKNOWN";
  }
}

// ================= STATUS LED CONTROL =================
void writeLedPhysical(bool on) {
  ledPhysicalState = on;
  uint8_t level = STATUS_LED_ACTIVE_LOW ? (on ? LOW : HIGH) : (on ? HIGH : LOW);
  digitalWrite(STATUS_LED_PIN, level);
}

void setSystemStatus(SystemStatus nextStatus) {
  if (currentStatus != nextStatus) {
    currentStatus = nextStatus;
    Serial.printf("[LED] Status changed to: %s\n", statusToString(currentStatus));
  }
}

void updateStatusLed() {
  unsigned long now = millis();

  if (currentStatus == STATUS_TRANSMITTING) {
    // Fast continuous blink (80 ms) while transmitting the 60-second WWVB frame
    if (now - lastLedToggleMs >= 80) {
      lastLedToggleMs = now;
      writeLedPhysical(!ledPhysicalState);
    }
  } else if (currentStatus == STATUS_BOOTING) {
    // Medium blink (250 ms) during Wi-Fi connection, time zone lookup, or NTP sync
    if (now - lastLedToggleMs >= 250) {
      lastLedToggleMs = now;
      writeLedPhysical(!ledPhysicalState);
    }
  } else if (currentStatus == STATUS_IDLE_SYNCED) {
    // Short heartbeat pulse every 2000 ms: clock is synced and waiting for second 00
    unsigned long phase = now % 2000;
    writeLedPhysical(phase < 120);
  } else if (currentStatus == STATUS_ERROR) {
    // Double blink every 2000 ms: Wi-Fi disconnected or internal clock not synced
    unsigned long phase = now % 2000;
    bool blinkOn = (phase < 120) || (phase >= 240 && phase < 360);
    writeLedPhysical(blinkOn);
  }
}

// ================= TIME ZONE AND DST =================
String offsetSecondsToPosix(long offsetSeconds, bool isDstActive) {
  long totalMinutes = offsetSeconds / 60;
  bool westOfGreenwich = (totalMinutes < 0);
  long absMinutes = labs(totalMinutes);
  int hours = absMinutes / 60;
  int mins = absMinutes % 60;

  String stdAbbr = isDstActive ? "STD" : "LOC";
  String tz = stdAbbr;

  if (!westOfGreenwich && (hours > 0 || mins > 0)) {
    tz += "-";
  }
  tz += String(hours);
  if (mins > 0) {
    tz += ":" + (mins < 10 ? "0" + String(mins) : String(mins));
  }
  return tz;
}

bool lookupPosixRuleByIana(const String &ianaZone, String &outPosix) {
  for (size_t i = 0; i < TZ_RULES_COUNT; i++) {
    if (ianaZone.equalsIgnoreCase(TZ_RULES_TABLE[i].ianaName)) {
      outPosix = String(TZ_RULES_TABLE[i].posixRule);
      return true;
    }
  }
  return false;
}

bool fetchPosixFromIanaApi(const String &ianaZone, String &outPosix) {
  if (WiFi.status() != WL_CONNECTED || ianaZone.length() == 0) {
    Serial.println("[DST] Skipping online DST lookup: Wi-Fi is not connected.");
    return false;
  }

  HTTPClient http;
  http.setTimeout(6000);
  String url = "https://timeapi.io/api/time/current/zone?timeZone=" + ianaZone;
  Serial.printf("[DST] Querying online zone/DST info for '%s'...\n", ianaZone.c_str());

  if (!http.begin(url)) {
    Serial.println("[DST] Failed to initialize HTTP client for timeapi.io.");
    return false;
  }

  int httpCode = http.GET();
  if (httpCode == HTTP_CODE_OK) {
    String payload = http.getString();
    http.end();

    bool dstActive = (payload.indexOf("\"dstActive\":true") != -1);
    int secIdx = payload.indexOf("\"seconds\":");
    if (secIdx != -1) {
      secIdx += 10;
      long offsetSec = payload.substring(secIdx).toInt();
      outPosix = offsetSecondsToPosix(offsetSec, dstActive);
      Serial.printf("[DST] API result for %s: offset=%ld s, dstActive=%s -> POSIX '%s'\n",
                    ianaZone.c_str(), offsetSec, dstActive ? "true" : "false", outPosix.c_str());
      return true;
    }
    Serial.println("[DST] API response received, but 'seconds' offset field was not found.");
  } else {
    Serial.printf("[DST] Online DST lookup failed with HTTP code: %d\n", httpCode);
    http.end();
  }
  return false;
}

bool detectZoneByIP(String &outIana, long &outOffsetSec) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[TZ] Cannot detect time zone by IP: Wi-Fi is not connected.");
    return false;
  }

  HTTPClient http;
  http.setTimeout(6000);
  String url = "http://ip-api.com/json/?fields=status,timezone,offset";
  Serial.println("[TZ] Detecting time zone via public IP (ip-api.com)...");

  if (!http.begin(url)) {
    Serial.println("[TZ] Failed to initialize HTTP client for ip-api.com.");
    return false;
  }

  int httpCode = http.GET();
  if (httpCode == HTTP_CODE_OK) {
    String payload = http.getString();
    http.end();

    if (payload.indexOf("\"success\"") != -1) {
      int tzKey = payload.indexOf("\"timezone\":\"");
      if (tzKey != -1) {
        tzKey += 12;
        int tzEnd = payload.indexOf("\"", tzKey);
        if (tzEnd != -1) {
          outIana = payload.substring(tzKey, tzEnd);
        }
      }

      int offKey = payload.indexOf("\"offset\":");
      outOffsetSec = (offKey != -1) ? payload.substring(offKey + 9).toInt() : 0;

      if (outIana.length() > 0) {
        Serial.printf("[TZ] IP geolocation detected IANA zone '%s' (offset: %ld s).\n",
                      outIana.c_str(), outOffsetSec);
        return true;
      }
      Serial.println("[TZ] IP lookup succeeded, but 'timezone' string was empty.");
    } else {
      Serial.println("[TZ] IP geolocation service returned non-success status.");
    }
  } else {
    Serial.printf("[TZ] IP geolocation HTTP request failed (code: %d).\n", httpCode);
    http.end();
  }
  return false;
}

String resolveIanaToPosix(const String &ianaZone, long fallbackOffsetSec) {
  String posixRule;
  if (lookupPosixRuleByIana(ianaZone, posixRule)) {
    Serial.printf("[DST] Matched built-in DST rule for '%s' -> POSIX '%s'.\n",
                  ianaZone.c_str(), posixRule.c_str());
    return posixRule;
  }
  if (fetchPosixFromIanaApi(ianaZone, posixRule)) {
    return posixRule;
  }
  String fallbackPosix = offsetSecondsToPosix(fallbackOffsetSec, false);
  Serial.printf("[DST] No DST rule found for '%s'; falling back to fixed offset POSIX '%s'.\n",
                ianaZone.c_str(), fallbackPosix.c_str());
  return fallbackPosix;
}

void resolveTimezoneAndDst() {
  setSystemStatus(STATUS_BOOTING);
  String ianaZone = "";
  long offsetSec = 0;
  bool resolved = false;

  if (TZ_MODE == 1) {
    String manual = String(TZ_MANUAL_INPUT);
    Serial.printf("[TZ] Manual mode selected (TZ_MANUAL_INPUT='%s').\n", manual.c_str());
    if (lookupPosixRuleByIana(manual, activeTzPosix)) {
      detectedIanaZone = manual;
      resolved = true;
    } else if (manual.indexOf('/') != -1) {
      detectedIanaZone = manual;
      activeTzPosix = resolveIanaToPosix(manual, 0);
      resolved = true;
    } else {
      activeTzPosix = manual;
      resolved = true;
      Serial.printf("[TZ] Using raw POSIX rule from config: '%s'.\n", activeTzPosix.c_str());
    }
  } else {
    Serial.println("[TZ] Automatic IP mode selected (TZ_MODE=0).");
    if (detectZoneByIP(ianaZone, offsetSec)) {
      detectedIanaZone = ianaZone;
      activeTzPosix = resolveIanaToPosix(ianaZone, offsetSec);
      resolved = true;
    }
  }

  if (!resolved) {
    String fallback = String(TZ_MANUAL_INPUT);
    if (!lookupPosixRuleByIana(fallback, activeTzPosix)) {
      activeTzPosix = fallback;
    }
    Serial.printf("[TZ] Auto detection unavailable; using fallback TZ_MANUAL_INPUT -> POSIX '%s'.\n",
                  activeTzPosix.c_str());
  }

  Serial.printf("[NTP] Applying POSIX time zone '%s' and configuring NTP servers ('%s', '%s')...\n",
                activeTzPosix.c_str(), NTP_SERVER_PRIMARY, NTP_SERVER_SECONDARY);
  configTzTime(activeTzPosix.c_str(), NTP_SERVER_PRIMARY, NTP_SERVER_SECONDARY);
  lastTzCheckMs = millis();
}

// ================= WWVB 60 kHz TRANSMISSION =================
void carrierOn() {
  ledcWrite(WWVB_ANTENNA_PIN, 128);
}

void carrierOff() {
  ledcWrite(WWVB_ANTENNA_PIN, 0);
}

// Sends a 1-second WWVB symbol while keeping the status LED blinking rapidly
void sendWWVBSymbol(char symbol) {
  int lowMs = 200;
  if (symbol == 'M') lowMs = 800;
  else if (symbol == '1') lowMs = 500;

  carrierOff();
  unsigned long t0 = millis();
  while (millis() - t0 < (unsigned long)lowMs) {
    updateStatusLed();
    delay(10);
  }

  carrierOn();
  unsigned long highMs = 1000 - (unsigned long)lowMs;
  unsigned long t1 = millis();
  while (millis() - t1 < highMs) {
    updateStatusLed();
    delay(10);
  }
}

void transmitWWVBMinute(const struct tm &sourceTime) {
  setSystemStatus(STATUS_TRANSMITTING);

  char frame[60];
  for (int i = 0; i < 60; i++) frame[i] = '0';

  frame[0] = frame[9] = frame[19] = frame[29] = frame[39] = frame[49] = frame[59] = 'M';

  struct tm workTime = sourceTime;
  time_t rawEpoch = mktime(&workTime);
  rawEpoch += (time_t)(CASIO_OFFSET_COMPENSATION_HOURS * 3600.0f);
  struct tm adjTime;
  localtime_r(&rawEpoch, &adjTime);

  int min  = adjTime.tm_min;
  int hour = adjTime.tm_hour;
  int yday = adjTime.tm_yday + 1;
  int year = adjTime.tm_year % 100;

  // Minutes (BCD)
  frame[1] = ((min / 10) & 4) ? '1' : '0';
  frame[2] = ((min / 10) & 2) ? '1' : '0';
  frame[3] = ((min / 10) & 1) ? '1' : '0';
  frame[5] = ((min % 10) & 8) ? '1' : '0';
  frame[6] = ((min % 10) & 4) ? '1' : '0';
  frame[7] = ((min % 10) & 2) ? '1' : '0';
  frame[8] = ((min % 10) & 1) ? '1' : '0';

  // Hours (BCD)
  frame[12] = ((hour / 10) & 2) ? '1' : '0';
  frame[13] = ((hour / 10) & 1) ? '1' : '0';
  frame[15] = ((hour % 10) & 8) ? '1' : '0';
  frame[16] = ((hour % 10) & 4) ? '1' : '0';
  frame[17] = ((hour % 10) & 2) ? '1' : '0';
  frame[18] = ((hour % 10) & 1) ? '1' : '0';

  // Day of year (BCD 1..366)
  int d100 = yday / 100;
  int d10  = (yday / 10) % 10;
  int d1   = yday % 10;
  frame[22] = (d100 & 2) ? '1' : '0';
  frame[23] = (d100 & 1) ? '1' : '0';
  frame[25] = (d10 & 8)  ? '1' : '0';
  frame[26] = (d10 & 4)  ? '1' : '0';
  frame[27] = (d10 & 2)  ? '1' : '0';
  frame[28] = (d10 & 1)  ? '1' : '0';
  frame[30] = (d1 & 8)   ? '1' : '0';
  frame[31] = (d1 & 4)   ? '1' : '0';
  frame[32] = (d1 & 2)   ? '1' : '0';
  frame[33] = (d1 & 1)   ? '1' : '0';

  // Year (BCD 00..99)
  frame[45] = ((year / 10) & 8) ? '1' : '0';
  frame[46] = ((year / 10) & 4) ? '1' : '0';
  frame[47] = ((year / 10) & 2) ? '1' : '0';
  frame[48] = ((year / 10) & 1) ? '1' : '0';
  frame[50] = ((year % 10) & 8) ? '1' : '0';
  frame[51] = ((year % 10) & 4) ? '1' : '0';
  frame[52] = ((year % 10) & 2) ? '1' : '0';
  frame[53] = ((year % 10) & 1) ? '1' : '0';

  // Leap year flag
  int fullYear = adjTime.tm_year + 1900;
  bool isLeap = ((fullYear % 4 == 0 && fullYear % 100 != 0) || (fullYear % 400 == 0));
  frame[55] = isLeap ? '1' : '0';

  // DST status bits
  if (adjTime.tm_isdst > 0) {
    frame[57] = '1';
    frame[58] = '1';
  }

  Serial.printf("[WWVB] Transmitting 60s frame for %02d:%02d | Day-of-year: %d | Year: %04d | DST active: %s\n",
                hour, min, yday, fullYear, (adjTime.tm_isdst > 0) ? "YES" : "NO");

  for (int sec = 0; sec < 60; sec++) {
    sendWWVBSymbol(frame[sec]);
  }

  Serial.println("[WWVB] 60-second frame completed. Returning to idle standby until next minute :00.");
  setSystemStatus(STATUS_IDLE_SYNCED);
}

bool connectWiFi() {
  setSystemStatus(STATUS_BOOTING);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("[WIFI] Connecting to SSID '%s' (timeout: %d ms)...\n", WIFI_SSID, WIFI_TIMEOUT_MS);

  unsigned long start = millis();
  unsigned long lastDotMs = 0;
  while (WiFi.status() != WL_CONNECTED && (millis() - start < WIFI_TIMEOUT_MS)) {
    updateStatusLed();
    delay(25);
    if (millis() - lastDotMs >= 1000) {
      lastDotMs = millis();
      Serial.printf("[WIFI] Still connecting... (%lu s elapsed)\n", (millis() - start) / 1000);
    }
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("[WIFI] Connected! IP: %s | RSSI: %d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
    return true;
  }

  Serial.printf("[WIFI] Failed to connect to '%s' within timeout. Check SSID/password or 2.4 GHz band.\n",
                WIFI_SSID);
  return false;
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[BOOT] Starting ESP32 WWVB (60 kHz) Time Transmitter...");

  pinMode(STATUS_LED_PIN, OUTPUT);
  writeLedPhysical(false);
  setSystemStatus(STATUS_BOOTING);

  Serial.printf("[WWVB] Initializing PWM carrier on GPIO %d at %d Hz (%d-bit resolution)...\n",
                WWVB_ANTENNA_PIN, WWVB_FREQ_HZ, WWVB_RESOLUTION);
  ledcAttach(WWVB_ANTENNA_PIN, WWVB_FREQ_HZ, WWVB_RESOLUTION);
  carrierOn();

  bool wifiOk = connectWiFi();
  resolveTimezoneAndDst();

  struct tm timeinfo;
  unsigned long ntpStart = millis();
  lastNtpWaitLogMs = 0;
  Serial.println("[NTP] Waiting for NTP server to synchronize the ESP32 internal clock...");

  while (!getLocalTime(&timeinfo) && (millis() - ntpStart < 20000)) {
    updateStatusLed();
    if (millis() - lastNtpWaitLogMs >= 2000) {
      lastNtpWaitLogMs = millis();
      Serial.printf("[NTP] Clock not yet synced with NTP... (%lu s elapsed)\n", (millis() - ntpStart) / 1000);
    }
    delay(50);
  }

  if (getLocalTime(&timeinfo)) {
    Serial.printf("[NTP] Internal clock synced! Local time: %04d-%02d-%02d %02d:%02d:%02d | Waiting until the second hand reaches :00.\n",
                  timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                  timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    setSystemStatus(STATUS_IDLE_SYNCED);
  } else {
    if (wifiOk) {
      Serial.println("[NTP] ERROR: Wi-Fi is connected, but no NTP time response arrived. Check firewall/UDP 123 or NTP servers.");
    } else {
      Serial.println("[NTP] ERROR: Cannot sync internal clock because Wi-Fi is not connected.");
    }
    setSystemStatus(STATUS_ERROR);
  }
}

void loop() {
  updateStatusLed();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WIFI] Connection lost or unavailable. Entering error indicator and retrying...");
    setSystemStatus(STATUS_ERROR);
    connectWiFi();
  }

  if (millis() - lastTzCheckMs >= (unsigned long)TZ_REFRESH_HOURS * 3600000UL) {
    Serial.printf("[TZ] Refresh interval (%d h) reached. Re-checking time zone and DST rules...\n", TZ_REFRESH_HOURS);
    resolveTimezoneAndDst();
  }

  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    setSystemStatus(STATUS_ERROR);
    if (millis() - lastClockErrorLogMs >= 5000) {
      lastClockErrorLogMs = millis();
      Serial.println("[NTP] ERROR: Local clock time is not available yet.");
    }
    delay(50);
    return;
  }

  if (currentStatus == STATUS_ERROR) {
    Serial.printf("[NTP] Internal clock recovered (%02d:%02d:%02d). System ready for WWVB transmission.\n",
                  timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    setSystemStatus(STATUS_IDLE_SYNCED);
  }

  int minuteKey = (timeinfo.tm_yday * 1440) + (timeinfo.tm_hour * 60) + timeinfo.tm_min;
  if (timeinfo.tm_sec == 0 && minuteKey != lastTransmittedMinuteKey) {
    lastTransmittedMinuteKey = minuteKey;
    transmitWWVBMinute(timeinfo);
  } else {
    delay(20);
  }
}