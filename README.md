# NextIoT for Arduino

[![CI](https://github.com/nextlabs-iot/nextiot-arduino/actions/workflows/ci.yml/badge.svg)](https://github.com/nextlabs-iot/nextiot-arduino/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/nextlabs-iot/nextiot-arduino?sort=semver)](https://github.com/nextlabs-iot/nextiot-arduino/releases)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Connects an ESP32, ESP8266, Raspberry Pi Pico W or Arduino UNO R4 WiFi to
NextIoT with one object. It sends timestamped
values, lets dashboard switches drive pins, runs commands, sends logs, takes
settings from the console, and installs signed firmware updates over the air.

The library is the same for every NextIoT installation and every project:
nothing about a server is built into it. The sketch, or the device itself
(set up over Serial or from a phone), says where the server is and which
device this is.

```cpp
#include <NextIoT.h>

NextIoT iot("https://iot.example.org/api/v1", "pump-001", "DEVICE-SECRET");

void setup() {
  iot.setWifi("my-wifi", "my-password");
  iot.setTimezone("UTC+4");
  iot.bindOutput("led", 2);          // a dashboard switch on "led" drives GPIO 2
  iot.begin();
}

void loop() {
  iot.loop();
  static unsigned long last = 0;
  if (millis() - last >= 30000) {
    last = millis();
    iot.send("temperature", 23.5);
  }
}
```

## Contents

1. [How it works](#1-how-it-works)
2. [Install](#2-install)
3. [What you need](#3-what-you-need)
4. [Quick start](#4-quick-start)
5. [What the device remembers](#5-what-the-device-remembers)
6. [Connecting: Wi-Fi, HTTP(S) or MQTT](#6-connecting-wi-fi-https-or-mqtt)
7. [The CA certificate](#7-the-ca-certificate)
8. [Sending data](#8-sending-data)
9. [Time and time zones](#9-time-and-time-zones)
10. [Offline: the queue](#10-offline-the-queue)
11. [Commands and dashboard controls](#11-commands-and-dashboard-controls)
12. [Settings from the console](#12-settings-from-the-console)
13. [Logs](#13-logs)
14. [Updates over the air](#14-updates-over-the-air)
15. [One firmware for many devices](#15-one-firmware-for-many-devices)
16. [Setting a device up without changing code](#16-setting-a-device-up-without-changing-code)
17. [Battery devices: deep sleep](#17-battery-devices-deep-sleep)
18. [What loop() does](#18-what-loop-does)
19. [API reference](#19-api-reference)
20. [Wire protocol](#20-wire-protocol)
21. [Troubleshooting](#21-troubleshooting)
22. [Limits](#22-limits)
23. [Radio sensors (ESP-NOW)](#23-radio-sensors-esp-now)

## 1. How it works

```
 sketch ── NextIoT object ──┬── HTTP(S) ──> NextIoT API   data, commands, logs, time, updates
                            └── MQTT ─────> NextIoT broker  data and commands (optional)
```

- **Device ID and secret** identify the device on every request (and as the
  MQTT user name and password). Both come from the device's page in NextIoT.
- **`begin()`** reads the settings, starts Wi-Fi, and prepares updates. It
  never blocks waiting for the network.
- **`loop()`** does everything that takes time: keeps Wi-Fi and MQTT up, sets
  the clock, fetches and runs commands, retries what could not be sent, sends
  logs and heartbeats, and checks for updates. Call it often and keep the
  rest of `loop()` free of long `delay()`s.
- Nothing a value, command or log needs is lost while the server is
  unreachable: values and logs wait on the device, commands wait on the
  server.

## 2. Install

1. Arduino IDE: **Tools > Manage Libraries...**, search for **NextIoT** and
   install **NextIoT** (Arduino CLI: `arduino-cli lib install NextIoT`).
2. Or download the zip, from **NextIoT > Libraries > NextIoT for Arduino**
   or from the [releases](https://github.com/nextlabs-iot/nextiot-arduino/releases), and add it with
   **Sketch > Include Library > Add .ZIP Library...**
3. Boards: *esp32* by Espressif 3.x, *esp8266* 3.1, *Raspberry Pi
   Pico/RP2040/RP2350* by Earle F. Philhower 6.5 or newer (Pico W, Pico 2 W),
   or *Arduino UNO R4 Boards* 1.6 or newer (UNO R4 WiFi). What each board can
   do: [Boards](#boards).
4. Start from **File > Examples > NextIoT**.

No library from anyone else is needed: JSON, the MQTT client and the Ed25519
signature check are part of this library; the rest comes with the board
package.

### PlatformIO

The library is also a PlatformIO library (it carries `library.json`). Name
its repository and release in `platformio.ini`, or put the zip in the
project (for example in `lib/`):

```ini
[env:esp8266]
platform = espressif8266
board = nodemcuv2
framework = arduino
lib_deps = https://github.com/nextlabs-iot/nextiot-arduino.git#0.8.1
; or: lib_deps = file://lib/nextiot-arduino-0.8.1.zip
```

ESP32 needs Arduino-ESP32 3.x. PlatformIO's own `espressif32` platform still
ships 2.x, so use a platform with 3.x (the community
[pioarduino](https://github.com/pioarduino/platform-espressif32) one).
With the modules, list each one the sketch uses (NextIoT Core first).

The UNO R4 WiFi is PlatformIO's `renesas-ra` platform (`board = uno_r4_wifi`).
The Pico W core above is not in PlatformIO's own `raspberrypi` platform; it
comes with the community
[platform-raspberrypi](https://github.com/maxgerhardt/platform-raspberrypi)
(`board = rpipicow`, `board_build.core = earlephilhower`,
`board_build.filesystem_size = 1m`).

### Boards

| | ESP32 | ESP8266 | Pico W, Pico 2 W | UNO R4 WiFi |
|---|---|---|---|---|
| Data, outbox, logs, commands, settings, MQTT | yes | yes | yes | yes |
| Set-up over Serial | yes | yes | yes | yes |
| Set-up from a phone | yes | yes | yes | no |
| CA changes from the console | yes | yes | yes | yes |
| Updates over the air | yes, with rollback | yes | not yet | not yet |
| Deep sleep | yes | yes | no | no |
| Online without Wi-Fi (`setNetworkCheck()`) | yes: Ethernet | a network on its TCP/IP stack (not tested) | a network on its TCP/IP stack (not tested) | no: connections go through the Wi-Fi chip |
| HTTPS without a CA | encrypted, not verified | encrypted, not verified | encrypted, not verified | verified against the Wi-Fi chip's public CAs |
| Remembers its settings in | NVS | LittleFS | LittleFS | data flash (Preferences) |

- **Pico W, Pico 2 W:** pick a **Flash Size** with a file system (Tools >
  Flash Size, for example *2MB (Sketch: 1MB, FS: 1MB)*). The default, *no
  FS*, leaves nowhere to remember anything: values from the sketch still
  work, but nothing set over Serial or a phone, and no outbox in flash.
- **UNO R4 WiFi:** its Wi-Fi chip does the TLS and cannot skip checking the
  server. Without `setCACert()` it checks against its own list of public CAs,
  so a server whose certificate comes from a public CA (such as Let's
  Encrypt) needs nothing, and a server with a private CA needs its CA. Joining
  Wi-Fi blocks `loop()` for up to about 10 seconds while it tries. The clock
  comes from NextIoT's answers only (no NTP).
- On a board without updates or deep sleep, `enableOta()` and `sleep()` say
  so in `lastError()` and change nothing.

### All in one, or modules

This library holds everything. Where space is short (an ESP32-C3 with a
large sketch), the same code also comes as separate libraries, and a sketch
includes only what it uses:

| Library | Adds | Header | Here |
|---|---|---|---|
| NextIoT Core | Wi-Fi, HTTPS, time, values, outbox, logs, heartbeats, deep sleep | `NextIoTCore.h` | the `NextIoT` object itself |
| NextIoT Control | Switches, your own commands, settings, restart | `NextIoTControl.h` | `bindOutput()`, `onCommand()`, ... |
| NextIoT MQTT | Data and commands over MQTT | `NextIoTMqtt.h` | `useMqtt()` |
| NextIoT OTA | Signed updates, CA changes from the console | `NextIoTOta.h` | `enableOta()` |
| NextIoT Setup | Set-up over Serial or a phone | `NextIoTSetup.h` | `enableSerialSetup()`, `enableSetupPortal()` |
| NextIoT Radio | Encrypted ESP-NOW sensors | `NextIoTRadio.h` | `#include <NextIoTRadio.h>` |

With the modules a sketch declares the core and then each module with it:

```cpp
#include <NextIoTCore.h>
#include <NextIoTControl.h>

NextIoTCore iot("https://iot.example.org/api/v1", "pump-001", "DEVICE-SECRET");
NextIoTControl control(iot);        // control.bindOutput("led", 2); ...
```

Install either this library or the modules, not both: they share file names.
This library links only what the sketch calls too, so it is the simplest
choice wherever it fits.

| Example | Shows |
|---|---|
| SendData | Wi-Fi, time zone and values: the smallest sketch |
| DashboardControls | Switches on pins, a slider and a button with your own code |
| OfflineBuffer | Readings with their real time, kept while offline |
| Mqtt | Data and commands over MQTT |
| Logs | Lines on the device's Logs tab |
| RemoteConfig | Settings changed from the console |
| OtaUpdate | Signed updates with rollback |
| OneFirmwareManyDevices | One `.bin` for a fleet, set up over Serial or a phone |
| DeepSleep | Wake, measure, send, sleep |
| VerifiedServer | When and how to use a CA certificate |

## 3. What you need

| Value | Where to find it | Needed for |
|---|---|---|
| Server URL | The address devices reach NextIoT at, ending in `/api/v1` | always |
| Device ID | NextIoT > Devices > the device | always |
| Device secret | The device page > Credentials > New secret (shown once) | always |
| CA certificate | See [the CA certificate](#7-the-ca-certificate) | verifying the server (optional) |
| Project key | NextIoT > Firmware > the project | updates, unless the device's profile sets the project |
| MQTT host and port | The device page > Connect > MQTT | MQTT only |

## 4. Quick start

1. In NextIoT, create the device and issue a secret (Devices > New device;
   the device page > Credentials > New secret).
2. Open **File > Examples > NextIoT > SendData**, fill in Wi-Fi,
   the server URL, the device ID and the secret.
3. Upload and open the Serial Monitor (115200). Within a few seconds the
   device page shows it online with its values.
4. Add a dashboard for the device; a switch on a key you `bindOutput()` drives
   that pin.
5. For updates, add `NEXTIOT_FIRMWARE_VERSION` and `enableOta()` (section 14).

## 5. What the device remembers

Everything the library is given is kept in flash that updates never
overwrite (NVS on ESP32, LittleFS on ESP8266 and the Pico, data flash on
the UNO R4):

| Kept | Given by | Key |
|---|---|---|
| Server URL, device ID, secret | constructor, Serial, phone | `server_url`, `device_id`, `device_secret` |
| CA for the server | `setCACert()`, Serial, phone, Certificates page | `ca_pem` |
| CA for the MQTT broker | `useMqtt(..., ca)`, Certificates page | `mqtt_ca` |
| Wi-Fi network and password | `setWifi()`, Serial, phone, `set_wifi` command | `wifi_ssid`, `wifi_password` (`wifi_setup`, `wifi_sketch`, `wifi_trial`, `wifi_prev_*`) |
| Settings from the console | `set_config` command | `config` |
| Output states | `bindOutput(..., restoreOnBoot = true)` | `o_<key>` |
| Update signing key, check interval, pending boot | the update client | `ota_*` |

The rule for every value given in the sketch:

- **A non-empty value** is saved and used. It wins over a saved one.
- **`""`** means "use what this device has saved".

So a sketch with `""` works on any device that was set up once, and one
firmware serves a whole fleet (section 15).

Wi-Fi is the exception, twice:

- **A network set on the device wins over the sketch's.** One set over
  Serial, on the phone page or with the `set_wifi` command stays after a
  restart, so Wi-Fi changes without new firmware. Firmware whose
  `setWifi()` names a different network wins again: the newest change
  counts. (Only a fingerprint of the sketch's network is saved to tell.)
- **The password goes with its network.** When the sketch's network is used,
  its password is used as given, and `""` (or none) means an open network,
  never "the saved password". `setWifi("", "")` uses the saved network and
  its password.

## 6. Connecting: Wi-Fi, HTTP(S) or MQTT

### Wi-Fi

`setWifi(ssid, password)` lets the library join Wi-Fi and rejoin it when it
drops (a 30 s attempt timeout, then an explicit disconnect before retry;
60 s while the setup portal is open). Without it, the sketch connects Wi-Fi
itself and the library waits until it is up. With the Serial or phone setup
enabled, the library manages Wi-Fi too.

An open network (no password) needs no password argument:

```cpp
iot.setWifi("Cafe Guest");      // same as setWifi("Cafe Guest", "")
```

To move a device to another network from the console, opt in with
`allowRemoteWifi()` and send the `set_wifi` command,
`{"ssid": "Office 2", "password": "..."}`. The device saves it and joins
it without a restart, so readings waiting to be sent stay. If it cannot
join it within 90 s it goes back to the network it had and logs a warning,
so a mistyped password never leaves it out of reach.
`switchWifi(ssid, password)` does the same from the sketch. The console
never shows the password, and forgets it once the device has answered.

`wifiRssi()` is the signal in dBm (0 while not connected).

### Online without Wi-Fi: Ethernet

A device online some other way, first of all an ESP32 on Ethernet, tells
the library how to see that it is online, before `begin()`:

```cpp
#include <ETH.h>
#include <bootloader_random.h>

bool ethernetOnline() { return ETH.connected() && ETH.hasIP(); }

void setup() {
  bootloader_random_enable();   // TLS needs random numbers; see below
  ETH.begin(ETH_PHY_LAN8720, 0, 23, 18, 5, ETH_CLOCK_GPIO17_OUT);
  iot.setNetworkCheck(ethernetOnline);
  iot.enableOta(nextiotFirmwareVersion(), "your-project-key");
  iot.begin();
}
```

The whole sketch is the **EthernetGateway** example. With a network check:

- The library asks the check wherever it asked Wi-Fi: sending, the outbox,
  logs, commands, MQTT, deep sleep and update checks. `networkConnected()`
  is what it says; `wifiConnected()` is the same call under its older name.
- The library never starts or configures Wi-Fi: `setWifi()` is ignored
  (with a warning in the log), the phone setup page does not open, `set_wifi`
  is refused and not listed, `nextiot wifi` over Serial is refused, and
  `switchWifi()` returns `false`. The radio stays off. That is required on an
  ESP32 that makes the Ethernet (RMII) clock itself, as on GPIO 17 above:
  Wi-Fi running beside it breaks Ethernet (ESP32 erratum CLK-3.22).
- `wifiRssi()` is 0, and an error says "Network is not connected" rather
  than Wi-Fi.
- Updates work as over Wi-Fi: the check, the download, and the first boot of
  a new build. A build that does not get online through the check within
  five minutes goes back to the one before.

**Random numbers.** TLS needs a true random source. On an ESP32 that source
comes with the radio; with the radio off, call `bootloader_random_enable()`
in `setup()`, before the first connection. It uses the ADC (and I2S), so
while it is on `analogRead()` gives no valid readings. A sketch that reads
analog inputs turns it off around the reading:

```cpp
bootloader_random_disable();
const int level = analogRead(34);
bootloader_random_enable();
```

The check is called often (every `loop()`): keep it quick, without waiting
or connecting. It may be any network the board's TCP/IP stack carries. On
the UNO R4 WiFi every connection goes through its Wi-Fi chip, so there it
can only be Wi-Fi.

### HTTP(S) or MQTT

Everything goes over **HTTP(S)** unless the sketch calls `useMqtt()`:

| | HTTP(S) (default) | MQTT (`useMqtt(host, port, ca)`) |
|---|---|---|
| Values | one request per batch (up to 20 readings) | up to 10 readings, also bounded by packet bytes |
| Commands | asked for every 5 s (`setCommandPollInterval`) | arrive at once |
| Answers to commands | HTTP | MQTT, with HTTP confirmation/retry |
| Logs, time, updates, command list | HTTP(S) | HTTP(S) |
| Best for | few values, simple networks | frequent values, instant controls |

```cpp
iot.useMqtt("mqtt.example.org", 8883, BROKER_CA);   // encrypted, broker verified
iot.useMqtt("mqtt.example.org", 8883);              // encrypted, not verified
iot.useMqtt("192.168.1.10", 1883);                  // plain, local network only
```

The broker knows the device by its ID and secret and lets it use only its
own topics. **Since 0.5.1, MQTT telemetry is strict by default:** a disconnected
broker leaves readings in the outbox. Opt in to fallback explicitly:

```cpp
iot.setHttpFallback(true);  // before begin(): telemetry AND command polling
```

HTTPS takes over only once MQTT has been out of reach for 30 s: a broker
restart is usually over by then, and an HTTPS request is a 2 to 4 s TLS
handshake inside `loop()`. Reconnects wait 5 s, doubling up to 60 s while
attempts fail. When the broker keeps closing the connection seconds after it
opens (three times in a row), another client is almost always using the same
device ID: the broker lets only one session per ID live. The device says so
in `lastError()` and on the Logs tab, and backs off the same way. Give every
device its own ID.

Fallback does not change logs, time, command acknowledgements or OTA: these
still need the HTTP(S) server URL. `mqttError()` and `mqttState()` preserve
MQTT diagnostics even when an HTTP request succeeds. `lastTransport()` is
`mqtt`, `https`, `http`, or empty before a confirmed ingest. In NextIoT, the
device list and Overview show **Last telemetry via** and when it was observed;
Activity and Ingest batches retain each source. The server calls both HTTP
and HTTPS `HTTP(S)` because its existing source field does not distinguish TLS.
`Online` describes recent device activity, not an MQTT connection guarantee.

MQTT receipts require the updated backend/ingestor and broker ACLs shipped
with 0.5.1. Upgrade the microservice and restart its broker before updating
devices. An older backend cannot confirm receipts: the library retains data.

## 7. The CA certificate

### When is it needed?

| Address | CA | Result |
|---|---|---|
| `http://` | never | Not encrypted. Local network and development only. |
| `https://` | none | Encrypted, but the device does not check *who* answers. |
| `https://` | given | Encrypted and the server is verified. |

The CA is optional on purpose: a test bench does not need one. What it
protects is the **device secret and the commands**. Every request carries the
secret; without a CA, something on the same network that pretends to be the
server can read the secret and send the device commands of its own. Use a CA
when the device talks over the internet or a network you do not control.
OTA signatures bind the application hash and size to the signed bytes.
Before the first update, **pin the signing public key with `setOtaKey()` or
configure a verified HTTPS CA**. An unverified connection cannot establish
the first trust key. A broker CA is separate from the HTTPS server CA.

### Where to get it

- **The server (HTTPS):** the *root* certificate of the server's certificate.
  Open NextIoT in a browser > padlock > certificate > the top certificate >
  export as PEM. For Let's Encrypt it is *ISRG Root X1*. Or run
  `openssl s_client -connect iot.example.org:443 -showcerts`.
- **The MQTT broker:** the device page > Connect > MQTT > *Download CA
  certificate*. NextIoT runs its own CA for the broker.

Administrators keep CAs on NextIoT's **Certificates** page (permission
*CA Certificates*): *Fetch from server* takes the root of the certificate a
server presents (checked against the public CAs browsers trust), *Upload*
keeps one you have, and *Generate CA* makes a private CA that also issues the
server certificate for a host without a public one. The broker CA is listed
there too.

Give it to a device with `setCACert(pem)` (or the third argument of
`useMqtt`), the Serial command `nextiot ca`, the phone setup, or **from the
Certificates page** (next section). `serverVerified()` says whether the server
is checked.

### Changing the CA of devices from the console

Certificates > a CA > **Send** sends the devices you pick a `set_ca` command
(*Stop verifying on devices* sends "no CA"). Each device then:

1. fetches the CA from NextIoT (`/device-ca`), **signed with the update
   signing key** it pins: a CA can only ever come from this NextIoT, even to
   a device that does not verify the server yet;
2. tries it: it reaches the server (or reconnects to the broker) through the
   new CA;
3. keeps it only if that worked, otherwise keeps the old one and answers why.

So a wrong CA cannot cut a device off. The device tells NextIoT which CA it
uses when it starts (a hash, not the certificate), and the Certificates page
and each device page show it. Commands wait an hour for devices that are
offline.

### How long it lasts, and changing hosts

The device checks the server's certificate against the **root** CA, not
against the server's own certificate. So:

- The server's own certificate can be renewed (Let's Encrypt every 90 days,
  the broker's every ~2 years) without touching any device.
- The host name can change, as long as the new certificate comes from the
  same root CA. The device needs the new server URL (sketch, Serial, phone,
  or an update that carries it), not a new CA.
- Root CAs last long: ISRG Root X1 until 2035, NextIoT's broker CA 10 years
  from its creation.

Only replacing the root CA itself needs a new CA on the devices. Plan it
like this: a PEM may hold **more than one certificate**, so upload the old
and the new root as one CA and send it to the devices ahead of the change;
both are trusted until the old one is retired, then send the new one alone.

## 8. Sending data

```cpp
iot.add("temperature", 23.5);   // values measured together...
iot.add("humidity", 61);
iot.send();                     // ...go as one reading

iot.send("level_cm", 112.4);    // one value
```

- Values: numbers, `true`/`false`, or text (up to the server's text limit).
  Keys are the metric names on the device page and in dashboards.
- `send()` returns `true` when NextIoT accepted everything; otherwise
  `lastError()` says why, and the values stay queued (section 10). MQTT sending
  waits up to 1.5 s for a backend receipt; a slower receipt leaves `send()`
  returning false with the batch still pending. Keep calling `loop()`; the matching receipt clears
  that batch. A socket write alone never clears it. HTTP replies are also
  checked for the batch ID, `accepted` status and nonzero stored readings.
  Quarantined batches and batches with warnings stay available for review;
  after investigating them, `discardQueued()` explicitly removes waiting data.
  Batch IDs stay unchanged on retry/fallback so lost responses do not duplicate data.
- NaN, infinity and readings dated more than 5 minutes ahead of the server
  are refused by the server.
- `heartbeat()` shows the device online without data;
  `setHeartbeatInterval(60)` sends one every minute from `loop()`.

### Units (optional)

Say which unit a value is in, once for the key or with the value:

```cpp
iot.setUnit("temperature", "°C");      // in setup(): every temperature is °C
iot.add("pressure", 1013, "hPa");      // or with one value
iot.send("tank", 300.0, "K");          // send() takes one too
```

Without a unit, the metric's unit on NextIoT is meant (Metric Catalog). With
one, NextIoT keeps every reading of a metric in the metric's own unit:

- a metric with no unit yet takes the first unit it is sent in;
- another unit of the same quantity is converted (300 K is stored as
  26.85 °C; °F, K, hPa/bar/psi, mV/kV, W/kW, cm/m, km/h... are known), and
  the value as sent is kept next to it;
- a unit that cannot be converted (humidity sent in °C) is stored as sent
  and flagged on the batch -- nothing is dropped.

## 9. Time and time zones

### Where the time comes from

1. **NextIoT itself.** Every answer from the server carries the time (the
   HTTP `Date` header), and the library sets the device clock from it. A
   device that has sent nothing yet asks once (`/device-time`). No outside
   service is involved, and the clock always agrees with the server, which
   refuses readings dated in its future.
2. **NTP, as a fallback.** Only if NextIoT gave no time within 20 s of being
   online is NTP asked (`pool.ntp.org` by default). `setNtpServer("ntp.lan")`
   picks another, `setNtpServer("")` never uses NTP.

The server's time has whole seconds, which is precise enough for telemetry.
The clock is corrected when it drifts by 2 s or more.

### Time zone

```cpp
iot.setTimezone("UTC+4");      // also "UTC-03:30", "+05:30", "GMT+1"
iot.setTimezone("CET-1CEST,M3.5.0,M10.5.0/3");   // POSIX rule, with daylight saving
```

`UTC+4` means four hours *ahead* of UTC, as on a phone (the POSIX form
`<+04>-4` is written for you). The zone only changes how times are written,
for example `2026-10-15T14:05:00+04:00`: NextIoT stores UTC and shows each
viewer their own time. Without `setTimezone()` times are written in UTC.

`timeIsSet()` says whether the clock is set; `timestamp()` gives the time
now, formatted. Values added before the clock is set carry no time, and the
server stamps them when they arrive.

## 10. Offline: the queue

What cannot be sent waits on the device (in RAM by default) and goes out
with the next `send()`, or by itself from `loop()` every 30 s after a failed
send, oldest first, in batches.

The outbox keeps readings compact: each metric name and unit once, and per
reading its time and values, about 140 bytes for ten values (as JSON they
were about 430). An hour of readings every 10 s (360) takes about 50 KB on an
ESP32. Whatever `setQueueSize()` allows, the oldest unsent reading goes when
free memory falls below 48 KB (ESP32, Pico), 16 KB (ESP8266) or 4 KB (UNO
R4), so a long outage never starves TLS or the sketch. Size the outbox by
time: `setQueueSize(3600 / intervalSeconds)` keeps an hour.

```cpp
iot.setQueueSize(200);                       // readings kept (default 50; the oldest are dropped)
iot.add("level_cm", 112.4, time(nullptr));   // a separate reading at its own time
Serial.println(iot.queued());                // readings waiting
iot.setQueuePersistence(true);               // before begin(): flash outbox survives restart
Serial.println(iot.droppedSamples());         // queue overflow / low memory / oversized samples / explicit discards
Serial.println(iot.outboxBytes());            // about how much RAM the waiting readings take
```

- `add(key, value)` adds to the reading being built now; it is stamped when
  the first value of it is added. Taken before the clock is set (a device
  that starts offline), it gets its real time once the clock is set, from
  its age.
- `add(key, value, at)` queues a separate reading measured at `at` (seconds
  since 1970), for measuring often and uploading once a minute.
- RAM queues are lost on unexpected resets. Flash persistence is opt-in
  because saving every outbox change writes flash; size/frequency must suit
  the board. Stored batches retain their IDs and original timestamps.
- Overflow drops oldest unsent readings, never an in-flight batch, and exposes
  the loss through `droppedSamples()` and `queueError()`. An individual sample
  larger than the MQTT packet is counted and refused so it cannot block the queue.
- `sleep()` returns false instead of sleeping with unconfirmed RAM data.
  With persistence enabled it sleeps only after the outbox is saved.
- `discardQueued()` is an explicit operator recovery for a permanently
  rejected payload; it increments the dropped counter. It is never automatic.

## 11. Commands and dashboard controls

A command has a **name** and an optional **value** (any JSON). It comes from
a dashboard control, the device page's **Commands** tab, or the console's
*Check for update now*.

### How a command travels

1. NextIoT stores it with a **time to live** (the console's *Expires
   after*): 60 s unless the sender sets another, at most 3600 s. A device
   that has not taken it by then never runs it, so an offline device does not
   switch a pump on an hour after someone asked.
2. It reaches the device over MQTT at once, or over HTTP(S) the next time the
   device asks (every 5 s by default).
3. The library runs it and **answers**: done, or failed with a reason. The
   console shows the answer next to the command.
4. One that arrives after its time to live is refused (*Arrived after it
   expired*); one delivered twice runs once.

### Switches: `bindOutput`

```cpp
iot.bindOutput("led", 2);                    // set_led / led -> GPIO 2
iot.bindOutput("relay", 5, true, true);      // active-low, back to its state after a restart
```

That is all a switch needs. A dashboard widget on key `relay` that *can be
controlled* sends `set_relay` with `true` or `false`; the library also
understands `relay`, `1`/`0`, `"on"`/`"off"` and `"toggle"`. It sets the pin
and reports the new state back as `relay`, so the switch shows what the
device really did. After it starts, the library reports every output's state
once. Because this is part of the firmware, it works the same after an
update: no keys or setup.

### Your own commands: `onCommand`

```cpp
iot.onCommand("set_target", [](NextIoTCommand& command) {
  const float value = command.asFloat();
  if (value < 5 || value > 35) {
    command.fail("Target must be between 5 and 35");   // the answer the console shows
    return false;
  }
  target = value;
  iot.send("target", target);
  return true;
}, "Sets the target temperature, 5 to 35 °C");          // shown in the Commands tab
```

- The handler returns `true` when it did the job, `false` (with `fail()`)
  when it did not.
- `command.value()` is the raw JSON value; `asBool()`, `asFloat()`, `asInt()`
  and `asString()` read it.
- Command names: letters, digits, `_`, `.`, `-`, up to 64 characters.
- A command the device has no handler for is answered *This device has no
  command "..."*.
- Handlers run from `loop()`, never in the middle of a network callback, so
  they may send values or logs.

### Built-in commands

| Command | Value | Does |
|---|---|---|
| `report_state` | — | Reports every bound output, plus what `onReportState()` adds |
| `check_update` | — | Checks for an update now (answered before checking) |
| `set_config` | `{"key": value}` | Saves settings, see section 12 |
| `restart` | — | Restarts the device, only after `allowRemoteRestart()` |
| `set_wifi` | `{"ssid": "...", "password": "..."}` | Another Wi-Fi network, back to the old one if not joined in 90 s; only after `allowRemoteWifi()` |
| `set_ca` | `{"target": "server" \| "mqtt", ...}` | Changes the CA (from the Certificates page; see section 7) |

The order of matching: your `onCommand()` handlers, then outputs, then the
built-ins. So a sketch can replace a built-in by handling its name.

### The device lists its commands

When it starts, the device sends NextIoT the commands it understands: each
`onCommand()` with its description, a `set_<key>` for each output, and the
built-ins it supports. The device page > **Commands** shows that list, offers
the names as you type, and says what each one does. The list is advice, not
a filter: any command can still be sent.

## 12. Settings from the console

Send `set_config` with an object (the device page > Commands):

```json
{"interval_s": 10, "threshold": 30.5, "label": "Tank B"}
```

The values are merged into what the device has, saved, and survive restarts
and updates. Read them with a fallback, and hear about changes:

```cpp
unsigned long interval = iot.config("interval_s", "30").toInt();
iot.onConfig([](const String& key, const String& value) { /* reload */ });
```

`config()` returns text (numbers and objects as JSON text); `onConfig()` is
called once per key that arrived, after it is saved.

## 13. Logs

```cpp
iot.log("Started");                                     // Info
iot.log(NextIoT::Warn, "Level high: " + String(raw));
iot.log(NextIoT::Error, "Sensor reads 0");              // sent at once
iot.setLogToSerial(true);                               // also print them
```

- Levels: `Debug`, `Info`, `Warn`, `Error`.
- Lines are sent every 10 s in one request; an error is sent at once. Each
  carries the time it happened.
- They appear on the device page's **Logs** tab, filtered by level.
- The newest 30 lines wait on the device while it is offline.
- NextIoT > Storage housekeeping removes old logs.

Logs are for what happened; values to chart go through `send()`.

## 14. Updates over the air

```cpp
NEXTIOT_FIRMWARE_VERSION("1.0.0");                          // raise it for every release
iot.setOtaKey("key-id", "base64-public-key");              // public key, never a private key
iot.enableOta(nextiotFirmwareVersion(), "pump-controller"); // before begin()
```

`"pump-controller"` is the firmware project's key (NextIoT > Firmware > the
project). Leave it out when the device's profile names the project. A device
with a **device profile** takes its project from the profile only; if the
sketch names a different one, NextIoT refuses the update (`checkForUpdate()`
returns `false`, `lastError()` says why) instead of installing firmware built
for other hardware.

To release: raise the version, **Sketch > Export Compiled Binary**, then in
NextIoT > Firmware > the project > **New version** pick the `.bin` (the
version is read from it) and roll it out. For ESP32 select the application
`your_sketch.ino.bin`, never `.bootloader.bin`, `.partitions.bin`, `boot_app0.bin`
or `.merged.bin`. Compile for the installed board/flash/OTA partition layout;
the application must fit an OTA slot. OTA does not replace the partition table.

How the device takes it:

1. It checks when it starts, then at the project's check interval (the
   server tells it; a changed interval takes effect at the next check).
   *Check for update now* on the device page or the project page checks at
   once.
2. It verifies the update: the signature, then the SHA-256 of the file.
3. It installs it, restarts and confirms the new version.
4. On an ESP32 built with bootloader rollback enabled, an unconfirmed build
   reaches its health timeout even without a network and rolls back. Online
   means what it means everywhere: Wi-Fi joined, or the sketch's network
   check (Ethernet) says so. The library
   reports rollback support only when that core option is actually enabled.

The signing key is learned on the first update only over verified HTTPS and
kept: from then on only updates signed with it are installed. `setOtaKey(id,
key)` pins it up front and is required if HTTPS is not CA-verified. Personalized
connection examples include the configured public signing key when available.
Wi-Fi, the secret, settings and everything in section 5 survive updates.

If the connection breaks during the download, the device keeps its version
and tries again at a later check. A NextIoT server updated after this release
(December 2026) offers the update up to five times, waiting longer after each
broken download; an older server does not offer it again after the first one,
so install the version once more from the console.

### With the ESP32's task watchdog

An update downloads inside `loop()`, which does not return until the update
is done. If the sketch has put its loop on the task watchdog, the library
resets the watchdog after every piece it receives and after each longer step.
It never turns the watchdog on or off and never changes its time.

It does not reset it while it waits, so the watchdog's time has to be longer
than the longest wait. A download gives up after 20 s without data, and one
request on a weak link can take up to about 35 s to connect and answer. The
core's default of 5 s is too short for that; 60 s is a safe choice:

```cpp
#include <esp_task_wdt.h>

void setup() {
  esp_task_wdt_config_t watchdog = {};
  watchdog.timeout_ms = 60000;
  watchdog.trigger_panic = true;       // restart the device
  esp_task_wdt_reconfigure(&watchdog);
  enableLoopWDT();                     // loop() is now watched
  // ... the rest of setup()
}
```

### Going back to an older version

A device installs a build lower than its own only when both hold:

- the server asks for a **rollback** (`"action": "rollback"` in its answer),
- the device verified the server: `https://` **with a CA** (section 7). A
  pinned signing key is not enough, and over `http://` it always refuses.

Otherwise it keeps its version and `lastError()` says "OTA downgrade needs an
explicit rollback over verified HTTPS". The signature and the SHA-256 are
checked as for any update.

**Roll back** on a rollout asks for a rollback. **Install version** with an
older version does so only on a NextIoT server updated after this release
(December 2026); an older server offers it as an ordinary update, which the
device refuses.

## 15. One firmware for many devices

An update sends the same `.bin` to every device, so it cannot carry one
device's ID and secret. Give each device its values once and build releases
with `""`:

```cpp
NextIoT iot("https://iot.example.org/api/v1", "", "");
iot.setWifi("", "");
```

Ways to give a device its values: over USB with the values filled in (then
build releases with `""` again), over Serial, or from a phone (next section).

`NextIoTSettings::provision(key, value)`, `get`, `put` and `remove` keep your
own values the same way (keys up to 15 characters).

## 16. Setting a device up without changing code

Both ways save the values and need a restart to use them. Values written in
the sketch win over saved ones, so a sketch meant for this passes `""`.

### Serial Monitor

```cpp
iot.enableSerialSetup();   // before begin()
```

At 115200 baud, line ending *Newline*:

| Command | Does |
|---|---|
| `nextiot help` | Lists the commands |
| `nextiot show` | What the device has, whether it is online, the problem if any |
| `nextiot wifi "Office 2" "password"` | Wi-Fi (quotes for spaces) |
| `nextiot wifi "Cafe Guest"` | An open Wi-Fi network (no password) |
| `nextiot server https://iot.example.org/api/v1` | Server |
| `nextiot device pump-017 SECRET` | Device ID and secret |
| `nextiot ca` | Then paste the CA; saved at `-----END CERTIFICATE-----` |
| `nextiot ca clear` | Stop verifying the server |
| `nextiot reset` | Forget all of the above |
| `nextiot restart` | Restart with the new values |

### From a phone

```cpp
iot.enableSetupPortal("NextIoT-Setup");             // open network
iot.enableSetupPortal("NextIoT-Setup", "12345678"); // with a password (8+ characters)
```

When the device is not set up, or cannot reach its Wi-Fi for a minute, it
opens that Wi-Fi network. A device online through `setNetworkCheck()` never
opens it (its radio stays off): set it up over Serial. Join it from a phone; the setup page opens by
itself (or browse to `http://192.168.4.1`). Fill in Wi-Fi, server, device ID,
secret and optionally the CA, and save: the device restarts and joins your
network. Empty fields keep what the device has. The network closes by itself
once the device is back online.

For an open Wi-Fi network, type its name and leave the password empty: a
network the device did not have is saved without a password. To make the
network the device already has an open one, tick **Open network (no
password)**; otherwise an empty password keeps the saved one.

## 17. Battery devices: deep sleep

```cpp
void setup() {
  iot.setWifi("my-wifi", "my-password");
  iot.enableOta(nextiotFirmwareVersion());
  iot.begin();
  // a few seconds of iot.loop(): connect, set the clock, pick up waiting commands
  iot.add("battery_v", readBattery());
  if (!iot.sleep(10 * 60)) Serial.println(iot.lastError());
}
void loop() {}
```

`sleep(s)` sends the queue and the logs, checks for an update when the
project's interval is due (counted across sleeps, not on every wake), then
deep-sleeps. The device starts again from `setup()`. ESP8266: connect GPIO16
(D0) to RST. ESP32 and ESP8266 only: on the Pico W and the UNO R4 `sleep()`
returns false and says so in `lastError()`.

Commands sent while it sleeps wait on the server for their time to live
(60 s by default, up to 3600 s): sleep for less than that, or send commands
for sleeping devices with a longer time to live.

## 18. What loop() does

Each pass, in this order (only what is due runs):

| Step | When |
|---|---|
| Serial setup commands | every pass, if enabled |
| Wi-Fi: rejoin; open the phone setup after 60 s without it | while down |
| Clock: ask the server; NTP after 20 s without an answer | until set |
| Update check | at start, then at the project's interval |
| MQTT: reconnect, receive | with `useMqtt()`; reconnect every 5 s while down |
| Commands over HTTP(S) | every 5 s (`setCommandPollInterval`) |
| Run received commands, answer them | when any arrived |
| Send the command list | once after start; retried every 60 s |
| Report output states | once after start |
| Heartbeat | every `setHeartbeatInterval` seconds |
| Retry the queue | 30 s after a failed send |
| Send logs | every 10 s (an error at once) |

## 19. API reference

### Set-up (call before `begin()`)

| Call | |
|---|---|
| `NextIoT(url, deviceId, secret)` | `""` = use the value this device remembers |
| `setWifi(ssid, password = "")` | The library joins and rejoins Wi-Fi; no password = open network |
| `setNetworkCheck(online)` | Online through something else (Ethernet): the library asks `online()` and never starts Wi-Fi |
| `setCACert(pem)` | Verify the server; PEM may hold several certificates |
| `useMqtt(host, port = 8883, ca = nullptr, prefix = "nextiot/devices")` | Values and commands over MQTT |
| `setHttpFallback(enabled)` | Explicit telemetry and command fallback; off by default |
| `setQueuePersistence(enabled)` | Flash outbox; opt in before begin() |
| `setTimezone(zone)` | How times are written: `"UTC+4"`, `"-03:30"`, POSIX |
| `setNtpServer(host)` | NTP fallback server; `""` = never |
| `enableOta(version, projectKey = "")` | Updates |
| `setOtaKey(keyId, publicKeyBase64)` | Pin the update signing key up front |
| `bindOutput(key, pin, activeLow = false, restoreOnBoot = false)` | A dashboard switch drives a pin |
| `onCommand(name, handler, description = nullptr)` | Your own command |
| `onReportState(fn)` | Add values to `report_state` |
| `onConfig(fn)` | Hear about `set_config` |
| `setCommandPollInterval(seconds)` | HTTP(S) command polling; 0 = never |
| `allowRemoteRestart(allow = true)` | Let `restart` restart the device |
| `allowRemoteWifi(allow = true)` | Let `set_wifi` move the device to another network |
| `switchWifi(ssid, password)` | Join another network now, without a restart (back to the old one after 90 s without it) |
| `setQueueSize(readings)` | Readings kept while offline (default 50; fewer when memory runs low) |
| `setHeartbeatInterval(seconds)` | Heartbeat from `loop()`; 0 = off |
| `setLogToSerial(on)` | Also print log lines |
| `enableSerialSetup(stream = Serial)` | `nextiot ...` commands |
| `enableSetupPortal(name, password = "")` | Phone setup network |

### Running

| Call | Returns |
|---|---|
| `begin()` | `false` when the setup cannot work (`lastError()` says why); the device keeps running |
| `loop()` | — |
| `add(key, value)` | — (part of the reading being built) |
| `add(key, value, unit)` | — the same, in `unit` (optional, see "Units") |
| `add(key, value, at)`, `add(key, value, unit, at)` | — (a separate reading at `at`) |
| `setUnit(key, unit)` | — every reading of `key` is in `unit` |
| `send()` | `true` when everything queued was accepted |
| `send(key, value)`, `send(key, value, unit)` | same, for one value |
| `heartbeat()` | `true` when accepted |
| `queued()` | readings waiting |
| `discardQueued()` | explicitly discard pending data and count the loss |
| `droppedSamples()` | cumulative lost/discarded samples |
| `lastTransport()` | last confirmed `mqtt`, `https`, `http`, or empty |
| `mqttError()`, `mqttState()`, `queueError()` | independent connection/outbox diagnostics |
| `log(message)`, `log(level, message)` | — |
| `config(key, fallback = "")` | the saved setting, as text |
| `checkForUpdate()` | `true` when the check worked (an update restarts the device) |
| `sleep(seconds)` | sleeps, or returns false if pending RAM data cannot be saved |
| `timestamp(at = now)` | `"2026-10-15T14:05:00+04:00"`, or `""` while the clock is not set |
| `timeIsSet()` | whether the clock is set |

### State

| Call | |
|---|---|
| `lastError()` | Why the last call failed (empty after success) |
| `lastStatus()` | The last HTTP status (negative: no connection) |
| `deviceId()` | The device ID in use |
| `usingMqtt()`, `mqttConnected()` | MQTT configured; connected now |
| `networkConnected()` | Online: Wi-Fi up, or the network check says so (`wifiConnected()` is the same) |
| `hasNetworkCheck()` | Whether `setNetworkCheck()` was given one |
| `wifiSsid()`, `wifiRssi()` | The Wi-Fi network; its signal in dBm (0 while down, and with a network check) |
| `queued()`, `outboxBytes()`, `droppedSamples()` | Readings waiting; about how much RAM they take; readings dropped |
| `serverVerified()` | Whether a CA is in use |
| `setupPortalOpen()` | Whether the phone setup network is open |
| `ota()` | The update client, for `forgetPinnedKey()` |

### `NextIoTCommand`

| Call | |
|---|---|
| `id()`, `name()` | The command |
| `value()` | The raw JSON value (`NextIoTJson`: `isNumber()`, `number()`, `str()`, `["key"]`, ...) |
| `asBool()`, `asFloat()`, `asInt()`, `asString()` | The value read as that type |
| `fail(reason)` | The reason shown in the console when the handler returns `false` |

### Other

| | |
|---|---|
| `NEXTIOT_FIRMWARE_VERSION("x.y.z")` | This build's version, readable from the `.bin` |
| `NextIoTSettings::get/put/remove/provision` | Your own remembered values |

## 20. Wire protocol

For other clients and for checking a device by hand. Every HTTP call carries
`X-NextIoT-Device-Id` and `X-NextIoT-Device-Secret`; paths are under the
server URL (`.../api/v1`).

| Call | Body | Answer |
|---|---|---|
| `POST /telemetry/ingest/http` | `{"samples": [{"measured_at": "2026-10-15T14:05:00+04:00", "metrics": {"t": 23.5}}]}` or `{"metrics": {...}}` | 2xx: accepted |
| `GET /device-commands` | — | `{"commands": [{"id", "name", "value", "expires_at"}]}` (`expires_at` in seconds since 1970) |
| `POST /device-commands/{id}/ack` | `{"id", "status": "ok" \| "error", "message"}` | 2xx |
| `POST /device-commands/catalog` | `{"commands": [{"name", "kind": "custom" \| "output" \| "builtin", "description", "value"}], "trust": {"server": sha256, "mqtt": sha256}}` (up to 64; sha256 of the normalized PEM, `""` = not verified) | `{"commands": n}` |
| `GET /device-time` | — | `{"now": ...}` plus the `Date` header |
| `GET /device-ca?command={id}` | — | `{"payload", "signature", "key_id", "public_key"}`: base64 JSON `{type, device_id, command, target, pem}`, Ed25519-signed |
| `POST /device-logs` | `{"entries": [{"level", "message", "at"}]}` (up to 50) | `{"stored": n}` |
| `POST /ota/check`, `/ota/events`, `GET /ota/artifacts/{id}` | used by the update client | |

MQTT (user name = device ID, password = secret), with the default prefix:

| Topic | Direction | Payload |
|---|---|---|
| `nextiot/devices/{id}/telemetry` | device → NextIoT | same as the HTTP telemetry body |
| `nextiot/devices/{id}/commands` | NextIoT → device | `{"id", "name", "value", "expires_at"}` |
| `nextiot/devices/{id}/commands/ack` | device → NextIoT | `{"id", "status", "message"}` |

Server limits per device: telemetry 240 requests a minute over HTTP, logs 60
a minute, update checks 30 a minute; 20 commands per 10 s may be sent to one
device.

## 21. Troubleshooting

| `lastError()` | Meaning |
|---|---|
| `Not set up: ...` | Server, ID or secret missing: give them in the sketch, over Serial or a phone |
| `The server URL must start with https:// or http://` | Fix the URL |
| `NextIoT refused the device ID or secret` | Wrong or revoked secret: issue a new one on the device page |
| `Could not reach the server (...)` | Wi-Fi, address, or a CA that does not match the server |
| `Sending too often: ...` | The server is rate-limiting this device: send less often |
| `MQTT connection failed (state -2)` | Broker unreachable; `state 5` = ID or secret refused |
| `Wi-Fi is not connected; ...` | Values are queued and sent later |
| `Network is not connected: ...` | The same, on a device with `setNetworkCheck()`: the check says offline |
| An Ethernet board sends nothing and never checks for updates | Give `setNetworkCheck()` before `begin()`: without it the library waits for Wi-Fi |
| `setNetworkCheck() must be called before begin()` | It was called after `begin()` and changed nothing |
| `Updates are off: ...` | `checkForUpdate()` without `enableOta()` |
| `OTA downgrade needs an explicit rollback over verified HTTPS` | The offered build is not newer than the running one: see section 14 |
| `The CA is not signed with this device's update key` (a `set_ca` answer) | The device pinned another update signing key: the server's key was replaced |
| `The server could not be verified with the new CA; ...` | That CA did not sign the server's certificate; the device kept its old one |

`nextiot show` over Serial prints the device's settings and its current
problem. The device page shows values, the command answers (Commands tab) and
the logs (Logs tab).

## 22. Limits

- The Pico W and the UNO R4 WiFi do not install updates over the air yet and
  have no deep sleep; the UNO R4 has no phone setup page. Both are built by
  CI with every example, but have not yet been run on a board.
- ESP8266 has no second app slot, so it cannot roll back by itself: try a new
  build on one device first.
- Each remembered value is up to about 4 KB: room for two root certificates
  of the usual size (ISRG Root X1 is 1.9 KB), not a long chain.
- The outbox lives in RAM unless persistence is enabled; waiting logs remain
  in RAM. Persistent snapshots use checksummed, chunked alternate banks and
  commit the active bank last. Flash capacity/endurance still bound persistence.
- A command's time to live is at most 3600 s.
- If the server's update signing key is replaced, devices refuse updates
  signed with the new key until `iot.ota()->forgetPinnedKey()` runs (or they
  are reflashed).

## 23. Radio sensors (ESP-NOW)

For sites with many sensors, or sensors out of Wi-Fi range: sensors talk
ESP-NOW (2.4 GHz, no Wi-Fi network needed) to a gateway radio on USB, and the
gateway forwards their data to NextIoT, each sensor as its own device.
`#include <NextIoTRadio.h>` gives the protocol; nothing else of the library is
linked, so it fits small boards (ESP32-C3) next to the Wi-Fi stack. The same
code is the standalone **NextIoT Radio** library, for sketches that want no
other dependency.

| | |
|---|---|
| Keys | One AES-128-GCM pair per sensor, `K_up`/`K_down` = HKDF-SHA256(site key, MAC); a sensor holds only its own |
| Frame | 24-byte header in clear (authenticated) + encrypted body + 16-byte tag, at most 250 bytes |
| Types | `DATA`, `ALERT`, `DISCOVER` (sensor), `ACK`, `DISCOVER_REPLY` (gateway, broadcast with the sensor's MAC inside) |
| Replay | boot counter in flash + frame counter; only a strictly newer pair is accepted |
| Records | up to 13 per frame: sample number, age in seconds, temperature and humidity in hundredths, alert state |
| Gateway ⇄ host | one compact JSON object per line, followed by `*` and a CRC-16 |

```cpp
#include <NextIoTRadio.h>

void setup() {
  Serial.begin(115200);
  const char* failed = nullptr;
  if (NextIoTRadio::selfTest(&failed)) Serial.printf("self-test failed: %s\n", failed);
}
```

Main calls (namespace `NextIoTRadio`): `deriveKeys`, `sealFrame`, `openFrame`,
`encodeUplink`/`decodeUplink`, `encodeDown`/`decodeDown`, `isNewer`,
`slotMs`, `lineSeal`/`lineCheck`, `selfTest`. Encryption needs an ESP32
(hardware AES through the core's mbedtls); ESP8266 gets the codec only. The
full specification with test vectors is the gateway project's `PROTOCOL.md`;
`selfTest()` checks the same vectors on the device.
