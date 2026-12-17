#include "Protocol.h"
#include <ArduinoJson.h>

namespace Protocol {

bool parseCommand(const char* json, JsonDocument& doc, CmdType& cmd_type) {
    DeserializationError err = deserializeJson(doc, json);
    if (err) {
        Serial.printf("[Protocol] JSON parse error: %s\n", err.c_str());
        return false;
    }

    const char* cmd = doc["cmd"];
    if (!cmd) {
        cmd_type = CMD_NONE;
        return false;
    }

    if (strcmp(cmd, "route") == 0) cmd_type = CMD_ROUTE;
    else if (strcmp(cmd, "nav_start") == 0) cmd_type = CMD_NAV_START;
    else if (strcmp(cmd, "nav_stop") == 0) cmd_type = CMD_NAV_STOP;
    else if (strcmp(cmd, "config") == 0) cmd_type = CMD_CONFIG;
    else if (strcmp(cmd, "ping") == 0) cmd_type = CMD_PING;
    else if (strcmp(cmd, "reboot") == 0) cmd_type = CMD_REBOOT;
    else cmd_type = CMD_NONE;

    return cmd_type != CMD_NONE;
}

String buildEvent(EventType type, const JsonVariant& data) {
    JsonDocument doc;
    doc["evt"] = [type]() -> const char* {
        switch (type) {
            case EVT_CONNECTED: return "connected";
            case EVT_DISCONNECTED: return "disconnected";
            case EVT_ROUTE_LOADED: return "route_loaded";
            case EVT_ROUTE_CLEARED: return "route_cleared";
            case EVT_NAV_STARTED: return "nav_started";
            case EVT_NAV_STOPPED: return "nav_stopped";
            case EVT_TURN_UPDATE: return "turn_update";
            case EVT_ARRIVED: return "arrived";
            case EVT_OFF_ROUTE: return "off_route";
            case EVT_BATTERY: return "battery";
            case EVT_GPS_FIX: return "gps_fix";
            case EVT_ERROR: return "error";
            case EVT_PONG: return "pong";
            default: return "unknown";
        }
    }();

    if (!data.isNull()) {
        doc["data"] = data;
    }

    String output;
    serializeJson(doc, output);
    output += '\n';  // Frame delimiter
    return output;
}

bool parseRoute(const JsonVariant& data, RouteData& route) {
    memset(&route, 0, sizeof(route));

    const char* name = data["name"];
    if (name) strlcpy(route.name, name, sizeof(route.name));
    else strcpy(route.name, "Unnamed Route");

    JsonArray turns = data["turns"].as<JsonArray>();
    if (!turns) return false;

    route.turn_count = 0;
    for (JsonVariant turn : turns) {
        if (route.turn_count >= 50) break;

        RouteData::Turn& t = route.turns[route.turn_count];
        t.lat = turn["lat"] | 0.0;
        t.lon = turn["lon"] | 0.0;
        t.distance_m = turn["dist"] | 0;
        
        const char* dir = turn["dir"];
        if (dir) strlcpy(t.direction, dir, sizeof(t.direction));
        else strcpy(t.direction, "straight");

        const char* street = turn["street"];
        if (street) strlcpy(t.street, street, sizeof(t.street));
        else t.street[0] = '\0';

        route.turn_count++;
    }

    return route.turn_count > 0;
}

} // namespace Protocol