#include "EPD_13in3e.h"
#include "GUI_Paint.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <rfc5424.h>


#define HOSTNAME "ESP8266-epaper-display"
#define STASSID ""
#define STAPSK ""
#define TZ "CST6CDT,M3.2.0,M11.1.0"  // America/Chicago
#define SYSLOG_HOST "syslog.k3s.home"
#define SYSLOG_PORT 30002
#define TAG "waveshare_13_3_e6_1"
#define IMAGE_SERVER "http://epaper-image-display-server.k3s.home/art"

const int buf_size = 1600 * 1200 / 2;
uint8_t *buf;
RFC5424 *rfc5424;
time_t now;
tm timeinfo;
WiFiClient client;

// assumes the wifi client has already been instantiated?
int syslogger(const char *format, va_list args) {
  // TODO: figure out how to make dynamic probably
  char buffer[256];
  size_t msg_len = sizeof(buffer) - rfc5424->prefix_len();
  char msg[msg_len];

  // get time info
  time(&now);
  localtime_r(&now, &timeinfo);

  vsnprintf(msg, msg_len, format, args);
  // TODO: use &timeinfo when we get a more accurate timestamp (currently just
  // seconds)
  rfc5424->format(buffer, sizeof(buffer), msg, NULL);
  int written_bytes = client.print(buffer);

  // if we fail to write everything to syslog, dump it to serial for debugger
  if (written_bytes < strlen(buffer)) {
    Serial.print(buffer);
  }

  va_end(args);
  return written_bytes;
}

void print_wakeup_reason() {
  esp_sleep_wakeup_cause_t wakeup_reason;

  wakeup_reason = esp_sleep_get_wakeup_cause();

  switch (wakeup_reason) {
  case ESP_SLEEP_WAKEUP_EXT0:
    Serial.println("Wakeup caused by external signal using RTC_IO");
    break;
  case ESP_SLEEP_WAKEUP_EXT1:
    Serial.println("Wakeup caused by external signal using RTC_CNTL");
    break;
  case ESP_SLEEP_WAKEUP_TIMER:
    Serial.println("Wakeup caused by timer");
    break;
  case ESP_SLEEP_WAKEUP_TOUCHPAD:
    Serial.println("Wakeup caused by touchpad");
    break;
  case ESP_SLEEP_WAKEUP_ULP:
    Serial.println("Wakeup caused by ULP program");
    break;
  default:
    Serial.printf("Wakeup was not caused by deep sleep: %d\n", wakeup_reason);
    break;
  }
}

void setup() {
  Serial.begin(115200);

  // pre-alloc buffer into PSRAM (don't forget to enable this!)
  buf = (uint8_t *)ps_malloc(buf_size * sizeof(uint8_t));
  if (!psramInit()) {
    Serial.println("Failed to init PSRAM");
    return;
  }

  print_wakeup_reason();

  // wifi
  Serial.println("Starting wifi connection");
  WiFi.hostname(HOSTNAME);
  WiFi.begin(STASSID, STAPSK);
  Serial.print("Connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.println("Connected");
  Serial.println(WiFi.localIP());
  rfc5424 = new RFC5424(HOSTNAME, TAG);
  if (!client.connect(SYSLOG_HOST, SYSLOG_PORT)) {
    Serial.println("Failed to connect");
    return;
  }
  esp_log_level_set(TAG, ESP_LOG_DEBUG);
  esp_log_level_set("epaper display", ESP_LOG_DEBUG);
  esp_log_set_vprintf(syslogger);

  // init display + clear it
  // TODO: show last image maybe?
  DEV_Module_Init();
  EPD_13IN3E_Init();
  EPD_13IN3E_Clear(EPD_13IN3E_WHITE);
  ESP_LOGD(TAG, "cleared display as part of setup()");

  // ntp
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  setenv("TZ", TZ, 1);
  tzset();
  ESP_LOGD(TAG, "completed NTP");

  // disallow wake from all sources except timer
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  // close 5V
  // Debug("close 5V, Module enters 0 power consumption ...\r\n");
  // DEV_Module_Exit();
}

void loop() {
  if (!WiFi.isConnected()) {
    return;
  }

  HTTPClient http;

  http.begin(IMAGE_SERVER);
  http.addHeader("Content-Type", "application/json");

  JsonDocument doc;

  // TODO: generate dynamically from display
  JsonArray palette = doc["palette"].to<JsonArray>();
  palette.add("#000");
  palette.add("#fff");
  palette.add("#b5af30");
  palette.add("#882b2b");
  palette.add("#2456b2");
  palette.add("#235c47");

  // TODO: generate dynamically from display
  JsonArray dimensions = doc["dimensions"].to<JsonArray>();
  // this maintains a 3:4 ratio without having to do the math
  // TODO: ensure this is even (odd widths display funny)
  const int scale_factor = 400;
  const int width = scale_factor * 3;
  const int height = scale_factor * 4;
  dimensions.add(width);
  dimensions.add(height);

  doc["pixels_per_byte"] = 2;

  // serialize for HTTP POST
  String json;
  serializeJson(doc, json);
  ESP_LOGD(TAG, "POSTing JSON: %s", json.c_str());

  int httpCode = http.POST(json);

  if (httpCode < 0) {
    ESP_LOGE(TAG, "Failed to POST, error: %s",
             http.errorToString(httpCode).c_str());
    http.end();
    return;
  }
  if (httpCode != HTTP_CODE_OK) {
    ESP_LOGE(TAG, "Got %i response from server, stopping", httpCode);
    http.end();
    return;
  }

  ESP_LOGD(TAG, "Waiting for response from server");
  while (!http.getStream().available()) {
    delay(1);
  }

  // write directly to ram?
  ESP_LOGD(TAG, "Saving response to RAM");
  http.getStream().readBytes((char *)buf, buf_size);

  // TODO: hash image to limit spurious updates to display
  // actually display the image now
  ESP_LOGD(TAG, "Rendering image");
  EPD_13IN3E_DisplayPart(buf, 0, 0, 1200, 1600);

  // cleanup
  ESP_LOGD(TAG, "Ending HTTP connection and sleeping");
  http.end();
  EPD_13IN3E_Sleep();
  delay(100); // allow log messages to flush, etc.
  esp_sleep_enable_timer_wakeup(1000000ULL * 60 * 60 * 24);
  esp_deep_sleep_start();
}
