#include "BleService.h"
#include <ArduinoJson.h>

BleService::BleService() {}

BleService::~BleService() {
    end();
}

void BleService::ServerCallbacks::onConnect(BLEServer* server) {
    _parent->_connected = true;
    _parent->_advertising = false;
    Serial.println("[BLE] Client connected");
    if (_parent->_conn_callback) _parent->_conn_callback(true);
    
    // Send connected event (deferred)
    JsonDocument doc;
    doc["ble"] = true;
    _parent->_pending_response.type = Protocol::EVT_CONNECTED;
    _parent->_pending_response.route_name = "";
    _parent->_pending_response.turn_count = 0;
    _parent->_pending_response.has_error = false;
    _parent->_pending_response.valid = true;
    _parent->_has_pending_response = true;
}

void BleService::ServerCallbacks::onDisconnect(BLEServer* server) {
    _parent->_connected = false;
    Serial.println("[BLE] Client disconnected");
    if (_parent->_conn_callback) _parent->_conn_callback(false);
    
    // Restart advertising after a short delay
    delay(500);
    _parent->startAdvertising();
}

void BleService::RxCallbacks::onWrite(BLECharacteristic* characteristic) {
    std::string value = characteristic->getValue();
    if (value.length() == 0) return;
    
    // Append to buffer
    _parent->_rx_buffer += value.c_str();
    
    Serial.printf("[BLE] RX chunk (%d bytes, buffer=%d): ", value.length(), _parent->_rx_buffer.length());
    for (size_t i = 0; i < value.length(); i++) {
        char c = value[i];
        if (c >= 32 && c <= 126) Serial.write(c);
        else Serial.printf("\\x%02X", (uint8_t)c);
    }
    Serial.println();
    
    // Check if JSON is complete (ends with '}')
    // Simple approach: count braces to handle nested objects
    int brace_count = 0;
    bool in_string = false;
    bool escaped = false;
    
    for (size_t i = 0; i < _parent->_rx_buffer.length(); i++) {
        char c = _parent->_rx_buffer[i];
        if (escaped) {
            escaped = false;
            continue;
        }
        if (c == '\\') {
            escaped = true;
            continue;
        }
        if (c == '"' && !escaped) {
            in_string = !in_string;
            continue;
        }
        if (!in_string) {
            if (c == '{') brace_count++;
            else if (c == '}') brace_count--;
        }
    }
    
    // If braces balanced and buffer has content, process it
    if (brace_count == 0 && _parent->_rx_buffer.length() > 0) {
        Serial.printf("[BLE] Complete JSON (%d bytes): %s\n", _parent->_rx_buffer.length(), _parent->_rx_buffer.c_str());
        _parent->processCommand(_parent->_rx_buffer.c_str());
        _parent->_rx_buffer = "";  // Clear buffer for next command
    } else {
        Serial.printf("[BLE] Incomplete JSON (brace_count=%d), buffering...\n", brace_count);
    }
}

bool BleService::begin(const char* device_name, CommandCallback cmd_cb, ConnectionCallback conn_cb) {
    if (_initialized) return true;

    strlcpy(_device_name, device_name, sizeof(_device_name));
    _cmd_callback = cmd_cb;
    _conn_callback = conn_cb;

    // Initialize BLE
    BLEDevice::init(_device_name);
    _server = BLEDevice::createServer();
    _server->setCallbacks(new ServerCallbacks(this));

    // Set MTU to 200 (allows larger writes)
    BLEDevice::setMTU(200);

    // Create service
    _service = _server->createService(NAV_SERVICE_UUID);

    // RX Characteristic (Phone -> Device, Write Without Response)
    // Using only WRITE_NR avoids GATT response crash
    _rx_char = _service->createCharacteristic(
        NAV_RX_CHAR_UUID,
        BLECharacteristic::PROPERTY_WRITE_NR | BLECharacteristic::PROPERTY_READ
    );
    _rx_char->setCallbacks(new RxCallbacks(this));
    Serial.printf("[BLE] RX Char created: %s\n", NAV_RX_CHAR_UUID);
    Serial.printf("[BLE] RX Char props: WRITE | WRITE_NR | READ\n");

    // TX Characteristic (Device -> Phone, Notify)
    _tx_char = _service->createCharacteristic(
        NAV_TX_CHAR_UUID,
        BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_READ
    );
    _tx_char->addDescriptor(new BLE2902());

    // Start service
    _service->start();

    // Start advertising
    startAdvertising();

    _initialized = true;
    Serial.printf("[BLE] Started as '%s' (MTU=200)\n", _device_name);
    return true;
}

void BleService::end() {
    if (!_initialized) return;

    stopAdvertising();
    
    if (_service) {
        _service->stop();
    }
    if (_server) {
        BLEDevice::deinit(true);
    }
    
    _initialized = false;
    _connected = false;
    _server = nullptr;
    _service = nullptr;
    _rx_char = nullptr;
    _tx_char = nullptr;
    
    Serial.println("[BLE] Stopped");
}

void BleService::loop() {
    // BLE stack handles events in background on ESP32
    // This is a placeholder for any periodic tasks
}

void BleService::startAdvertising() {
    if (!_server || _advertising) return;

    BLEAdvertising* advertising = BLEDevice::getAdvertising();
    advertising->addServiceUUID(NAV_SERVICE_UUID);
    advertising->setScanResponse(true);
    advertising->setMinPreferred(0x06);
    advertising->setMaxPreferred(0x12);
    
    BLEDevice::startAdvertising();
    _advertising = true;
    Serial.println("[BLE] Advertising started");
}

void BleService::stopAdvertising() {
    if (!_advertising) return;
    BLEDevice::stopAdvertising();
    _advertising = false;
    Serial.println("[BLE] Advertising stopped");
}

void BleService::setDeviceName(const char* name) {
    strlcpy(_device_name, name, sizeof(_device_name));
    if (_initialized) {
        Serial.println("[BLE] Name change requires restart to update advertising");
    }
}

void BleService::sendEvent(Protocol::EventType type, const JsonVariant& data) {
    if (!_connected || !_tx_char) return;

    String evt = Protocol::buildEvent(type, data);
    _tx_char->setValue(evt.c_str());
    _tx_char->notify();
}

void BleService::sendTurnUpdate(const NavStatus& status) {
    if (!_connected || !_tx_char) return;

    JsonDocument doc;
    doc["idx"] = status.current_turn;
    doc["dist"] = status.next_turn.distance_m;
    doc["dir"] = status.next_turn.direction;
    doc["street"] = status.next_turn.street_name;
    doc["bearing"] = status.next_turn.bearing_deg;
    doc["total_turns"] = status.total_turns;
    doc["dist_dest"] = status.dist_to_dest_m;
    doc["eta"] = status.eta_seconds;

    sendEvent(Protocol::EVT_TURN_UPDATE, doc.as<JsonVariant>());
}

void BleService::sendBattery(uint8_t pct) {
    if (!_connected || !_tx_char) return;

    JsonDocument doc;
    doc["pct"] = pct;
    sendEvent(Protocol::EVT_BATTERY, doc.as<JsonVariant>());
}

void BleService::sendGpsFix(double lat, double lon, uint8_t sats) {
    if (!_connected || !_tx_char) return;

    JsonDocument doc;
    doc["lat"] = lat;
    doc["lon"] = lon;
    doc["sats"] = sats;
    sendEvent(Protocol::EVT_GPS_FIX, doc.as<JsonVariant>());
}

void BleService::sendError(const char* msg) {
    if (!_connected || !_tx_char) return;

    JsonDocument doc;
    doc["msg"] = msg;
    sendEvent(Protocol::EVT_ERROR, doc.as<JsonVariant>());
}

void BleService::checkPendingResponse() {
    // First, execute any pending callback (in main loop context, not BLE context)
    if (_has_pending_callback && _cmd_callback) {
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, _pending_callback.json_data);
        if (!err) {
            _cmd_callback(_pending_callback.cmd_type, doc);
        }
        _has_pending_callback = false;
        _pending_callback.valid = false;
        _pending_callback.cmd_type = Protocol::CMD_NONE;
        _pending_callback.json_data = "";
    }

    // Then, send any pending response
    if (!_has_pending_response || !_connected || !_tx_char) return;

    JsonDocument doc;
    doc["evt"] = [this]() -> const char* {
        switch (_pending_response.type) {
            case Protocol::EVT_CONNECTED: return "connected";
            case Protocol::EVT_DISCONNECTED: return "disconnected";
            case Protocol::EVT_ROUTE_LOADED: return "route_loaded";
            case Protocol::EVT_ROUTE_CLEARED: return "route_cleared";
            case Protocol::EVT_NAV_STARTED: return "nav_started";
            case Protocol::EVT_NAV_STOPPED: return "nav_stopped";
            case Protocol::EVT_TURN_UPDATE: return "turn_update";
            case Protocol::EVT_ARRIVED: return "arrived";
            case Protocol::EVT_OFF_ROUTE: return "off_route";
            case Protocol::EVT_BATTERY: return "battery";
            case Protocol::EVT_GPS_FIX: return "gps_fix";
            case Protocol::EVT_ERROR: return "error";
            case Protocol::EVT_PONG: return "pong";
            default: return "unknown";
        }
    }();

    if (!_pending_response.has_error) {
        JsonObject data = doc["data"].to<JsonObject>();
        switch (_pending_response.type) {
            case Protocol::EVT_CONNECTED:
                data["ble"] = true;
                break;
            case Protocol::EVT_ROUTE_LOADED:
                data["name"] = _pending_response.route_name;
                data["turns"] = _pending_response.turn_count;
                break;
            case Protocol::EVT_NAV_STARTED:
            case Protocol::EVT_NAV_STOPPED:
            case Protocol::EVT_PONG:
                // No additional data (config ack data in route_name)
                if (_pending_response.type == Protocol::EVT_PONG && _pending_response.route_name.length() > 0) {
                    // Parse key=value for config ack
                    int eq_pos = _pending_response.route_name.indexOf('=');
                    if (eq_pos > 0) {
                        data["key"] = _pending_response.route_name.substring(0, eq_pos);
                        data["val"] = _pending_response.route_name.substring(eq_pos + 1);
                    }
                }
                break;
            default:
                break;
        }
    } else {
        JsonObject data = doc["data"].to<JsonObject>();
        data["msg"] = _pending_response.error_msg;
    }

    String output;
    serializeJson(doc, output);
    output += '\n';
    
    _tx_char->setValue(output.c_str());
    _tx_char->notify();
    
    _has_pending_response = false;
    _pending_response.valid = false;
    _pending_response.type = Protocol::EVT_NONE;
    _pending_response.route_name = "";
    _pending_response.turn_count = 0;
    _pending_response.error_msg = "";
    _pending_response.has_error = false;
}

void BleService::processCommand(const char* json) {
    Serial.printf("[BLE] RX: %s\n", json);

    JsonDocument doc;
    Protocol::CmdType cmd_type;
    
    if (!Protocol::parseCommand(json, doc, cmd_type)) {
        // Queue error response
        _pending_response.type = Protocol::EVT_ERROR;
        _pending_response.error_msg = "Invalid command format";
        _pending_response.has_error = true;
        _pending_response.valid = true;
        _has_pending_response = true;
        return;
    }

    // Queue the callback for execution in main loop (not BLE context)
    _pending_callback.cmd_type = cmd_type;
    _pending_callback.json_data = json;  // Store raw JSON
    _pending_callback.valid = true;
    _has_pending_callback = true;

    // Queue response based on command type
    switch (cmd_type) {
        case Protocol::CMD_ROUTE: {
            Protocol::RouteData route;
            if (Protocol::parseRoute(doc["data"], route)) {
                _pending_response.type = Protocol::EVT_ROUTE_LOADED;
                _pending_response.route_name = route.name;
                _pending_response.turn_count = route.turn_count;
                _pending_response.has_error = false;
                _pending_response.valid = true;
                _has_pending_response = true;
            } else {
                _pending_response.type = Protocol::EVT_ERROR;
                _pending_response.error_msg = "Invalid route data";
                _pending_response.has_error = true;
                _pending_response.valid = true;
                _has_pending_response = true;
            }
            break;
        }
        
        case Protocol::CMD_NAV_START:
            _pending_response.type = Protocol::EVT_NAV_STARTED;
            _pending_response.has_error = false;
            _pending_response.valid = true;
            _has_pending_response = true;
            break;
            
        case Protocol::CMD_NAV_STOP:
            _pending_response.type = Protocol::EVT_NAV_STOPPED;
            _pending_response.has_error = false;
            _pending_response.valid = true;
            _has_pending_response = true;
            break;
            
        case Protocol::CMD_CONFIG: {
            _pending_response.type = Protocol::EVT_PONG;
            _pending_response.route_name = doc["key"].as<String>() + "=" + doc["val"].as<String>();
            _pending_response.has_error = false;
            _pending_response.valid = true;
            _has_pending_response = true;
            break;
        }
        
        case Protocol::CMD_PING:
            _pending_response.type = Protocol::EVT_PONG;
            _pending_response.has_error = false;
            _pending_response.valid = true;
            _has_pending_response = true;
            break;
            
        case Protocol::CMD_REBOOT:
            _pending_response.type = Protocol::EVT_PONG;
            _pending_response.has_error = false;
            _pending_response.valid = true;
            _has_pending_response = true;
            // Note: reboot will happen after response is sent
            delay(100);
            ESP.restart();
            break;
            
        default:
            _pending_response.type = Protocol::EVT_ERROR;
            _pending_response.error_msg = "Unknown command";
            _pending_response.has_error = true;
            _pending_response.valid = true;
            _has_pending_response = true;
            break;
    }
}