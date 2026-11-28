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

#define THREADS "threads"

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
    if (read_file(task.idx, title, author, year, pages, text) < 0) {
        std::cout << "Error: could not open file or file content isn't complete " << get_file_name(task.idx) << std::endl;
    }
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
            if (file_name_check(entry.path().filename().string())) {
                IndexTask task{};
                task.idx = std::stoull(entry.path().stem().string());
                thread_pool.enqueue(task);
                cnt++;
            }
            else {
                std::cout << "File " << entry.path().filename().string() << " skipped because of incorrect naming" << std::endl;
            }
        }
    }

    return cnt;
}

bool check_index_params(const dom::element& params) {
    simdjson::dom::element field;
    auto error = params[THREADS].get(field);
    if (error == simdjson::NO_SUCH_FIELD || !params[THREADS].is_uint64()) {
        return false;
    }
    return true;
}

void index_request(int socket, const KeyValueMap& header_map, std::string& body) {
    std::unique_lock lock(index_mtx);

    dom::parser parser;
    dom::element params;
    if (get_request_body(socket, header_map, body, parser, params) < 0) {
        return;
    }

    if (!check_index_params(params)) {
        send_http_response(socket, 400, "Bad Request", "Incorrect param name or value\n");
        return;
    }

    IndexThreadPool t_pool;
    int threads = static_cast<int>(params[THREADS].get_int64().value());
    t_pool.initialize(threads, index_thread_worker);

    auto start = std::chrono::steady_clock::now();
    text_index.clear();
    tag_index.clear();

    int tasks_cnt = index_task_producer(t_pool);

    if (tasks_cnt <= 0 ){
        send_http_response(socket, 500, "Internal Server Error", "No dataset folder or dataset is empty.\n");
        return;
    }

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

    std::cout << "Duration: " << dur << " ms" << std::endl;

    std::string response_body = std::format(
        "{{ \"status\": \"ok\", \"documents_indexed\": {}, \"time_ms\": {} }}\n", 
        index_stat.documents, 
        index_stat.index_build_time_ms
    );

    send_http_response(socket, 200, "OK", response_body, APPLICATION_JSON);
}