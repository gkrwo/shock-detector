// 05. GPS로 위도·경도 읽기 (TinyGPSPlus 라이브러리)
//
// 04번에서 본 글자를 TinyGPSPlus가 해석해서 숫자로 바꿔 줘요.
// 1초마다 위성 수, 위도, 경도를 보여 주고, 위치를 잡으면 지도 링크도 찍어요.
//
// 준비: 라이브러리 관리자에서 "TinyGPSPlus"(Mikal Hart) 설치
// 배선: 04번과 같아요 (GPS TX -> D7, VCC -> 3V3, GND -> GND. GPS RX는 연결하지 않아요)
// 시리얼 모니터: 115200
// 실내에서는 위치가 거의 안 잡혀요. 창가나 야외에서 하늘이 보이게 두세요.

#include <TinyGPSPlus.h>

const int      PIN_GPS_RX = D7;
const uint32_t GPS_BAUD   = 9600;

TinyGPSPlus gps;           // GPS 글자를 해석해 주는 도우미
uint32_t lastPrint = 0;

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);

  Serial1.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, -1);   // 받기만 해요. 보내는 핀(-1)은 안 써요
  Serial.println("=== 05. GPS 위치 읽기 ===");
}

void loop() {
  // 1) 들어온 글자를 전부 TinyGPSPlus에 넣어요 (loop가 돌 때마다 꼭 해야 해요)
  while (Serial1.available() > 0) {
    gps.encode(Serial1.read());
  }

  // 2) 1초마다 한 번 결과를 출력해요
  if (millis() - lastPrint < 1000) return;
  lastPrint = millis();

  if (gps.charsProcessed() < 10) {
    Serial.println("GPS 글자가 안 들어와요. 04번 코드로 배선부터 확인하세요.");
    return;
  }

  uint32_t sats = gps.satellites.isValid() ? gps.satellites.value() : 0;

  if (gps.location.isValid()) {
    double lat = gps.location.lat();   // 위도 (북쪽이 +)
    double lng = gps.location.lng();   // 경도 (동쪽이 +)
    Serial.printf("위성 %u개 | 위도 %.6f, 경도 %.6f | 정확도(HDOP) %.1f | %lu초 전 값\n",
                  (unsigned)sats, lat, lng, gps.hdop.hdop(),
                  (unsigned long)(gps.location.age() / 1000));
    Serial.printf("  지도: https://maps.google.com/?q=%.6f,%.6f\n", lat, lng);
  } else {
    Serial.printf("위치 찾는 중... 위성 %u개, 받은 글자 %lu개, 잘못 온 문장 %lu개\n",
                  (unsigned)sats, (unsigned long)gps.charsProcessed(),
                  (unsigned long)gps.failedChecksum());
  }
}
