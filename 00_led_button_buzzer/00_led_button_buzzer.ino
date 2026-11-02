// 00. LED · 버튼 · 부저 · 진동 모터 시험
//
// 켜지면 녹색 LED 1초 -> 빨강 LED 1초 -> 부저 "삑" -> 진동 모터 순서로 하나씩 시험해요.
// 그다음부터는
//   버튼을 누르고 있는 동안   : 빨강 LED가 켜져요
//   버튼을 누를 때마다        : "삑" 소리와 진동이 나고 녹색 LED가 켜졌다 꺼졌다 해요
//
// 배선 (제작 가이드 7·8단계)
//   D0 : 취소 버튼 (대각선 반대쪽 다리는 GND)
//   D1 : 330Ω -> SS8050 베이스 (부저는 트랜지스터를 거쳐요)
//   D2 : 220Ω -> 녹색 LED -> GND
//   D3 : 220Ω -> 빨강 LED -> GND
//   D6 : 330Ω -> SS8050 베이스 (진동 모터도 트랜지스터를 거쳐요. 아직 안 달았으면 그냥 두세요)
// 시리얼 모니터: 115200

const int PIN_BUTTON    = D0;
const int PIN_BUZZER    = D1;
const int PIN_LED_GREEN = D2;
const int PIN_LED_RED   = D3;
const int PIN_VIBE      = D6;

const uint32_t DEBOUNCE_MS = 30;   // 버튼이 떨리는 시간(채터링)을 무시하는 시간
const uint32_t BEEP_MS     = 150;  // "삑" 길이 (진동 모터는 100ms보다 짧으면 잘 안 느껴져요)

bool     lastReading   = HIGH;     // 바로 전에 읽은 값 (안 눌림 = HIGH)
bool     stableState   = HIGH;     // 떨림이 끝나고 확정된 값
uint32_t lastChangeMs  = 0;        // 읽은 값이 마지막으로 바뀐 시각
uint32_t pressCount    = 0;
bool     greenOn       = false;
uint32_t beepUntil     = 0;        // 이 시각까지 부저를 울려요 (0이면 꺼짐)

void beep(uint32_t ms) {           // 기다리지 않고 부저와 진동을 켜 두기만 해요
  digitalWrite(PIN_BUZZER, HIGH);
  digitalWrite(PIN_VIBE, HIGH);
  beepUntil = millis() + ms;
}

void setup() {
  // 핀 설정을 맨 먼저 해요. D6은 켜진 직후에 잠깐 HIGH일 수 있어서, 모터를 얼른 꺼 둬요.
  pinMode(PIN_VIBE, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);   // 안 누르면 HIGH, 누르면 LOW
  digitalWrite(PIN_VIBE, LOW);
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED_GREEN, LOW);
  digitalWrite(PIN_LED_RED, LOW);

  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);

  Serial.println("=== 00. LED·버튼·부저·진동 시험 ===");
  Serial.println("1) 녹색 LED 1초");
  digitalWrite(PIN_LED_GREEN, HIGH); delay(1000); digitalWrite(PIN_LED_GREEN, LOW);
  Serial.println("2) 빨강 LED 1초");
  digitalWrite(PIN_LED_RED, HIGH);   delay(1000); digitalWrite(PIN_LED_RED, LOW);
  Serial.println("3) 부저 0.2초");
  digitalWrite(PIN_BUZZER, HIGH);    delay(200);  digitalWrite(PIN_BUZZER, LOW);
  Serial.println("4) 진동 모터 0.5초 (안 달았으면 아무 일도 안 일어나요)");
  digitalWrite(PIN_VIBE, HIGH);      delay(500);  digitalWrite(PIN_VIBE, LOW);
  Serial.println("이제 버튼을 눌러 보세요.");
}

void loop() {
  uint32_t now = millis();

  // ---- 버튼 읽기 (떨림 거르기) ----
  bool reading = digitalRead(PIN_BUTTON);
  if (reading != lastReading) {        // 값이 바뀌면 시계를 다시 재요
    lastReading = reading;
    lastChangeMs = now;
  }
  if (now - lastChangeMs >= DEBOUNCE_MS && reading != stableState) {
    stableState = reading;             // 30ms 동안 그대로면 진짜로 바뀐 거예요
    if (stableState == LOW) {          // 눌렸어요
      pressCount++;
      greenOn = !greenOn;
      digitalWrite(PIN_LED_GREEN, greenOn ? HIGH : LOW);
      beep(BEEP_MS);
      Serial.printf("눌림 (%u번째)\n", (unsigned)pressCount);
    } else {
      Serial.println("뗌");
    }
  }

  // ---- 누르고 있는 동안 빨강 LED ----
  digitalWrite(PIN_LED_RED, stableState == LOW ? HIGH : LOW);

  // ---- 부저와 진동 끄기 ----
  if (beepUntil != 0 && (int32_t)(now - beepUntil) >= 0) {
    digitalWrite(PIN_BUZZER, LOW);
    digitalWrite(PIN_VIBE, LOW);
    beepUntil = 0;
  }
}
