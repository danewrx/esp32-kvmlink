#include "kvm/kvm_keyboard.h"

#include <USB.h>
#include <USBHID.h>
#include <class/hid/hid.h>
#include <tusb.h>

static const uint32_t KEY_HOLD_MS = 50;
static const uint32_t KEY_GAP_MS  = 80;
static const size_t   MAX_SEQ_KEYS = 2;
static const uint32_t SEND_TIMEOUT_MS = 1000;
static const uint32_t USB_DETACH_MS = 1500;

// A plain keyboard with no Report ID, so reports use the classic 8-byte boot
// layout (modifiers, reserved, 6 keys). The stock USBHIDKeyboard prefixes every
// report with a Report ID, which simple KVM keyboard ports don't understand.
static const uint8_t reportDescriptor[] = {
  TUD_HID_REPORT_DESC_KEYBOARD()
};

class KvmKeyboard : public USBHIDDevice {
 public:
  KvmKeyboard() {
    static bool initialized = false;
    if (!initialized) {
      initialized = true;
      hid.addDevice(this, sizeof(reportDescriptor));
    }
  }

  uint16_t _onGetDescriptor(uint8_t *dst) override {
    memcpy(dst, reportDescriptor, sizeof(reportDescriptor));
    return sizeof(reportDescriptor);
  }

  void _onOutput(uint8_t, const uint8_t *buffer, uint16_t len) override {
    if (len) Serial.printf("HID host keyboard LEDs: 0x%02x\n", buffer[0]);
  }

  void begin() { hid.begin(); }
  void onEvent(esp_event_handler_t callback) { hid.onEvent(callback); }

  void press(uint8_t usage) {
    if (usage >= 0xE0 && usage < 0xE8) {
      report.modifier |= 1 << (usage - 0xE0);
    } else if (usage) {
      for (uint8_t k : report.keycode) if (k == usage) { send(); return; }
      for (uint8_t &k : report.keycode) if (!k) { k = usage; break; }
    }
    send();
  }

  void release(uint8_t usage) {
    if (usage >= 0xE0 && usage < 0xE8) {
      report.modifier &= ~(1 << (usage - 0xE0));
    } else {
      for (uint8_t &k : report.keycode) if (k == usage) k = 0;
    }
    send();
  }

  void releaseAll() {
    memset(&report, 0, sizeof(report));
    send();
  }

 private:
  // SendReport() drops the report if the host hasn't yet read the previous one,
  // which happens when the KVM stops polling (e.g. while it beeps). Retry until
  // the host takes it, otherwise key presses silently go missing.
  void send() {
    const uint32_t deadline = millis() + SEND_TIMEOUT_MS;
    uint32_t retries = 0;
    while (!hid.SendReport(0, &report, sizeof(report))) {
      if ((int32_t)(millis() - deadline) >= 0) {
        Serial.printf("HID report dropped after %lu retries\n", (unsigned long)retries);
        return;
      }
      retries++;
      delay(2);
    }
    if (retries) Serial.printf("HID report needed %lu retries\n", (unsigned long)retries);
  }

  USBHID hid;
  hid_keyboard_report_t report = {};
};

// Reshape the USB configuration descriptor so the board looks like an ordinary boot keyboard, which is all a KVM's keyboard port reliably accepts.
// This shrink the IN endpoint to 8 bytes and drop the OUT endpoint (LEDs use the control pipe).
// Hooked via -Wl,--wrap=tud_descriptor_configuration_cb in platformio.ini.
extern "C" const uint8_t *__real_tud_descriptor_configuration_cb(uint8_t index);
extern "C" const uint8_t *__wrap_tud_descriptor_configuration_cb(uint8_t index) {
  const uint8_t *cfg = __real_tud_descriptor_configuration_cb(index);
  if (!cfg) return cfg;

  uint8_t *config = const_cast<uint8_t *>(cfg);  // heap buffer owned by USB core
  uint16_t total = config[2] | (config[3] << 8);

  for (uint16_t i = 0; i + 8 < total && config[i]; i += config[i]) {
    bool isHidInterface = config[i + 1] == 4 && config[i + 5] == 3;
    if (!isHidInterface) continue;

    config[i + 6] = 1;  // bInterfaceSubClass: boot
    config[i + 7] = 1;  // bInterfaceProtocol: keyboard
    if (config[i + 4] != 2) break;  // already reshaped (descriptor is requested repeatedly)

    uint16_t e = i + config[i];
    while (e + 6 < total && config[e]) {
      if (config[e + 1] == 5 && !(config[e + 2] & 0x80)) {
        // OUT endpoint: remove, next descriptor sits at `e`.
        uint8_t len = config[e];
        memmove(config + e, config + e + len, total - e - len);
        total -= len;
        config[2] = total & 0xFF;
        config[3] = total >> 8;
        config[i + 4] = 1;
        continue;
      }
      if (config[e + 1] == 5) {  // IN endpoint
        config[e + 4] = 8;  // wMaxPacketSize low byte
        config[e + 5] = 0;
      }
      e += config[e];
    }
    break;
  }
  return config;
}

static KvmKeyboard Keyboard;
static volatile bool mounted = false;

static void onUsbEvent(void *, esp_event_base_t, int32_t id, void *) {
  switch (id) {
    case ARDUINO_USB_STARTED_EVENT:
      mounted = true;
      Serial.println("USB HID mounted");
      break;
    case ARDUINO_USB_STOPPED_EVENT:
      mounted = false;
      Serial.println("USB HID unmounted");
      break;
    case ARDUINO_USB_SUSPEND_EVENT:
      Serial.println("USB suspended");
      break;
    case ARDUINO_USB_RESUME_EVENT:
      Serial.println("USB resumed");
      break;
  }
}

static void onHidEvent(void *, esp_event_base_t, int32_t id, void *data) {
  auto *e = (arduino_usb_hid_event_data_t *)data;
  if (id == ARDUINO_USB_HID_SET_PROTOCOL_EVENT) {
    Serial.printf("HID host set protocol: %s\n", e->set_protocol.protocol ? "report" : "boot");
  } else if (id == ARDUINO_USB_HID_SET_IDLE_EVENT) {
    Serial.printf("HID host set idle: %u\n", e->set_idle.idle_rate);
  }
}

void keyboardSetup() {
  USB.productName("KVM Hotkey Keyboard");
  USB.usbVersion(0x0110);  // match plain USB 1.1 keyboard
  USB.usbClass(0);         // class defined per interface, no IAD
  USB.usbSubClass(0);
  USB.usbProtocol(0);
  USB.onEvent(onUsbEvent);
  Keyboard.onEvent(onHidEvent);
  Keyboard.begin();
  USB.begin();

  // After a reset the host (a KVM behind a hub) can miss the brief disconnect and never
  // re-enumerate us. Drop the D+ pull-up for a while, like unplugging the cable.
  delay(200);
  tud_disconnect();
  delay(USB_DETACH_MS);
  tud_connect();
}

bool keyboardMounted() {
  return mounted;
}

static void tapKey(uint8_t usage) {
  Keyboard.press(usage);
  delay(KEY_HOLD_MS);
  Keyboard.release(usage);
  delay(KEY_GAP_MS);
}

bool typeSequence(uint8_t modifier, const uint8_t *keys, size_t count) {
  if (!mounted || count > MAX_SEQ_KEYS) return false;
  tapKey(modifier);
  tapKey(modifier);
  for (size_t i = 0; i < count; i++) tapKey(keys[i]);
  Keyboard.releaseAll();
  return true;
}
