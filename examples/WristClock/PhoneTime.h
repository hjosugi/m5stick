#pragma once

#include <atomic>
#include <NimBLEDevice.h>
#include "Usb.h"

// One write-only characteristic. Incoming bytes never reach the USB dispatcher.
// A proposal is untrusted until the wearer sees and accepts it on the watch.
class PhoneReceiver : public NimBLECharacteristicCallbacks {
 public:
  bool begin() {
    pending.store(-1);
    if (!NimBLEDevice::init("WristClock")) return false;
    auto* server = NimBLEDevice::createServer();
    if (!server) return false;
    auto* service = server->createService("da0a29a0-82a3-43ad-a118-cf1af3bc54ef");
    if (!service) return false;
    auto* input = service->createCharacteristic("da0a29a1-82a3-43ad-a118-cf1af3bc54ef",
                                               NIMBLE_PROPERTY::WRITE, 20);
    if (!input) return false;
    input->setCallbacks(this);
    auto* advertising = NimBLEDevice::getAdvertising();
    advertising->enableScanResponse(true);
    return advertising->addServiceUUID(service->getUUID()) &&
           advertising->setName("WristClock") && advertising->start(60000);
  }

  void end() {
    if (!NimBLEDevice::isInitialized()) return;
    NimBLEDevice::stopAdvertising();
    NimBLEDevice::deinit(true);
  }

  int received() const { return pending.load(); }

 private:
  std::atomic<int> pending{-1};
  void onWrite(NimBLECharacteristic* input, NimBLEConnInfo&) override {
    const auto data = input->getValue();
    if (data.size() != 14) return;
    int first = -1;
    int t = UsbLine::seconds(data.c_str());
    if (t >= 0) pending.compare_exchange_strong(first, t);
  }
};
