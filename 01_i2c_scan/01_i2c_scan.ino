// 01. I2C 스캐너
// 선(SDA/SCL)에 연결된 부품의 "주소"를 찾아 줘요.
// GY-521(MPU-6050)은 0x68이 나오면 정상이에요.
//
// 배선: GY-521  VCC -> 3V3,  GND -> GND,  SDA -> D4,  SCL -> D5
// 시리얼 모니터: 115200 baud
// (Tools 메뉴에서 USB CDC On Boot = Enabled 로 바꿔야 글자가 보여요)

#include <Wire.h>

void setup() {
  Serial.begin(115200);
  // 컴퓨터가 시리얼 모니터를 열 때까지 최대 3초 기다려요
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);

  Wire.begin(D4, D5);   // SDA = D4, SCL = D5
  Serial.println("I2C 스캔을 시작합니다...");
}

void loop() {
  int found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {      // 0 = 그 주소의 부품이 대답했다는 뜻
      Serial.printf("찾았어요: 0x%02X\n", addr);
      found++;
    }
  }
  if (found == 0) {
    Serial.println("아무것도 못 찾았어요. 전원(3V3, GND), SDA, SCL 연결과 납땜을 확인하세요.");
  }
  Serial.println("--- 2초 뒤 다시 스캔합니다 ---");
  delay(2000);
}
