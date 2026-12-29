#include <HTTPClient.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

// Copie "secrets.example.h" para "secrets.h" e preencha suas credenciais e IP local
#include "secrets.h"

const unsigned long SELF_READING_INTERVAL_MS = 10000;

#define STATUS_LED 2

typedef struct struct_telemetry {
  char mac_address[18];
  int weevil_count;
  float battery_level;
  int rssi;
} struct_telemetry;

struct_telemetry incomingTelemetry;
volatile bool hasIncomingData = false;
unsigned long lastSelfReadTime = 0;

void blinkLed(int times, int delayMs) {
  for (int i = 0; i < times; i++) {
    digitalWrite(STATUS_LED, HIGH);
    delay(delayMs);
    digitalWrite(STATUS_LED, LOW);
    delay(delayMs);
  }
}

bool sendToLaravelApi(const struct_telemetry &data) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[HTTP] Wi-Fi desconectado! Tentando reconectar...");
    WiFi.reconnect();
    return false;
  }

  HTTPClient http;
  http.begin(API_URL);
  http.addHeader("Content-Type", "application/json");

  String jsonPayload = "{";
  jsonPayload += "\"mac_address\":\"" + String(data.mac_address) + "\",";
  jsonPayload += "\"weevil_count\":" + String(data.weevil_count) + ",";
  jsonPayload += "\"battery_level\":" + String(data.battery_level, 2) + ",";
  jsonPayload += "\"rssi\":" + String(data.rssi);
  jsonPayload += "}";

  Serial.println("\n[HTTP] Enviando pacote para API Laravel:");
  Serial.println("  Payload: " + jsonPayload);

  int httpCode = http.POST(jsonPayload);

  if (httpCode > 0) {
    Serial.printf("[HTTP] Sucesso! Status Code: %d\n", httpCode);
    String response = http.getString();
    Serial.println("  Resposta do Servidor: " + response);
    blinkLed(2, 80);
    http.end();
    return true;
  } else {
    Serial.printf("[HTTP] Falha na requisição. Erro: %s (%d)\n",
                  http.errorToString(httpCode).c_str(), httpCode);
    http.end();
    return false;
  }
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
void OnDataRecv(const esp_now_recv_info_t *recv_info,
                const uint8_t *incomingData, int len) {
#else
void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len) {
#endif
  if (len == sizeof(incomingTelemetry)) {
    memcpy(&incomingTelemetry, incomingData, sizeof(incomingTelemetry));
    hasIncomingData = true;

    Serial.println("\n[ESP-NOW] Pacote recebido de no_sensor remoto!");
    Serial.printf("  > MAC Remoto: %s\n", incomingTelemetry.mac_address);
    Serial.printf("  > Bicudos: %d | Bateria: %.2f%%\n",
                  incomingTelemetry.weevil_count,
                  incomingTelemetry.battery_level);
  } else {
    Serial.printf("[ESP-NOW] Aviso: Tamanho de pacote divergente. Esperado: "
                  "%u, Recebido: %d\n",
                  sizeof(incomingTelemetry), len);
  }
}

void performSelfReading() {
  struct_telemetry selfData;

  uint8_t baseMac[6];
  esp_wifi_get_mac(WIFI_IF_STA, baseMac);
  snprintf(selfData.mac_address, sizeof(selfData.mac_address),
           "%02X:%02X:%02X:%02X:%02X:%02X", baseMac[0], baseMac[1], baseMac[2],
           baseMac[3], baseMac[4], baseMac[5]);

  selfData.weevil_count = random(0, 8);
  selfData.battery_level = (float)random(950, 1000) / 10.0;
  selfData.rssi = WiFi.RSSI();

  Serial.println("\n==============================================");
  Serial.println("[Gateway] Realizando leitura da armadilha local (10s)...");
  Serial.printf("  > MAC Local: %s\n", selfData.mac_address);
  Serial.printf("  > Bicudos: %d | Bateria: %.2f%%\n", selfData.weevil_count,
                selfData.battery_level);
  Serial.println("==============================================");

  sendToLaravelApi(selfData);
}

void setup() {
  Serial.begin(115200);
  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(STATUS_LED, LOW);

  Serial.println("\n==============================================");
  Serial.println("  ESP32 STANDALONE GATEWAY & SENSOR (TCC)     ");
  Serial.println("==============================================");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("[Wi-Fi] Conectando à rede: ");
  Serial.println(WIFI_SSID);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print(".");
    digitalWrite(STATUS_LED, !digitalRead(STATUS_LED));
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    digitalWrite(STATUS_LED, HIGH);
    Serial.println("\n[Wi-Fi] Conectado com sucesso!");
    Serial.print("  IP Address: ");
    Serial.println(WiFi.localIP());
    Serial.print("  Wi-Fi Channel: ");
    Serial.println(WiFi.channel());
    Serial.print("  Gateway Real MAC: ");
    Serial.println(WiFi.macAddress());
  } else {
    Serial.println("\n[Wi-Fi] Falha ao conectar. Reiniciando...");
    ESP.restart();
  }

  if (esp_now_init() != ESP_OK) {
    Serial.println("[ESP-NOW] Erro crítico ao inicializar protocolo!");
    return;
  }

  esp_now_register_recv_cb(OnDataRecv);
  Serial.println("[Gateway] Escutando no_sensor remoto e lendo sensor local a "
                 "cada 10s...");

  blinkLed(3, 200);
}

void loop() {
  if (hasIncomingData) {
    hasIncomingData = false;
    sendToLaravelApi(incomingTelemetry);
  }

  if (millis() - lastSelfReadTime >= SELF_READING_INTERVAL_MS) {
    lastSelfReadTime = millis();
    performSelfReading();
  }

  delay(50);
}