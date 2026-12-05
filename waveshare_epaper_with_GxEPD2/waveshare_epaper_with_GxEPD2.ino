#include <GxEPD2_BW.h>
#include <Fonts/FreeMonoBold12pt7b.h>

GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT>
  display(GxEPD2_154_D67(/*CS*/11, /*DC*/10, /*RST*/9, /*BUSY*/8));

void setup() {
  pinMode(6, OUTPUT);
  digitalWrite(6, LOW);          // power on the e-paper panel
  delay(10);
  SPI.begin(/*SCK*/12, /*MISO*/-1, /*MOSI*/13, /*SS*/11);
  display.init(115200, true, 2, false);
  display.setRotation(0);
  display.setFont(&FreeMonoBold12pt7b);
  display.setTextColor(GxEPD_BLACK);
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.setCursor(10, 100);
    display.print("Hello World!");
  } while (display.nextPage());
  display.hibernate();
}

void loop() {}