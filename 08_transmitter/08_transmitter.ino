// 08. 송신기 완성 코드 (몸에 다는 쪽 보드에 올려요)
//
// 하는 일
//   1) 가속도 센서로 큰 충격을 감시해요                         (03번과 같은 방식)
//   2) 충격 뒤 30초 동안 움직임이 없으면 10초 카운트다운을 해요 (부저 + 진동 + 빨강 LED)
//   3) 그동안 버튼을 누르면 취소, 안 누르면 GPS 위치를 LoRa로 보내요
//   4) 수신기가 "받았어요(ACK)"라고 답할 때까지 5초마다 다시 보내요
//
// 배선: 제작 가이드 4장 그대로
//   D0 버튼, D1 부저(SS8050), D2 녹색 LED, D3 빨강 LED,
//   D4/D5 가속도 센서(SDA/SCL), D6 진동 모터(SS8050), D7 GPS의 TX.
//   GPS의 RX 선은 연결하지 않아요 (우리는 GPS에게 보낼 말이 없어서 D6이 비어요).
//   LoRa는 커넥터로 이미 연결돼 있어요.
// 준비: RadioLib, TinyGPSPlus 라이브러리
// 시리얼 모니터: 115200 (노트북 없이 배터리로 켜도 똑같이 동작해요)

#include <Wire.h>
#include <RadioLib.h>
#include <TinyGPSPlus.h>

// ================= 1. 자주 바꾸는 숫자 =================
const bool     DEMO_MODE       = false;  // true면 시연용으로 기다리는 시간이 짧아져요
const uint32_t STILL_CHECK_SEC = DEMO_MODE ? 10 : 30;  // 충격 뒤 움직임이 없어야 하는 시간(초)
const uint32_t COUNTDOWN_SEC   = DEMO_MODE ? 5 : 10;   // 카운트다운(초). 이 안에 버튼을 누르면 취소
const float    IMPACT_G        = 3.0;    // 이 값(g)보다 세면 "충격"
const float    MOTION_P2P_G    = 0.15;   // 1초 동안 이 값(g)보다 크게 변하면 "움직임"
const uint32_t SETTLE_MS       = 2000;   // 충격 직후 무시하는 시간(ms)
const bool     MANUAL_SOS      = true;   // 감시 중에 버튼을 3초 누르면 바로 구조 신호
const uint32_t LONG_PRESS_MS   = 3000;

const uint8_t  DEVICE_ID       = 1;      // 송신기 번호 (송신기가 여러 대면 서로 다르게)

// GPS가 위치를 한 번도 못 잡았을 때 대신 보낼 좌표. 둘 다 0이면 "위치 모름"으로 보내요.
// 전시장 창가에서 05번 코드로 재서 적어 두면, 실내에서도 수신기에 지도 링크가 나와요.
const double   FALLBACK_LAT    = 0.0;
const double   FALLBACK_LON    = 0.0;

// 부저가 "딱" 소리만 나고 "삐" 소리가 안 나면 true로 바꿔요 (신호를 직접 만들어 줘야 하는 부저)
const bool     BUZZER_NEEDS_TONE = false;
const uint32_t BUZZER_TONE_HZ    = 2700;

// 소리와 진동은 따로 켜고 끌 수 있어요
const bool     SOUND_ENABLED     = true;   // false면 소리 없이 진동과 LED로만 알려요
const bool     VIBRATION_ENABLED = true;   // 진동 모터를 아직 안 달았으면 false

// ================= 2. 다시 보내는 규칙 =================
const uint32_t RETRY_MS  = 5000;   // ACK가 안 오면 5초마다 다시 보내요
const uint8_t  MAX_TRIES = 12;     // 최대 12번 (약 1분)

// ================= 3. LoRa (수신기와 반드시 같아야 해요) =================
const float    LORA_FREQ_MHZ  = 922.1;
const float    LORA_BW_KHZ    = 125.0;
const uint8_t  LORA_SF        = 9;
const uint8_t  LORA_CR        = 7;
const int8_t   LORA_POWER_DBM = 10;
const float    LBT_THRESHOLD_DBM = -65.0;
const uint32_t LBT_LISTEN_MS     = 6;

// ================= 4. 핀과 부품 =================
const int PIN_BUTTON    = D0;
const int PIN_BUZZER    = D1;
const int PIN_LED_GREEN = D2;
const int PIN_LED_RED   = D3;
const int PIN_VIBE      = D6;   // 진동 모터 (GPS RX 선을 안 쓰니까 비는 핀이에요)
const int PIN_GPS_RX    = D7;   // GPS가 보내는 글자를 받는 핀 (GPS의 TX와 연결)

//                     NSS  DIO1 RESET BUSY
SX1262 radio = new Module(41, 39, 42, 40);
const uint32_t PIN_LORA_RF_SWITCH = 38;

TinyGPSPlus gps;

const uint8_t  MPU_ADDR  = 0x68;
const float    LSB_PER_G = 2048.0;
const uint32_t SAMPLE_MS = 2;
const uint32_t DEBOUNCE_MS = 30;

// ================= 5. 상태 =================
enum State { S_MONITOR, S_SETTLE, S_STILL, S_COUNTDOWN, S_SEND, S_DONE };
const char* STATE_NAMES[] = { "감시", "충격 직후", "움직임 확인", "카운트다운", "보내는 중", "끝" };

State    state      = S_MONITOR;
uint32_t stateStart = 0;        // 지금 상태가 시작된 시각
uint32_t shownLeft  = 0;        // 카운트다운에서 마지막으로 출력한 남은 초

// 충격과 움직임
float    peakG    = 0;
uint32_t winStart = 0;
float    winMin[3], winMax[3];
uint32_t quietSec = 0;

// 보내기
uint32_t seq        = 0;        // 사고 번호 (새 사고마다 1씩 늘어요, 다시 보낼 때는 그대로)
float    sosPeakG   = 0;        // 보낼 충격 세기 (0이면 버튼으로 직접 보낸 신고)
uint8_t  tries      = 0;        // 이번 사고에서 보낸 횟수
uint32_t lastSendMs = 0;        // 마지막으로 보내기를 시도한 시각
uint32_t sendWaitMs = 0;        // 다음 시도까지 기다릴 시간
uint32_t lastTxMs   = 0;        // 실제로 전파를 보낸 시각 (부저 "삑" 용)
bool     ackOk      = false;

// LoRa 칩이 "뭔가 받았어요"라고 알려 주면 세우는 깃발
volatile bool packetArrived = false;
#if defined(ESP8266) || defined(ESP32)
  ICACHE_RAM_ATTR
#endif
void onPacket(void) {
  packetArrived = true;
}

// 버튼
bool     btnReading  = HIGH;
bool     btnStable   = HIGH;
uint32_t btnChangeMs = 0;
uint32_t btnDownMs   = 0;
bool     longFired   = false;   // 이번 누름에서 3초 신고를 이미 했거나, 취소에 써 버렸으면 true
bool     pressEvent  = false;   // 이번 loop에서 버튼이 막 눌렸으면 true
bool     longEvent   = false;   // 이번 loop에서 3초 누름이 막 채워졌으면 true

// 부저와 진동 모터
bool     buzzerOn   = false;
bool     vibeOn     = false;
uint32_t pulseStart = 0;
uint32_t pulseLen   = 0;

// ================= MPU-6050 (02·03번과 같아요) =================
bool writeReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

bool readRegs(uint8_t reg, uint8_t *buf, uint8_t len) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)MPU_ADDR, (int)len) != len) return false;
  for (uint8_t i = 0; i < len; i++) buf[i] = Wire.read();
  return true;
}

bool initMPU() {
  uint8_t who = 0;
  if (!readRegs(0x75, &who, 1)) return false;
  Serial.printf("가속도 센서 WHO_AM_I = 0x%02X\n", who);
  if (!writeReg(0x6B, 0x00)) return false;   // 깨우기
  delay(100);
  writeReg(0x1A, 0x01);                      // 필터 184Hz
  writeReg(0x1C, 0x18);                      // ±16g
  return true;
}

bool readAccelG(float &ax, float &ay, float &az) {
  uint8_t b[6];
  if (!readRegs(0x3B, b, 6)) return false;
  ax = (int16_t)((b[0] << 8) | b[1]) / LSB_PER_G;
  ay = (int16_t)((b[2] << 8) | b[3]) / LSB_PER_G;
  az = (int16_t)((b[4] << 8) | b[5]) / LSB_PER_G;
  return true;
}

// 2ms마다 한 번만 true와 함께 새 값을 줘요
bool sampleAccel(uint32_t now, float v[3], float &g) {
  static uint32_t lastSample = 0;
  if (now - lastSample < SAMPLE_MS) return false;
  lastSample = now;
  if (!readAccelG(v[0], v[1], v[2])) return false;
  g = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  return true;
}

// ================= LoRa =================
bool initLoRa() {
  radio.tcxoVoltage = 1.8;
  ConfigLoRa_t config;
  config.frequency       = LORA_FREQ_MHZ;
  config.bandwidth       = LORA_BW_KHZ;
  config.spreadingFactor = LORA_SF;
  config.codingRate      = LORA_CR;
  config.power           = LORA_POWER_DBM;
  int st = radio.begin(config);
  if (st != RADIOLIB_ERR_NONE) {
    Serial.printf("LoRa 시작 실패, 코드 %d\n", st);
    return false;
  }
  radio.setRfSwitchPins(PIN_LORA_RF_SWITCH, RADIOLIB_NC);
  radio.setPacketReceivedAction(onPacket);
  return true;
}

bool channelIsFree() {
  radio.startReceive();
  delay(LBT_LISTEN_MS);
  float rssi = radio.getRSSI(false);
  radio.standby();
  return rssi < LBT_THRESHOLD_DBM;
}

// ================= GPS =================
void readGps() {
  while (Serial1.available() > 0) {
    gps.encode(Serial1.read());
  }
}

// 1 = 지금 위치(10초 안에 갱신됨), 2 = 예전에 잡았던 위치, 0 = 한 번도 못 잡음
int gpsFixCode() {
  if (!gps.location.isValid()) return 0;
  if (gps.location.age() < 10000) return 1;
  return 2;
}

unsigned gpsSats() {
  return gps.satellites.isValid() ? (unsigned)gps.satellites.value() : 0;
}

const char* fixText(int fix) {
  if (fix == 1) return "위치 잡음";
  if (fix == 2) return "예전 위치만 있음";
  return "위치 못 잡음";
}

// ================= 버튼 =================
void updateButton(uint32_t now) {
  pressEvent = false;
  longEvent  = false;

  bool reading = digitalRead(PIN_BUTTON);
  if (reading != btnReading) {
    btnReading  = reading;
    btnChangeMs = now;
  }
  if (now - btnChangeMs >= DEBOUNCE_MS && reading != btnStable) {
    btnStable = reading;
    if (btnStable == LOW) {        // 막 눌렸어요
      pressEvent = true;
      btnDownMs  = now;
      longFired  = false;
    }
  }
  if (btnStable == LOW && !longFired && now - btnDownMs >= LONG_PRESS_MS) {
    longEvent = true;              // 3초를 막 채웠어요
    longFired = true;
  }
}

// ================= 부저, 진동, LED =================
void setBuzzer(bool on) {
  if (!SOUND_ENABLED) on = false;  // 소리를 끄기로 했으면 늘 꺼 둬요
  if (on == buzzerOn) return;      // 바뀔 때만 손대요
  buzzerOn = on;
  if (BUZZER_NEEDS_TONE) {
    if (on) tone(PIN_BUZZER, BUZZER_TONE_HZ);
    else    noTone(PIN_BUZZER);
  } else {
    digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
  }
}

void setVibe(bool on) {
  if (!VIBRATION_ENABLED) on = false;
  if (on == vibeOn) return;
  vibeOn = on;
  digitalWrite(PIN_VIBE, on ? HIGH : LOW);
}

void pulse(uint32_t ms) {          // 소리와 진동을 한 번 (기다리지 않아요)
  pulseStart = millis();
  pulseLen   = ms;
}

// 지금 상태에 맞게 LED, 부저, 진동을 정해요. loop()가 돌 때마다 불러요.
// 진동 모터는 켜지고 나서 제대로 떨리기까지 0.05~0.1초 걸려요. 그래서 진동은 부저보다 조금 길게 켜요.
void updateOutputs(uint32_t now) {
  uint32_t t = now - stateStart;   // 지금 상태가 된 지 몇 ms
  bool green = false, red = false, buzz = false, vibe = false;

  switch (state) {
    case S_MONITOR: {              // 3초마다 녹색 깜빡: 1번 = GPS 못 잡음, 2번 = 잡음
      uint32_t p = now % 3000;
      green = (p < 100) || (gpsFixCode() == 1 && p >= 300 && p < 400);
      break;
    }
    case S_SETTLE:
    case S_STILL:                  // 1초마다 빨강 짧게: 확인하는 중
      red = (t % 1000) < 50;
      break;
    case S_COUNTDOWN:              // 1초마다 "삑" + 진동 + 빨강
      red  = (t % 1000) < 500;
      buzz = (t % 1000) < 150;
      vibe = (t % 1000) < 200;
      break;
    case S_SEND:                   // 빨강 계속, 보낼 때마다 짧게 "삑". 진동은 맨 처음 보내기 전에 한 번만
      red  = true;                 // (전파를 보내거나 기다리는 동안에는 모터를 안 돌려요. 잡음이 섞일 수 있어서요)
      buzz = (tries > 0) && (now - lastTxMs < 80);
      vibe = (tries == 0) && (t < 150);
      break;
    case S_DONE:
      if (ackOk) {                 // 성공: 녹색 계속 + "삑삑" + 조금 쉬었다가 짧게 두 번 진동
        green = true;
        buzz  = (t < 100) || (t >= 200 && t < 300);
        vibe  = (t >= 250 && t < 400) || (t >= 550 && t < 700);
      } else {                     // 실패: 빨강 천천히 깜빡 + 긴 "삐-" + 1초 진동
        red  = (t % 2000) < 1000;
        buzz = t < 1000;
        vibe = t < 1000;
      }
      break;
  }
  if (now - pulseStart < pulseLen) { buzz = true; vibe = true; }

  digitalWrite(PIN_LED_GREEN, green ? HIGH : LOW);
  digitalWrite(PIN_LED_RED,   red   ? HIGH : LOW);
  setBuzzer(buzz);
  setVibe(vibe);
}

// ================= 상태 바꾸기 =================
void changeState(State s, uint32_t now) {
  Serial.printf("[상태] %s -> %s\n", STATE_NAMES[state], STATE_NAMES[s]);
  state      = s;
  stateStart = now;
  shownLeft  = 0;
}

void resetWindow(uint32_t now) {
  winStart = now;
  for (int i = 0; i < 3; i++) {
    winMin[i] = 1000;
    winMax[i] = -1000;
  }
}

void cancelAlarm(uint32_t now) {
  Serial.println("[취소] 버튼이 눌렸어요. 감시로 돌아갑니다.");
  radio.standby();                 // 듣고 있었다면 멈춰요
  longFired = true;                // 이 누름이 3초 신고로 이어지지 않게
  pulse(300);
  changeState(S_MONITOR, now);
}

void startSending(uint32_t now, float g) {
  seq++;
  sosPeakG   = g;
  tries      = 0;
  ackOk      = false;
  lastSendMs = now;
  sendWaitMs = 250;                // 진동(0.15초)이 끝난 뒤에 첫 번째로 보내요
  changeState(S_SEND, now);
}

// ================= 보내기와 ACK =================
void sendSos(uint32_t now) {
  if (!channelIsFree()) {
    Serial.println("채널이 사용 중이라 0.5초 뒤에 다시 해요.");
    lastSendMs = now;
    sendWaitMs = 500;
    return;
  }

  int    fix = gpsFixCode();
  double lat = FALLBACK_LAT;
  double lon = FALLBACK_LON;
  if (fix > 0) {
    lat = gps.location.lat();
    lon = gps.location.lng();
  }

  // 메시지 형식: SOS,송신기번호,사고번호,위도,경도,위치종류,위성수,충격세기
  char msg[80];
  snprintf(msg, sizeof(msg), "SOS,%u,%lu,%.6f,%.6f,%d,%u,%.1f",
           (unsigned)DEVICE_ID, (unsigned long)seq, lat, lon, fix, gpsSats(), sosPeakG);

  tries++;
  int st = radio.transmit(msg);
  packetArrived = false;           // 보내기가 끝날 때도 칩이 신호를 줘서 깃발이 서요. 지워요.
  radio.startReceive();            // 이제 ACK를 들어요

  lastTxMs   = millis();
  lastSendMs = lastTxMs;
  sendWaitMs = RETRY_MS;
  if (st == RADIOLIB_ERR_NONE) {
    Serial.printf("[보냄 %u/%u] %s\n", (unsigned)tries, (unsigned)MAX_TRIES, msg);
  } else {
    Serial.printf("[보내기 실패 %u/%u] 코드 %d\n", (unsigned)tries, (unsigned)MAX_TRIES, st);
  }
}

// 받은 패킷이 이번 사고에 대한 내 ACK인지 확인해요
bool gotMyAck() {
  String text;
  int st = radio.readData(text);
  if (st != RADIOLIB_ERR_NONE) {
    Serial.printf("무언가 받았지만 읽지 못했어요, 코드 %d\n", st);
    return false;
  }
  unsigned id = 0;
  unsigned long s = 0;
  if (sscanf(text.c_str(), "ACK,%u,%lu", &id, &s) == 2 && id == DEVICE_ID && s == seq) {
    Serial.printf("[ACK] 수신기가 받았어요! (RSSI %.0f dBm)\n", radio.getRSSI());
    return true;
  }
  Serial.printf("다른 메시지를 받았어요: %s\n", text.c_str());
  return false;
}

// ================= 상태마다 할 일 =================
void doMonitor(uint32_t now) {
  static uint32_t lastReport = 0;

  if (MANUAL_SOS && longEvent) {
    Serial.println("[직접 신고] 버튼을 3초 눌렀어요. 바로 보냅니다.");
    startSending(now, 0.0);
    return;
  }

  float v[3], g;
  if (!sampleAccel(now, v, g)) return;

  if (now - lastReport >= 5000) {
    lastReport = now;
    int fix = gpsFixCode();
    Serial.printf("감시 중 | 지금 %.2f g | GPS %s, 위성 %u개\n", g, fixText(fix), gpsSats());
  }
  if (g > IMPACT_G) {
    peakG = g;
    Serial.printf("[충격] %.1f g! %u초 뒤 움직임을 확인합니다.\n", g, (unsigned)(SETTLE_MS / 1000));
    changeState(S_SETTLE, now);
  }
}

void doSettle(uint32_t now) {
  if (pressEvent) { cancelAlarm(now); return; }

  float v[3], g;
  if (!sampleAccel(now, v, g)) return;
  if (g > peakG) peakG = g;

  if (now - stateStart >= SETTLE_MS) {
    Serial.printf("충격 최댓값 %.1f g. %u초 동안 움직임을 확인합니다.\n", peakG, (unsigned)STILL_CHECK_SEC);
    quietSec = 0;
    resetWindow(now);
    changeState(S_STILL, now);
  }
}

void doStill(uint32_t now) {
  if (pressEvent) { cancelAlarm(now); return; }

  float v[3], g;
  if (!sampleAccel(now, v, g)) return;

  for (int i = 0; i < 3; i++) {
    if (v[i] < winMin[i]) winMin[i] = v[i];
    if (v[i] > winMax[i]) winMax[i] = v[i];
  }
  if (now - winStart < 1000) return;   // 1초가 다 모일 때까지

  float p2p = 0;
  for (int i = 0; i < 3; i++) {
    float width = winMax[i] - winMin[i];
    if (width > p2p) p2p = width;
  }
  if (p2p > MOTION_P2P_G) {
    Serial.printf("[움직임 있음] 변화 폭 %.2f g. 괜찮은 것 같아요.\n", p2p);
    changeState(S_MONITOR, now);
    return;
  }
  quietSec++;
  Serial.printf("조용함 %u/%u초 (변화 폭 %.2f g)\n", (unsigned)quietSec, (unsigned)STILL_CHECK_SEC, p2p);
  if (quietSec >= STILL_CHECK_SEC) {
    Serial.printf("[알람] 움직임이 없어요! %u초 안에 버튼을 누르면 취소돼요.\n", (unsigned)COUNTDOWN_SEC);
    changeState(S_COUNTDOWN, now);
  } else {
    resetWindow(now);
  }
}

void doCountdown(uint32_t now) {
  if (pressEvent) { cancelAlarm(now); return; }

  uint32_t elapsed = now - stateStart;
  if (elapsed >= COUNTDOWN_SEC * 1000) {
    Serial.println("취소가 없어서 구조 신호를 보냅니다.");
    startSending(now, peakG);
    return;
  }
  uint32_t left = COUNTDOWN_SEC - elapsed / 1000;
  if (left != shownLeft) {
    shownLeft = left;
    Serial.printf("  %u...\n", (unsigned)left);
  }
}

void doSend(uint32_t now) {
  if (pressEvent) { cancelAlarm(now); return; }

  if (packetArrived) {
    packetArrived = false;
    if (gotMyAck()) {
      ackOk = true;
      radio.standby();
      changeState(S_DONE, now);
      return;
    }
  }

  if (now - lastSendMs >= sendWaitMs) {
    if (tries >= MAX_TRIES) {
      Serial.println("[실패] 수신기의 답이 없어서 멈춰요. 버튼을 누르면 감시로 돌아가요.");
      radio.standby();
      ackOk = false;
      changeState(S_DONE, now);
      return;
    }
    sendSos(now);
  }
}

void doDone(uint32_t now) {
  if (pressEvent) {
    Serial.println("버튼이 눌렸어요. 감시로 돌아갑니다.");
    longFired = true;
    changeState(S_MONITOR, now);
  }
}

// 고칠 수 없는 문제: 빨강 LED를 빠르게 깜빡이며 이유를 계속 출력해요
void fatal(const char* why) {
  setBuzzer(false);
  setVibe(false);
  while (true) {
    Serial.printf("[오류] %s\n", why);
    for (int i = 0; i < 10; i++) {
      digitalWrite(PIN_LED_RED, HIGH); delay(100);
      digitalWrite(PIN_LED_RED, LOW);  delay(100);
    }
  }
}

// ================= setup / loop =================
void setup() {
  // 핀 설정을 맨 먼저 해요. D6은 켜진 직후에 잠깐 HIGH일 수 있어서, 모터를 얼른 꺼 둬요.
  pinMode(PIN_VIBE, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  digitalWrite(PIN_VIBE, LOW);
  digitalWrite(PIN_BUZZER, LOW);

  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);   // 노트북이 없으면 3초 뒤 그냥 시작

  Serial.println("=== 08. 충격감지기 송신기 ===");
  Serial.printf("확인 %u초, 카운트다운 %u초, 충격 기준 %.1f g%s\n",
                (unsigned)STILL_CHECK_SEC, (unsigned)COUNTDOWN_SEC, IMPACT_G,
                DEMO_MODE ? " (시연 모드)" : "");
  Serial.printf("소리 %s, 진동 %s\n", SOUND_ENABLED ? "켬" : "끔", VIBRATION_ENABLED ? "켬" : "끔");

  Wire.begin(D4, D5);
  Wire.setClock(400000);
  if (!initMPU()) fatal("가속도 센서가 대답하지 않아요. 01번 코드로 배선을 확인하세요.");

  Serial1.begin(9600, SERIAL_8N1, PIN_GPS_RX, -1);   // 받기만 해요. 보내는 핀(-1)은 안 써요

  if (!initLoRa()) fatal("LoRa를 시작하지 못했어요. 06번 코드로 먼저 확인하세요.");
  Serial.printf("LoRa 준비 완료: %.1f MHz, SF%u, %d dBm\n", LORA_FREQ_MHZ, LORA_SF, LORA_POWER_DBM);

  digitalWrite(PIN_LED_GREEN, HIGH);   // 켜졌다는 표시
  setBuzzer(true);  setVibe(true);  delay(150);    // 켜질 때 "삑" + 진동 (모터 시험도 겸해요)
  setBuzzer(false); setVibe(false); delay(350);
  digitalWrite(PIN_LED_GREEN, LOW);

  // 사고 번호는 켤 때마다 다른 숫자에서 시작해요.
  // 그래야 송신기를 다시 켰을 때 수신기가 예전 사고와 헷갈리지 않아요.
  seq = random(1000, 9000);

  Serial.println("준비 완료. 감시를 시작합니다. GPS는 야외에서 몇 분 걸릴 수 있어요.");
  state = S_MONITOR;
  stateStart = millis();
}

void loop() {
  uint32_t now = millis();

  readGps();               // 1) GPS 글자는 언제나 받아 둬요
  updateButton(now);       // 2) 버튼이 막 눌렸는지 확인해요

  switch (state) {         // 3) 지금 상태의 할 일만 해요
    case S_MONITOR:   doMonitor(now);   break;
    case S_SETTLE:    doSettle(now);    break;
    case S_STILL:     doStill(now);     break;
    case S_COUNTDOWN: doCountdown(now); break;
    case S_SEND:      doSend(now);      break;
    case S_DONE:      doDone(now);      break;
  }

  updateOutputs(millis()); // 4) LED와 부저를 상태에 맞게 켜고 꺼요
}
