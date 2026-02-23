#include <Bluepad32.h>

// ============ PIN DEFINITIONS ============
// Maker Drive / Motor Driver connections
#define MOT1_A 18
#define MOT1_B 19
#define MOT2_A 22
#define MOT2_B 23  

const int LED_PIN = 2;        // Built-in LED for status indication

// ============ BLUEPAD32 SETUP ============
// Array to hold up to 4 connected controllers
ControllerPtr myControllers[BP32_MAX_GAMEPADS];

// Your ESP32's Bluetooth MAC address (from your earlier upload)
const char* esp32MacAddress = "4C:EB:D6:71:3A:B2";

// Joystick deadzone to prevent drift (adjust as needed)
const int JOYSTICK_DEADZONE = 15;

// PWM settings
const int PWM_FREQ = 1000;      // 1kHz PWM frequency
const int PWM_RESOLUTION = 8;   // 8-bit resolution (0-255)

// ============ CALLBACK FUNCTIONS ============
// Called when a controller connects
void onConnectedController(ControllerPtr ctl) {
    bool foundEmptySlot = false;
    for (int i = 0; i < BP32_MAX_GAMEPADS; i++) {
        if (myControllers[i] == nullptr) {
            Serial.printf("CALLBACK: Controller connected, index=%d\n", i);
            ControllerProperties properties = ctl->getProperties();
            Serial.printf("Controller model: %s, VID=0x%04x, PID=0x%04x\n", 
                          ctl->getModelName().c_str(), 
                          properties.vendor_id, 
                          properties.product_id);
            myControllers[i] = ctl;
            foundEmptySlot = true;
            
            // Turn on LED to indicate connection
            digitalWrite(LED_PIN, HIGH);
            break;
        }
    }
    if (!foundEmptySlot) {
        Serial.println("CALLBACK: Controller connected, but no empty slot found");
    }
}

// Called when a controller disconnects
void onDisconnectedController(ControllerPtr ctl) {
    bool foundController = false;
    for (int i = 0; i < BP32_MAX_GAMEPADS; i++) {
        if (myControllers[i] == ctl) {
            Serial.printf("CALLBACK: Controller disconnected from index=%d\n", i);
            myControllers[i] = nullptr;
            foundController = true;
            
            // Turn off LED if no controllers remain
            bool anyConnected = false;
            for (int j = 0; j < BP32_MAX_GAMEPADS; j++) {
                if (myControllers[j] != nullptr) {
                    anyConnected = true;
                    break;
                }
            }
            if (!anyConnected) {
                digitalWrite(LED_PIN, LOW);
            }
            break;
        }
    }
    if (!foundController) {
        Serial.println("CALLBACK: Controller disconnected, but not found in myControllers");
    }
}

// Motor control function
void motors(ControllerPtr ctl) {
    int speed;
    
    // Only process if controller has data
    if (!ctl->hasData()) {
        return;
    }
    
    int leftY = ctl->axisY();     // Left stick Y-axis
    int rightX = ctl->axisRX();   // Right stick X-axis
    
    // Debug output (optional - comment out if too noisy)
    static unsigned long lastPrint = 0;
    if (millis() - lastPrint > 500) {
        Serial.printf("leftY: %4d, rightX: %4d\n", leftY, rightX);
        lastPrint = millis();
    }
    
    // Reset all motors to stop first
    analogWrite(MOT1_A, 0);
    analogWrite(MOT1_B, 0);
    analogWrite(MOT2_A, 0);
    analogWrite(MOT2_B, 0);
    
    // Check if we have significant input on either stick
    bool hasInput = (abs(leftY) > JOYSTICK_DEADZONE) || (abs(rightX) > JOYSTICK_DEADZONE);
    
    if (hasInput) {
        // Forward/Backward control (using left stick Y-axis)
        if (abs(leftY) > JOYSTICK_DEADZONE) {
            // Map joystick value to speed
            speed = map(abs(leftY), 0, 512, 0, 255);
            
            if (leftY < 0) { // Forward (negative Y is forward on PS4)
                Serial.printf("Forward, speed: %d\n", speed);
                analogWrite(MOT1_A, 0);
                analogWrite(MOT1_B, speed);
                analogWrite(MOT2_A, speed);
                analogWrite(MOT2_B, 0);
            } 
            else { // Backward (positive Y is backward)
                Serial.printf("Backward, speed: %d\n", speed);
                analogWrite(MOT1_A, speed);
                analogWrite(MOT1_B, 0);
                analogWrite(MOT2_A, 0);
                analogWrite(MOT2_B, speed);
            }
        }
        
        // Left/Right turning (using right stick X-axis)
        if (abs(rightX) > JOYSTICK_DEADZONE) {
            // Map joystick value to speed
            speed = map(abs(rightX), 0, 512, 0, 255);
            
            if (rightX > 0) { // Turn Right
                Serial.printf("Turn Right, speed: %d\n", speed);
                analogWrite(MOT1_A, speed);
                analogWrite(MOT1_B, 0);
                analogWrite(MOT2_A, speed);
                analogWrite(MOT2_B, 0);
            } 
            else { // Turn Left
                Serial.printf("Turn Left, speed: %d\n", speed);
                analogWrite(MOT1_A, 0);
                analogWrite(MOT1_B, speed);
                analogWrite(MOT2_A, 0);
                analogWrite(MOT2_B, speed);
            }
        }
    } else {
        // Stop motors when no input
        Serial.println("Stopped");
        analogWrite(MOT1_A, 0);
        analogWrite(MOT1_B, 0);
        analogWrite(MOT2_A, 0);
        analogWrite(MOT2_B, 0);
    }
}

// Process all connected controllers
void processControllers() {
    for (int i = 0; i < BP32_MAX_GAMEPADS; i++) {
        ControllerPtr myController = myControllers[i];
        if (myController && myController->isConnected()) {
            // Check if it's a gamepad (PS4 controller)
            if (myController->isGamepad()) {
                // Call motors function with this controller
                motors(myController);
            }
        }
    }
}

// ============ SETUP ============
void setup() {
    // Initialize serial communication
    Serial.begin(115200);
    Serial.println();
    Serial.println("ESP32 PS4 Controller Tank Drive starting...");
    Serial.printf("Target MAC Address: %s\n", esp32MacAddress);
    
    pinMode(MOT1_A, OUTPUT);
    pinMode(MOT1_B, OUTPUT);
    pinMode(MOT2_A, OUTPUT);
    pinMode(MOT2_B, OUTPUT);
    pinMode(LED_PIN, OUTPUT);

    // Initialize motors to stop
    analogWrite(MOT1_A, 0);
    analogWrite(MOT1_B, 0);
    analogWrite(MOT2_A, 0);
    analogWrite(MOT2_B, 0);
    digitalWrite(LED_PIN, LOW);
        
    // Initialize Bluepad32
    Serial.println("Initializing Bluepad32...");
    BP32.setup(&onConnectedController, &onDisconnectedController);
    
    // Optional: Forget previous Bluetooth pairings (uncomment if needed)
    // BP32.forgetBluetoothKeys();
    
    // Get and display the actual Bluetooth MAC address
    const uint8_t* addr = BP32.localBdAddress();
    Serial.printf("ESP32 Bluetooth MAC Address: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  addr[0], addr[1], addr[2], addr[3], addr[4], addr[5]);
    Serial.println("Make sure this matches the address used with Sixaxis Pair Tool!");
    Serial.println("Waiting for PS4 controller connection...");
    Serial.println("(Press PS button to connect)");
}

// ============ MAIN LOOP ============
void loop() {
    // This call updates the Bluepad32 state and processes Bluetooth events
    // It returns true if new controller data is available
    bool dataUpdated = BP32.update();
    
    if (dataUpdated) {
        // Process all connected controllers
        processControllers();
    }
    
    // Small delay to prevent watchdog issues
    delay(1);
}