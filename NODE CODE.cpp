#include <WiFi.h>
#include <esp_now.h>

// --- Configuration ---
// EXACT MAC Address of your MASTER Board (Change this to match your actual Master MAC!)
uint8_t masterMacAddress[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00}; 

// Pins for Local 8 Relays (Node Matrix Units 9-16)
const int relayPins[8] = {13, 12, 14, 27, 26, 25, 33, 32};

unsigned long lastPingTime = 0;
const unsigned long pingInterval = 2000; // Ping master every 2 seconds for status syncing

typedef struct struct_message {
  int relayNum; 
  int action;   
} struct_message;

struct_message myData;
esp_now_peer_info_t peerInfo;

// Callback when data is received from Master
void OnDataRecv(const esp_now_recv_info_t *recvInfo, const uint8_t *incomingData, int len) {
  memcpy(&myData, incomingData, sizeof(myData));
  
  // Validate relay bounds safely (0 to 7 maps to Units 9 to 16)
  if (myData.relayNum >= 0 && myData.relayNum < 8) {
    digitalWrite(relayPins[myData.relayNum], myData.action);
    
    Serial.printf("Received Action from Master -> Relay [%d] Set To: %d\n", 
                  myData.relayNum + 9, myData.action);
  }
}

// Callback when data is sent to Master
void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  // Can be used for debugging link latency if needed
}

void setup() {
  Serial.begin(115200);
  
  // Initialize all 8 local relays as outputs
  for (int i = 0; i < 8; i++) {
    pinMode(relayPins[i], OUTPUT);
    digitalWrite(relayPins[i], LOW);
  }

  // Set device as a Wi-Fi Station
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(); // Disconnect from any networks to stay on clean channel

  Serial.println("Initializing Vortex Node Core...");
  Serial.print("Node MAC Address: ");
  Serial.println(WiFi.macAddress());

  // Init ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  // Register callbacks
  esp_now_register_recv_cb(OnDataRecv);
  esp_now_register_send_cb(OnDataSent);
  
  // Register Master board as peer
  memcpy(peerInfo.peer_addr, masterMacAddress, 6);
  peerInfo.channel = 0;  // Will automatically scan or match master channel
  peerInfo.encrypt = false;
  
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to link Master Peer");
    return;
  }
  Serial.println("Node Setup Complete. Awaiting propulsion instructions...");
}

void loop() {
  // Periodically ping Master to verify network link status
  if (millis() - lastPingTime > pingInterval) {
    lastPingTime = millis();
    
    uint8_t pingMessage = 0xAA; // Simple heart-beat byte identifier
    esp_err_t result = esp_now_send(masterMacAddress, &pingMessage, sizeof(pingMessage));
    
    if (result == ESP_OK) {
      Serial.println("Heartbeat pulse delivered to Master Cores.");
    } else {
      Serial.println("Heartbeat transmission failure.");
    }
  }
}