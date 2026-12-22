// ============================================================
//  galvo_dac_test.ino
//  Arduino Uno -> DC1684A-B (LTC2752) -> QS7 galvo command
//
//  [배선]  Uno 13 -> J1 SCK(4) / Uno 11 -> J1 MOSI(7)
//          Uno 12 -> J1 MISO(5) / Uno 10 -> J1 CS(6) / Uno GND -> J1 GND(3)
//  [점퍼]  MSPAN=1, S2/S1/S0 = 1/0/0  -> 출력 범위 ±2.5 V (하드웨어 고정)
//
//  [사용법] 시리얼 모니터 115200 baud, 줄 끝 "Newline"
//    숫자 입력 (예: 1, -1, 0.5)  -> 그 전압을 OUTA로 출력
//    s                           -> 느린 사인파 스캔 시작 (±SCAN_AMP V, SCAN_HZ Hz)
//    x                           -> 스캔 정지 + 0 V
// ============================================================

#include <SPI.h>

const int   CS_PIN   = 10;

// --- 안전 한계 ---------------------------------------------
const float SPAN_MIN = -2.5;   // 점퍼로 고정한 범위 (S2/S1/S0 = 1/0/0)
const float SPAN_MAX =  2.5;
const float SAFE_MAX =  2.0;   // 코드에서 한 번 더 제한 (갈보 입력 한계 ±5 V보다 충분히 작게)

// --- 스캔 설정 ---------------------------------------------
float SCAN_AMP = 0.2;          // 사인파 진폭 [V]  (처음엔 작게!)
float SCAN_HZ  = 1.0;          // 사인파 주파수 [Hz] (처음엔 느리게!)

// --- LTC2752 명령 (LTC2752/2754/2758 계열 명령표 기준) -------
//  24비트 = [명령 4비트][주소 4비트][데이터 16비트], MSB 먼저
const byte CMD_WRITE_UPDATE_N = 0x7;   // 0111: Write Code to n, Update n
const byte ADDR_DAC_A         = 0x0;   // 0000: DAC A (OUTA)

bool scanning = false;
unsigned long scanStart = 0;

// 전압 -> 16비트 코드 (양극성 범위: 코드 0 = 최솟값, 32768 = 0 V, 65535 = 최댓값)
uint16_t voltsToCode(float v) {
  float frac = (v - SPAN_MIN) / (SPAN_MAX - SPAN_MIN);
  long code = lround(frac * 65536.0);
  if (code < 0) code = 0;
  if (code > 65535) code = 65535;
  return (uint16_t)code;
}

void dacWrite(byte cmd, byte addr, uint16_t code) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(CS_PIN, LOW);
  SPI.transfer((cmd << 4) | (addr & 0x0F));
  SPI.transfer(highByte(code));
  SPI.transfer(lowByte(code));
  digitalWrite(CS_PIN, HIGH);      // CS가 올라갈 때 명령 실행
  SPI.endTransaction();
}

void setVolts(float v) {
  if (v >  SAFE_MAX) v =  SAFE_MAX;
  if (v < -SAFE_MAX) v = -SAFE_MAX;
  dacWrite(CMD_WRITE_UPDATE_N, ADDR_DAC_A, voltsToCode(v));
}

void setup() {
  pinMode(CS_PIN, OUTPUT);
  digitalWrite(CS_PIN, HIGH);
  SPI.begin();
  Serial.begin(115200);

  setVolts(0.0);                   // 시작하자마자 0 V
  Serial.println(F("Ready. OUTA = 0 V"));
  Serial.println(F("숫자 입력 = 전압 설정 (예: 1, -1, 0.5) / s = 스캔 시작 / x = 정지"));
}

void loop() {
  if (Serial.available()) {
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) return;

    if (line == "s") {
      scanning = true;
      scanStart = millis();
      Serial.print(F("Scan ON: ±")); Serial.print(SCAN_AMP); Serial.print(F(" V, "));
      Serial.print(SCAN_HZ); Serial.println(F(" Hz"));
    } else if (line == "x") {
      scanning = false;
      setVolts(0.0);
      Serial.println(F("Scan OFF, OUTA = 0 V"));
    } else {
      scanning = false;
      float v = line.toFloat();
      if (v >  SAFE_MAX) v =  SAFE_MAX;
      if (v < -SAFE_MAX) v = -SAFE_MAX;
      setVolts(v);
      Serial.print(F("OUTA = ")); Serial.print(v, 3); Serial.println(F(" V"));
    }
  }

  if (scanning) {
    float t = (millis() - scanStart) / 1000.0;
    setVolts(SCAN_AMP * sin(2.0 * PI * SCAN_HZ * t));
    delay(2);
  }
}
