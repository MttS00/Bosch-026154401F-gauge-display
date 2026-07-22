#include <SD.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>

// OLED settings
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 128
#define OLED_ADDR 0x3C

Adafruit_SH1107 display = Adafruit_SH1107(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire);

// Simulation of analog signals
const int analogPressurePin = A0; // Analog input for pressure
const int analogTempPin = A1; // Analog input for temperature
const int pinWarningLightRelay  = 7;  // simulates the oil pressure sensor (dashboard warning light)
const int pinAlarm = 8;
const int pinCS = 10;

// PWM outputs for gauges
const int pinPWMPressure = 5;
const int pinPWMTemperature = 6;

const float VCC = 5.0;

unsigned long lastLogTime = 0;
const unsigned long logInterval = 5000;
unsigned long startMillis = 0;

bool alarmState = false;
unsigned long lastAlarmTime = 0;
bool messageVisible = false;
const float pressureThreshold = 1.5; // bar (turns on the warning light below 1.5 bar)

bool relayBlinkState = false;
unsigned long lastRelayBlinkTime = 0;
const unsigned long relayBlinkInterval = 1000; // ms, blink rate of the oil warning light during alarm

// Table of values (voltage in Volts, pressure in bar)
const int nPoints = 16;
float voltageTable[nPoints] = {0.16, 0.24, 0.31, 0.39, 0.65, 1.06, 1.73, 2.65, 3.16, 3.39, 3.63, 3.75, 4.06, 4.37, 4.69, 4.71};
float pressureTable[nPoints] = {0.1, 0.2, 0.3, 0.4, 0.9, 1.7, 3.0, 5.3, 6.6, 7.3, 7.8, 8.1, 8.9, 9.7, 10.5, 10.6};

// Table of values (voltage in Volts, temperature in °C)
const int nTempPoints = 16;
float tempTable[nTempPoints] = {
  140, 120, 110, 100, 80, 60, 40, 20, 10, 5, 0, -10, -20, -30, -39, -40
};
float voltageTempTable[nTempPoints] = {
  0.16, 0.24, 0.31, 0.39, 0.65, 1.06, 1.73, 2.65, 3.16, 3.39, 3.63, 3.75, 4.06, 4.37, 4.69, 4.71
};

File logFile;

void setup() {
  Serial.begin(9600);
  startMillis = millis();

  pinMode(pinAlarm, OUTPUT);
  digitalWrite(pinAlarm, LOW);

  pinMode(pinWarningLightRelay, OUTPUT);
  digitalWrite(pinWarningLightRelay, HIGH); // relay open (warning light off)

  pinMode(pinPWMPressure, OUTPUT);
  pinMode(pinPWMTemperature, OUTPUT);

  if (!display.begin(OLED_ADDR, true)) {
    Serial.println(F("OLED SH1107 display not found!"));
    while (true);
  }

  display.clearDisplay();
  display.setRotation(0); // try 0–3 to rotate
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);

  if (!SD.begin(pinCS)) {
    display.println("SD error!");
    display.display();
  } 
  else {
    display.println("SD initialized");
    display.display();
    if (SD.exists("log.txt") == false) {
      logFile = SD.open("log.txt", FILE_WRITE);
      if (logFile) {
        logFile.println("Time(ms),Pressure(bar),Temperature(C)");
        logFile.close();
      }
    }
  }

  display.println("Initialization OK");
  display.display();
  delay(1500);
}

void loop() {
  unsigned long elapsed = millis() - startMillis;
  
  float rawPressure = analogRead(analogPressurePin);
  float voltPressure = rawPressure * VCC / 1023.0;
  float pressureBar = readPressureFromVoltage(voltPressure);

  int rawTemp = analogRead(analogTempPin);
  float voltTemp = rawTemp * VCC / 1023.0;
  float temperatureC = readTempFromVoltage(voltTemp);

  // Alarm handling
  bool alarm = (temperatureC > 125.0);
  digitalWrite(pinAlarm, alarm ? HIGH : LOW);
  
  if (alarm && !alarmState) {
    logFile = SD.open("log.txt", FILE_WRITE);
    if (logFile) {
      logFile.print(millis());
      logFile.println(",!!! ALARM TRIGGERED !!!");
      logFile.close();
    }
    alarmState = true;
    lastAlarmTime = millis();
  }
  
  if (!alarm && alarmState) {
    alarmState = false;
    logFile = SD.open("log.txt", FILE_WRITE);
    if (logFile) {
      logFile.print(millis());
      logFile.println(",Alarm cleared");
      logFile.close();
    }
  }

  // --- PWM for analog gauges ---
  analogWrite(pinPWMPressure, barToPWM(pressureBar));
  analogWrite(pinPWMTemperature, tempToPWM(temperatureC));

  // Print to serial
  Serial.print("Pressure: ");
  Serial.print(pressureBar);
  Serial.print(" bar | Temp: ");
  Serial.print(temperatureC);
  Serial.println(" °C");

  // --- Save to SD ---
  if (millis() - lastLogTime > logInterval) {
    lastLogTime = millis();

    logFile = SD.open("log.txt", FILE_WRITE);
    if (logFile) {
      logFile.print(millis() - startMillis);
      logFile.print(",");
      logFile.print(pressureBar, 2);
      logFile.print(",");
      logFile.println(temperatureC, 1);
      logFile.close();
    }
    else {
      Serial.println("Error writing to SD");
    }
  }

  // --- Handling of the oil pressure sensor simulation ---
  if (alarmState) {
    // During the alarm, blink the oil warning light by opening/closing the relay every 1 second
    if (millis() - lastRelayBlinkTime > relayBlinkInterval) {
      relayBlinkState = !relayBlinkState;
      lastRelayBlinkTime = millis();
    }
    digitalWrite(pinWarningLightRelay, relayBlinkState ? HIGH : LOW);
  } else {
    if (pressureBar < pressureThreshold) {
      digitalWrite(pinWarningLightRelay, LOW);  // Open circuit → light off
    } else {
      digitalWrite(pinWarningLightRelay, HIGH); // Closed to ground →  light on
    }
  }

  // --- Show on display ---
  display.clearDisplay();
  
  if (alarmState) {
    if (millis() - lastAlarmTime > 500) {
      messageVisible = !messageVisible;
      lastAlarmTime = millis();
    }
  
    if (messageVisible) {
      display.setTextSize(2);
      display.setCursor(0, 0);
      display.print("ALARM!!!");
      
      display.setTextSize(5);
      display.setCursor(0, 60);
      display.print(temperatureC, 0);
      display.print("C");
    }
  } else {
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Bosch 026154401F");

    display.setTextSize(3);
    display.setCursor(0, 20);
    display.print(pressureBar, 1);
    display.print(" bar");

    display.setTextSize(5);
    display.setCursor(0, 60);
    display.print(temperatureC, 0);
    if(temperatureC <= 99 && temperatureC >= -10 )
      display.print(" C");
    else
    display.print("C");
  }
  
  display.display();

  delay(1000);
}

// Maps pressure (0–7 bar) → PWM (0–255)
int barToPWM(float bar) {
  bar = constrain(bar, 0.0, 7.0);
  return map(bar * 10, 0, 70, 0, 255);
}

// Maps temperature (50–150 °C) → PWM (0–255)
int tempToPWM(float temp) {
  temp = constrain(temp, 50.0, 150.0);
  return map(temp * 10, 500, 1500, 0, 255);
}

float readPressureFromVoltage(float voltage) {
  if (voltage <= voltageTable[0]) return pressureTable[0];
  if (voltage >= voltageTable[nPoints - 1]) return pressureTable[nPoints - 1];

  for (int i = 0; i < nPoints - 1; i++) {
    if (voltage >= voltageTable[i] && voltage <= voltageTable[i + 1]) {
      float v1 = voltageTable[i];
      float v2 = voltageTable[i + 1];
      float p1 = pressureTable[i];
      float p2 = pressureTable[i + 1];
      float pressure = p1 + (voltage - v1) * (p2 - p1) / (v2 - v1);
      return pressure;
    }
  }
  return 0;
}

float readTempFromVoltage(float voltage) {
  if (voltage <= voltageTempTable[0]) return tempTable[0];
  if (voltage >= voltageTempTable[nTempPoints - 1]) return tempTable[nTempPoints - 1];

  for (int i = 0; i < nTempPoints - 1; i++) {
    if (voltage >= voltageTempTable[i] && voltage <= voltageTempTable[i + 1]) {
      float v1 = voltageTempTable[i];
      float v2 = voltageTempTable[i + 1];
      float t1 = tempTable[i];
      float t2 = tempTable[i + 1];
      float temp = t1 + (voltage - v1) * (t2 - t1) / (v2 - v1);
      return temp;
    }
  }
  return 0;
}
