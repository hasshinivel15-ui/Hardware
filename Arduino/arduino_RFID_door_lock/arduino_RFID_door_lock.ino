#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>

#include "config.h"

MFRC522 rfid(PIN_RFID_SS, PIN_RFID_RST);
Servo doorServo;

bool doorUnlocked = false;
unsigned long unlockStartedAt = 0;

// Authorized UIDs (4-byte examples). Replace with your real card UIDs.
const byte AUTHORIZED_UIDS[][4] = {
  {0xDE, 0xAD, 0xBE, 0xEF},
  {0x12, 0x34, 0x56, 0x78}
};
constexpr uint8_t AUTHORIZED_UID_COUNT = sizeof(AUTHORIZED_UIDS) / sizeof(AUTHORIZED_UIDS[0]);

void setLockedIndicators() {
  digitalWrite(PIN_LED_GREEN, LOW);
  digitalWrite(PIN_LED_RED, HIGH);
}

void setUnlockedIndicators() {
  digitalWrite(PIN_LED_GREEN, HIGH);
  digitalWrite(PIN_LED_RED, LOW);
}

void playSuccessTone() {
  tone(PIN_BUZZER, 1200, 120);
  delay(140);
  tone(PIN_BUZZER, 1700, 140);
  delay(170);
  noTone(PIN_BUZZER);
}

void playErrorTone() {
  tone(PIN_BUZZER, 300, 220);
  delay(260);
  tone(PIN_BUZZER, 220, 260);
  delay(300);
  noTone(PIN_BUZZER);
}

void lockDoor(bool announce = true) {
  doorServo.write(SERVO_LOCK_ANGLE);
  doorUnlocked = false;
  setLockedIndicators();

  if (announce) {
    Serial.println(F("Door LOCKED"));
  }
}

void unlockDoor(const __FlashStringHelper* reason) {
  doorServo.write(SERVO_UNLOCK_ANGLE);
  doorUnlocked = true;
  unlockStartedAt = millis();
  setUnlockedIndicators();
  playSuccessTone();

  Serial.print(F("Door UNLOCKED: "));
  Serial.println(reason);
}

bool isAuthorizedUid(const byte* uid, byte uidSize) {
  if (uidSize != 4) {
    return false;
  }

  for (uint8_t i = 0; i < AUTHORIZED_UID_COUNT; i++) {
    bool match = true;
    for (uint8_t j = 0; j < 4; j++) {
      if (AUTHORIZED_UIDS[i][j] != uid[j]) {
        match = false;
        break;
      }
    }
    if (match) {
      return true;
    }
  }

  return false;
}

void printUid(const byte* uid, byte uidSize) {
  Serial.print(F("UID:"));
  for (byte i = 0; i < uidSize; i++) {
    Serial.print(uid[i] < 0x10 ? F(" 0") : F(" "));
    Serial.print(uid[i], HEX);
  }
  Serial.println();
}

void handleRfid() {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
    return;
  }

  printUid(rfid.uid.uidByte, rfid.uid.size);

  if (isAuthorizedUid(rfid.uid.uidByte, rfid.uid.size)) {
    Serial.println(F("Access GRANTED"));
    unlockDoor(F("Authorized RFID card"));
  } else {
    Serial.println(F("Access DENIED"));
    if (!doorUnlocked) {
      setLockedIndicators();
    }
    playErrorTone();
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}

void handleExitButton() {
  static bool btnPrev = HIGH;
  bool btn = digitalRead(PIN_EXIT_BUTTON);

  if (btn == LOW && btnPrev == HIGH) {
    Serial.println(F("Exit button pressed"));
    unlockDoor(F("Inside exit button"));
  }

  btnPrev = btn;
}

void handleAutoRelock() {
  if (!doorUnlocked) {
    return;
  }

  if (millis() - unlockStartedAt >= UNLOCK_TIME_MS) {
    lockDoor();
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_EXIT_BUTTON, INPUT_PULLUP);

  doorServo.attach(PIN_SERVO);
  lockDoor(false);

  SPI.begin();
  rfid.PCD_Init();

  Serial.println(F("RFID Smart Door Lock Ready"));
  Serial.println(F("Scan card or press inside button to unlock."));
}

void loop() {
  handleExitButton();
  handleRfid();
  handleAutoRelock();
}
