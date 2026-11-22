#include <string>
#include <vector>
#include <cstring>
#include <cstdint>
#include <sstream>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <iostream>
#include <ranges>

// OpenSSL headers for SHA-1 and Base64
#include <openssl/sha.h>
#include <openssl/evp.h>

#include "data.h"

// 1. Handshake Key Computation (Using OpenSSL)
std::string computeAcceptKey(const std::string& clientKey) {
    const std::string magicGUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    std::string combined = clientKey + magicGUID;

    // 1. Compute SHA-1 hash
    unsigned char hash[SHA_DIGEST_LENGTH];
    SHA1(reinterpret_cast<const unsigned char*>(combined.c_str()), combined.size(), hash);

    // 2. Base64 encode the 20-byte hash
    // EVP_EncodeBlock writes 4 bytes for every 3 input bytes (20 bytes -> 28 chars + null terminator)
    char base64Out[32] = {0};
    EVP_EncodeBlock(reinterpret_cast<unsigned char*>(base64Out), hash, SHA_DIGEST_LENGTH);

    return std::string(base64Out);
}

// ============================================================================
// 2. WebSocket Protocol & Raw Socket I/O
// ============================================================================

bool websocket_handshake(int socket, const KeyValueMap& header_map) {
    std::string client_key = header_map.at("sec-websocket-key");;
    std::string accept_key = computeAcceptKey(client_key);

    std::string response = 
        "HTTP/1.1 101 Switching Protocols\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Accept: " + accept_key + "\r\n\r\n";

    return send(socket, (void*)response.c_str(), response.size(), 0) > 0;
}

void websocket_send(int socket, const std::string& message, uint8_t opcode = 0x01) {
    std::vector<uint8_t> frame;
    frame.push_back(0x80 | opcode); // FIN bit + Opcode

    if (message.size() <= 125) {
        frame.push_back(static_cast<uint8_t>(message.size()));
    } else if (message.size() <= 65535) {
        frame.push_back(126);
        frame.push_back((message.size() >> 8) & 0xFF);
        frame.push_back(message.size() & 0xFF);
    } else {
        frame.push_back(127);
        for (int i = 7; i >= 0; --i) {
            frame.push_back((message.size() >> (i * 8)) & 0xFF);
        }
    }

    frame.insert(frame.end(), message.begin(), message.end());
    send(socket, frame.data(), frame.size(), 0);
}

void ws_search_request(int socket, const KeyValueMap& header_map, std::string& body) {
    std::shared_lock index_lock(index_mtx, std::try_to_lock);

    if (!index_lock.owns_lock()) {
        send_http_response(socket, 409, "Indexing is in progress", "");
        return;
    }

    if (!websocket_handshake(socket, header_map)) {
        std::cout << "WebSocket handshake failed.\n";
        return;
    }
    std::cout << "Client connected.\n";

    while (true) {
        uint8_t header[2];
        if (!recv(socket, header, 2, 0)) break;

        uint8_t opcode = header[0] & 0x0F;
        bool masked = (header[0] & 0x80) != 0;
        uint64_t payloadLen = header[1] & 0x7F;

        if (opcode == 0x08) { // Close frame
            websocket_send(socket, "", 0x08);
            break;
        }

        if (payloadLen == 126) {
            uint8_t ext[2];
            if (!recv(socket, ext, 2, 0)) break;
            payloadLen = (ext[0] << 8) | ext[1];
        } else if (payloadLen == 127) {
            uint8_t ext[8];
            if (!recv(socket, ext, 8, 0)) break;
            payloadLen = 0;
            for (int i = 0; i < 8; ++i) {
                payloadLen = (payloadLen << 8) | ext[i];
            }
        }

        uint8_t maskKey[4] = {0};
        if (masked && !recv(socket, maskKey, 4, 0)) break;

        std::vector<uint8_t> payload(payloadLen);
        if (payloadLen > 0 && !recv(socket, payload.data(), payloadLen, 0)) break;

        if (masked) {
            for (uint64_t i = 0; i < payloadLen; ++i) {
                payload[i] ^= maskKey[i % 4];
            }
        }

        if (opcode == 0x01) { // Text frame
            std::string msg(payload.begin(), payload.end());
            std::cout << "Received: " << msg << "\n";
            KeyValueMap params = parse_search_params(msg);
            std::string query = params["query"];

            std::atomic<int> callback_stage{0};
            int old_callback_stage = callback_stage.load();
            std::string callback_response;
            std::function<void(std::string&)> callback = [&](std::string& response) {
                callback_response = response;
                callback_stage++;
                callback_stage.notify_one();
            };
            std::cout << "start search\n";
            std::thread search_thread(get_search_result, query, callback);     

            while(true) {
                callback_stage.wait(old_callback_stage);
                old_callback_stage++;
                if (old_callback_stage == 1) {
                    StringSet words = words_extractor(callback_response);
                    std::string expansion;
                    for (auto w: words) if (w.size() > 2) expansion += '"' + w + "\",";
                    if (!expansion.empty()) expansion.pop_back();
                    websocket_send(socket, "{ \"stage\": \"query_expansion\", \"data\": {\"original\": \"" + query + "\", \"expanded_terms\": [" + expansion + "]} }");
                }
                else if (old_callback_stage == 2) {
                    websocket_send(socket, "{ \"stage\": \"keyword_search\", \"data\": " + callback_response + " }");
                    break;
                }
            }
            websocket_send(socket, "{ \"stage\": \"done\" }");
            if (search_thread.joinable()) search_thread.join();
        } else if (opcode == 0x09) { // Ping -> Pong
            websocket_send(socket, std::string(payload.begin(), payload.end()), 0x0A);
        }
    }
    std::cout << "Client disconnected.\n";
}