// { "status": "ok", "ollama": true|false }

#pragma once

#include <format>
#include "ollama_service.h"

void health_request(int socket, const KeyValueMap& header_map, std::string& body) {
    std::string response_body = std::format("{{ \"status\": \"ok\", \"ollama\": {} }}\n", ollama_health());

    send_http_response(socket, 200, "OK", response_body, APPLICATION_JSON);
}
