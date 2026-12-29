#pragma once
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLE2902.h>
#include <atomic>
#include "Csc.h"

class BikeBluetooth : public BLEServerCallbacks, public BLECharacteristicCallbacks {
    BLECharacteristic *data, *control;
    BLE2902 *notifications, *indications;
    std::atomic<bool> connected{false}, restart{false};
    std::atomic<uint16_t> response{0};
    std::atomic<uint32_t> offset{0}, latestWheel{0};
    uint32_t lastSent = 0;

    void onConnect(BLEServer *) override { connected = true; }
    void onDisconnect(BLEServer *) override {
        connected = false;
        response = 0;
        notifications->setNotifications(false);
        indications->setIndications(false);
        restart = true;
    }

    void onWrite(BLECharacteristic *point) override {
        auto request = point->getValue();
        if (request.empty() || !indications->getIndications()) return;
        const uint8_t opcode = request[0];
        uint8_t result = 2; // unsupported procedure
        if (opcode == 1) { // Set Cumulative Value
            result = 3;
            if (request.size() == 5) {
                uint32_t count = 0;
                for (int i = 4; i > 0; --i)
                    count = (count << 8) | uint8_t(request[i]);
                offset = count - latestWheel.load();
                result = 1;
            }
        }
        response = (result << 8) | opcode;
    }

public:
    void begin() {
        BLEDevice::init("MBC");
        auto server = BLEDevice::createServer();
        server->setCallbacks(this);
        auto service = server->createService(BLEUUID(uint16_t(0x1816)));
        auto feature = service->createCharacteristic(BLEUUID(uint16_t(0x2A5C)), BLECharacteristic::PROPERTY_READ);
        uint8_t supported[] = {3, 0};
        feature->setValue(supported, sizeof supported);
        data = service->createCharacteristic(BLEUUID(uint16_t(0x2A5B)), BLECharacteristic::PROPERTY_NOTIFY);
        notifications = new BLE2902();
        data->addDescriptor(notifications);
        control = service->createCharacteristic(BLEUUID(uint16_t(0x2A55)),
            BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_INDICATE);
        indications = new BLE2902();
        control->addDescriptor(indications);
        control->setCallbacks(this);
        service->start();
        auto advertising = BLEDevice::getAdvertising();
        advertising->addServiceUUID(service->getUUID());
        advertising->setAppearance(0x0485);
        advertising->setScanResponse(true);
        advertising->start();
    }

    bool update(Csc snapshot) {
        latestWheel = snapshot.wheelCount;
        if (restart.exchange(false)) BLEDevice::startAdvertising();
        if (!connected) return false;
        const auto pending = response.exchange(0);
        if (pending) {
            uint8_t reply[] = {0x10, uint8_t(pending), uint8_t(pending >> 8)};
            control->setValue(reply, sizeof reply);
            control->indicate();
        }
        if (notifications->getNotifications() && millis() - lastSent >= 1000) {
            snapshot.wheelCount += offset.load();
            auto packet = snapshot.measurement();
            data->setValue(packet.data(), packet.size());
            data->notify();
            lastSent = millis();
        }
        return true;
    }
};
