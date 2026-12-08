#include "NextIoT.h"

#if defined(ESP32)
#include <esp_ota_ops.h>
#endif


NextIoT::NextIoT(const char* serverUrl, const char* deviceId, const char* deviceSecret)
    : NextIoTCore(serverUrl, deviceId, deviceSecret), control_(*this), ca_(*this) {}


NextIoT::~NextIoT() = default;


bool NextIoT::begin() {
#if defined(ESP32)
  // This library always carries the update client, whose
  // verifyRollbackLater() tells arduino-esp32 to leave a new image
  // unconfirmed until NextIoT OTA has reached the server. With updates off
  // nothing would confirm it, and an image installed some other way
  // (ArduinoOTA, a web updater) would roll back at the next restart.
  if (!ota_) esp_ota_mark_app_valid_cancel_rollback();
#endif
  return NextIoTCore::begin();
}


void NextIoT::useMqtt(const char* host, uint16_t port, const char* caPem, const char* topicPrefix) {
  if (!mqtt_) {
    mqtt_ = new NextIoTMqtt(*this);
    mqttHolder_.reset(mqtt_);
  }
  mqtt_->use(host, port, caPem, topicPrefix);
  mqtt_->setHttpFallback(httpFallback_);
}


void NextIoT::setHttpFallback(bool enabled) {
  httpFallback_ = enabled;
  if (mqtt_) mqtt_->setHttpFallback(enabled);
}


const String& NextIoT::mqttError() const {
  static const String kNone;
  return mqtt_ ? mqtt_->error() : kNone;
}


void NextIoT::enableOta(const char* firmwareVersion, const char* projectKey) {
  if (!ota_) {
    ota_ = new NextIoTOta(*this);
    otaHolder_.reset(ota_);
  }
  ota_->use(firmwareVersion, projectKey);
  if (otaKeyId_.length()) ota_->setKey(otaKeyId_.c_str(), otaPublicKey_.c_str());
}


void NextIoT::setOtaKey(const char* keyId, const char* publicKeyBase64) {
  otaKeyId_ = keyId ? keyId : "";
  otaPublicKey_ = publicKeyBase64 ? publicKeyBase64 : "";
  ca_.setKey(keyId, publicKeyBase64);
  if (ota_) ota_->setKey(keyId, publicKeyBase64);
}


bool NextIoT::checkForUpdate() {
  if (!ota_) {
    setError("Updates are off: call enableOta() before begin()");
    return false;
  }
  return ota_->checkNow();
}


NextIoTSetup& NextIoT::setupModule() {
  if (!setup_) {
    setup_ = new NextIoTSetup(*this);
    setupHolder_.reset(setup_);
  }
  return *setup_;
}


void NextIoT::enableSerialSetup(Stream& stream) {
  setupModule().serial(stream);
}


void NextIoT::enableSetupPortal(const char* apName, const char* apPassword) {
  setupModule().portal(apName, apPassword);
}
