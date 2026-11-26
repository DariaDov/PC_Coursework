#pragma once
#include <string>
#include <vector>
#include <map>
#include <set>
#include <shared_mutex>
#include "data_struct.h"

struct Data {
    std::string title;
    std::string author;
    std::string year;
    std::string page_count;
    std::string text;
};

struct IndexStatistic {
    int documents;
    unsigned int index_build_time_ms;
    short threads_used;
} index_stat;

using DataArray = ThreadSafeVector<Data>;
using KeyValueMap = std::map<std::string, std::string>; 
using StringSet = std::set<std::string>;

using StopWords = std::set<std::string>;
using IndexMap = HashMap<std::string, ThreadSafeVector<std::size_t>>;

StopWords stop_words;

IndexMap tag_index(17);
IndexMap text_index(21);

std::shared_mutex index_mtx;

// global vars set from env vars
#define BOOK_SEARCH_STOP_WORDS_FILE "BOOK_SEARCH_STOP_WORDS_FILE"
std::string stop_words_file = "./stop_words.txt";
#define BOOK_SEARCH_LISTEN_ADDRESS "BOOK_SEARCH_LISTEN_ADDRESS"
std::string listen_address = "127.0.0.1";
#define BOOK_SEARCH_LISTEN_PORT "BOOK_SEARCH_LISTEN_PORT"
int listen_port = 5000;
#define BOOK_SEARCH_OLLAMA_HOST "BOOK_SEARCH_OLLAMA_HOST"
std::string ollama_host = "127.0.0.1";
#define BOOK_SEARCH_OLLAMA_PORT "BOOK_SEARCH_OLLAMA_PORT"
int ollama_port = 11434;
#define BOOK_SEARCH_OLLAMA_MODEL "BOOK_SEARCH_OLLAMA_MODEL"
std::string ollama_model = "hf.co/s-emanuilov/query-expansion-Qwen2.5-7B-GGUF:Q8_0";
std::string data_path = "./Data";