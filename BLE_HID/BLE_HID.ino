#include <bluefruit.h>
#include <InternalFileSystem.h>

using namespace Adafruit_LittleFS_Namespace;

// BLE HID Keyboard Service only (No BLE UART needed!)
BLEDis bledis;          
BLEHidAdafruit blehid;  

// Foot Switch Pin (D0 connected to GND)
const int FOOT_SWITCH_PIN = D0;
bool lastSwitchState = HIGH;

// Configuration variables
uint8_t currentModifier = HID_KEY_CONTROL_LEFT | HID_KEY_SHIFT_LEFT;
char targetKey = 'm';

const char* CONFIG_FILE = "/macro_config.txt";

void loadConfiguration() {
  File file(CONFIG_FILE, FILE_O_READ, InternalFS);
  if (file) {
    String content = "";
    while (file.available()) {
      content += (char)file.read();
    }
    file.close();
    content.trim();
    
    int commaIndex = content.indexOf(',');
    if (commaIndex > 0) {
      String modStr = content.substring(0, commaIndex);
      String keyStr = content.substring(commaIndex + 1);
      
      if (keyStr.length() > 0) {
        targetKey = keyStr.charAt(0);
      }
      
      if (modStr == "CTRL") currentModifier = HID_KEY_CONTROL_LEFT;
      else if (modStr == "SHIFT") currentModifier = HID_KEY_SHIFT_LEFT;
      else if (modStr == "ALT") currentModifier = HID_KEY_ALT_LEFT;
      else if (modStr == "CTRL+SHIFT") currentModifier = HID_KEY_CONTROL_LEFT | HID_KEY_SHIFT_LEFT;
      else if (modStr == "NONE") currentModifier = 0;
      
      Serial.println("[Init] Loaded custom configuration from flash.");
    }
  } else {
    Serial.println("[Init] No saved config found. Using default (Ctrl+Shift+m).");
  }
}

void saveConfiguration(String modStr, char keyChar) {
  File file(CONFIG_FILE, FILE_O_WRITE, InternalFS);
  if (file) {
    file.print(modStr + "," + keyChar);
    file.close();
    Serial.println("SUCCESS: Configuration saved to flash!");
  } else {
    Serial.println("ERROR: Failed to save to flash.");
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  
  pinMode(FOOT_SWITCH_PIN, INPUT_PULLUP);
  Serial.println("[System] Booting XIAO Foot Pedal (USB Config + BLE HID)...");

  InternalFS.begin();

  Bluefruit.begin();
  Bluefruit.setTxPower(4);
  Bluefruit.setName("XIAO-Configurable-Pedal");

  bledis.setManufacturer("Seeed Studio");
  bledis.setModel("XIAO nRF52840");
  bledis.begin();

  blehid.begin();

  // Advertise only the HID Keyboard service
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addTxPower();
  Bluefruit.Advertising.addAppearance(BLE_APPEARANCE_HID_KEYBOARD);
  Bluefruit.Advertising.addService(blehid);
  Bluefruit.ScanResponse.addName();

  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(32, 244);
  Bluefruit.Advertising.setFastTimeout(30);
  Bluefruit.Advertising.start(0);

  loadConfiguration();
  Serial.println("[System] Setup complete. Ready.");
}

void loop() {
  // 1. Handle configuration commands via standard USB Serial (when plugged in)
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();

    if (cmd.startsWith("SET:")) {
      int commaIdx = cmd.indexOf(',', 4);
      if (commaIdx > 0) {
        String modStr = cmd.substring(4, commaIdx);
        String keyStr = cmd.substring(commaIdx + 1);
        
        if (keyStr.length() > 0) {
          char newKey = keyStr.charAt(0);
          uint8_t newMod = 0;
          
          if (modStr == "CTRL") newMod = HID_KEY_CONTROL_LEFT;
          else if (modStr == "SHIFT") newMod = HID_KEY_SHIFT_LEFT;
          else if (modStr == "ALT") newMod = HID_KEY_ALT_LEFT;
          else if (modStr == "CTRL+SHIFT") newMod = HID_KEY_CONTROL_LEFT | HID_KEY_SHIFT_LEFT;
          else if (modStr == "NONE") newMod = 0;

          currentModifier = newMod;
          targetKey = newKey;

          saveConfiguration(modStr, newKey);
          
          Serial.print("Updated macro to: ");
          Serial.print(modStr);
          Serial.print(" + ");
          Serial.println(targetKey);
        }
      } else {
        Serial.println("ERR: Use format SET:MODIFIER,KEY (e.g. SET:CTRL,c)");
      }
    } else if (cmd == "STATUS") {
      Serial.print("Current Macro Target -> Key: ");
      Serial.println(targetKey);
    }
  }

  // 2. Handle Foot Switch Presses
  bool currentSwitchState = digitalRead(FOOT_SWITCH_PIN);
  if (lastSwitchState == HIGH && currentSwitchState == LOW) {
    delay(30); // Debounce
    if (digitalRead(FOOT_SWITCH_PIN) == LOW) {
      Serial.println("[Hardware] Foot switch press confirmed!");
      
      if (Bluefruit.connected()) {
        if (currentModifier != 0) {
          blehid.keyPress(currentModifier);
        }
        blehid.keyPress(targetKey);
        
        delay(15);
        blehid.keyRelease();
        Serial.println("[BLE HID] Keystroke sent.");
      } else {
        Serial.println("[BLE HID] Not connected via Bluetooth to Windows.");
      }

      while (digitalRead(FOOT_SWITCH_PIN) == LOW) {
        delay(10);
      }
    }
  }
  lastSwitchState = currentSwitchState;
  delay(10);
}
