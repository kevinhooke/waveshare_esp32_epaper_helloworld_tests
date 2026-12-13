// Battery diagnostics for the Waveshare ESP32-S3-ePaper-1.54 (V1/V2).
//
// Board facts (from Waveshare's 01_ADC_Test / 07_BATT_PWR_Test examples):
//   GPIO17 VBAT_PWR  - battery power latch. Must be driven HIGH by firmware,
//                      otherwise the board turns off on battery as soon as the
//                      PWR button is released. USB power bypasses this latch.
//   GPIO18 PWR button (active low)
//   GPIO4  ADC1_CH3  - battery voltage through a 1/2 divider
//   GPIO6  e-paper power (active LOW), GPIO42 audio power (active LOW)
//
// Shows battery voltage, an estimated charge %, USB/battery source, reset
// reason and boot count on the e-paper and on Serial, refreshing every 30 s.

#include <GxEPD2_BW.h>
#include <Fonts/FreeMonoBold9pt7b.h>
#include <Fonts/FreeMonoBold18pt7b.h>
#include "driver/gpio.h"
#include "esp_system.h"

#define VBAT_PWR_PIN   17
#define PWR_BUTTON_PIN 18
#define VBAT_ADC_PIN   4
#define EPD_PWR_PIN    6
#define AUDIO_PWR_PIN  42

#define REFRESH_MS     30000UL

GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT>
  display(GxEPD2_154_D67(/*CS*/11, /*DC*/10, /*RST*/9, /*BUSY*/8));

RTC_NOINIT_ATTR uint32_t bootCount;   // survives resets (not power loss)
RTC_NOINIT_ATTR uint32_t bootMagic;

float minVolts = 99, maxVolts = 0;
uint32_t refreshes = 0;

// Latch battery power first thing, before anything slow happens.
void latchBatteryPower() {
  pinMode(VBAT_PWR_PIN, OUTPUT);
  digitalWrite(VBAT_PWR_PIN, HIGH);
  // Keep the latch held through any light/deep sleep too.
  gpio_hold_en((gpio_num_t)VBAT_PWR_PIN);
}

float readBatteryVolts() {
  // Average several calibrated readings; *2 for the on-board divider.
  uint32_t mv = 0;
  const int N = 16;
  for (int i = 0; i < N; i++) {
    mv += analogReadMilliVolts(VBAT_ADC_PIN);
    delay(2);
  }
  return (mv / (float)N) * 2.0f / 1000.0f;
}

// Rough single-cell LiPo resting-voltage curve.
int batteryPercent(float v) {
  static const float tbl[][2] = {
    {4.20, 100}, {4.10, 90}, {4.00, 80}, {3.92, 70}, {3.87, 60},
    {3.82, 50},  {3.79, 40}, {3.77, 30}, {3.74, 20}, {3.68, 10},
    {3.45, 5},   {3.00, 0},
  };
  const int n = sizeof(tbl) / sizeof(tbl[0]);
  if (v >= tbl[0][0]) return 100;
  if (v <= tbl[n - 1][0]) return 0;
  for (int i = 0; i < n - 1; i++) {
    if (v >= tbl[i + 1][0]) {
      float f = (v - tbl[i + 1][0]) / (tbl[i][0] - tbl[i + 1][0]);
      return (int)(tbl[i + 1][1] + f * (tbl[i][1] - tbl[i + 1][1]) + 0.5f);
    }
  }
  return 0;
}

const char *batteryVerdict(float v) {
  if (v < 0.5)  return "NO BATTERY";      // nothing on the divider
  if (v < 3.0)  return "DEAD/CUTOFF";
  if (v < 3.4)  return "VERY LOW";
  if (v < 3.6)  return "LOW";
  if (v > 4.25) return "CHARGING/USB";    // charger output with no/odd cell
  return "OK";
}

const char *resetReasonStr() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "power-on";
    case ESP_RST_SW:        return "software";
    case ESP_RST_PANIC:     return "panic";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:       return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    case ESP_RST_BROWNOUT:  return "BROWNOUT";
    case ESP_RST_USB:       return "usb";
    case ESP_RST_EXT:       return "external";
    default:                return "other";
  }
}

bool usbHostConnected() {
#if ARDUINO_USB_CDC_ON_BOOT
  return (bool)Serial;   // true when a USB host has the CDC port open/enumerated
#else
  return false;
#endif
}

void report() {
  float v = readBatteryVolts();
  if (v > 0.5) {
    minVolts = min(minVolts, v);
    maxVolts = max(maxVolts, v);
  }
  int pct = batteryPercent(v);
  bool usb = usbHostConnected();
  refreshes++;

  Serial.printf("[%lus] VBAT=%.3fV (%d%%) %s | min=%.3f max=%.3f | src=%s | reset=%s boot#%lu btn=%d\n",
                millis() / 1000, v, pct, batteryVerdict(v),
                minVolts < 99 ? minVolts : 0, maxVolts,
                usb ? "USB" : "battery?", resetReasonStr(),
                (unsigned long)bootCount, digitalRead(PWR_BUTTON_PIN));

  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.setTextColor(GxEPD_BLACK);

    display.setFont(&FreeMonoBold9pt7b);
    display.setCursor(4, 16);
    display.print("Battery diags");
    display.drawLine(0, 22, 199, 22, GxEPD_BLACK);

    display.setFont(&FreeMonoBold18pt7b);
    display.setCursor(4, 56);
    display.printf("%.2fV", v);

    // Gauge bar
    display.drawRect(4, 66, 170, 22, GxEPD_BLACK);
    display.fillRect(174, 72, 5, 10, GxEPD_BLACK);
    display.fillRect(6, 68, (166 * pct) / 100, 18, GxEPD_BLACK);

    display.setFont(&FreeMonoBold9pt7b);
    display.setCursor(4, 106);
    display.printf("%d%% %s", pct, batteryVerdict(v));
    display.setCursor(4, 124);
    display.printf("min %.2f max %.2f", minVolts < 99 ? minVolts : 0, maxVolts);
    display.setCursor(4, 142);
    display.printf("src: %s", usb ? "USB" : "battery");
    display.setCursor(4, 160);
    display.printf("rst: %s", resetReasonStr());
    display.setCursor(4, 178);
    display.printf("boot#%lu up %lum", (unsigned long)bootCount, millis() / 60000);
    display.setCursor(4, 196);
    display.printf("refresh #%lu", (unsigned long)refreshes);
  } while (display.nextPage());
  display.hibernate();
}

void setup() {
  latchBatteryPower();

  pinMode(PWR_BUTTON_PIN, INPUT_PULLUP);
  pinMode(AUDIO_PWR_PIN, OUTPUT);
  digitalWrite(AUDIO_PWR_PIN, HIGH);   // audio amp off: saves battery
  pinMode(EPD_PWR_PIN, OUTPUT);
  digitalWrite(EPD_PWR_PIN, LOW);      // e-paper on

  if (bootMagic != 0xB0071234) { bootMagic = 0xB0071234; bootCount = 0; }
  bootCount++;

  Serial.begin(115200);
  delay(500);   // give a USB host a moment; don't block when on battery
  Serial.println("\nbattery-diags starting");

  analogReadResolution(12);
  analogSetPinAttenuation(VBAT_ADC_PIN, ADC_11db);

  SPI.begin(/*SCK*/12, /*MISO*/-1, /*MOSI*/13, /*SS*/11);
  display.init(115200, true, 2, false);
  display.setRotation(0);

  report();
}

void loop() {
  static uint32_t last = millis();
  if (millis() - last >= REFRESH_MS) {
    last = millis();
    report();
  }
  delay(50);
}
