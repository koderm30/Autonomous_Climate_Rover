#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <Servo.h>

// ── OLED ────────────────────────────────────────────
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ── DHT22 ───────────────────────────────────────────
#define DHTPIN 8
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// ── MQ-135 ──────────────────────────────────────────
#define MQ135_PIN A0

// ── Ultrasonic ──────────────────────────────────────
#define TRIG_PIN 12
#define ECHO_PIN 13

// ── Servo ───────────────────────────────────────────
#define SERVO_PIN 9
Servo scanServo;

// ── L298 Motor Driver ───────────────────────────────
#define IN1 2
#define IN2 3
#define IN3 4
#define IN4 5
#define ENA 10
#define ENB 11

#define DRIVE_SPEED    200
#define TURN_SPEED     160
#define SAFE_DISTANCE   25
#define CLEAR_DISTANCE  30

// ── Display timing ──────────────────────────────────
unsigned long lastDisplay = 0;
const int DISPLAY_INTERVAL = 500;
String carStatus = "Starting";
long lastDistanceShown = 0;

// ── State machine ────────────────────────────────────
enum CarState {
  DRIVE,
  AVOID_STOP,
  AVOID_REVERSE,
  SCAN_LEFT, SCAN_LEFT_WAIT,
  SCAN_FRONT, SCAN_FRONT_WAIT,
  SCAN_RIGHT, SCAN_RIGHT_WAIT,
  SCAN_CENTER,
  DECIDE,
  TURN_LEFT,
  TURN_RIGHT,
  RECHECK_REVERSE
};

CarState state = DRIVE;
unsigned long stateStart = 0;

long distLeft = 0, distFront = 0, distRight = 0;

// ════════════════════════════════════════════════════
//  MOTOR FUNCTIONS (L298)
// ════════════════════════════════════════════════════

void motorStop() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
  analogWrite(ENA, 0);    analogWrite(ENB, 0);
}

void motorForward(int speed) {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
  analogWrite(ENA, speed);
  analogWrite(ENB, speed);
}

void motorReverse(int speed) {
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH);
  analogWrite(ENA, speed);
  analogWrite(ENB, speed);
}

void motorLeft(int speed) {
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
  analogWrite(ENA, speed);
  analogWrite(ENB, speed);
}

void motorRight(int speed) {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH);
  analogWrite(ENA, speed);
  analogWrite(ENB, speed);
}

// ════════════════════════════════════════════════════
//  ULTRASONIC
// ════════════════════════════════════════════════════

long getDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) return 999;
  return duration * 0.034 / 2;
}

// ════════════════════════════════════════════════════
//  OLED
// ════════════════════════════════════════════════════
void updateDisplay(long distance) {
  float temp = dht.readTemperature();
  float hum  = dht.readHumidity();
  int   raw  = constrain(analogRead(MQ135_PIN), 0, 1023);
  int   aqi  = constrain(map(raw, 0, 1023, 0, 500), 0, 499);

  const char* airLabel;
  if      (aqi < 50)  airLabel = "Good";
  else if (aqi < 100) airLabel = "Moderate";
  else if (aqi < 200) airLabel = "Unhealthy";
  else                airLabel = "Hazardous";

  display.clearDisplay();

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("CAR: ");
  display.print(carStatus);
  display.drawLine(0, 10, 128, 10, SSD1306_WHITE);

  display.setCursor(0, 13);
  display.print("Dist: ");
  if (distance == 999) display.println("Clear");
  else { display.print(distance); display.println(" cm"); }

  display.setCursor(0, 23);
  if (!isnan(temp)) {
    display.print("Temp: ");
    display.print(temp, 1);
    display.println(" C");
  } else display.println("Temp: --");

  display.setCursor(0, 33);
  if (!isnan(hum)) {
    display.print("Hum:  ");
    display.print(hum, 1);
    display.println(" %");
  } else display.println("Hum:  --");

  display.setCursor(0, 43);
  display.print("Air:  ");
  display.println(airLabel);

  uint16_t barWidth = constrain(map(aqi, 0, 500, 0, 126), 0, 126);
  display.drawRect(0, 57, 128, 6, SSD1306_WHITE);
  display.fillRect(0, 57, barWidth, 6, SSD1306_WHITE);

  display.display();
}

// ════════════════════════════════════════════════════
//  SETUP
// ════════════════════════════════════════════════════

void setup() {
  delay(500);
  Serial.begin(9600);
  Wire.begin();
  dht.begin();

  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(ENA, OUTPUT); pinMode(ENB, OUTPUT);
  motorStop();

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  scanServo.attach(SERVO_PIN);
  scanServo.write(90);
  delay(500);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED not found!");
    while (true);
  }
  display.setTextColor(SSD1306_WHITE);
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(16, 18);
  display.println("Autonomous Car");
  display.setCursor(24, 32);
  display.println("Non-Blocking v2");
  display.display();
  delay(2000);

  stateStart = millis();
}

// ════════════════════════════════════════════════════
//  STATE MACHINE — runs the car's brain
// ════════════════════════════════════════════════════

void runStateMachine(unsigned long now) {
  switch (state) {

    case DRIVE: {
      long d = getDistance();
      lastDistanceShown = d;
      if (d > SAFE_DISTANCE) {
        motorForward(DRIVE_SPEED);
        carStatus = "Forward";
      } else {
        motorStop();
        carStatus = "Stopped";
        state = AVOID_STOP;
        stateStart = now;
      }
      break;
    }

    case AVOID_STOP:
      if (now - stateStart > 200) {
        motorReverse(TURN_SPEED);
        carStatus = "Reverse";
        state = AVOID_REVERSE;
        stateStart = now;
      }
      break;

    case AVOID_REVERSE:
      if (now - stateStart > 350) {
        motorStop();
        carStatus = "Scanning";
        state = SCAN_LEFT;
        stateStart = now;
      }
      break;

    case SCAN_LEFT:
      scanServo.write(160);
      state = SCAN_LEFT_WAIT;
      stateStart = now;
      break;

    case SCAN_LEFT_WAIT:
      if (now - stateStart > 400) {
        distLeft = getDistance();
        state = SCAN_FRONT;
      }
      break;

    case SCAN_FRONT:
      scanServo.write(90);
      state = SCAN_FRONT_WAIT;
      stateStart = now;
      break;

    case SCAN_FRONT_WAIT:
      if (now - stateStart > 400) {
        distFront = getDistance();
        state = SCAN_RIGHT;
      }
      break;

    case SCAN_RIGHT:
      scanServo.write(20);
      state = SCAN_RIGHT_WAIT;
      stateStart = now;
      break;

    case SCAN_RIGHT_WAIT:
      if (now - stateStart > 400) {
        distRight = getDistance();
        state = SCAN_CENTER;
      }
      break;

    case SCAN_CENTER:
      scanServo.write(90);
      state = DECIDE;
      stateStart = now;
      break;

    case DECIDE:
      if (now - stateStart > 200) {
        int best;
        if (distFront >= distLeft && distFront >= distRight) best = 1;
        else if (distLeft >= distRight) best = 0;
        else best = 2;

        if (best == 1) {
          long frontCheck = getDistance();
          if (frontCheck > CLEAR_DISTANCE) {
            state = DRIVE;
          } else {
            motorReverse(TURN_SPEED);
            carStatus = "Reverse";
            state = RECHECK_REVERSE;
            stateStart = now;
          }
        } else if (best == 0) {
          motorRight(TURN_SPEED);
          carStatus = "Left";
          state = TURN_LEFT;
          stateStart = now;
        } else {
          motorLeft(TURN_SPEED);
          carStatus = "Right";
          state = TURN_RIGHT;
          stateStart = now;
        }
      }
      break;

    case TURN_LEFT:
      if (now - stateStart > 400) {
        motorStop();
        state = DRIVE;
      }
      break;

    case TURN_RIGHT:
      if (now - stateStart > 400) {
        motorStop();
        state = DRIVE;
      }
      break;

    case RECHECK_REVERSE:
      if (now - stateStart > 500) {
        motorStop();
        state = DRIVE;
      }
      break;
  }
}

// ════════════════════════════════════════════════════
//  MAIN LOOP
// ════════════════════════════════════════════════════

void loop() {
  unsigned long now = millis();

  runStateMachine(now);

  if (now - lastDisplay > DISPLAY_INTERVAL) {
    updateDisplay(lastDistanceShown);
    lastDisplay = now;
  }
}