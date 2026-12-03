#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>
#include <string.h>

const byte BUZZER_PIN = 5;
const byte SERVO_PIN = 6;
const byte TRIG_PIN = 7;
const byte ECHO_PIN = 8;

const byte LOCK_ANGLE = 0;
const byte UNLOCK_ANGLE = 90;
const byte ITEM_DISTANCE_CM = 14;
const byte CARD_UID[] = {0x67, 0x32, 0x6A, 0xE7};

LiquidCrystal_I2C lcd(0x27, 16, 2);
MFRC522 rfid(10, 9);  // SS = D10, RST = D9
Servo lockServo;

bool locked = true;
bool showingUnregistered = false;
unsigned long unregisteredAt = 0;
unsigned long lastMeasure = 0;

// LCD 첫째 줄에 잠금 상태 표시
void showLock() {
  lcd.setCursor(0, 0);
  lcd.print(locked ? F("LOCKED          ") : F("UNLOCKED        "));
}

// LCD 둘째 줄에 물건 유무 표시
void showItem(bool hasItem) {
  lcd.setCursor(0, 1);
  lcd.print(hasItem ? F("Item: YES       ") : F("Item: NO        "));
}

void updateItem() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long echoTime = pulseIn(ECHO_PIN, HIGH, 5000);

  // 응답이 없으면 LCD의 이전 표시를 유지
  if (echoTime == 0) return;

  // 초음파 왕복 시간은 1cm당 약 58마이크로초
  showItem(echoTime < ITEM_DISTANCE_CM * 58UL);
}

void checkCard() {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
    return;
  }

  bool allowed = rfid.uid.size == sizeof(CARD_UID) &&
                 memcmp(rfid.uid.uidByte, CARD_UID, sizeof(CARD_UID)) == 0;

  rfid.PICC_HaltA();

  if (allowed) {
    showingUnregistered = false;
    locked = !locked;
    lockServo.write(locked ? LOCK_ANGLE : UNLOCK_ANGLE);
    showLock();
    tone(BUZZER_PIN, 2000, 100);
  } else {
    lcd.setCursor(0, 0);
    lcd.print(F("UNREGISTERED    "));
    tone(BUZZER_PIN, 400, 300);

    showingUnregistered = true;
    unregisteredAt = millis();
  }
}

void setup() {
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  lcd.init();
  lcd.backlight();

  lockServo.attach(SERVO_PIN);
  lockServo.write(LOCK_ANGLE);

  SPI.begin();
  rfid.PCD_Init();
  delay(10);

  byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  if (version == 0x00 || version == 0xFF) {
    lcd.setCursor(0, 0);
    lcd.print(F("RFID LINK ERROR "));
    lcd.setCursor(0, 1);
    lcd.print(F("Check SPI / 3.3V"));
    tone(BUZZER_PIN, 400, 1000);
    while (true) { }
  }

  showLock();
  showItem(false);
  updateItem();
  lastMeasure = millis();
}

void loop() {
  checkCard();
  unsigned long now = millis();

  // 미등록 카드 안내를 2초간 표시한 뒤 잠금 상태로 복귀
  if (showingUnregistered && now - unregisteredAt >= 2000) {
    showingUnregistered = false;
    showLock();
  }

  // 1초마다 물건 유무 확인
  if (now - lastMeasure >= 1000) {
    lastMeasure = now;
    updateItem();
  }
}
