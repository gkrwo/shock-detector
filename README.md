# 충격감지기 코드 (1학년 창의적공학설계)

송신기(몸에 다는 쪽)와 수신기(노트북에 꽂는 쪽) 코드를 모아 둔 저장소예요.
보드는 둘 다 **Seeed XIAO ESP32S3 + Wio-SX1262(LoRa)** 키트예요.

## 폴더

| 폴더 | 하는 일 | 올리는 보드 |
|---|---|---|
| `board_check` | 업로드가 되는지 확인 ("XIAO 연결 OK") | 아무 보드 |
| `06_lora_tx_test` | 2초마다 PING 보내기 | 송신기 |
| `07_lora_rx_test` | PING 받고 신호 세기 보기 | 수신기 |
| `01_i2c_scan` | 가속도 센서 주소 찾기 (0x68) | 송신기 |
| `02_mpu6050_read` | 가속도 값 보기 (가만히 두면 total ≈ 1.0) | 송신기 |
| `03_shock_detect` | 충격 → 30초 확인 → 알람(글자만) | 송신기 |
| `04_gps_raw` | GPS가 보내는 글자 그대로 보기 | 송신기 |
| `05_gps_location` | 위도·경도 읽기 | 송신기 |
| `00_led_button_buzzer` | LED, 버튼, 부저, 진동 모터 시험 | 송신기 |
| `08_transmitter` | 송신기 완성 코드 | 송신기 |
| `09_receiver` | 수신기 완성 코드 | 수신기 |

Arduino IDE는 폴더 이름과 `.ino` 파일 이름이 같아야 열려요. 이름을 바꾸지 마세요.

## 새 컴퓨터에서 처음 한 번 할 일

이 설정은 GitHub에 올라가지 않아요. 컴퓨터마다 한 번씩 설치해요. 한 번 하면 그 컴퓨터에 계속 남아요.

1. Arduino IDE 2 설치: https://www.arduino.cc/en/software
2. File > Preferences > Additional boards manager URLs에 붙여 넣기:
   `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
3. Boards Manager에서 **esp32 by Espressif Systems** 설치
4. Library Manager에서 **RadioLib** (Jan Gromes), **TinyGPSPlus** (Mikal Hart) 설치
5. Tools > Board > esp32 > **XIAO_ESP32S3** 선택, Tools > Port에서 COM 번호 선택

이 코드는 아래 버전으로 컴파일을 확인했어요. 팀원 모두 같은 버전을 쓰면 "내 컴퓨터에선 되는데" 문제가 줄어요.

| 이름 | 버전 |
|---|---|
| esp32 by Espressif Systems | 3.3.12 |
| RadioLib | 7.8.1 |
| TinyGPSPlus | 1.0.3 |

## 업로드할 때 자주 생기는 일

- **처음 산 보드는 첫 업로드가 실패할 수 있어요.** USB를 빼고, XIAO의 B(BOOT) 버튼을 누른 채 USB를 꽂고, 1초 뒤에 손을 떼요. 새로 생긴 COM 번호를 골라 다시 올려요. 끝나면 R(RESET) 버튼을 한 번 눌러요.
- **포트 번호는 바뀔 수 있어요.** 아래 상태줄에 `[not connected]`가 보이면 보드 선택 ▼에서 지금 있는 COM 번호를 다시 골라요.
- **시리얼 모니터 속도는 115200**이에요.
- LoRa 코드를 올리기 전에는 LoRa 보드에 **860-930M 안테나**를 꼭 끼워요.

## 이 저장소 쓰는 법

- **받기:** 저장소 페이지에서 Code > Download ZIP으로 받아 압축을 풀어요. GitHub Desktop을 쓸 수 있으면 Clone으로 받아요.
- **올리기:** 고친 `.ino` 파일만 그 폴더에 들어가서 Add file > Upload files로 올려요. 무엇을 고쳤는지 한 줄 적어요.
- **같은 파일을 두 사람이 동시에 고치지 않기:** 파일마다 담당을 정해요.
- 저장소는 **Private(비공개)**로 만들고 Settings > Collaborators에서 조원을 초대해요.

## 배선

송신기 브레드보드 배선(구멍 위치, 연결선 30개)은 프로젝트 문서 `브레드보드_배선표.md`와
"송신기 조립 따라하기" 페이지에 있어요.

| XIAO 핀 | 연결 |
|---|---|
| D0 | 취소 버튼 (반대편 다리는 GND) |
| D1 | 330Ω → SS8050 → 부저 |
| D2 | 220Ω → 녹색 LED |
| D3 | 220Ω → 빨강 LED |
| D4 / D5 | GY-521 SDA / SCL |
| D6 | 330Ω → SS8050 → 진동 모터 |
| D7 | GPS TX (GPS RX는 연결 안 함) |
| D8~D10 | LoRa 보드가 사용 (연결 안 함) |
