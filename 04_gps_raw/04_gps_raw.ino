// 04. GPS가 보내는 글자를 그대로 보기
//
// GPS 모듈은 켜지면 1초마다 "$GPGGA,..." 같은 글자(NMEA 문장)를 보내요.
// 이 코드는 그 글자를 받아서 시리얼 모니터에 그대로 옮겨 적기만 해요.
// 글자가 흘러나오면 배선과 통신 속도가 맞은 거예요.
//
// 배선 (제작 가이드 6단계)
//   GPS VCC -> 3V3,  GND -> GND
//   GPS TX  -> D7 (XIAO가 받는 핀)
//   GPS RX  -> 연결하지 않아요 (GPS에게 보낼 말이 없어요. D6은 나중에 진동 모터가 써요)
// 시리얼 모니터: 115200  (GPS 쪽 속도 9600은 코드 안에서 맞춰요)

const int      PIN_GPS_RX = D7;   // XIAO가 GPS 글자를 받는 핀
const uint32_t GPS_BAUD   = 9600; // NEO-6M 기본 속도

uint32_t byteCount  = 0;          // 지금까지 받은 글자 수
uint32_t lastReport = 0;

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);

  // Serial1 = GPS와 대화하는 두 번째 통신 통로
  Serial1.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, -1);   // 받기만 해요. 보내는 핀(-1)은 안 써요
  Serial.println("=== 04. GPS 글자 보기 ===");
  Serial.println("GPS가 보내는 글자를 그대로 보여 줘요. 처음 위치를 잡는 데 몇 분 걸릴 수 있어요.");
}

void loop() {
  // GPS에서 온 글자가 있으면 한 글자씩 꺼내서 그대로 출력
  while (Serial1.available() > 0) {
    char c = Serial1.read();
    Serial.write(c);
    byteCount++;
  }

  // 5초마다 한 번, 글자가 하나도 안 왔으면 알려 줘요
  if (millis() - lastReport >= 5000) {
    lastReport = millis();
    if (byteCount == 0) {
      Serial.println("[알림] GPS에서 글자가 하나도 안 와요. VCC/GND가 맞는지, GPS의 TX가 D7에 꽂혔는지 확인하세요.");
    }
  }
}
