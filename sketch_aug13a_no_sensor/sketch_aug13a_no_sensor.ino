#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

uint8_t broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

#define WIFI_CHANNEL 6

typedef struct struct_telemetry {
  char mac_address[18];
  int weevil_count;
  float battery_level;
  int rssi;
} struct_telemetry;

struct_telemetry sensorPayload;

esp_now_peer_info_t peerInfo;

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
void OnDataSent(const esp_now_send_info_t *info, esp_now_send_status_t status) {
#else
void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
#endif
  Serial.print("[ESP-NOW] Delivery Status: ");
  if (status == ESP_NOW_SEND_SUCCESS) {
    Serial.println("SUCCESS (Packet dispatched)");
  } else {
    Serial.println("FAIL (Transmission error)");
  }
}

void readSensors() {
  sensorPayload.weevil_count = random(0, 15);
  sensorPayload.battery_level = (float)random(750, 1000) / 10.0;
  sensorPayload.rssi = WiFi.RSSI();
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n==============================================");
  Serial.println("  ESP32 SENSOR NODE - BOLL WEEVIL MONITORING  ");
  Serial.println("==============================================");

  WiFi.mode(WIFI_STA);

  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);

  uint8_t baseMac[6];
  esp_wifi_get_mac(WIFI_IF_STA, baseMac);
  snprintf(sensorPayload.mac_address, sizeof(sensorPayload.mac_address),
           "%02X:%02X:%02X:%02X:%02X:%02X", baseMac[0], baseMac[1], baseMac[2],
           baseMac[3], baseMac[4], baseMac[5]);

  Serial.print("[Node] Registered Physical MAC Address: ");
  Serial.println(sensorPayload.mac_address);
  Serial.printf("[Node] Operating on Wi-Fi Channel: %d\n", WIFI_CHANNEL);

  if (esp_now_init() != ESP_OK) {
    Serial.println("[ESP-NOW] Critical Error: Failed to initialize protocol!");
    return;
  }

  esp_now_register_send_cb(OnDataSent);

  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = WIFI_CHANNEL;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("[ESP-NOW] Warning: Failed to register Broadcast peer!");
  } else {
    Serial.println("[ESP-NOW] Broadcast peer registered successfully.");
  }
}

void loop() {
  readSensors();

  Serial.println("\n----------------------------------------------");
  Serial.printf("[Node] Dispatching Telemetry from %s:\n",
                sensorPayload.mac_address);
  Serial.printf("  > Weevil Count  : %d\n", sensorPayload.weevil_count);
  Serial.printf("  > Battery Level : %.1f%%\n", sensorPayload.battery_level);
  Serial.println("----------------------------------------------");

  esp_err_t result = esp_now_send(broadcastAddress, (uint8_t *)&sensorPayload,
                                  sizeof(sensorPayload));

  if (result != ESP_OK) {
    Serial.printf("[ESP-NOW] Error dispatching packet: %d\n", result);
  }

  delay(10000);
}