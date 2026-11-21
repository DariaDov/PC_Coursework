#include <iostream>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <format>
#include <unistd.h>
#include <thread>
#include "json_parser.h"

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

    std::cout << server_host << " " << server_port << " " << query << std::endl;

    sockaddr_in server_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(std::stoi(server_port)),
        .sin_addr = {.s_addr = inet_addr(server_host.c_str())}
    };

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

    std::string json_body = std::format(R"({{ "query": "{}", "mode": "keyword"}})", query);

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

        int doc_pos = 0;

        while ((doc_pos = body.find("\"doc_id\":", doc_pos)) != std::string::npos) {
            int score_pos = body.find("\"score\":", doc_pos);
            int year_pos = body.find("\"year\":", score_pos);
            int title_pos = body.find("\"title\":", year_pos);
            int snippet_pos = body.find("\"snippet\":", title_pos);

            std::string key, doc_id, score, year, title, snippet; 
            parse_json_row(&body, doc_pos, score_pos - 2, key, doc_id);
            parse_json_row(&body, score_pos, year_pos - 2, key, score);
            parse_json_row(&body, year_pos, title_pos - 2, key, year);
            parse_json_row(&body, title_pos, snippet_pos - 2, key, title);
            parse_json_row(&body, snippet_pos, body.find("\"\n}", snippet_pos), key, snippet);

            doc_pos = snippet_pos;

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