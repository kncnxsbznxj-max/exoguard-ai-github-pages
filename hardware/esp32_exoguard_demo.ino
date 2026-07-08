#include <Wire.h>
#include "Adafruit_SHT31.h"
#include <BH1750.h>
#include <math.h>

Adafruit_SHT31 sht31 = Adafruit_SHT31();
BH1750 lightMeter;

#define LED_PIN 25
#define BUZZER_PIN 26

// 如果你的蜂鸣器 HIGH 会响，保持 false
// 如果你的蜂鸣器 LOW 会响，改成 true
bool BUZZER_ACTIVE_LOW = false;

// 1 = 豹纹守宫
// 2 = 角蛙
// 3 = 陆龟
// 4 = 鬃狮蜥
int PET_PROFILE = 1;

struct AnimalProfile {
  const char* name;
  float tempLow;
  float tempHigh;
  float humLow;
  float humHigh;
  float lightLow;
  float lightHigh;
};

AnimalProfile profile;

// 基线学习
const int BASELINE_SAMPLES = 10;
int baselineCount = 0;
bool baselineReady = false;

float baselineTemp = 0;
float baselineHum = 0;
float baselineLux = 0;

unsigned long lastReadTime = 0;
const unsigned long READ_INTERVAL = 2000;

void setupPetProfile() {
  if (PET_PROFILE == 1) {
    profile = {"Leopard Gecko", 24.0, 32.0, 35.0, 65.0, 20.0, 600.0};
  } else if (PET_PROFILE == 2) {
    profile = {"Pacman Frog", 24.0, 29.0, 60.0, 85.0, 10.0, 400.0};
  } else if (PET_PROFILE == 3) {
    profile = {"Tortoise", 22.0, 34.0, 40.0, 75.0, 80.0, 900.0};
  } else if (PET_PROFILE == 4) {
    profile = {"Bearded Dragon", 25.0, 38.0, 25.0, 55.0, 150.0, 1200.0};
  }
}

void buzzerOn() {
  digitalWrite(BUZZER_PIN, BUZZER_ACTIVE_LOW ? LOW : HIGH);
}

void buzzerOff() {
  digitalWrite(BUZZER_PIN, BUZZER_ACTIVE_LOW ? HIGH : LOW);
}

void hardwareAlert(String level) {
  if (level == "NORMAL") {
    digitalWrite(LED_PIN, LOW);
    buzzerOff();
  } else if (level == "LOW") {
    digitalWrite(LED_PIN, HIGH);
    buzzerOn();
    delay(80);
    buzzerOff();
  } else if (level == "MEDIUM") {
    digitalWrite(LED_PIN, HIGH);
    buzzerOn();
    delay(150);
    buzzerOff();
    delay(150);
    buzzerOn();
    delay(150);
    buzzerOff();
  } else {
    digitalWrite(LED_PIN, HIGH);
    for (int i = 0; i < 3; i++) {
      buzzerOn();
      delay(180);
      buzzerOff();
      delay(120);
    }
  }
}

void learnBaseline(float temperature, float humidity, float lux) {
  baselineTemp += temperature;
  baselineHum += humidity;
  baselineLux += lux;
  baselineCount++;

  if (baselineCount >= BASELINE_SAMPLES) {
    baselineTemp = baselineTemp / BASELINE_SAMPLES;
    baselineHum = baselineHum / BASELINE_SAMPLES;
    baselineLux = baselineLux / BASELINE_SAMPLES;
    baselineReady = true;
  }

  Serial.print("{");
  Serial.print("\"mode\":\"baseline_learning\",");
  Serial.print("\"animal\":\""); Serial.print(profile.name); Serial.print("\",");
  Serial.print("\"sample\":"); Serial.print(baselineCount); Serial.print(",");
  Serial.print("\"totalSamples\":"); Serial.print(BASELINE_SAMPLES); Serial.print(",");
  Serial.print("\"temp\":"); Serial.print(temperature, 2); Serial.print(",");
  Serial.print("\"hum\":"); Serial.print(humidity, 2); Serial.print(",");
  Serial.print("\"light\":"); Serial.print(lux, 2); Serial.print(",");
  Serial.print("\"baselineReady\":"); Serial.print(baselineReady ? "true" : "false");
  Serial.println("}");
}

void evaluateAndOutput(float temperature, float humidity, float lux) {
  int riskScore = 0;
  String mainCause = "No major risk detected";
  String suggestion = "Keep monitoring the enclosure.";

  if (temperature > profile.tempHigh + 3) {
    riskScore += 40;
    mainCause = "Temperature is severely too high";
    suggestion = "Reduce heat source and improve ventilation immediately.";
  } else if (temperature > profile.tempHigh) {
    riskScore += 25;
    mainCause = "Temperature is slightly too high";
    suggestion = "Improve airflow or reduce heating duration.";
  } else if (temperature < profile.tempLow - 3) {
    riskScore += 40;
    mainCause = "Temperature is severely too low";
    suggestion = "Check heating pad, lamp, or room temperature immediately.";
  } else if (temperature < profile.tempLow) {
    riskScore += 25;
    mainCause = "Temperature is slightly too low";
    suggestion = "Check heating source and enclosure warm zone.";
  }

  if (humidity > profile.humHigh + 15) {
    riskScore += 35;
    mainCause = "Humidity is severely too high";
    suggestion = "Increase ventilation and inspect wet substrate.";
  } else if (humidity > profile.humHigh) {
    riskScore += 20;
    mainCause = "Humidity is too high";
    suggestion = "Improve ventilation and check whether substrate is too wet.";
  } else if (humidity < profile.humLow - 15) {
    riskScore += 35;
    mainCause = "Humidity is severely too low";
    suggestion = "Add suitable water source or humidity hide if appropriate.";
  } else if (humidity < profile.humLow) {
    riskScore += 20;
    mainCause = "Humidity is too low";
    suggestion = "Check water source and humidity control.";
  }

  if (lux > profile.lightHigh) {
    riskScore += 15;
    mainCause = "Light is too strong";
    suggestion = "Reduce direct exposure or add shaded areas.";
  } else if (lux < profile.lightLow) {
    riskScore += 15;
    mainCause = "Light is too low";
    suggestion = "Check lighting schedule or lamp position.";
  }

  if (baselineReady) {
    if (fabs(temperature - baselineTemp) > 4.0) {
      riskScore += 15;
      mainCause = "Temperature changed sharply from individual baseline";
      suggestion = "Check whether heating or ventilation changed suddenly.";
    }

    if (fabs(humidity - baselineHum) > 20.0) {
      riskScore += 15;
      mainCause = "Humidity changed sharply from individual baseline";
      suggestion = "Check misting, water bowl, substrate moisture, or ventilation.";
    }

    if (baselineLux > 5 && fabs(lux - baselineLux) > baselineLux * 0.8) {
      riskScore += 10;
      mainCause = "Light changed sharply from individual baseline";
      suggestion = "Check lamp status, cover, shelter, or room lighting.";
    }
  }

  if (riskScore > 100) riskScore = 100;

  String riskLevel = "NORMAL";
  if (riskScore == 0) {
    riskLevel = "NORMAL";
  } else if (riskScore <= 25) {
    riskLevel = "LOW";
  } else if (riskScore <= 60) {
    riskLevel = "MEDIUM";
  } else {
    riskLevel = "HIGH";
  }

  hardwareAlert(riskLevel);

  Serial.print("{");
  Serial.print("\"mode\":\"risk_report\",");
  Serial.print("\"animal\":\""); Serial.print(profile.name); Serial.print("\",");
  Serial.print("\"temp\":"); Serial.print(temperature, 2); Serial.print(",");
  Serial.print("\"hum\":"); Serial.print(humidity, 2); Serial.print(",");
  Serial.print("\"light\":"); Serial.print(lux, 2); Serial.print(",");
  Serial.print("\"baselineTemp\":"); Serial.print(baselineTemp, 2); Serial.print(",");
  Serial.print("\"baselineHum\":"); Serial.print(baselineHum, 2); Serial.print(",");
  Serial.print("\"baselineLight\":"); Serial.print(baselineLux, 2); Serial.print(",");
  Serial.print("\"riskScore\":"); Serial.print(riskScore); Serial.print(",");
  Serial.print("\"riskLevel\":\""); Serial.print(riskLevel); Serial.print("\",");
  Serial.print("\"mainCause\":\""); Serial.print(mainCause); Serial.print("\",");
  Serial.print("\"suggestion\":\""); Serial.print(suggestion); Serial.print("\",");
  Serial.print("\"led\":"); Serial.print(riskLevel == "NORMAL" ? "false" : "true"); Serial.print(",");
  Serial.print("\"buzzer\":"); Serial.print(riskLevel == "NORMAL" ? "false" : "true");
  Serial.println("}");
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);
  buzzerOff();

  setupPetProfile();

  Wire.begin(21, 22);

  if (!sht31.begin(0x44)) {
    while (1) {
      Serial.println("{\"mode\":\"error\",\"message\":\"SHT31 not found\"}");
      hardwareAlert("HIGH");
      delay(1000);
    }
  }

  if (!lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE, 0x23, &Wire)) {
    while (1) {
      Serial.println("{\"mode\":\"error\",\"message\":\"GY-30 / BH1750 not found\"}");
      hardwareAlert("HIGH");
      delay(1000);
    }
  }

  Serial.println("{\"mode\":\"system\",\"message\":\"ExoGuard AI JSON mode started\"}");
}

void loop() {
  if (millis() - lastReadTime < READ_INTERVAL) {
    return;
  }

  lastReadTime = millis();

  float temperature = sht31.readTemperature();
  float humidity = sht31.readHumidity();
  float lux = lightMeter.readLightLevel();

  if (isnan(temperature) || isnan(humidity) || lux < 0) {
    Serial.println("{\"mode\":\"error\",\"message\":\"Invalid sensor reading\"}");
    hardwareAlert("HIGH");
    return;
  }

  if (!baselineReady) {
    learnBaseline(temperature, humidity, lux);
  } else {
    evaluateAndOutput(temperature, humidity, lux);
  }
}