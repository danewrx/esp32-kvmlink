#include "device/recovery_help.h"

#include "core/board.h"
#include "core/config.h"
#include "core/json_util.h"
#include "device/hold_tracker.h"

static String holdInstruction(uint32_t holdMs, const char *ledColour) {
  String text = String("Hold the ") + BOARD_BOOT_BUTTON_NAME + " button for " + String((unsigned long)(holdMs / 1000)) +
                " seconds";
#if BOARD_STATUS_LED_KIND == BOARD_LED_RGB
  text += String(" until the LED turns ") + ledColour;
#elif BOARD_STATUS_LED_KIND == BOARD_LED_GPIO
  (void)ledColour;
  text += " until the LED lights";
#else
  (void)ledColour;
#endif
  text += ", then let go.";
  return text;
}

static void appendString(String &out, const char *key, const String &value) {
  out += String("\"") + key + "\":\"";
  appendJsonEscaped(out, value.c_str());
  out += "\"";
}

static void appendOption(String &out, const String &title, const String &steps, const String &effect) {
  out += "{";
  appendString(out, "title", title);
  out += ",";
  appendString(out, "steps", steps);
  out += ",";
  appendString(out, "effect", effect);
  out += "}";
}

String recoveryHelpJson(const String &setupNetwork) {
  String after = "The KVM restarts";
#if BOARD_STATUS_LED_KIND != BOARD_LED_NONE
  after += " after the LED flashes green";
#endif
  after += ". Join the Wi-Fi network called " + setupNetwork + " and create a new admin account on the page that opens.";
#if SETUP_AP_PASSWORD_ENABLED
  after += " That network is password protected: use the setup password set when the firmware was built.";
#endif

  String out = "{";
  appendString(out, "title", "Forgot your password?");
  out += ",";
  appendString(out, "intro",
               "Passwords cannot be recovered, but you can reset the accounts from the KVM itself. "
               "You need to be next to it.");
  out += ",\"options\":[";
  appendOption(out, "Reset the accounts", holdInstruction(RECOVERY_HOLD_ACCOUNTS_MS, "amber"),
               "Removes all accounts and API keys. The Wi-Fi settings are kept.");
  out += ",";
  appendOption(out, "Reset everything", holdInstruction(RECOVERY_HOLD_ALL_MS, "red"),
               "Removes all accounts, API keys and the Wi-Fi settings.");
  out += "],";
  appendString(out, "after", after);
  out += "}";
  return out;
}
