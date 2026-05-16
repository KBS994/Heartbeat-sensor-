#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <qrcode.h>   // Richard Moore's QRcode library

// NRF24 setup
#define CE_PIN 9
#define CSN_PIN 10
const byte thisSlaveAddress[5] = {'R','x','A','A','A'};
RF24 radio(CE_PIN, CSN_PIN);

struct HealthData {
  int bpm;
  int spo2;
  float lat;   // latitude
  float lng;   // longitude
};

HealthData dataReceived;
bool newData = false;

QRCode qrcode;
uint8_t qrcodeData[200];   // buffer for QR

// OLED setup
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// motor setup
int motorPin = 3;

void setup() {
  Serial.begin(9600);
  Serial.println("Receiver with OLED + Motor starting");

  // NRF24 init
  radio.begin();
  radio.setDataRate(RF24_250KBPS);
  radio.openReadingPipe(1, thisSlaveAddress);
  radio.startListening();

  // OLED init
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)){
    Serial.println(F("SSD1306 allocation failed"));
    for(;;);
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  // motor init
  pinMode(motorPin, OUTPUT);
  digitalWrite(motorPin, LOW);
}

// ---------------- QR DISPLAY FUNCTION ----------------
void displayQRCode(String text) {
  qrcode_initText(&qrcode, qrcodeData, 3, ECC_LOW, text.c_str());
  display.clearDisplay();

  int scale = 2;
  int offsetX = (SCREEN_WIDTH - qrcode.size * scale) / 2;
  int offsetY = 0;

  for (uint8_t y = 0; y < qrcode.size; y++) {
    for (uint8_t x = 0; x < qrcode.size; x++) {
      if (qrcode_getModule(&qrcode, x, y)) {
        display.fillRect(offsetX + x * scale,
                         offsetY + y * scale,
                         scale, scale,
                         SSD1306_WHITE);
      }
    }
  }

  display.setTextSize(1);
  display.setCursor(0, 55);
  display.println("Scan to open map");
  display.display();
}

void loop() {
  if(radio.available()) {
    radio.read(&dataReceived, sizeof(dataReceived));
    newData = true;
  }

  if (newData) {
    Serial.print("Received -> BPM:");
    Serial.print(dataReceived.bpm);
    Serial.print(" | SpO2: ");
    Serial.println(dataReceived.spo2);

    // --- Check abnormal readings ---
    static int abnormalCount = 0;
    bool abnormal = false;

    if (dataReceived.bpm <= 0 || dataReceived.spo2 <= 0 ||
        dataReceived.bpm <= 40 || dataReceived.bpm > 120 ||
        dataReceived.spo2 < 90) {
      abnormal = true;
    }

    if (abnormal) {
      abnormalCount++;
    } else {
      abnormalCount = 0;
    }

    // --- If abnormal for 3 consecutive readings ---
    if (abnormalCount >= 3) {
      // Motor alert
      digitalWrite(motorPin, HIGH);
      delay(500);
      digitalWrite(motorPin, LOW);
      delay(500);

      // OLED alert + QR code
      display.clearDisplay();
      display.setTextSize(2);
      display.setCursor(0, 0);
      display.println("ALERT!");
      display.setTextSize(1);

      if (dataReceived.lat != 0.0 && dataReceived.lng != 0.0) {
        String mapURL = "https://www.google.com/maps?q=" +
                        String(dataReceived.lat,6) + "," +
                        String(dataReceived.lng,6);
        displayQRCode(mapURL);
      } else {
        displayQRCode("No GPS data");
      }
    } else {
      // Normal OLED display
      digitalWrite(motorPin, LOW);
      display.clearDisplay();
      display.setCursor(0,0);
      display.println("Health Monitor");
      display.setCursor(0,20);
      display.print("BPM: ");
      display.println(dataReceived.bpm);
      display.setCursor(0,35);
      display.print("SpO2: ");
      display.print(dataReceived.spo2);
      display.println("%");
      display.display();
    }

    newData = false;
  }
}