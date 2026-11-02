// 06. LoRa 송신 시험 (송신기 보드에 올려요)
//
// 2초마다 "PING 1", "PING 2", ... 를 LoRa 전파로 보내요.
// 다른 보드에 07번(수신 시험)을 올려 두면 받은 글자가 찍혀요.
// 배선은 필요 없어요. 안테나만 꼭 꽂아 두세요 (안테나 없이 보내면 무선 칩이 상할 수 있어요).
//
// 준비: 라이브러리 관리자에서 "RadioLib"(Jan Gromes) 설치
// 시리얼 모니터: 115200

#include <RadioLib.h>

// XIAO ESP32S3 + Wio-SX1262 키트의 LoRa 칩 연결 핀 (B2B 커넥터, 배선 불필요)
//                     NSS  DIO1 RESET BUSY
SX1262 radio = new Module(41, 39, 42, 40);
const uint32_t PIN_LORA_RF_SWITCH = 38;   // 안테나 스위치

// ===== 송신기와 수신기가 반드시 같아야 하는 값 =====
const float    LORA_FREQ_MHZ  = 922.1;    // 한국 KR920 대역의 채널
const float    LORA_BW_KHZ    = 125.0;
const uint8_t  LORA_SF        = 9;
const uint8_t  LORA_CR        = 7;        // 4/7
const int8_t   LORA_POWER_DBM = 10;       // 송신 세기 (낮게)
// ===================================================

// 보내기 전에 채널이 비었는지 듣기 (한국 920MHz 대역의 LBT 규칙, KR920 기준값)
const float    LBT_THRESHOLD_DBM = -65.0; // 이보다 크게 들리면 누군가 쓰는 중
const uint32_t LBT_LISTEN_MS     = 6;

uint32_t count = 0;
uint32_t lastSend = 0;

bool channelIsFree() {
  radio.startReceive();                   // 잠깐 듣기 모드로
  delay(LBT_LISTEN_MS);
  float rssi = radio.getRSSI(false);      // 지금 들리는 신호 세기 (패킷이 아니라 주변 잡음)
  radio.standby();
  return rssi < LBT_THRESHOLD_DBM;
}

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);
  Serial.println("=== 06. LoRa 송신 시험 ===");

  radio.tcxoVoltage = 1.8;                // 이 키트의 LoRa 칩은 1.8V 기준 발진기를 써요
  ConfigLoRa_t config;
  config.frequency       = LORA_FREQ_MHZ;
  config.bandwidth       = LORA_BW_KHZ;
  config.spreadingFactor = LORA_SF;
  config.codingRate      = LORA_CR;
  config.power           = LORA_POWER_DBM;
  int state = radio.begin(config);
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("LoRa 시작 실패, 코드 %d\n", state);
    Serial.println("코드가 -2면 LoRa 보드가 XIAO에 끝까지 꽂혔는지 확인하세요.");
    while (true) delay(1000);
  }
  radio.setRfSwitchPins(PIN_LORA_RF_SWITCH, RADIOLIB_NC);
  Serial.printf("LoRa 준비 완료: %.1f MHz, SF%u, %d dBm\n", LORA_FREQ_MHZ, LORA_SF, LORA_POWER_DBM);
}

void loop() {
  if (millis() - lastSend < 2000) return;
  lastSend = millis();

  if (!channelIsFree()) {
    Serial.println("채널이 사용 중이라 이번에는 건너뛰어요.");
    return;
  }

  count++;
  char msg[32];
  snprintf(msg, sizeof(msg), "PING %lu", (unsigned long)count);

  uint32_t t = millis();
  int state = radio.transmit(msg);        // 다 보낼 때까지 기다려요 (보통 0.2초쯤)
  t = millis() - t;

  if (state == RADIOLIB_ERR_NONE) {
    Serial.printf("보냄: %s  (%lu ms)\n", msg, (unsigned long)t);
  } else {
    Serial.printf("보내기 실패, 코드 %d\n", state);
  }
}
