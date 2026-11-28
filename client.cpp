#include <iostream>
#include <sys/socket.h>
#include <sys/types.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <format>
#include <unistd.h>
#include <thread>
#include "simdjson.h"

using namespace simdjson;

int main(int arg_cnt, char** args){
    if (arg_cnt != 3) {
        std::cerr << "Incorrect parameters\n";
        return 1;
    }

    std::string arg1 = std::string(args[1]);
    int colon_pos = arg1.find(':');
    std::string server_host = arg1.substr(0, colon_pos);
    std::string server_port = arg1.substr(colon_pos + 1);

    std::string query = std::string(args[2]);

    addrinfo *addr;
    getaddrinfo(server_host.c_str(), server_port.c_str(), nullptr, &addr);
    char ip_str[INET_ADDRSTRLEN]{0};
    inet_ntop(addr->ai_family, &((struct sockaddr_in *)addr->ai_addr)->sin_addr, ip_str, sizeof ip_str);
    freeaddrinfo(addr);

    sockaddr_in server_addr;
    try {
        server_addr = {
            .sin_family = AF_INET,
            .sin_port = htons(std::stoi(server_port)),
            .sin_addr = {.s_addr = inet_addr(ip_str)}
        };
    }
    catch (...) {
        std::cout << "Incorrect server port" << std::endl;
        return 1;
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        std::cerr << "Failed to create socket\n";
        return 1;
    }

    if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        std::cerr << "Connection failed. Is server running on port " + server_port + "?\n";
        close(sock);
        return 1;
    }

    // { "query": "{}", "mode": "keyword"}

    builder::string_builder sb;
    sb.start_object();
    sb.append_key_value<"query">(query);
    sb.append_comma();
    sb.append_key_value<"mode">("keyword");
    sb.end_object();

    std::string json_body(sb.c_str());

    std::string http_request =
        "POST /api/search HTTP/1.1\r\n"
        "Host: " + server_host + ":" + server_port + "\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: " + std::to_string(json_body.length()) + "\r\n"
        "Connection: close\r\n\r\n" + json_body;

    if (send(sock, http_request.c_str(), http_request.length(), 0) < 0) {
        std::cerr << "Failed to send request\n";
        close(sock);
        return 1;
    }

    std::string response;
    char buffer[4096];
    ssize_t bytes_received;
    while ((bytes_received = recv(sock, buffer, sizeof(buffer) - 1, 0)) > 0) {
        buffer[bytes_received] = '\0';
        response += buffer;
    }

    close(sock);

    size_t body_pos = response.find("\r\n\r\n");
    if (body_pos != std::string::npos) {
        std::string headers = response.substr(0, body_pos);
        std::string body = response.substr(body_pos + 4);

        ondemand::parser parser;
        padded_string json(body);
        ondemand::document dataset = parser.iterate(json);
        auto d = dataset["results"];

        for (auto data : d) {
            std::string doc_id = std::to_string(data["doc_id"].get_int64().value());
            std::string score = std::to_string(data["score"].get_float().value());
            std::string year = std::string(data["year"].get_string().value());
            std::string title = std::string(data["title"].get_string().value());
            std::string snippet = std::string(data["snippet"].get_string().value());

            std::cout << std::string(50, '-') << std::endl;
            std::cout << "Document id: " << doc_id << std::endl;
            std::cout << "Score: " << score << std::endl;
            std::cout << "Year: " << year << std::endl;
            std::cout << "Title: " << title << std::endl;
            std::cout << "Snippet: " << snippet << std::endl;
        }
    } else {
        std::cout << response << "\n";
    }

    return 0;
}