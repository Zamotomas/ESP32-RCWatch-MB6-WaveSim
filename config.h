#ifndef CONFIG_H
#define CONFIG_H

// ================= RED WI-FI =================
#define WIFI_SSID      "Your_WIFI_SSID"
#define WIFI_PASSWORD  "Your_WIFI_PASSWORD"
#define WIFI_TIMEOUT_MS 20000

// ================= TIME (NTP) =================
#define NTP_SERVER_PRIMARY   "pool.ntp.org"
#define NTP_SERVER_SECONDARY "time.nist.gov"

// How often (in hours) to re-check the zone/DST ( 12 hours)
#define TZ_REFRESH_HOURS 12

// ================= HARDWARE WWVB =================
// PWM/LEDC pin for WWVB coil (60 kHz) on ESP32-S
#define WWVB_ANTENNA_PIN 25
#define WWVB_FREQ_HZ     60000
#define WWVB_RESOLUTION  8


// ESP32 built-in LED (on most ESP32-S boards, it is GPIO 2)
#ifndef LED_BUILTIN
  #define LED_BUILTIN 2
#endif
#define STATUS_LED_PIN LED_BUILTIN
// Change to true if the LED on your board turns on with LOW
#define STATUS_LED_ACTIVE_LOW false


// ================= TIME ZONE DETECTION =================
// Available modes:
//   0 = Automatic by IP (no extra hardware, requires internet)
//   1 = Manual via IANA or POSIX name (uses TZ_MANUAL_INPUT)
#define TZ_MODE 0


// Human-readable IANA name Example: "America/Santiago", "America/New_York",
// "Europe/Madrid", "UTC" or a complete POSIX rule.
// Example Chile: "CLT4CLST,M9.1.6/24,M4.1.6/24" | UTC: "UTC0"
#define TZ_MANUAL_INPUT "America/Santiago"
/*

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
  */


// Extra compensation in hours for the clock (for example, if the clock 
// is set to a city like NYC = UTC-5 and you want to adjust the offset).
// Leave it at 0.0f if you adjust the time directly or calibrate the clock.
#define CASIO_OFFSET_COMPENSATION_HOURS 0.0f


#endif