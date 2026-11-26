#pragma once
#include <thread>
#include <sys/socket.h>
#include <unistd.h>
#include <fstream>
#include <filesystem>
#include "simdjson.h"
#include "string_utils.h"
#include "network.h"
#include "data.h"
#include "thread_pool.h"
#include "file_utils.h"

using namespace simdjson;
namespace fs = std::filesystem;

struct IndexTask {
    size_t idx;
    std::function<void(IndexTask)> callback = nullptr;

    IndexTask() {}
    IndexTask(const IndexTask& src): idx(src.idx) {}
    IndexTask(size_t idx): idx(idx) {}
};

void load_stop_words() {
    std::ifstream f(stop_words_file);
    std::string wrd;
    while (f >> wrd) {
	stop_words.insert(wrd);
    }
    f.close();     
}

void string_indexer(const std::size_t doc_id, const std::string& str, const StopWords& stop_words, IndexMap& index) {
    StringSet word_list;
    std::string word;
    std::string::size_type word_pos = 0;
    while(true) {
        word = word_extractor(str, word_pos);
        if (word.empty()) break;
        if (word.length() < 3) continue;

        // to lower case
        std::transform(word.begin(), word.end(), word.begin(), [](unsigned char c){ return std::tolower(c); });

        // skip stop words
        if (stop_words.contains(word)) continue;
        word_list.insert(word);
    }
    
	index.push_back(word_list, doc_id);
}

void dataset_indexer(const size_t pos, const std::string& author, const std::string& year, const std::string& title, const std::string& text) {
    std::string tag = author + " " + year + " " + title;
    string_indexer(pos, tag, stop_words, tag_index);
    string_indexer(pos, text, stop_words, text_index);
}

int index_thread_worker(IndexTask& task) {
    std::string author, year, title, text, pages;
    read_file(task.idx, title, author, year, pages, text);

    std::cout << task.idx << " ";
    dataset_indexer(task.idx, author, year, title, text);
    return 0;
}

using IndexThreadPool = ThreadPool<IndexTask>;

int index_task_producer(IndexThreadPool& thread_pool) {
    if (!fs::exists(data_path) || !fs::is_directory(data_path)) {
        std::cout << "Directory does not exist: " << data_path << '\n';
        return -1;
    }

    int cnt = 0;
    for (const auto& entry : fs::directory_iterator(data_path)) {
        if (entry.is_regular_file()) {
            if (entry.path().extension() == ".txt") {
                IndexTask task{};
                task.idx = std::stoull(entry.path().stem().string());
                thread_pool.enqueue(task);
                cnt++;
            }
        }
    }

    return cnt;
}

void index_request(int socket, const KeyValueMap& header_map, std::string& body) {
    std::unique_lock lock(index_mtx);

    if (!header_map.contains(CONTENT_LENGH) || !header_map.contains(CONTENT_TYPE)) {
        send_http_response(socket, 400, "Bad Request", "Missing Content-Length or Content-Type.\n");
        return;
    }

    size_t content_length = std::stoull(header_map.at(CONTENT_LENGH));

    char temp[4096];
    while (body.size() < content_length) {
        int bytes = recv(socket, temp, sizeof(temp), 0);
        if (bytes <= 0) break;
        body.append(temp, bytes);
    }

    if (body.size() < content_length) {
        send_http_response(socket, 400, "Bad Request", "Incomplete request body.\n");
        return;
    }

    dom::parser parser;
    dom::element params;
    if (get_request_body(socket, header_map, body, parser, params) < 0) {
        return;
    }

    IndexThreadPool t_pool;
    int threads = static_cast<int>(params["threads"].get_int64().value());
    t_pool.initialize(threads, index_thread_worker);

    auto start = std::chrono::steady_clock::now();
    text_index.clear();
    tag_index.clear();

    int tasks_cnt = index_task_producer(t_pool);

    while (t_pool.tasks_complited < tasks_cnt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    auto end = std::chrono::steady_clock::now();
    auto dur = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    text_index.print_stats();
    tag_index.print_stats();

    index_stat.documents = tasks_cnt;
    index_stat.index_build_time_ms = dur;
    index_stat.threads_used = threads;

    std::cout << dur << std::endl;

    std::string response_body = std::format(
        "{{ \"status\": \"ok\", \"documents_indexed\": {}, \"time_ms\": {} }}\n", 
        index_stat.documents, 
        index_stat.index_build_time_ms
    );

    send_http_response(socket, 200, "OK", response_body, APPLICATION_JSON);

    // send_http_response_extra(socket, 200, "OK", "Access-Control-Allow-Origin: *", response_body);
}