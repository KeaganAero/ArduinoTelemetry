#include <Arduino.h>
#include <Servo.h>
#include <ArduinoJson.h>

Servo actuator;

// ---------------------- Pins ------------------------
const int BUTTON_PIN = 2;
const int SERVO_PIN = 9;
const int LED_PIN = 13;
const int MOTOR_PIN = 5; // PWM DC motor output
const int MOTOR_BUTTON_TOGGLE_PIN = 4;

// ---------------------- Timing ----------------------
unsigned long lastHeartbeat = 0;
unsigned long lastTelemetry = 0;
unsigned long lastDebounceTime = 0;
unsigned long lastMotorDebounceTime = 0;

const unsigned long DEBOUNCE_MS = 30;

// ---------------------- State ----------------------
int actuatorAngle = 90; // Neutral position
bool fault = false;

int lastButtonReading = HIGH;
int stableButtonState = HIGH; // LOW when truly pressed

// Motor toggle
bool motorState = false;           // Current motor ON/OFF
int lastMotorButtonReading = HIGH; // For debounce
int stableMotorButtonState = HIGH; // LOW when truly pressed

// ---------------------------------------------------
// Debounced servo button press detection
// ---------------------------------------------------
bool readButtonPressed()
{
  int reading = digitalRead(BUTTON_PIN);

  if (reading != lastButtonReading)
  {
    lastDebounceTime = millis();
  }

  if ((millis() - lastDebounceTime) > DEBOUNCE_MS)
  {
    if (reading != stableButtonState)
    {
      stableButtonState = reading;
      if (stableButtonState == LOW)
      {
        lastButtonReading = reading;
        return true;
      }
    }
  }

  lastButtonReading = reading;
  return false;
}

// ---------------------------------------------------
// Debounced motor toggle button press detection
// ---------------------------------------------------
bool readMotorButtonPressed()
{
  int reading = digitalRead(MOTOR_BUTTON_TOGGLE_PIN);

  if (reading != lastMotorButtonReading)
  {
    lastMotorDebounceTime = millis();
  }

  if ((millis() - lastMotorDebounceTime) > DEBOUNCE_MS)
  {
    if (reading != stableMotorButtonState)
    {
      stableMotorButtonState = reading;
      if (stableMotorButtonState == LOW)
      {
        lastMotorButtonReading = reading;
        return true;
      }
    }
  }

  lastMotorButtonReading = reading;
  return false;
}

// ---------------------------------------------------
void setup()
{
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(MOTOR_BUTTON_TOGGLE_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  pinMode(MOTOR_PIN, OUTPUT);

  actuator.attach(SERVO_PIN);
  actuator.write(actuatorAngle);

  delay(200);
}

// ---------------------------------------------------
void loop()
{
  unsigned long now = millis();

  // ---------------------------------------------------
  // 1. HEARTBEAT LED (1 Hz)
  // ---------------------------------------------------
  if (now - lastHeartbeat >= 500)
  {
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
    lastHeartbeat = now;
  }

  // ---------------------------------------------------
  // 2. SENSOR ACQUISITION
  // ---------------------------------------------------
  int light = analogRead(A0);
  int temp = analogRead(A1);
  int btnRaw = digitalRead(BUTTON_PIN); // raw for telemetry

  // ---------------------------------------------------
  // 3. FAULT DETECTION
  // ---------------------------------------------------
  if (light > 1015 || light < 10)
  {
    fault = true;
  }
  else
  {
    fault = false;
  }

  // ---------------------------------------------------
  // 4. ACTUATOR CONTROL (servo)
  // ---------------------------------------------------
  if (fault)
  {
    actuatorAngle = 90; // Neutral (failsafe)
  }
  else
  {
    if (readButtonPressed())
    {
      actuatorAngle = 150; // override action
    }
    else if (stableButtonState == HIGH)
    {
      actuatorAngle = map(light, 0, 1023, 0, 180);
    }
  }
  actuator.write(actuatorAngle);

  // ---------------------------------------------------
  // 5. MOTOR CONTROL (toggle button + failsafe)
  // ---------------------------------------------------
  if (fault)
  {
    analogWrite(MOTOR_PIN, 0); // Failsafe
  }
  else
  {
    if (readMotorButtonPressed())
    {
      motorState = !motorState;
    }
    analogWrite(MOTOR_PIN, motorState ? 255 : 0);
  }

  // ---------------------------------------------------
  // 6. TELEMETRY (4 Hz, JSON)
  // ---------------------------------------------------
  if (now - lastTelemetry >= 250)
  {
    StaticJsonDocument<512> doc;

    // Match PMU JSON structure
    doc["id0"] = "PMU";
    doc["timeElapsed"] = now;
    doc["genVoltage"] = 12.45;      // dummy
    doc["batteryVoltage"] = 24.6;   // dummy
    doc["genCurrent"] = 3.2;        // dummy
    doc["shoreCurrent"] = 0.0;      // dummy
    doc["batteryCurrentNet"] = 0.2; // dummy
    doc["statorTemp"] = 45.5;       // dummy
    doc["rectifierTemp"] = 48.2;    // dummy
    doc["systemPower"] = 120.3;     // dummy
    doc["RPM"] = 0;                 // dummy
    doc["statusGen"] = "STANDBY";   // dummy
    doc["statusEng"] = "OFF";       // dummy
    doc["battery1Percentage"] = 98.5;
    doc["b1c0"] = 3.72;
    doc["b1c1"] = 3.73;
    doc["b1c2"] = 3.71;
    doc["runIndex"] = 1;
    doc["engineRunTime_total"] = now / 1000;

    // Real system values
    doc["light"] = light;
    doc["temp"] = temp;
    doc["fault"] = fault;
    doc["actuatorAngle"] = actuatorAngle;
    doc["motorState"] = motorState ? 1 : 0;
    doc["buttonRaw"] = btnRaw;
    doc["buttonDebounced"] = stableButtonState;

    // Output as array (to match your reference)
    Serial.print("[");
    serializeJson(doc, Serial);
    Serial.println("]");

    lastTelemetry = now;
  }
}
