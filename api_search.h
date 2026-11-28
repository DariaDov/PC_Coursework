#pragma once
#include <vector>
#include <algorithm>
#include <format>
#include "simdjson.h"
#include "data.h"
#include "ollama_service.h"

using namespace simdjson;

#define MAX_SEARCH_RESULT 10
#define TAG_SCORE_MUL 2
#define QUERY "query"
#define MODE "mode"

using ScoreMap = std::map<int, int>;

ScoreMap get_score(const StringSet& words, const IndexMap& index) {
    std::map<int, int> scores;
    if (words.empty()) return scores;

    // find score base
    // the more the word is met in the documents the less score it will get (score = score_base - word_found)
    // i.e. most used words get less score
    // so the score base is equal to the number the most used word is found in the document + 1
    size_t score_base = 0;
    for (auto word: words) {
        auto w_score = index.at(word).size();
        if (w_score > score_base) score_base = w_score;
    }
    score_base++;

    for (auto word: words) {
        auto w_index = index.at(word);
        for (int i = 0; i < w_index.size(); i++) {
	    scores[w_index[i]] += score_base - w_index.size();
        }
    }

    return scores;
}

ScoreMap score_merge(const ScoreMap& tag_score, const ScoreMap& text_score) {
    auto score = text_score;

    for (const auto& [key, value]: tag_score) {
        score[key] += value * TAG_SCORE_MUL;
    }

    return score;
}

std::vector<std::pair<int, int>> search(std::string query) {
    std::transform(query.begin(), query.end(), query.begin(), [](unsigned char c){ return std::tolower(c); });

    StringSet words = words_extractor(query);

    auto tag_score = get_score(words, tag_index);
    auto text_score = get_score(words, text_index);

    auto score_merged = score_merge(tag_score, text_score);

    std::vector<std::pair<int, int>> scores(score_merged.begin(), score_merged.end());

    std::sort(scores.begin(), scores.end(), [](const auto& a, const auto& b) {
        return a.second > b.second;
    });
    if (!scores.empty()) {
        int max_score = scores[0].second;
        for (auto& s: scores) s.second = s.second * 100 / max_score;
    }

    return scores;
}

builder::string_builder response_body_constructor(const std::vector<std::pair<int, int>>& scores, unsigned long long dur) {
    builder::string_builder sb;
    sb.start_object();
    sb.escape_and_append_with_quotes("results");
    sb.append_colon();
    sb.start_array();

    for (int i = 0; i < std::min((size_t)MAX_SEARCH_RESULT, scores.size()); i++) {
        std::string author, year, title, text, pages;
        read_file(scores[i].first, title, author, year, pages, text);

        if (i > 0) sb.append_comma();

        sb.start_object();
        sb.append_key_value<"doc_id">(scores[i].first);
        sb.append_comma();
        sb.append_key_value<"score">(scores[i].second / 100.0);
        sb.append_comma();
        sb.append_key_value<"year">(year);
        sb.append_comma();
        sb.append_key_value<"title">(title);
        sb.append_comma();
        sb.append_key_value<"snippet">("..." + utf8_tail(text, 1500) + "...");
        sb.end_object();
    }

    sb.end_array();
    sb.append_comma();
    sb.append_key_value<"time_ms">(dur);
    sb.end_object();

    return sb;
}

std::string get_search_result(const std::string& query, std::function<void(int, std::string&)> callback) {
    auto start = std::chrono::steady_clock::now();
    
    std::mutex mtx;
    std::condition_variable cv;

    OllamaTask ollama_task;
    ollama_task.query = query;
    std::string expansion;

    bool done = false;

    ollama_task.callback = [&](OllamaTask& task) {
        {
            std::lock_guard<std::mutex> lock(mtx);
            expansion = task.response;
            done = true;
        }
        cv.notify_one();
    };

    ollama_service.enqueue(ollama_task);

    std::unique_lock<std::mutex> lock(mtx);
    cv.wait(lock, [&]{ return done; });

    if (callback) callback(1, expansion);

    auto scores = search(query + " " + expansion);

    auto end = std::chrono::steady_clock::now();
    auto dur = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    auto sb = response_body_constructor(scores, dur);
    std::string json(sb.c_str()); 
    if (callback) callback(2, json);
    return json;
}

bool check_search_params(const dom::element& params) {
    simdjson::dom::element field;
    auto error = params[QUERY].get(field);
    if (error == simdjson::NO_SUCH_FIELD || !params[QUERY].is_string()) {
        return false;
    }
    error = params[MODE].get(field);
    if (error == simdjson::NO_SUCH_FIELD || !params[MODE].is_string()) {
        return false;
    }
    return true;
}

void search_request(int socket, const KeyValueMap& header_map, std::string& body, std::function<void(int, std::string&)> callback = nullptr) {
    if (index_stat.documents == 0) {
        send_http_response(socket, 409, "Dataset is empty", "");
        return;
    }

    std::shared_lock index_lock(index_mtx, std::try_to_lock);

    if (!index_lock.owns_lock()) {
        send_http_response(socket, 409, "Indexing is in progress", "");
        return;
    }

    dom::parser parser;
    dom::element params;
    if (get_request_body(socket, header_map, body, parser, params) < 0) {
        return;
    }

    if (!check_search_params(params)) {
        send_http_response(socket, 400, "Bad Request", "Incorrect param name or value\n");
        return;
    }

    std::string query = std::string(params["query"].get_string().value());
    std::string mode = std::string(params["mode"].get_string().value());

    std::cout << query << " | " << mode << std::endl;

    send_http_response_extra(socket, 200, "OK", "Access-Control-Allow-Origin: *", get_search_result(query, callback), APPLICATION_JSON);
}