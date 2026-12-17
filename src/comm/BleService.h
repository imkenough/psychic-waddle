#pragma once

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include "Protocol.h"
#include "navigation/NavTypes.h"

class BleService {
public:
    using CommandCallback = void(*)(Protocol::CmdType, JsonDocument&);
    using ConnectionCallback = void(*)(bool connected);

    BleService();
    ~BleService();

    bool begin(const char* device_name, CommandCallback cmd_cb, ConnectionCallback conn_cb);
    void end();
    void loop();

    // Send event to connected phone
    void sendEvent(Protocol::EventType type, const JsonVariant& data = JsonVariant());
    void sendTurnUpdate(const NavStatus& status);
    void sendBattery(uint8_t pct);
    void sendGpsFix(double lat, double lon, uint8_t sats);
    void sendError(const char* msg);

    bool isConnected() const { return _connected; }
    bool isInitialized() const { return _initialized; }

    // Update device name (requires restart to take effect in advertising)
    void setDeviceName(const char* name);
    void checkPendingResponse();

    // Public test method
    void testCommand(const char* json) { processCommand(json); }

private:
    // BLE callbacks
    class ServerCallbacks : public BLEServerCallbacks {
        BleService* _parent;
    public:
        ServerCallbacks(BleService* parent) : _parent(parent) {}
        void onConnect(BLEServer* server) override;
        void onDisconnect(BLEServer* server) override;
    };

    class RxCallbacks : public BLECharacteristicCallbacks {
        BleService* _parent;
    public:
        RxCallbacks(BleService* parent) : _parent(parent) {}
        void onWrite(BLECharacteristic* characteristic) override;
    };

    BLEServer* _server = nullptr;
    BLEService* _service = nullptr;
    BLECharacteristic* _rx_char = nullptr;  // Phone -> Device (Write)
    BLECharacteristic* _tx_char = nullptr;  // Device -> Phone (Notify)

    CommandCallback _cmd_callback = nullptr;
    ConnectionCallback _conn_callback = nullptr;

    char _device_name[32] = "NavDisplay";
    bool _connected = false;
    bool _initialized = false;
    bool _advertising = false;

    // Queue for deferred responses AND callbacks (to avoid stack overflow in BLE callback)
    struct PendingResponse {
        Protocol::EventType type = Protocol::EVT_NONE;
        String route_name;
        uint8_t turn_count = 0;
        String error_msg;
        bool has_error = false;
        bool valid = false;
    };
    struct PendingCallback {
        Protocol::CmdType cmd_type = Protocol::CMD_NONE;
        String json_data;
        bool valid = false;
    };
    
    // Buffer for fragmented BLE writes (MTU may split large JSON)
    String _rx_buffer;
    bool _rx_buffer_active = false;

    PendingResponse _pending_response;
    PendingCallback _pending_callback;
    bool _has_pending_response = false;
    bool _has_pending_callback = false;

    void startAdvertising();
    void stopAdvertising();
    void processCommand(const char* json);
};