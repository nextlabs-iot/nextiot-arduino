#include "NextIoTSetup.h"
#include "NextIoTProtocol.h"

#if NEXTIOT_HAS_PORTAL
#include <DNSServer.h>
#if NEXTIOT_ESP8266
#include <ESP8266WebServer.h>
using NextIoTWebServer = ESP8266WebServer;
#else
#include <WebServer.h>
using NextIoTWebServer = WebServer;
#endif

// Made only by openPortal(), which only portal() refers to.
struct NextIoTPortal {
  NextIoTWebServer web{80};
  DNSServer dns;
};
#else
struct NextIoTPortal {};
#endif


namespace {

const uint32_t kWifiGiveUpMs = 60000;  // then the portal opens

void deletePortal(NextIoTPortal* portal) { delete portal; }

// What "nextiot reset" forgets: the connection, and where the CAs came from,
// so the sketch's own CA applies again.
const char* const kConnectionKeys[] = {
    NextIoTKeys::kServer, NextIoTKeys::kDeviceId, NextIoTKeys::kSecret, NextIoTKeys::kCa,
    NextIoTKeys::kCaRemote, NextIoTKeys::kMqttCa, NextIoTKeys::kMqttCaRemote,
    NextIoTKeys::kWifiSsid, NextIoTKeys::kWifiPassword, NextIoTKeys::kWifiSetup, NextIoTKeys::kWifiSketch,
    NextIoTKeys::kWifiTrial, NextIoTKeys::kWifiPrevSsid, NextIoTKeys::kWifiPrevPass,
};

bool validServer(const String& url) {
  return url.startsWith("https://") || url.startsWith("http://");
}

// Splits a line into words; "double quotes" keep spaces together, for Wi-Fi
// names such as "Office 2".
std::vector<String> words(const String& line) {
  std::vector<String> out;
  String word;
  bool quoted = false, started = false;
  for (size_t i = 0; i < line.length(); ++i) {
    const char c = line[i];
    if (c == '"') {
      quoted = !quoted;
      started = true;
    } else if (c == ' ' && !quoted) {
      if (started) out.push_back(word);
      word = "";
      started = false;
    } else {
      word += c;
      started = true;
    }
  }
  if (started) out.push_back(word);
  return out;
}

String escapeHtml(const String& text) {
  String out;
  out.reserve(text.length());
  for (size_t i = 0; i < text.length(); ++i) {
    const char c = text[i];
    if (c == '&') out += "&amp;";
    else if (c == '<') out += "&lt;";
    else if (c == '>') out += "&gt;";
    else if (c == '"') out += "&quot;";
    else if (c == '\'') out += "&#39;";  // an apostrophe: the form's values are in '...'
    else out += c;
  }
  return out;
}

void restartSoon() {
  delay(500);
  nextiotRestart();
}

}  // namespace


NextIoTSetup::NextIoTSetup(NextIoTCore& iot) : iot_(iot) {
  iot_.attach(*this);
}


bool NextIoTSetup::begin() {
  if (portalEnabled_ && iot_.hasNetworkCheck()) {
    // The phone page is a Wi-Fi network of its own, and this device keeps
    // its radio off (see NextIoTCore::setNetworkCheck()).
    portalEnabled_ = false;
    iot_.log(NextIoTCore::Warn, "The phone setup page needs Wi-Fi, which this device leaves off: use the Serial setup");
  }
  // Not set up (or set up wrongly, such as a server URL without https://),
  // or no network to join: the phone is the way to fix it.
  if (portalEnabled_ && (!iot_.ready() || (iot_.wifiManaged() && iot_.wifiSsid().length() == 0))) {
    (this->*open_)();
  }
  return true;
}


void NextIoTSetup::always() {
  if (serial_) handleSerial();
  if (!portalEnabled_) return;
  // A network that could not be opened is tried again a minute later, not on
  // every pass of loop().
  if (!portalOpen_ && iot_.wifiManaged() && iot_.wifiDownMs() > kWifiGiveUpMs &&
      (portalTriedAt_ == 0 || millis() - portalTriedAt_ >= kWifiGiveUpMs)) {
    (this->*open_)();
  }
  if (portalOpen_) (this->*handle_)();
}


// ---------------------------------------------------------------------------
// Serial Monitor
// ---------------------------------------------------------------------------

void NextIoTSetup::serial(Stream& stream) {
  serial_ = &stream;
  // A Wi-Fi network set over Serial is joined by the library (none on a
  // device online through the sketch's network check).
  if (!iot_.hasNetworkCheck()) iot_.manageWifi();
}


void NextIoTSetup::handleSerial() {
  while (serial_->available()) {
    const char c = static_cast<char>(serial_->read());
    if (c == '\r') continue;
    if (c != '\n') {
      if (serialLine_.length() < 600) serialLine_ += c;
      continue;
    }
    String line = serialLine_;
    serialLine_ = "";
    line.trim();
    if (serialCaOpen_) {
      // Collecting a pasted certificate, line by line.
      if (line.length()) serialCa_ += line + "\n";
      if (line == "-----END CERTIFICATE-----") {
        serialCaOpen_ = false;
        NextIoTSettings::put(NextIoTKeys::kCa, serialCa_);
        serial_->println(F("NextIoT: CA saved. Type 'nextiot restart' to use it."));
        serialCa_ = "";
      }
      continue;
    }
    if (line.startsWith("nextiot")) runSerialCommand(line);
  }
}


void NextIoTSetup::runSerialCommand(const String& line) {
  const std::vector<String> args = words(line);
  const String command = args.size() > 1 ? args[1] : String("help");
  Stream& out = *serial_;
  bool saved = false;
  NextIoTUplink* uplink = iot_.uplink();

  if (command == "show") {
    out.println(F("NextIoT settings on this device:"));
    out.print(F("  server   ")); out.println(NextIoTSettings::get(NextIoTKeys::kServer, "(not set)"));
    out.print(F("  device   ")); out.println(NextIoTSettings::get(NextIoTKeys::kDeviceId, "(not set)"));
    out.print(F("  secret   ")); out.println(NextIoTSettings::get(NextIoTKeys::kSecret).length() ? F("(set)") : F("(not set)"));
    out.print(F("  CA       ")); out.println(iot_.caPem().length() ? F("(set: server verified)") : F("(none: encrypted, server not verified)"));
    if (iot_.hasNetworkCheck()) {
      out.println(F("  network  the sketch's own (Wi-Fi off)"));
    } else {
      out.print(F("  Wi-Fi    ")); out.println(NextIoTSettings::get(NextIoTKeys::kWifiSsid, "(not set)"));
    }
    out.print(F("  online   ")); out.println(iot_.networkConnected() ? F("yes") : F("no"));
    out.print(F("  selected ")); out.println(uplink ? F("MQTT") : F("HTTP(S)"));
    if (uplink) { out.print(F("  fallback ")); out.println(uplink->fallback() ? F("HTTP(S) enabled") : F("off")); }
    out.print(F("  last sent ")); out.println(iot_.lastTransport().length() ? iot_.lastTransport() : String("not confirmed yet"));
    out.print(F("  outbox   ")); out.print(iot_.queued());
    out.print(F(" readings, ")); out.print(static_cast<unsigned long>((iot_.outboxBytes() + 512) / 1024));
    out.print(F(" KB of RAM, ")); out.print(static_cast<unsigned long>(nextiotFreeHeap() / 1024)); out.println(F(" KB free"));
    if (iot_.networkConnected() && !iot_.hasNetworkCheck()) { out.print(F("  signal   ")); out.print(iot_.wifiRssi()); out.println(F(" dBm")); }
    out.print(F("  dropped  ")); out.println(iot_.droppedSamples());
    if (uplink && uplink->error().length()) { out.print(F("  MQTT error ")); out.println(uplink->error()); }
    if (iot_.queueError().length()) { out.print(F("  outbox error ")); out.println(iot_.queueError()); }
    out.print(F("  time     ")); out.println(iot_.timeIsSet() ? iot_.timestamp() : String(F("(not set yet)")));
    if (iot_.lastError().length()) {
      out.print(F("  problem  ")); out.println(iot_.lastError());
    }
  } else if (command == "wifi" && iot_.hasNetworkCheck()) {
    out.println(F("NextIoT: this device is online through the sketch's own network and leaves Wi-Fi off."));
  } else if (command == "wifi" && args.size() >= 3) {
    NextIoTSettings::put(NextIoTKeys::kWifiSsid, args[2]);
    if (args.size() > 3 && args[3].length()) NextIoTSettings::put(NextIoTKeys::kWifiPassword, args[3]);
    else NextIoTSettings::remove(NextIoTKeys::kWifiPassword);  // an open network
    NextIoTSettings::put(NextIoTKeys::kWifiSetup, "1");  // wins over the sketch's network
    saved = true;
  } else if (command == "server" && args.size() == 3) {
    if (!validServer(args[2])) {
      out.println(F("NextIoT: the server must start with https:// or http:// (e.g. https://iot.example.org/api/v1)"));
    } else {
      NextIoTSettings::put(NextIoTKeys::kServer, args[2]);
      saved = true;
    }
  } else if (command == "device" && args.size() == 4) {
    NextIoTSettings::put(NextIoTKeys::kDeviceId, args[2]);
    NextIoTSettings::put(NextIoTKeys::kSecret, args[3]);
    saved = true;
  } else if (command == "ca" && args.size() == 3 && args[2] == "clear") {
    NextIoTSettings::remove(NextIoTKeys::kCa);
    saved = true;
  } else if (command == "ca" && args.size() == 2) {
    serialCaOpen_ = true;
    serialCa_ = "";
    out.println(F("NextIoT: paste the CA certificate (PEM) now; it is saved at -----END CERTIFICATE-----."));
  } else if (command == "reset") {
    for (const char* key : kConnectionKeys) NextIoTSettings::remove(key);
    out.println(F("NextIoT: connection settings removed. Type 'nextiot restart'."));
  } else if (command == "restart") {
    out.println(F("NextIoT: restarting."));
    restartSoon();
  } else {
    out.println(F("NextIoT setup commands:"));
    out.println(F("  nextiot show                      what this device has"));
    if (!iot_.hasNetworkCheck()) {
      out.println(F("  nextiot wifi \"<name>\" \"<password>\"  Wi-Fi network (no password = open network)"));
    }
    out.println(F("  nextiot server <url>              e.g. https://iot.example.org/api/v1"));
    out.println(F("  nextiot device <id> <secret>      from Devices > the device > Credentials"));
    out.println(F("  nextiot ca                        then paste the CA certificate"));
    out.println(F("  nextiot ca clear                  stop verifying the server"));
    out.println(F("  nextiot reset                     forget all of the above"));
    out.println(F("  nextiot restart                   restart and use the new settings"));
  }
  if (saved) out.println(F("NextIoT: saved. Type 'nextiot restart' to use it."));
}


// ---------------------------------------------------------------------------
// Phone setup portal
// ---------------------------------------------------------------------------

void NextIoTSetup::portal(const char* apName, const char* apPassword) {
#if !NEXTIOT_HAS_PORTAL
  (void)apName;
  (void)apPassword;
  iot_.setError("The phone setup page is not available on this board: use the Serial setup");
  if (iot_.logsToSerial()) Serial.println(String("NextIoT: ") + iot_.lastError());
  return;
#endif
  portalEnabled_ = true;
  open_ = &NextIoTSetup::openPortal;
  handle_ = &NextIoTSetup::handlePortal;
  portalName_ = apName && apName[0] ? apName : "NextIoT-Setup";
  // A WPA2 password needs 8 characters; a shorter one would stop the network
  // from starting, so it is left open instead.
  portalPassword_ = apPassword && strlen(apPassword) >= 8 ? apPassword : "";
  if (!iot_.hasNetworkCheck()) iot_.manageWifi();
}


void NextIoTSetup::openPortal() {
#if NEXTIOT_HAS_PORTAL
  if (portalOpen_ || iot_.hasNetworkCheck()) return;
  portalTriedAt_ = nextiotStamp(millis());
  WiFi.mode(WIFI_AP_STA);
  // A password shorter than 8 characters, or a radio that will not start an
  // access point: say so, rather than claim a network nobody can see.
  if (!WiFi.softAP(portalName_.c_str(), portalPassword_.length() ? portalPassword_.c_str() : nullptr)) {
    iot_.setError(String("Could not open the setup network \"") + portalName_ +
                  "\" (a password needs 8 characters or more)");
    if (iot_.logsToSerial()) Serial.println(String("NextIoT: ") + iot_.lastError());
    WiFi.mode(WIFI_STA);
    return;
  }
  portalOpen_ = true;
  iot_.setSlowWifiRetry(true);
  const IPAddress address = WiFi.softAPIP();

  // Every name points to the device, so the phone shows the form by itself.
  server_ = std::unique_ptr<NextIoTPortal, void (*)(NextIoTPortal*)>(new NextIoTPortal(), deletePortal);
  server_->dns.start(53, "*", address);

  server_->web.on("/", HTTP_GET, [this]() {
    String page;
    page.reserve(3000);
    page += F("<!doctype html><html><head><meta charset='utf-8'>"
              "<meta name='viewport' content='width=device-width,initial-scale=1'>"
              "<title>NextIoT setup</title><style>"
              "body{font-family:system-ui,sans-serif;max-width:480px;margin:0 auto;padding:16px;color:#1f2937}"
              "h1{font-size:20px}label{display:block;margin:14px 0 4px;font-size:14px;font-weight:600}"
              "input,textarea{width:100%;box-sizing:border-box;padding:10px;font-size:16px;border:1px solid #cbd5e1;border-radius:8px}"
              "textarea{height:120px;font-family:monospace;font-size:12px}small{color:#64748b}"
              "button{margin-top:20px;width:100%;padding:12px;font-size:16px;border:0;border-radius:8px;background:#2563eb;color:#fff}"
              "</style></head><body><h1>NextIoT setup</h1>"
              "<p><small>Device ");
    page += escapeHtml(iot_.deviceId().length() ? iot_.deviceId() : String("(not set)"));
    page += F(". Leave a field empty to keep what the device has.</small></p>");
    if (iot_.lastError().length() && !iot_.ready()) {
      page += F("<p><small>Problem: ");
      page += escapeHtml(iot_.lastError());
      page += F("</small></p>");
    }
    page += F("<form method='post' action='/save'>"
              "<label>Wi-Fi name</label><input name='wifi_ssid' value='");
    page += escapeHtml(iot_.wifiSsid());
    page += F("'><label>Wi-Fi password</label><input name='wifi_password' type='password' autocomplete='off'>"
              "<label><input type='checkbox' name='wifi_open' value='1' style='width:auto'> "
              "Open network (no password)</label>"
              "<label>NextIoT server</label><input name='server_url' placeholder='https://iot.example.org/api/v1' value='");
    page += escapeHtml(iot_.serverUrl());
    page += F("'><label>Device ID</label><input name='device_id' value='");
    page += escapeHtml(iot_.deviceId());
    page += F("'><label>Device secret</label><input name='device_secret' type='password' autocomplete='off'>"
              "<label>CA certificate <small>(optional)</small></label>"
              "<textarea name='ca_pem' placeholder='-----BEGIN CERTIFICATE-----'></textarea>"
              "<button type='submit'>Save and restart</button></form></body></html>");
    server_->web.send(200, "text/html", page);
  });
  server_->web.on("/save", HTTP_POST, [this]() {
    String server = server_->web.arg(NextIoTKeys::kServer);
    server.trim();
    if (server.length() && !validServer(server)) {
      server_->web.send(400, "text/html",
                        String(F("<!doctype html><meta name='viewport' content='width=device-width'>"
                                 "<p style='font-family:system-ui;padding:16px'>The server must start with https:// "
                                 "or http://. <a href='/'>Back</a></p>")));
      return;
    }
    const char* const plain[] = {NextIoTKeys::kServer, NextIoTKeys::kDeviceId, NextIoTKeys::kSecret, NextIoTKeys::kCa};
    for (const char* key : plain) {
      String value = server_->web.arg(key);
      value.trim();
      if (value.length()) NextIoTSettings::put(key, value);
    }
    String ssid = server_->web.arg(NextIoTKeys::kWifiSsid), password = server_->web.arg(NextIoTKeys::kWifiPassword);
    ssid.trim();
    password.trim();
    if (ssid.length()) {
      // An empty password keeps the saved one only for the same network and
      // only while "open network" is not ticked; a new network without a
      // password is an open one.
      const String savedSsid = NextIoTSettings::get(NextIoTKeys::kWifiSsid);
      const String savedPassword = NextIoTSettings::get(NextIoTKeys::kWifiPassword);
      const NextIoTWifiChoice wifi = nextiotChooseWifi(ssid.c_str(), password.c_str(),
          savedSsid.c_str(), savedPassword.c_str(), !server_->web.hasArg("wifi_open"));
      const String chosenPassword = wifi.password;
      NextIoTSettings::put(NextIoTKeys::kWifiSsid, ssid);
      if (chosenPassword.length()) NextIoTSettings::put(NextIoTKeys::kWifiPassword, chosenPassword);
      else NextIoTSettings::remove(NextIoTKeys::kWifiPassword);
      NextIoTSettings::put(NextIoTKeys::kWifiSetup, "1");  // wins over the sketch's network
    }
    server_->web.send(200, "text/html",
                      String(F("<!doctype html><meta name='viewport' content='width=device-width'>"
                               "<p style='font-family:system-ui;padding:16px'>Saved. The device restarts and joins your Wi-Fi.</p>")));
    restartSoon();
  });
  server_->web.onNotFound([this]() {
    server_->web.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
    server_->web.send(302, "text/plain", "");
  });
  server_->web.begin();
  const String message = String("Setup: join the Wi-Fi \"") + portalName_ + "\" from a phone";
  iot_.setError(message);
  if (iot_.logsToSerial() || serial_) Serial.println(String("NextIoT: ") + message + " (http://" + address.toString() + ")");
#endif
}


void NextIoTSetup::handlePortal() {
#if NEXTIOT_HAS_PORTAL
  server_->dns.processNextRequest();
  server_->web.handleClient();
  // Wi-Fi came back and the device is set up: close the network again.
  if (iot_.ready() && iot_.networkConnected()) {
    server_->web.stop();
    server_->dns.stop();
    server_.reset();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    portalOpen_ = false;
    iot_.setSlowWifiRetry(false);
    iot_.setError("");
  }
#endif
}
