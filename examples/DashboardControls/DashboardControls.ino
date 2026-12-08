// NextIoT: let dashboard controls drive the device.
//
// Add to a dashboard of this device:
//   - a Switch on key "led"         -> turns the LED on and off
//   - a Switch on key "relay"       -> the relay, remembered across restarts
//   - a Slider/Number on "target"   -> a set point, sent as command "set_target"
//   - a Button with command "beep"  -> runs your own code
//
// bindOutput() is all a switch needs: the library receives the command,
// sets the pin and reports the new state back, so the switch shows what the
// device really did. Nothing else to write, and it keeps working after an
// update over the air because it is part of the firmware.
//
// When it starts, the device tells NextIoT which commands it understands
// (the switches, your onCommand()s with their descriptions, the built-ins):
// the device page > Commands lists them, so nobody has to guess names.

#include <NextIoT.h>

NextIoT iot("https://iot.example.org/api/v1", "your-device-id", "your-device-secret");

// The on-board LED: GPIO 2 on most ESP32 boards.
#if defined(LED_BUILTIN)
const uint8_t LED_PIN = LED_BUILTIN;
#else
const uint8_t LED_PIN = 2;
#endif
const uint8_t RELAY_PIN = 5;
const uint8_t BUZZER_PIN = 4;
float target = 21.0;


void setup() {
  Serial.begin(115200);
  pinMode(BUZZER_PIN, OUTPUT);
  iot.setWifi("your-wifi", "your-wifi-password");

  iot.bindOutput("led", LED_PIN);
  // Active-low relay board (on = LOW), and back to its last state after a restart.
  iot.bindOutput("relay", RELAY_PIN, true, true);

  // A number from a slider. Return false (with a reason) to refuse it.
  iot.onCommand("set_target", [](NextIoTCommand& command) {
    const float value = command.asFloat();
    if (value < 5 || value > 35) {
      command.fail("Target must be between 5 and 35");
      return false;
    }
    target = value;
    iot.send("target", target);   // the slider shows the accepted value
    return true;
  }, "Sets the target temperature, 5 to 35 °C");

  // A button: no value needed.
  iot.onCommand("beep", [](NextIoTCommand&) {
    tone(BUZZER_PIN, 2000, 200);
    return true;
  }, "Beeps once");

  // A dashboard's refresh asks for "report_state": the bound outputs are
  // reported by themselves; add anything else here.
  iot.onReportState([]() { iot.add("target", target); });

  // Commands are fetched every 2 s over HTTPS. With useMqtt() they arrive at once.
  iot.setCommandPollInterval(2);
  if (!iot.begin()) Serial.println(iot.lastError());
}


void loop() {
  iot.loop();
}
