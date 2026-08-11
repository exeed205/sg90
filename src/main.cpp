#include <Arduino.h>
#include <Servo.h>
#include <TM1637Display.h>

// Encoder pin definitions
const int ENCODER_PIN_A = 2; // interrupt pin 0
const int ENCODER_PIN_B = 3; // interrupt pin 1
const int ENCODER_BUTTON = 4; // button to toggle modes

// Servo pin definitions
const int SERVO_PIN = 9;
const int SERVO_PIN_2 = 10;

// HW-069 4-digit 7-segment display pins
const int TM1637_CLK = 13; // CLK
const int TM1637_DIO = 11; // DIO

Servo servo;
Servo servo2;
TM1637Display display(TM1637_CLK, TM1637_DIO);
volatile int lastEncoded = 0;
volatile int encoderAngle = 90;
volatile int lastEncoderDelta = 1;
volatile bool angleUpdated = false;
volatile bool autoSweep = false;

unsigned long lastButtonMillis = 0;
const unsigned long BUTTON_DEBOUNCE = 50;
int lastButtonState = HIGH;
bool buttonPressed = false;
int sweepDirection = 1;
unsigned long lastSweepMillis = 0;
const unsigned long SWEEP_INTERVAL = 20;

void updateDisplay(int angle) {
  display.showNumberDec(angle, false, 3, 0);
}

// Gray code transition table for rotary encoder
const int8_t ENCODER_TABLE[16] = {
  0, -1, 1, 0,
  1, 0, 0, -1,
  -1, 0, 0, 1,
  0, 1, -1, 0
};

void updateEncoder() {
  if (autoSweep) {
    return;
  }

  int msb = digitalRead(ENCODER_PIN_A);
  int lsb = digitalRead(ENCODER_PIN_B);
  int encoded = (msb << 1) | lsb;
  int sum = (lastEncoded << 2) | encoded;
  int8_t delta = ENCODER_TABLE[sum & 0x0F];

  if (delta != 0) {
    lastEncoderDelta = delta;
    encoderAngle += delta;
    if (encoderAngle < 0) encoderAngle = 0;
    if (encoderAngle > 180) encoderAngle = 180;
    angleUpdated = true;
  }

  lastEncoded = encoded;
}

void toggleMode() {
  autoSweep = !autoSweep;
  if (autoSweep) {
    Serial.println("Auto sweep mode ON");
    if (encoderAngle <= 0) {
      sweepDirection = 1;
    } else if (encoderAngle >= 180) {
      sweepDirection = -1;
    } else {
      sweepDirection = (lastEncoderDelta >= 0) ? 1 : -1;
      if (sweepDirection == 0) sweepDirection = 1;
    }
    lastSweepMillis = millis();
  } else {
    Serial.println("Manual mode ON");
  }
  updateDisplay(encoderAngle);
}

void setup() {
  Serial.begin(9600);
  pinMode(ENCODER_PIN_A, INPUT_PULLUP);
  pinMode(ENCODER_PIN_B, INPUT_PULLUP);
  pinMode(ENCODER_BUTTON, INPUT_PULLUP);

  servo.attach(SERVO_PIN);
  servo2.attach(SERVO_PIN_2);
  servo.write(encoderAngle);
  servo2.write(encoderAngle);

  display.setBrightness(0x0f);
  updateDisplay(encoderAngle);

  lastEncoded = (digitalRead(ENCODER_PIN_A) << 1) | digitalRead(ENCODER_PIN_B);

  attachInterrupt(digitalPinToInterrupt(ENCODER_PIN_A), updateEncoder, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENCODER_PIN_B), updateEncoder, CHANGE);

  Serial.println("SG90 Servo + Rotary Encoder Ready");
  Serial.print("Initial angle: ");
  Serial.println(encoderAngle);
}

void loop() {
  int buttonState = digitalRead(ENCODER_BUTTON);
  if (buttonState != lastButtonState) {
    lastButtonMillis = millis();
    lastButtonState = buttonState;
  }

  if (millis() - lastButtonMillis > BUTTON_DEBOUNCE) {
    if (buttonState == LOW && !buttonPressed) {
      buttonPressed = true;
      toggleMode();
    } else if (buttonState == HIGH) {
      buttonPressed = false;
    }
  }

  if (autoSweep) {
    if (millis() - lastSweepMillis >= SWEEP_INTERVAL) {
      lastSweepMillis = millis();
      encoderAngle += sweepDirection;
      if (encoderAngle >= 180) {
        encoderAngle = 180;
        sweepDirection = -1;
      } else if (encoderAngle <= 0) {
        encoderAngle = 0;
        sweepDirection = 1;
      }
      servo.write(encoderAngle);
      servo2.write(encoderAngle);
      updateDisplay(encoderAngle);
      Serial.print("Auto angle: ");
      Serial.println(encoderAngle);
    }
    return;
  }

  if (angleUpdated) {
    noInterrupts();
    int angle = encoderAngle;
    angleUpdated = false;
    interrupts();

    servo.write(angle);
    servo2.write(angle);
    Serial.print("Servo angle: ");
    Serial.println(angle);
    updateDisplay(angle);
  }
}
