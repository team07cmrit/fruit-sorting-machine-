#include <Servo.h>

// --- Conveyor Motor Driver (L298N Channel B) ---
const int in3Pin = 5;
const int in4Pin = 6;
const int enbPin = 7;          // Connect to ENB (Connect L298N GND to Arduino GND)
const int conveyorSpeed = 180; // 0 to 255 PWM speed

// --- IR Obstacle Sensor ---
const int irPin = 2;

// --- Sorter Servo ---
const int servoPin = 9;
Servo sorterServo;

const int POS_CENTER = 90;        // Idle / Neutral (90 deg)
const int SWING_ANGLE = 35;       // 35-degree turn from center
const int POS_ORANGE = POS_CENTER - SWING_ANGLE; // 55 deg (Left)
const int POS_GREEN  = POS_CENTER + SWING_ANGLE; // 125 deg (Right)

// --- Timing Constants (in milliseconds) ---
const int IR_TO_COLOR_DELAY = 250;            // Nudge so fruit aligns with color sensor (0 for instant stop)
const int SETTLE_DELAY      = 300;            // Settle time before reading color
const int POST_SCAN_PAUSE   = 1700;           // Remaining pause after scanning/turning servo
const unsigned long GATE_IDLE_TIMEOUT = 5000; // 5-second idle timeout to reset gate to 90 deg

// --- TCS230 / TCS3200 Color Sensor (Arduino Mega Pins) ---
#define S0 24
#define S1 25
#define S2 26
#define S3 27
#define sensorOut 22

int redFrequency = 0;
int greenFrequency = 0;
int blueFrequency = 0;

int blackRed = 0;
int blackGreen = 0;
int blackBlue = 0;

// Sensitivity & Ratio Thresholds
const float GAIN_MARGIN = 50.0;      // Minimum gain above empty belt baseline
const float ORANGE_RED_RATIO = 1.15; // Orange requires Red gain > 1.15x Green gain

bool beltRunning = false;
bool gateOpen = false;
unsigned long gateOpenedTime = 0;

void startConveyor() {
  digitalWrite(in3Pin, HIGH);
  digitalWrite(in4Pin, LOW);
  analogWrite(enbPin, conveyorSpeed);
  beltRunning = true;
}

void stopConveyor() {
  digitalWrite(in3Pin, LOW);
  digitalWrite(in4Pin, LOW);
  analogWrite(enbPin, 0);
  beltRunning = false;
}

void setup() {
  Serial.begin(9600);
  while (!Serial) {
    ; // Wait for Serial Monitor
  }

  // Motor & IR pins
  pinMode(in3Pin, OUTPUT);
  pinMode(in4Pin, OUTPUT);
  pinMode(enbPin, OUTPUT);
  pinMode(irPin, INPUT);

  // Color sensor pins
  pinMode(S0, OUTPUT);
  pinMode(S1, OUTPUT);
  pinMode(S2, OUTPUT);
  pinMode(S3, OUTPUT);
  pinMode(sensorOut, INPUT);

  // 20% frequency scaling (S0 = HIGH, S1 = LOW)
  digitalWrite(S0, HIGH);
  digitalWrite(S1, LOW);

  // Initialize hardware states
  stopConveyor();
  sorterServo.attach(servoPin);
  sorterServo.write(POS_ORANGE);
  delay(400);
  sorterServo.write(POS_GREEN);
  delay(400);
  sorterServo.write(POS_CENTER);
  gateOpen = false;

  // Step 1: Calibrate on empty belt / black paper
  calibrateBlack();

  // Step 2: Prompt user to start
  Serial.println("=========================================");
  Serial.println("SYSTEM READY");
  Serial.println("Type 'go' to start, or 'stop' to halt.");
  Serial.println("=========================================");
}

void loop() {
  // 1. Check Serial Monitor for 'go' or 'stop' commands
  if (Serial.available() > 0) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();

    if (cmd.equalsIgnoreCase("go")) {
      startConveyor();
      Serial.println("Command received -> Conveyor STARTED");
    } else if (cmd.equalsIgnoreCase("stop")) {
      stopConveyor();
      sorterServo.write(POS_CENTER);
      gateOpen = false;
      Serial.println("Command received -> Conveyor STOPPED");
    }
  }

  // 2. Auto-reset gate to 90 deg if no fruit passes within 5 seconds
  if (beltRunning && gateOpen && (millis() - gateOpenedTime >= GATE_IDLE_TIMEOUT)) {
    sorterServo.write(POS_CENTER);
    gateOpen = false;
    Serial.println("5s idle timeout -> Gate reset to 90 deg.");
  }

  // 3. When belt is running and IR sensor detects a fruit
  if (beltRunning && digitalRead(irPin) == LOW) {
    Serial.println("\nFruit detected at IR -> Aligning with color sensor...");

    if (IR_TO_COLOR_DELAY > 0) {
      delay(IR_TO_COLOR_DELAY);
    }

    stopConveyor();
    Serial.println("Belt stopped (2s window) -> Analyzing color...");
    delay(SETTLE_DELAY);

    int result = classifyBall();

    if (result == 1) {
      Serial.print("Result: ORANGE -> Turning servo to ");
      Serial.print(POS_ORANGE);
      Serial.println(" deg (Left)");
      sorterServo.write(POS_ORANGE);
      gateOpen = true;
    } else if (result == 2) {
      Serial.print("Result: GREEN -> Turning servo to ");
      Serial.print(POS_GREEN);
      Serial.println(" deg (Right)");
      sorterServo.write(POS_GREEN);
      gateOpen = true;
    } else {
      Serial.println("Result: UNKNOWN -> Centering servo to 90 deg");
      sorterServo.write(POS_CENTER);
      gateOpen = false;
    }

    delay(POST_SCAN_PAUSE);

    startConveyor();
    if (gateOpen) {
      gateOpenedTime = millis();
      Serial.println("Belt RESUMED -> Fruit dropping (gate resets in 5s if idle)...");
    } else {
      Serial.println("Belt RESUMED...");
    }

    // Wait until the current fruit clears the IR sensor
    while (digitalRead(irPin) == LOW) {
      delay(20);
    }
  }
}

// Returns: 1 = Orange, 2 = Green, 0 = Unknown/Too Dark
int classifyBall() {
  readColor();

  Serial.print("Raw Pulse (us) -> R: "); Serial.print(redFrequency);
  Serial.print(" | G: "); Serial.print(greenFrequency);
  Serial.print(" | B: "); Serial.println(blueFrequency);

  if (redFrequency == 0 || greenFrequency == 0 || blueFrequency == 0) {
    Serial.println("WARNING: Color sensor timeout/0! Check Pin 22 (OUT) and 5V/GND.");
    return 0;
  }

  // Convert pulse width to frequency-like values (bigger = brighter color)
  float rVal = 100000.0 / redFrequency;
  float gVal = 100000.0 / greenFrequency;
  float bVal = 100000.0 / blueFrequency;

  float rBase = 100000.0 / max(blackRed, 1);
  float gBase = 100000.0 / max(blackGreen, 1);
  float bBase = 100000.0 / max(blackBlue, 1);

  float redGain   = rVal - rBase;
  float greenGain = gVal - gBase;
  float blueGain  = bVal - bBase;

  Serial.print("Color Gain -> R: "); Serial.print(redGain);
  Serial.print(" | G: "); Serial.print(greenGain);
  Serial.print(" | B: "); Serial.println(blueGain);

  if (redGain > GAIN_MARGIN || greenGain > GAIN_MARGIN || blueGain > GAIN_MARGIN) {
    if (redGain > (greenGain * ORANGE_RED_RATIO)) {
      return 1; // Orange
    } else {
      return 2; // Green
    }
  }
  return 0; // Unknown
}

// Averages 5 samples per channel to stabilize readings
void readColor() {
  long rSum = 0, gSum = 0, bSum = 0;
  const int samples = 5;

  for (int i = 0; i < samples; i++) {
    digitalWrite(S2, LOW);
    digitalWrite(S3, LOW);
    rSum += pulseIn(sensorOut, LOW, 50000);

    digitalWrite(S2, HIGH);
    digitalWrite(S3, HIGH);
    gSum += pulseIn(sensorOut, LOW, 50000);

    digitalWrite(S2, LOW);
    digitalWrite(S3, HIGH);
    bSum += pulseIn(sensorOut, LOW, 50000);
  }

  redFrequency = rSum / samples;
  greenFrequency = gSum / samples;
  blueFrequency = bSum / samples;
}

// Initial calibration routine (best run on the empty conveyor belt)
void calibrateBlack() {
  Serial.println("=========================================");
  Serial.println("STEP 1: BASELINE CALIBRATION");
  Serial.println("Make sure the conveyor belt under the sensor is EMPTY.");
  Serial.println("Type 'cal' and press Send to calibrate...");
  Serial.println("=========================================");

  while (true) {
    if (Serial.available() > 0) {
      String input = Serial.readStringUntil('\n');
      input.trim();
      if (input.equalsIgnoreCase("cal")) {
        break;
      }
    }
  }

  Serial.println("Calibrating... Hold steady.");
  delay(500);

  long rTotal = 0, gTotal = 0, bTotal = 0;
  for (int i = 0; i < 20; i++) {
    readColor();
    rTotal += redFrequency;
    gTotal += greenFrequency;
    bTotal += blueFrequency;
    delay(20);
  }

  blackRed = rTotal / 20;
  blackGreen = gTotal / 20;
  blackBlue = bTotal / 20;

  Serial.println("Calibration Complete!");
  Serial.print("Baseline Pulse -> R: "); Serial.print(blackRed);
  Serial.print(" | G: "); Serial.print(blackGreen);
  Serial.print(" | B: "); Serial.println(blackBlue);
  Serial.println();
}
