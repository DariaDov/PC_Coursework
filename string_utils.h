#pragma once
#include <string>
#include <algorithm>
#include <cctype>
#include <regex>
#include "data.h"

void remove_whitespace(std::string& str) {
    str.erase(std::remove_if(str.begin(), str.end(), ::isspace), str.end());
}

std::pair<std::string, std::string> parse_key_value_string(std::string& str, const char delimiter = ':') {
    remove_whitespace(str);
    size_t pos = str.find(delimiter);

    if (pos != std::string::npos) {
        std::string key = str.substr(0, pos);
        std::string value = str.substr(pos + 1);
        return std::make_pair(key, value);
    }
    return std::make_pair(std::string(), std::string());
}

std::string word_extractor(const std::string& str, std::string::size_type& pos) {
    // skip initial delimiters
    while (pos < str.size() && !std::isalpha(str[pos]) && !std::isdigit(str[pos])) pos++;

    // collect word characters
    std::string word;
    while (pos < str.size() && (std::isalpha(str[pos]) || std::isdigit(str[pos]))) {
	    word += str[pos];
	    pos++;
    }
    return word;
}

StringSet words_extractor(const std::string& str) {
    StringSet words;
    std::size_t pos = 0;
    while (true) {
        std::string word = word_extractor(str, pos);
        if (word.empty()) break;
        words.insert(word);
    }
    return words;
}

std::string utf8_tail(const std::string& s, size_t max_bytes) {
    if (s.size() <= max_bytes) return s;
    size_t start = s.size() - max_bytes;
    while (start < s.size() && (static_cast<unsigned char>(s[start]) & 0xC0) == 0x80) start++;
    return s.substr(start);
}