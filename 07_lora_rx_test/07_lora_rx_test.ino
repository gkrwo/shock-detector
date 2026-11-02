// 07. LoRa 수신 시험 (수신기 보드에 올려요)
//
// 계속 들으면서, 06번이 보낸 "PING ..."을 받으면
// 받은 글자, 신호 세기(RSSI), 잡음 대비 신호(SNR)를 찍어요.
// 배선은 필요 없어요. 안테나를 꽂고 노트북에 USB로 연결해 두면 돼요.
//
// 준비: 라이브러리 관리자에서 "RadioLib"(Jan Gromes) 설치
// 시리얼 모니터: 115200

#include <RadioLib.h>

//                     NSS  DIO1 RESET BUSY
SX1262 radio = new Module(41, 39, 42, 40);
const uint32_t PIN_LORA_RF_SWITCH = 38;

// ===== 06번 송신기와 똑같이 맞춰요 =====
const float    LORA_FREQ_MHZ  = 922.1;
const float    LORA_BW_KHZ    = 125.0;
const uint8_t  LORA_SF        = 9;
const uint8_t  LORA_CR        = 7;
const int8_t   LORA_POWER_DBM = 10;
// =======================================

// 패킷이 도착하면 LoRa 칩이 DIO1 핀으로 알려 주고, 그때 이 함수가 불려요.
// 이 안에서는 깃발만 세우고, 실제 처리는 loop()에서 해요.
volatile bool packetArrived = false;
#if defined(ESP8266) || defined(ESP32)
  ICACHE_RAM_ATTR
#endif
void onPacket(void) {
  packetArrived = true;
}

uint32_t received = 0;

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);
  Serial.println("=== 07. LoRa 수신 시험 ===");

  radio.tcxoVoltage = 1.8;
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

  radio.setPacketReceivedAction(onPacket);   // 도착하면 onPacket을 불러 달라고 등록
  state = radio.startReceive();              // 계속 듣기 시작
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("듣기 시작 실패, 코드 %d\n", state);
    while (true) delay(1000);
  }
  Serial.printf("듣는 중: %.1f MHz, SF%u\n", LORA_FREQ_MHZ, LORA_SF);
}

void loop() {
  if (!packetArrived) return;
  packetArrived = false;

  String text;
  int state = radio.readData(text);          // 받은 내용을 글자로 꺼내요
  if (state == RADIOLIB_ERR_NONE) {
    received++;
    Serial.printf("받음 #%lu: %s | RSSI %.0f dBm | SNR %.1f dB\n",
                  (unsigned long)received, text.c_str(), radio.getRSSI(), radio.getSNR());
  } else if (state == RADIOLIB_ERR_CRC_MISMATCH) {
    Serial.println("깨진 패킷을 받았어요 (CRC 오류). 너무 멀거나 잡음이 많을 수 있어요.");
  } else {
    Serial.printf("읽기 실패, 코드 %d\n", state);
  }
  // readData 뒤에도 계속 듣기 상태예요. 다음 패킷을 기다려요.
}
