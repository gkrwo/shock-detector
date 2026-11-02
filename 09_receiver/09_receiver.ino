// 09. 수신기 완성 코드 (노트북에 연결해 두는 보드에 올려요)
//
// 하는 일
//   1) 계속 들으면서 송신기가 보낸 "SOS,..." 메시지를 기다려요
//   2) 받으면 시리얼 모니터에 사고 정보와 지도 링크를 찍어요
//   3) 송신기에 "ACK"를 보내서 받았다고 알려 줘요 (송신기는 ACK를 받으면 다시 보내기를 멈춰요)
//   4) XIAO 보드 위의 작은 LED(USER LED)를 30초 동안 켜요
//
// 배선: 없어요. Wio-SX1262를 꽂고 안테나를 연결한 뒤 노트북에 USB로 연결해요.
// 준비: RadioLib 라이브러리
// 시리얼 모니터: 115200

#include <RadioLib.h>

// ===== 송신기(08)와 반드시 같아야 하는 값 =====
const float    LORA_FREQ_MHZ  = 922.1;
const float    LORA_BW_KHZ    = 125.0;
const uint8_t  LORA_SF        = 9;
const uint8_t  LORA_CR        = 7;
const int8_t   LORA_POWER_DBM = 10;
const float    LBT_THRESHOLD_DBM = -65.0;
const uint32_t LBT_LISTEN_MS     = 6;
// =============================================

const uint32_t LED_ON_MS   = 30000;   // SOS를 받으면 LED를 켜 두는 시간
const int      MAX_DEVICES = 16;      // 송신기 번호 0~15까지 기억해요

//                     NSS  DIO1 RESET BUSY
SX1262 radio = new Module(41, 39, 42, 40);
const uint32_t PIN_LORA_RF_SWITCH = 38;

volatile bool packetArrived = false;
#if defined(ESP8266) || defined(ESP32)
  ICACHE_RAM_ATTR
#endif
void onPacket(void) {
  packetArrived = true;
}

uint32_t lastSeq[MAX_DEVICES];        // 송신기마다 마지막으로 받은 사고 번호
uint16_t repeats[MAX_DEVICES];        // 같은 사고 번호를 몇 번 받았는지
uint32_t sosCount  = 0;               // 지금까지 받은 사고 수
uint32_t ledOnAt   = 0;
bool     ledOn     = false;

// 이 LED는 LOW일 때 켜져요
void setLed(bool on) {
  digitalWrite(LED_BUILTIN, on ? LOW : HIGH);
  ledOn = on;
}

bool channelIsFree() {
  radio.startReceive();
  delay(LBT_LISTEN_MS);
  float rssi = radio.getRSSI(false);
  radio.standby();
  return rssi < LBT_THRESHOLD_DBM;
}

// 송신기에 "ACK,송신기번호,사고번호"를 보내요
void sendAck(unsigned id, unsigned long seq) {
  char ack[32];
  snprintf(ack, sizeof(ack), "ACK,%u,%lu", id, seq);

  bool free = false;
  for (int i = 0; i < 5; i++) {        // 채널이 비기를 최대 5번(약 0.3초) 기다려요
    if (channelIsFree()) { free = true; break; }
    delay(50);
  }
  if (!free) {
    Serial.println("  채널이 계속 사용 중이라 이번 답장은 건너뛰어요. (송신기가 다시 보내면 그때 답해요)");
  } else {
    int st = radio.transmit(ack);
    if (st == RADIOLIB_ERR_NONE) Serial.printf("  답장 보냄: %s\n", ack);
    else                         Serial.printf("  답장 실패, 코드 %d\n", st);
  }
  packetArrived = false;               // 보내기가 끝날 때 선 깃발을 지워요
  radio.startReceive();                // 다시 듣기
}

void handleSos(const String &text, float rssi, float snr) {
  // "SOS,1,3,37.566500,126.978000,1,7,6.8" 를 쉼표로 잘라요
  char buf[96];
  text.toCharArray(buf, sizeof(buf));
  char *field[8];
  int n = 0;
  char *p = strtok(buf, ",");
  while (p != NULL && n < 8) {
    field[n++] = p;
    p = strtok(NULL, ",");
  }
  if (n < 8) {
    Serial.printf("SOS 형식이 맞지 않아요: %s\n", text.c_str());
    return;
  }

  unsigned      id   = (unsigned)atoi(field[1]);
  unsigned long seq  = strtoul(field[2], NULL, 10);
  double        lat  = atof(field[3]);
  double        lon  = atof(field[4]);
  int           fix  = atoi(field[5]);
  unsigned      sats = (unsigned)atoi(field[6]);
  float         peak = atof(field[7]);

  // 같은 사고를 또 받았나요? (송신기는 ACK를 못 받으면 5초마다 다시 보내요)
  if (id < MAX_DEVICES && lastSeq[id] == seq) {
    repeats[id]++;
    Serial.printf("(%u번 송신기의 사고 #%lu 신호를 또 받았어요: %u번째, RSSI %.0f dBm)\n",
                  id, seq, (unsigned)repeats[id] + 1, rssi);
    sendAck(id, seq);
    return;
  }
  if (id < MAX_DEVICES) {
    lastSeq[id] = seq;
    repeats[id] = 0;
  }
  sosCount++;

  Serial.println();
  Serial.println("==================================================");
  Serial.printf("[SOS] %u번 송신기에서 사고 신호가 왔어요! (사고 #%lu)\n", id, seq);
  if (peak > 0) Serial.printf("  충격 세기: %.1f g\n", peak);
  else          Serial.println("  종류: 버튼을 3초 눌러 직접 보낸 신고");

  bool hasCoord = !(lat == 0.0 && lon == 0.0);
  if (fix == 1)      Serial.printf("  위치: GPS 현재 위치 (위성 %u개)\n", sats);
  else if (fix == 2) Serial.printf("  위치: 마지막으로 잡았던 GPS 위치 (지금 위성 %u개)\n", sats);
  else if (hasCoord) Serial.println("  위치: 미리 정해 둔 좌표 (GPS를 못 잡았어요)");
  else               Serial.println("  위치: 모름 (GPS를 못 잡았고 미리 정한 좌표도 없어요)");

  if (hasCoord) {
    Serial.printf("  위도, 경도: %.6f, %.6f\n", lat, lon);
    Serial.printf("  지도: https://maps.google.com/?q=%.6f,%.6f\n", lat, lon);
  }
  Serial.printf("  신호: RSSI %.0f dBm, SNR %.1f dB\n", rssi, snr);
  Serial.printf("  받은 때: 수신기를 켠 뒤 %lu초\n", (unsigned long)(millis() / 1000));
  Serial.println("==================================================");

  setLed(true);
  ledOnAt = millis();
  sendAck(id, seq);
}

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);

  pinMode(LED_BUILTIN, OUTPUT);
  setLed(false);
  for (int i = 0; i < MAX_DEVICES; i++) {
    lastSeq[i] = 0;
    repeats[i] = 0;
  }

  Serial.println("=== 09. 충격감지기 수신기 ===");

  radio.tcxoVoltage = 1.8;
  ConfigLoRa_t config;
  config.frequency       = LORA_FREQ_MHZ;
  config.bandwidth       = LORA_BW_KHZ;
  config.spreadingFactor = LORA_SF;
  config.codingRate      = LORA_CR;
  config.power           = LORA_POWER_DBM;
  int st = radio.begin(config);
  if (st != RADIOLIB_ERR_NONE) {
    Serial.printf("LoRa 시작 실패, 코드 %d (07번 코드로 먼저 확인하세요)\n", st);
    while (true) {                     // LED를 빠르게 깜빡여 알려요
      setLed(true);  delay(100);
      setLed(false); delay(100);
    }
  }
  radio.setRfSwitchPins(PIN_LORA_RF_SWITCH, RADIOLIB_NC);
  radio.setPacketReceivedAction(onPacket);
  radio.startReceive();
  Serial.printf("듣는 중: %.1f MHz, SF%u. 송신기의 신호를 기다려요.\n", LORA_FREQ_MHZ, LORA_SF);
}

void loop() {
  static uint32_t lastAlive = 0;
  uint32_t now = millis();

  if (ledOn && now - ledOnAt >= LED_ON_MS) setLed(false);

  if (now - lastAlive >= 60000) {      // 1분마다 살아 있다는 표시
    lastAlive = now;
    Serial.printf("듣는 중... (지금까지 사고 %lu건)\n", (unsigned long)sosCount);
  }

  if (!packetArrived) return;
  packetArrived = false;

  String text;
  int st = radio.readData(text);
  float rssi = radio.getRSSI();
  float snr  = radio.getSNR();

  if (st == RADIOLIB_ERR_CRC_MISMATCH) {
    Serial.println("깨진 패킷을 받았어요 (CRC 오류). 송신기가 다시 보내기를 기다려요.");
  } else if (st != RADIOLIB_ERR_NONE) {
    Serial.printf("읽기 실패, 코드 %d\n", st);
  } else if (text.startsWith("SOS,")) {
    handleSos(text, rssi, snr);
  } else {
    Serial.printf("다른 메시지: %s (RSSI %.0f dBm)\n", text.c_str(), rssi);
  }
}
