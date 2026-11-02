// 보드 연결 확인 (송신기, 수신기 아무 보드에나 올려요)
//
// 1초마다 시리얼 모니터에 "XIAO 연결 OK"를 찍고, XIAO의 주황색 LED를 깜빡여요.
// 이게 보이면 Arduino IDE 설치, 보드 선택, 포트 선택, 업로드가 모두 된 거예요.
// 배선은 필요 없어요.
//
// 시리얼 모니터: 115200

const int PIN_USER_LED = LED_BUILTIN;   // XIAO ESP32S3는 21번 핀, LOW일 때 켜져요

uint32_t seconds = 0;

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);   // 시리얼 모니터를 열 때까지 최대 3초 기다려요

  pinMode(PIN_USER_LED, OUTPUT);
  Serial.println("=== 보드 연결 확인 ===");
  Serial.printf("칩: %s, 속도: %lu MHz, 저장 공간: %lu MB\n",
                ESP.getChipModel(),
                (unsigned long)ESP.getCpuFreqMHz(),
                (unsigned long)(ESP.getFlashChipSize() / (1024 * 1024)));
}

void loop() {
  seconds++;
  digitalWrite(PIN_USER_LED, (seconds % 2) ? LOW : HIGH);   // 1초마다 켰다 껐다
  Serial.printf("XIAO 연결 OK  %lu초\n", (unsigned long)seconds);
  delay(1000);
}
