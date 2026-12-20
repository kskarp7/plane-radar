// Touch probe: bit-bangs the XPT2046 on both common wirings and logs which one answers.
#include <Arduino.h>
#include <TFT_eSPI.h>
TFT_eSPI tft;
struct PinSet { const char* name; int clk, mosi, miso, cs; };
PinSet sets[] = {{"SEPARATE 25/32/39/33", 25, 32, 39, 33}, {"SHARED 14/13/12/33", 14, 13, 12, 33}};
uint16_t xpt(const PinSet& p, uint8_t cmd) {
  digitalWrite(p.cs, LOW);
  for (int i = 7; i >= 0; i--) { digitalWrite(p.mosi, (cmd >> i) & 1); digitalWrite(p.clk, HIGH); delayMicroseconds(3); digitalWrite(p.clk, LOW); delayMicroseconds(3); }
  uint16_t v = 0;
  for (int i = 0; i < 16; i++) { digitalWrite(p.clk, HIGH); delayMicroseconds(3); v = (v << 1) | digitalRead(p.miso); digitalWrite(p.clk, LOW); delayMicroseconds(3); }
  digitalWrite(p.cs, HIGH);
  return (v >> 3) & 0xFFF;
}
void setup() {
  Serial.begin(115200);
  tft.init(); tft.setRotation(0); tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_GREEN, TFT_BLACK); tft.setTextDatum(MC_DATUM);
  tft.drawString("TOUCH TEST", 120, 130, 4);
  tft.drawString("Press and hold the screen", 120, 170, 2);
  tft.drawString("in different spots", 120, 190, 2);
  delay(200);
  pinMode(36, INPUT);
  for (auto& p : sets) { pinMode(p.clk, OUTPUT); pinMode(p.mosi, OUTPUT); pinMode(p.miso, INPUT); pinMode(p.cs, OUTPUT); digitalWrite(p.cs, HIGH); digitalWrite(p.clk, LOW); }
}
void loop() {
  for (auto& p : sets) {
    uint16_t z1 = xpt(p, 0xB1), z2 = xpt(p, 0xC1), x = xpt(p, 0xD1), y = xpt(p, 0x91);
    xpt(p, 0x90);
    Serial.printf("%-22s z1=%4u z2=%4u x=%4u y=%4u | ", p.name, z1, z2, x, y);
  }
  Serial.printf("irq36=%d\n", digitalRead(36));
  delay(300);
}
