#pragma once
#include <format>
#include <shared_mutex>
#include "data.h"

void stats_request(int socket, const KeyValueMap& header_map, std::string& body) {
    std::shared_lock index_lock(index_mtx, std::try_to_lock);

    if (!index_lock.owns_lock()) {
        send_http_response(socket, 409, "Indexing is in progress", "");
        return;
    }

    std::string response_body = std::format(
        "{{ \"documents\": {}, \"index_build_time_ms\": {}, \"threads_used\": {} }}\n", 
        index_stat.documents, 
        index_stat.index_build_time_ms,
        index_stat.threads_used
    );

    send_http_response(socket, 200, "OK", response_body, APPLICATION_JSON);
}
