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
const byte ITEM_DISTANCE_CM = 11;

const byte CARD_UID[] = {0x67, 0x32, 0x6A, 0xE7};

LiquidCrystal_I2C lcd(0x27, 16, 2);
MFRC522 rfid(10, 9);  // SDA(SS), RST
Servo lockServo;

bool locked = true;
unsigned long lastMeasure = 0;

// 첫째 줄: 잠금 상태 표시
void showLock() {
  lcd.setCursor(0, 0);
  lcd.print(locked ? F("LOCKED          ")
                   : F("UNLOCKED        "));
}

// 둘째 줄: 물건 유무 표시
void updateItem() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long echoTime = pulseIn(ECHO_PIN, HIGH, 5000);

  lcd.setCursor(0, 1);

  if (echoTime == 0) {
    lcd.print(F("Item: UNKNOWN   "));
  } else if (echoTime < ITEM_DISTANCE_CM * 58UL) {
    lcd.print(F("Item: YES       "));
  } else {
    lcd.print(F("Item: NO        "));
  }
}

// RFID 카드 확인
void checkCard() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial()) return;

  bool allowed =
      rfid.uid.size == sizeof(CARD_UID) &&
      memcmp(rfid.uid.uidByte, CARD_UID, sizeof(CARD_UID)) == 0;

  rfid.PICC_HaltA();

  if (allowed) {
    locked = !locked;
    lockServo.write(locked ? LOCK_ANGLE : UNLOCK_ANGLE);
    showLock();
    tone(BUZZER_PIN, 2000, 100);
  } else {
    // 미등록 카드는 부저음으로 알림
    tone(BUZZER_PIN, 400, 300);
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

  // RFID 연결 오류 확인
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
  updateItem();
  lastMeasure = millis();
}

void loop() {
  checkCard();

  if (millis() - lastMeasure >= 1000) {
    lastMeasure = millis();
    updateItem();
  }
}
