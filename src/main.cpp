#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <HTTPClient.h>


const char* ssid = "NhaCuaBoi";
const char* password = "NhacuaBoi1.";
const char* apiUrl = "http://192.168.1.6:3000/parking";
struct ParkingData {
    int nodeId;
    bool occupied;
};

ParkingData incomingData;

// Trạng thái bãi đỗ
bool slot1 = false; // ADS1115
bool slot2 = false; // NonADS1115

// Biến cờ cho phép gửi HTTP từ loop()
volatile bool pendingSend1 = false;
volatile bool pendingState1 = false;

volatile bool pendingSend2 = false;
volatile bool pendingState2 = false;


void sendToServer(
    String slotId,
    int nodeId,
    bool occupied)
{
    if (WiFi.status() != WL_CONNECTED)
    {
        Serial.println("WiFi Disconnected");
        return;
    }

    HTTPClient http;

    Serial.print("Sending to URL: ");
    Serial.println(apiUrl);

    http.begin(apiUrl);

    http.addHeader(
        "Content-Type",
        "application/json"
    );

    String json =
        "{"
        "\"slotId\":\"" + slotId + "\","
        "\"nodeId\":" + String(nodeId) + ","
        "\"occupied\":" +
        String(occupied ? "true" : "false")
        + "}";

    int code = http.POST(json);

    Serial.print("HTTP Code: ");
    Serial.println(code);

    if (code <= 0)
    {
        Serial.print("HTTP Error: ");
        Serial.println(http.errorToString(code));
    }

    Serial.print("HTTP Code: ");
    Serial.println(code);

    Serial.println(json);

    http.end();
}


// Callback nhận dữ liệu
void onDataRecv(const uint8_t *mac,
                const uint8_t *incomingDataBytes,
                int len)
{
    memcpy(&incomingData,
           incomingDataBytes,
           sizeof(incomingData));

    Serial.print("Node: ");
    Serial.print(incomingData.nodeId);

    Serial.print(" Occupied: ");
    Serial.println(incomingData.occupied);

    if (incomingData.nodeId == 1)
    {
        if(slot1 != incomingData.occupied)
        {
            slot1 = incomingData.occupied;
            pendingSend1 = true;
            pendingState1 = slot1;
        }
    }

    if (incomingData.nodeId == 2)
    {
        if(slot2 != incomingData.occupied)
        {
            slot2 = incomingData.occupied;
            pendingSend2 = true;
            pendingState2 = slot2;
        }
    }
}



void setup()
{
    Serial.begin(9600);

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false); 

    WiFi.begin(ssid, password);

    Serial.print("Connecting");

    while (WiFi.status() != WL_CONNECTED)
    {
        delay(500);
        Serial.print(".");
    }

    Serial.println();
    Serial.println("WiFi Connected");

    Serial.print("IP: ");
    Serial.println(WiFi.localIP());

    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ESP-NOW Init Failed");
        while (1);
    }

    esp_now_register_recv_cb(onDataRecv);

    Serial.println("Main Ready");
    Serial.print("MAC Address: ");
    Serial.println(WiFi.macAddress());
    Serial.print("WiFi Channel: ");
    Serial.println(WiFi.channel());
}

void loop()
{
    if (pendingSend1)
    {
        sendToServer("A1", 1, pendingState1);
        pendingSend1 = false;

        Serial.println("====== PARKING ======");
        Serial.print("Slot 1: ");
        Serial.println(slot1 ? "CO XE" : "TRONG");
        Serial.print("Slot 2: ");
        Serial.println(slot2 ? "CO XE" : "TRONG");
        Serial.println("=====================");
    }

    if (pendingSend2)
    {
        sendToServer("A2", 2, pendingState2);
        pendingSend2 = false;

        Serial.println("====== PARKING ======");
        Serial.print("Slot 1: ");
        Serial.println(slot1 ? "CO XE" : "TRONG");
        Serial.print("Slot 2: ");
        Serial.println(slot2 ? "CO XE" : "TRONG");
        Serial.println("=====================");
    }

    delay(50);
}