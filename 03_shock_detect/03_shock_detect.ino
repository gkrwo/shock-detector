// 03. 충격 감지 + 무동작 확인 (가속도 센서만 사용)
//
// 흐름
//   감시 --(큰 충격)--> 2초 기다림 --> 30초 동안 움직임 확인
//        움직임 있음 : 감시로 돌아감   (괜찮은 사람)
//        움직임 없음 : 알람            (의식이 없을 수 있음)
//
// 배선: GY-521  VCC -> 3V3,  GND -> GND,  SDA -> D4,  SCL -> D5
// 시리얼 모니터: 115200 baud (Tools > USB CDC On Boot = Enabled)

#include <Wire.h>

// ===== 여기 숫자를 바꿔 가며 조정해요 =====
const float    IMPACT_G        = 3.0;    // 이 값(g)보다 세게 흔들리면 "충격"
const uint32_t SETTLE_MS       = 2000;   // 충격 직후 2초는 기기가 굴러다니니까 무시
const uint32_t STILL_CHECK_SEC = 30;     // 이 시간(초) 동안 움직임이 없으면 알람 (시험할 땐 10)
const float    MOTION_P2P_G    = 0.15;   // 1초 동안 어느 방향이든 이 값(g)보다 크게 변하면 "움직임"
const uint32_t SAMPLE_MS       = 2;      // 2ms마다 측정 (1초에 500번)
// ==========================================

const uint8_t MPU_ADDR = 0x68;
const float   LSB_PER_G = 2048.0;        // 측정 범위 ±16g 일 때 1g = 2048

enum State { S_MONITOR, S_SETTLE, S_STILL, S_ALARM };
State    state      = S_MONITOR;
uint32_t stateStart = 0;        // 지금 상태가 시작된 시각(ms)
float    peakG      = 0;        // 충격 중 가장 컸던 값
uint32_t winStart   = 0;        // 1초짜리 관찰 창이 시작된 시각
float    winMin[3], winMax[3];  // 관찰 창 안에서 x, y, z 각각의 최솟값, 최댓값
uint32_t quietSec   = 0;        // 조용했던 창이 연속 몇 번인지

// ---------- MPU-6050 통신 (02번과 같아요) ----------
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
  if (!readRegs(0x75, &who, 1)) return false;           // WHO_AM_I
  Serial.printf("WHO_AM_I = 0x%02X (0x68이면 정상)\n", who);
  if (!writeReg(0x6B, 0x00)) return false;              // 잠에서 깨우기
  delay(100);
  writeReg(0x1A, 0x01);                                 // 필터 184Hz
  writeReg(0x1C, 0x18);                                 // 측정 범위 ±16g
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

// ---------- 상태 관리 ----------
void changeState(State s, uint32_t now) {
  state = s;
  stateStart = now;
}

void resetWindow(uint32_t now) {
  winStart = now;
  for (int i = 0; i < 3; i++) {
    winMin[i] = 1000;
    winMax[i] = -1000;
  }
}

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);

  Wire.begin(D4, D5);       // SDA = D4, SCL = D5
  Wire.setClock(400000);

  if (!initMPU()) {
    Serial.println("MPU-6050이 대답하지 않아요. 배선과 납땜을 확인하세요 (01_i2c_scan으로 확인).");
    while (true) delay(1000);
  }
  Serial.println("준비 완료. 감시를 시작합니다. (보드를 가만히 두세요)");
  changeState(S_MONITOR, millis());
}

void loop() {
  static uint32_t lastSample = 0;
  static uint32_t lastReport = 0;

  uint32_t now = millis();
  if (now - lastSample < SAMPLE_MS) return;
  lastSample = now;

  float v[3];                                  // x, y, z 가속도(g)
  if (!readAccelG(v[0], v[1], v[2])) return;   // 읽기 실패하면 이번 차례는 건너뜀
  float g = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);   // 세 방향을 합친 힘의 크기

  switch (state) {

    case S_MONITOR:
      if (now - lastReport >= 2000) {          // 살아 있다는 표시를 2초마다
        lastReport = now;
        Serial.printf("감시 중... 지금 %.2f g\n", g);
      }
      if (g > IMPACT_G) {
        peakG = g;
        Serial.printf("[충격] 감지! (처음 %.1f g를 넘었어요) %u초 기다린 뒤 움직임을 확인합니다\n", g, (unsigned)(SETTLE_MS / 1000));
        changeState(S_SETTLE, now);
      }
      break;

    case S_SETTLE:
      if (g > peakG) peakG = g;
      if (now - stateStart >= SETTLE_MS) {
        Serial.printf("충격 최댓값: %.1f g  (IMPACT_G를 정할 때 참고하세요)\n", peakG);
        Serial.printf("움직임 확인을 시작합니다 (%u초)\n", (unsigned)STILL_CHECK_SEC);
        quietSec = 0;
        resetWindow(now);
        changeState(S_STILL, now);
      }
      break;

    case S_STILL:
      for (int i = 0; i < 3; i++) {
        if (v[i] < winMin[i]) winMin[i] = v[i];
        if (v[i] > winMax[i]) winMax[i] = v[i];
      }
      if (now - winStart >= 1000) {            // 1초가 지났으니 그 1초를 평가해요
        float p2p = 0;                         // 세 방향 중 가장 크게 변한 폭
        for (int i = 0; i < 3; i++) {
          float width = winMax[i] - winMin[i];
          if (width > p2p) p2p = width;
        }
        if (p2p > MOTION_P2P_G) {
          Serial.printf("[움직임 있음] 변화 폭 %.2f g -> 정상으로 돌아갑니다\n", p2p);
          changeState(S_MONITOR, now);
        } else {
          quietSec++;
          Serial.printf("조용함 %u/%u초 (변화 폭 %.2f g)\n", (unsigned)quietSec, (unsigned)STILL_CHECK_SEC, p2p);
          if (quietSec >= STILL_CHECK_SEC) {
            Serial.println("[알람] 움직임이 없습니다!");
            changeState(S_ALARM, now);
          } else {
            resetWindow(now);
          }
        }
      }
      break;

    case S_ALARM:
      // ★ 나중에 여기에 "부저 카운트다운 -> 취소 버튼 -> GPS 읽기 -> LoRa 전송"을 넣어요.
      if (now - stateStart >= 5000) {
        Serial.println("(시험용) 5초 뒤 감시로 돌아갑니다");
        changeState(S_MONITOR, now);
      }
      break;
  }
}
