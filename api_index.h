#pragma once
#include <thread>
#include <sys/socket.h>
#include <unistd.h>
#include <fstream>
#include "simdjson.h"
#include "string_utils.h"
#include "network.h"
#include "data.h"
#include "thread_pool.h"

using namespace simdjson;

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

void dataset_indexer(const size_t pos) {
    Data book;
    books.get(pos, book);
    std::string tag = book.author + " " + book.year + " " + book.title;
    string_indexer(pos, tag, stop_words, tag_index);
    string_indexer(pos, book.text, stop_words, text_index);
}

int index_thread_worker(IndexTask& task) {
    dataset_indexer(task.idx);
    return 0;
}

using IndexThreadPool = ThreadPool<IndexTask>;

int index_task_producer(const std::string& file_data, IndexThreadPool& thread_pool) {
    ondemand::parser parser;
    padded_string json(file_data);
    ondemand::document dataset = parser.iterate(json);
    auto d = dataset["array"];

    for (auto data : d) {
        Data book;

        book.title = std::string(data["title"].get_string().value());
        book.author = std::string(data["author"].get_string().value());
        book.year = std::to_string(data["year"].get_int64().value());
        book.page_count =std::to_string(data["page_count"].get_int64().value());
        book.text = std::string(data["full_text"].get_string().value());
        
        auto pos = books.push_back(book);
        IndexTask task{pos - 1};
        thread_pool.enqueue(task);
    }

    return books.size();
}

void index_request(int socket, const KeyValueMap& header_map, std::string& body) {
    std::unique_lock lock(index_mtx);

    if (!header_map.contains(CONTENT_LENGH) || !header_map.contains(CONTENT_TYPE)) {
        send_http_response(socket, 400, "Bad Request", "", "Missing Content-Length or Content-Type.\n");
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

    size_t b_pos = header_map.at(CONTENT_TYPE).find(MULTYPART_BOUNDARY_PREFIX);
    if (b_pos == std::string::npos) {
        send_http_response(socket, 400, "Bad Request", "Missing multipart boundary.\n");
        return;
    }

    std::string boundary = "--" + header_map.at(CONTENT_TYPE).substr(b_pos + std::strlen(MULTYPART_BOUNDARY_PREFIX));

    std::string param_value;
    std::string file_data;
    size_t pos = 0;

    while ((pos = body.find(boundary, pos)) != std::string::npos) {
        if (body.compare(pos + boundary.length(), 2, "--") == 0) break;

        size_t part_header_end = body.find("\r\n\r\n", pos);
        if (part_header_end == std::string::npos) break;

        std::string headers = body.substr(pos, part_header_end - pos);
        size_t data_start = part_header_end + 4;

        size_t next_boundary = body.find("\r\n" + boundary, data_start);
        if (next_boundary == std::string::npos) break;

        std::string content = body.substr(data_start, next_boundary - data_start);

        KeyValueMap b_header_map;
        header_parser(headers, b_header_map);
        int error = 0;
        std::string filename = extract_param(b_header_map[CONTENT_DISPOSITION], "filename", error);
        if (error < 0) {
            send_http_response(socket, 400, "Bad Request", "Incorrect value for filename parameter.\n");
            return;
        }

        std::string name = extract_param(b_header_map[CONTENT_DISPOSITION], "name", error);
        if (error < 0) {
            send_http_response(socket, 400, "Bad Request", "Incorrect value for name parameter.\n");
            return;
        }

        if (!filename.empty()) {
            file_data = content;
        } else if (!name.empty()) {
            param_value = content;
        }

        pos = next_boundary + 2;
    }

    if (file_data.size() == 0 || param_value.size() == 0) {
        send_http_response(socket, 400, "Bad Request", "Missing file or param section.\n");
        return;
    }

    IndexThreadPool t_pool;

    int threads = std::stoull(param_value);
    t_pool.initialize(threads, index_thread_worker);

    auto start = std::chrono::steady_clock::now();
    books.clear();
    text_index.clear();
    tag_index.clear();

    int tasks_cnt = index_task_producer(file_data, t_pool);

    while (t_pool.tasks_complited < tasks_cnt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    auto end = std::chrono::steady_clock::now();
    auto dur = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    send_http_response_extra(socket, 200, "OK", "Access-Control-Allow-Origin: *", "");

    text_index.print_stats(); //
    tag_index.print_stats();

    index_stat.documents = books.size();
    index_stat.index_build_time_ms = dur;
    index_stat.threads_used = threads;

    std::cout << dur << std::endl;
}