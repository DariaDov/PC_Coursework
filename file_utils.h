#pragma once
#include <fstream>
#include <format>
#include <iostream>
#include "data.h"

std::string get_file_name(int idx) {
    return std::format("{:07}.txt", idx);
}

int read_file(const int idx, std::string& title, std::string& author, std::string& year, std::string& pages, std::string& text) {
    std::string file_name = std::format("{}/{}", data_path, get_file_name(idx));
    std::ifstream f(file_name);
    if (!f.is_open()) return -1;

    std::getline(f, title);
    if (title.empty()) return -1;
    std::getline(f, author);
    if (author.empty()) return -1;
    std::getline(f, year);
    if (year.empty()) return -1;
    std::getline(f, pages);
    if (pages.empty()) return -1;
    text = std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (text.empty()) return -1;
    f.close();
    return 0;
}

bool file_name_check(const std::string& file_name) {
    std::regex file_name_pattern(R"(\d{7}\.txt)");
    return std::regex_match(file_name, file_name_pattern);
}