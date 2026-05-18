#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <Servo.h>
#include <DHT.h>

//====================================================
//                     LCD SETUP
//====================================================
LiquidCrystal_I2C lcd(0x27, 16, 2);

//====================================================
//                  SERVO MOTORS
//====================================================
Servo doorServo;
Servo garageServo;

//====================================================
//                     BUZZERS
//====================================================
int buzzerPass = 7;
int buzzerAlarm = 11;

//====================================================
//                 PASSWORD SYSTEM
//====================================================
String pass = "";
String correctPass = "111";

int wrongCount = 0;
int cursorPos = 5;

bool doorOpen = false;
bool wrongWait = false;

unsigned long previousMillis = 0;
unsigned long buzzerTimer = 0;
unsigned long servoTimer = 0;

//====================================================
//                     KEYPAD
//====================================================
const byte ROWS = 2;
const byte COLS = 1;

char keys[ROWS][COLS] = {
  {'1'},
  {'2'}
};

byte rowPins[ROWS] = {2, 3};
byte colPins[COLS] = {4};

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

//====================================================
//                GARAGE IR SENSOR
//====================================================
int IR = 6;
bool garageOpened = false;

//====================================================
//            TEMPERATURE + FAN SYSTEM
//====================================================
#define DHTPIN A0
DHT dht(DHTPIN, DHT11);

int fanPin = 5;

//====================================================
//                  LIGHT SYSTEM
//====================================================
int lightLed = 9;

//====================================================
//                 FLAME DETECTION
//====================================================
#define flamePin A3
#define alarmLed 12

bool flameActive = false;
unsigned long flameTimer = 0;

//====================================================
//               BLUETOOTH CONTROL
//====================================================
char com;

//====================================================
//                      SETUP
//====================================================
void setup() {

  Serial.begin(9600);

  // LCD Initialization
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("ENTER PASSWORD:");

  // Servo Initialization
  doorServo.attach(8);
  garageServo.attach(10);

  doorServo.write(0);
  garageServo.write(0);

  // Buzzer Pins
  pinMode(buzzerPass, OUTPUT);
  pinMode(buzzerAlarm, OUTPUT);

  // IR Sensor
  pinMode(IR, INPUT);

  // DHT + Fan
  dht.begin();
  pinMode(fanPin, OUTPUT);

  // Light Sensor
  pinMode(A2, INPUT);
  pinMode(lightLed, OUTPUT);

  // Flame Sensor
  pinMode(flamePin, INPUT);
  pinMode(alarmLed, OUTPUT);
}

//====================================================
//                       LOOP
//====================================================
void loop() {

  handlePassword();
  handleTemperature();
  handleGarageIR();
  light();
  flame();
  bluetooth();
}

//====================================================
//                PASSWORD FUNCTION
//====================================================
void handlePassword() {

  unsigned long currentMillis = millis();

  // Waiting after wrong password attempts
  if (wrongWait) {

    if (currentMillis - previousMillis >= 5000) {
      wrongWait = false;

      digitalWrite(buzzerPass, LOW);

      lcd.clear();
      lcd.print("ENTER PASSWORD:");
    }

    return;
  }

  // Read keypad input
  char key = keypad.getKey();

  if (key) {

    pass += key;

    digitalWrite(buzzerPass, HIGH);
    buzzerTimer = currentMillis;

    lcd.setCursor(cursorPos++, 1);
    lcd.print("*");
  }

  // Turn off keypad buzzer after short delay
  if (currentMillis - buzzerTimer >= 80) {
    digitalWrite(buzzerPass, LOW);
  }

  // Check password
  if (pass.length() == 3) {

    if (pass == correctPass) {

      lcd.clear();
      lcd.print("OPEN");

      doorServo.write(105);

      doorOpen = true;
      servoTimer = currentMillis;
      wrongCount = 0;
    }
    else {

      wrongCount++;

      lcd.clear();
      lcd.print("WRONG");

      // Lock system after 3 wrong attempts
      if (wrongCount >= 3) {

        lcd.clear();
        lcd.print("WAIT 5 SEC");

        digitalWrite(buzzerPass, HIGH);

        wrongWait = true;
        previousMillis = currentMillis;

        wrongCount = 0;
      }
    }

    pass = "";
    cursorPos = 5;
  }

  // Auto close door after 2 seconds
  if (doorOpen && currentMillis - servoTimer >= 2000) {

    doorServo.write(0);

    doorOpen = false;

    lcd.clear();
    lcd.print("ENTER PASSWORD:");
  }
}

//====================================================
//            TEMPERATURE CONTROL FUNCTION
//====================================================
void handleTemperature() {

  float temp = dht.readTemperature();

  if (isnan(temp)) return;

  // Turn fan on if temperature is high
  if (temp > 26) {

    int speed = map(temp, 26, 28, 40, 255);
    analogWrite(fanPin, speed);
  }
  else {

    analogWrite(fanPin, 0);
  }
}

//====================================================
//               GARAGE SYSTEM FUNCTION
//====================================================
void handleGarageIR() {

  static unsigned long garageTimer = 0;
  static bool garageMoving = false;

  unsigned long currentMillis = millis();

  int IRstate = digitalRead(IR);

  // Open garage door when object detected
  if (IRstate == LOW && !garageOpened && !garageMoving) {

    garageServo.write(90);

    garageTimer = currentMillis;

    garageMoving = true;
    garageOpened = true;
  }

  // Close garage door after 3 seconds
  if (garageMoving && currentMillis - garageTimer >= 3000) {

    garageServo.write(0);
    garageMoving = false;
  }

  if (IRstate == HIGH) {
    garageOpened = false;
  }
}

//====================================================
//                 LIGHT SYSTEM FUNCTION
//====================================================
void light() {

  int readlight = digitalRead(A2);

  if (readlight == 1) {
    digitalWrite(lightLed, HIGH);
  }
  else {
    digitalWrite(lightLed, LOW);
  }
}

//====================================================
//              FLAME DETECTION FUNCTION
//====================================================
void flame() {

  unsigned long currentMillis = millis();

  int readfire = digitalRead(flamePin);

  // Fire detected
  if (readfire == LOW) {

    digitalWrite(alarmLed, HIGH);
    digitalWrite(buzzerAlarm, HIGH);

    flameActive = true;
    flameTimer = currentMillis;

    Serial.println("Flame detected!");
  }

  // Stop buzzer after 900 ms
  if (flameActive && currentMillis - flameTimer >= 900) {

    digitalWrite(buzzerAlarm, LOW);
    flameActive = false;
  }

  // Turn LED off when no flame detected
  if (readfire == HIGH) {
    digitalWrite(alarmLed, LOW);
  }
}

//====================================================
//             BLUETOOTH CONTROL FUNCTION
//====================================================
void bluetooth() {

  if (Serial.available()) {
    com = Serial.read();
  }

  // Door Control
  if (com == 'a') {
    doorServo.write(90);
  }

  if (com == 'A') {
    doorServo.write(0);
  }

  // Garage Control
  if (com == 'm') {
    garageServo.write(90);
  }

  if (com == 'M') {
    garageServo.write(0);
  }

  com = '0';
}