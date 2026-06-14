#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

// =========================
// GPIO
// =========================
const int ldrPin1 = 34;
const int ldrPin2 = 32;
const int ldrPin3 = 35;

const int ledPin = 25;

// =========================
// MAC Address ESP32 Main
// =========================
uint8_t receiverMac[] = {0xB0, 0xCB, 0xD8,0xC9, 0xE2, 0x74};

// =========================
// ESP-NOW Data
// =========================
struct ParkingData {
    int nodeId;
    bool occupied;
};

ParkingData data;

// =========================
// THRESHOLD
// Cần hiệu chỉnh theo thực tế
// =========================
const int THRESHOLD1 = 1000;
const int THRESHOLD2 = 1000;
const int THRESHOLD3 = 1000;

// =========================
// STATE
// =========================
bool occupied = false;
bool lastSentState = false;

volatile bool awaitingAck = false;
volatile bool sendSuccess = false;

unsigned long stateTimer = 0;
bool timing = false;

// =========================
// Callback gửi
// =========================
void onSent(const uint8_t *mac_addr,
            esp_now_send_status_t status)
{
    Serial.print("Send: ");
    Serial.println(
        status == ESP_NOW_SEND_SUCCESS ?
        "OK" : "FAIL");
    sendSuccess = (status == ESP_NOW_SEND_SUCCESS);
    awaitingAck = false;
}

// =========================
// Gửi trạng thái
// =========================
void sendParkingStatus(bool state)
{
    data.nodeId = 2;      // Node NonADS1115
    data.occupied = state;

    awaitingAck = true;
    sendSuccess = false;

    // Delay lệch pha để tránh xung đột với Node 1
    delay(100 + random(10, 100));

    esp_now_send(
        receiverMac,
        (uint8_t *)&data,
        sizeof(data)
    );

    Serial.print("SEND -> occupied = ");
    Serial.println(state);
}

void setup()
{
    Serial.begin(9600);
    
    pinMode(ledPin, OUTPUT);
    digitalWrite(ledPin, LOW);

    WiFi.mode(WIFI_STA);

    // Sử dụng promiscuous mode để ép kênh 13 thành công
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_channel(13, WIFI_SECOND_CHAN_NONE);
    esp_wifi_set_promiscuous(false);

    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ESP-NOW Init Failed");
        while (1);
    }

    esp_now_register_send_cb(onSent);

    esp_now_peer_info_t peerInfo = {};

    memcpy(peerInfo.peer_addr,
           receiverMac,
           6);

    peerInfo.channel = 13; // Set matching channel
    peerInfo.encrypt = false;

    esp_now_add_peer(&peerInfo);

    Serial.println("NonADS1115 Node Ready");
}

void loop()
{
    int ldr1 = analogRead(ldrPin1);
    int ldr2 = analogRead(ldrPin2);
    int ldr3 = analogRead(ldrPin3);

    bool blocked1 = (ldr1 < THRESHOLD1);
    bool blocked2 = (ldr2 < THRESHOLD2);
    bool blocked3 = (ldr3 < THRESHOLD3);

    bool allBlocked =
        blocked1 &&
        blocked2 &&
        blocked3;

    bool allClear =
        !blocked1 &&
        !blocked2 &&
        !blocked3;

    Serial.print("LDR1=");
    Serial.print(ldr1);

    Serial.print(" LDR2=");
    Serial.print(ldr2);

    Serial.print(" LDR3=");
    Serial.print(ldr3);

    Serial.print(" OCC=");
    Serial.println(occupied);

    // ====================
    // XE ĐI VÀO
    // ====================
    if (!occupied)
    {
        if (!allClear)
        {
            digitalWrite(ledPin, HIGH);
        }

        if (allBlocked)
        {
            if (!timing)
            {
                timing = true;
                stateTimer = millis();
            }

            if (millis() - stateTimer >= 2000)
            {
                occupied = true;
                digitalWrite(ledPin, LOW);
                timing = false;
            }
        }
        else
        {
            timing = false;
        }
    }

    // ====================
    // XE ĐI RA
    // ====================
    else
    {
        if (!allBlocked)
        {
            digitalWrite(ledPin, HIGH);
        }

        if (allClear)
        {
            if (!timing)
            {
                timing = true;
                stateTimer = millis();
            }

            if (millis() - stateTimer >= 2000)
            {
                occupied = false;
                digitalWrite(ledPin, LOW);
                timing = false;
            }
        }
        else
        {
            timing = false;
        }
    }

    // ====================
    // GỬI / RETRY ESP-NOW
    // ====================
    if (occupied != lastSentState)
    {
        static unsigned long lastSendAttempt = 0;
        if (!awaitingAck && (millis() - lastSendAttempt >= 2000))
        {
            sendParkingStatus(occupied);
            lastSendAttempt = millis();
        }

        if (sendSuccess)
        {
            lastSentState = occupied;
            sendSuccess = false; // Reset cờ
        }
    }

    delay(1000);
}