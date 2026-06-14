#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_ADS1X15.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#define I2C_SDA 19
#define I2C_SCL 21

#define LED_PIN 25

Adafruit_ADS1115 ads;

// MAC của ESP32 Main
uint8_t receiverMac[] = {0xB0, 0xCB, 0xD8,0xC9, 0xE2, 0x74};

struct ParkingData {
    int nodeId;
    bool occupied;
};

ParkingData data;

// ====== THRESHOLD ======
// Chỉnh theo thực tế sau khi test
const int THRESHOLD1 = 5000;
const int THRESHOLD2 = 3000;
const int THRESHOLD3 = 10000;

// ====== STATE ======
bool occupied = false;
bool lastSentState = false;

volatile bool awaitingAck = false;
volatile bool sendSuccess = false;

unsigned long stateTimer = 0;
bool timing = false;

// Callback gửi
void onSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
    Serial.print("Send: ");
    Serial.println(status == ESP_NOW_SEND_SUCCESS ? "OK" : "FAIL");
    sendSuccess = (status == ESP_NOW_SEND_SUCCESS);
    awaitingAck = false;
}

void sendParkingStatus(bool state)
{
    data.nodeId = 1;
    data.occupied = state;

    awaitingAck = true;
    sendSuccess = false;

    // Delay lệch pha để tránh xung đột với Node 2
    delay(50 + random(10, 100));

    esp_now_send(receiverMac, (uint8_t *)&data, sizeof(data));

    Serial.print("SEND -> occupied = ");
    Serial.println(state);
}

void setup()
{
    Serial.begin(9600);

    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    Wire.begin(I2C_SDA, I2C_SCL);

    if (!ads.begin(0x48, &Wire))
    {
        Serial.println("ADS1115 not found!");
        while (1);
    }

    ads.setGain(GAIN_ONE);

    // WiFi ESP-NOW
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

    memcpy(peerInfo.peer_addr, receiverMac, 6);
    peerInfo.channel = 13; // Set matching channel
    peerInfo.encrypt = false;

    esp_now_add_peer(&peerInfo);

    Serial.println("ADS1115 Node Ready");
}

void loop()
{
    int16_t ldr1 = ads.readADC_SingleEnded(0);
    int16_t ldr2 = ads.readADC_SingleEnded(2);
    int16_t ldr3 = ads.readADC_SingleEnded(3);

    bool blocked1 = ldr1 < THRESHOLD1;
    bool blocked2 = ldr2 < THRESHOLD2;
    bool blocked3 = ldr3 < THRESHOLD3;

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

    // =====================
    // XE ĐI VÀO
    // =====================
    if (!occupied)
    {
        if (!allClear)
        {
            digitalWrite(LED_PIN, HIGH);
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
                digitalWrite(LED_PIN, LOW);
                timing = false;
            }
        }
        else
        {
            timing = false;
        }
    }

    // =====================
    // XE ĐI RA
    // =====================
    else
    {
        if (!allBlocked)
        {
            digitalWrite(LED_PIN, HIGH);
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
                digitalWrite(LED_PIN, LOW);
                timing = false;
            }
        }
        else
        {
            timing = false;
        }
    }

    // =====================
    // GỬI / RETRY ESP-NOW
    // =====================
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