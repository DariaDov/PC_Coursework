#include <iostream>
#include <sys/socket.h>
#include <unistd.h>
#include <thread>
#include "api_index.h"
#include "data_struct.h"
#include "network.h"
#include "requests.h"
#include "ollama_service.h"

int sock = socket(AF_INET, SOCK_STREAM, 0);

void resolve_env_var(std::string& var, const std::string& env_var_name) {
    char *value = std::getenv(env_var_name.c_str());
    if (value) {
        var = std::move(std::string(value));
        std::cout << "env: " << env_var_name << " = " << value << std::endl;
    }
    else {
	    std::cout << env_var_name << " not found, use default: " << var << std::endl;
    }
}

int resolve_env_var(int& var, const std::string& env_var_name) {
    char *value = std::getenv(env_var_name.c_str());
    if (value) {
        try {
            var = std::stoi(value);
        }
        catch (...) {
            std::cout << env_var_name << " value convertion error: " << var << std::endl;
            return -1;
        }
        std::cout << "env: " << env_var_name << " = " << value << std::endl;
    }
    else {
        std::cout << env_var_name << " not found, use default: " << var << std::endl;
    }
    return 0;
}

int main(int, char**){
    std::cout.setf(std::ios::unitbuf);

    resolve_env_var(listen_address, BOOK_SEARCH_LISTEN_ADDRESS);
    if (resolve_env_var(listen_port, BOOK_SEARCH_LISTEN_PORT) < 0) return 1;
    resolve_env_var(stop_words_file, BOOK_SEARCH_STOP_WORDS_FILE);
    resolve_env_var(ollama_host, BOOK_SEARCH_OLLAMA_HOST);
    if (resolve_env_var(ollama_port, BOOK_SEARCH_OLLAMA_PORT) < 0) return 1;
    resolve_env_var(ollama_model, BOOK_SEARCH_OLLAMA_MODEL);

    if (sock == -1) {
        std::cerr << "Помилка виклику socket" << std::endl;
        return 1;
    }

    sockaddr_in serv_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(listen_port),
        .sin_addr = {.s_addr = inet_addr(listen_address.c_str())}
    };

    ollama_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(ollama_port),
        .sin_addr = {.s_addr = inet_addr(ollama_host.c_str())}
    };
    
    int opt = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    if (bind(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) == -1) {
        std::cerr << "Помилка виклику bind" << std::endl;
        close(sock);
        return 1;
    }

    if (listen(sock, SOMAXCONN) == -1) {
        std::cerr << "Помилка виклику listen" << std::endl;
        close(sock);
        return 1;
    }

    ollama_service.initialize(1, ollama_worker);

    load_stop_words();

    std::cout << "--Listening--" << std::endl;

    while (true) {
        int new_socket = accept(sock, NULL, NULL);
        if (new_socket != -1) {
            std::cout << "--Server is starting working with client--" << std::endl;
            auto thread = std::thread(handle_request, new_socket);
            thread.detach();
        }
    }

    return 0;
}