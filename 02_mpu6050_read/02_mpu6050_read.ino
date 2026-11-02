// 02. MPU-6050 가속도 값 읽기 (라이브러리 없이 Wire만 사용)
//
// 가속도 센서는 "지금 얼마나 세게 밀리고 있는지"를 g 단위로 알려 줘요.
// 1g = 지구 중력. 가만히 놓아도 위아래 방향 하나에서 약 1g가 나와요.
//
// 배선: GY-521  VCC -> 3V3,  GND -> GND,  SDA -> D4,  SCL -> D5
// 보는 법: Tools > Serial Plotter (115200)  또는  Serial Monitor (115200)
// 주의: 시리얼 플로터와 시리얼 모니터는 동시에 열 수 없어요.

#include <Wire.h>

const uint8_t MPU_ADDR = 0x68;      // AD0 핀을 비워 두면 0x68

// MPU-6050 안에는 번호가 붙은 "서랍"(레지스터)이 있어요. 필요한 서랍 번호들이에요.
const uint8_t MPU_REG_CONFIG       = 0x1A;   // 잡음을 거르는 필터 설정
const uint8_t MPU_REG_ACCEL_CONFIG = 0x1C;   // 측정 범위 설정
const uint8_t MPU_REG_ACCEL_XOUT_H = 0x3B;   // 가속도 값이 들어 있는 첫 서랍
const uint8_t MPU_REG_PWR_MGMT_1   = 0x6B;   // 전원 관리 (처음엔 잠들어 있어요)
const uint8_t MPU_REG_WHO_AM_I     = 0x75;   // 이름표

// 측정 범위를 ±16g로 쓰면 1g = 2048 이라는 숫자로 나와요
const float LSB_PER_G = 2048.0;

// 서랍 하나에 값을 써 넣기
bool writeReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

// 서랍 번호 reg부터 len개를 한 번에 읽기
bool readRegs(uint8_t reg, uint8_t *buf, uint8_t len) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;   // false = 선을 놓지 않고 이어서 읽겠다는 뜻
  if (Wire.requestFrom((int)MPU_ADDR, (int)len) != len) return false;
  for (uint8_t i = 0; i < len; i++) buf[i] = Wire.read();
  return true;
}

// 센서를 깨우고 설정하기
bool initMPU() {
  uint8_t who = 0;
  if (!readRegs(MPU_REG_WHO_AM_I, &who, 1)) return false;
  Serial.printf("WHO_AM_I = 0x%02X (0x68이면 정상, 0x70 같은 값이어도 값이 나오면 써도 돼요)\n", who);

  if (!writeReg(MPU_REG_PWR_MGMT_1, 0x00)) return false;    // 잠에서 깨우기
  delay(100);
  writeReg(MPU_REG_CONFIG, 0x01);          // 필터 184Hz (짧은 충격도 놓치지 않게 넓게)
  writeReg(MPU_REG_ACCEL_CONFIG, 0x18);    // 측정 범위 ±16g
  return true;
}

// x, y, z 가속도를 g 단위로 읽기
bool readAccelG(float &ax, float &ay, float &az) {
  uint8_t b[6];
  if (!readRegs(MPU_REG_ACCEL_XOUT_H, b, 6)) return false;
  // 값 하나는 2바이트(앞 바이트가 윗자리)이고, 음수도 있어서 int16_t로 합쳐요
  int16_t rx = (int16_t)((b[0] << 8) | b[1]);
  int16_t ry = (int16_t)((b[2] << 8) | b[3]);
  int16_t rz = (int16_t)((b[4] << 8) | b[5]);
  ax = rx / LSB_PER_G;
  ay = ry / LSB_PER_G;
  az = rz / LSB_PER_G;
  return true;
}

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);

  Wire.begin(D4, D5);       // SDA = D4, SCL = D5
  Wire.setClock(400000);    // 400kHz로 빠르게 통신

  if (!initMPU()) {
    Serial.println("MPU-6050이 대답하지 않아요. 01_i2c_scan을 먼저 해 보세요.");
    while (true) delay(1000);
  }
}

void loop() {
  float ax, ay, az;
  if (readAccelG(ax, ay, az)) {
    float total = sqrtf(ax * ax + ay * ay + az * az);   // 세 방향을 합친 힘의 크기
    // "이름:값" 쌍을 콤마로 이으면 시리얼 플로터가 선 4개를 그려 줘요
    Serial.printf("ax:%.2f,ay:%.2f,az:%.2f,total:%.2f\n", ax, ay, az, total);
  } else {
    Serial.println("읽기 실패");
  }
  delay(20);   // 1초에 약 50번
}
