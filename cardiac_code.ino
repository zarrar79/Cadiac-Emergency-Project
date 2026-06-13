#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

BLEServer* pServer = NULL;
BLECharacteristic* pTxCharacteristic;
BLEAdvertising* pAdvertising = NULL;
bool deviceConnected = false;

#define SERVICE_UUID           "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_RX "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_TX "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
#define BUTTON_PIN 2

// Button state tracking
bool lastButtonState = HIGH;
unsigned long lastDebounceTime = 0;
unsigned long debounceDelay = 300;

class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
      deviceConnected = true;
      Serial.println("Client connected");
    };

    void onDisconnect(BLEServer* pServer) {
  deviceConnected = false;
  Serial.println("✗ Client disconnected");
  
  // RESTART ADVERTISING - This is the critical fix!
  pAdvertising->start();
  Serial.println("Device is now visible in Bluetooth pairing list");
}
};

class MyCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      String rxValue = pCharacteristic->getValue();

      if (rxValue.length() > 0) {
        Serial.print("Received from phone: ");
        Serial.println(rxValue);
      }
    }
};

void setup() {
  Serial.begin(115200);
  delay(1000);

  // Setup button pin
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  // Create BLE device
  BLEDevice::init("ESP32-C3-BLE");

  // Create BLE server
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  // Create BLE service
  BLEService *pService = pServer->createService(SERVICE_UUID);

  // Create BLE characteristics
  pTxCharacteristic = pService->createCharacteristic(
                      CHARACTERISTIC_UUID_TX,
                      BLECharacteristic::PROPERTY_NOTIFY
                    );
  pTxCharacteristic->addDescriptor(new BLE2902());

  BLECharacteristic *pRxCharacteristic = pService->createCharacteristic(
                       CHARACTERISTIC_UUID_RX,
                       BLECharacteristic::PROPERTY_WRITE
                     );
  pRxCharacteristic->setCallbacks(new MyCallbacks());

  // Start service
  pService->start();

  // Start advertising
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(false);
  pAdvertising->setMinPreferred(0x0);
  BLEDevice::startAdvertising();

  Serial.println("System Ready - BLE device started, waiting for connection...");
}

void loop() {
  // Read button state
  bool currentButtonState = digitalRead(BUTTON_PIN);

  // Check if button was pressed (transition from HIGH to LOW)
  if (currentButtonState == LOW && lastButtonState == HIGH) {
    // Debounce check
    if ((millis() - lastDebounceTime) > debounceDelay) {
      // Button pressed!
      Serial.println("EMERGENCY BUTTON PRESSED");

      // Send to phone via BLE if connected
      if (deviceConnected) {
        String alertMessage = "EMERGENCY BUTTON PRESSED";
        pTxCharacteristic->setValue(alertMessage.c_str());
        pTxCharacteristic->notify();
        Serial.println("Alert sent to phone!");
      } else {
        Serial.println("Not connected to phone - message not sent");
      }

      lastDebounceTime = millis();
    }
  }

  lastButtonState = currentButtonState;
  delay(50); // Small delay to avoid overwhelming the loop
}