#pragma once
#include <fstream>
#include <format>
#include <iostream>
#include "data.h"

int read_file(const int idx, std::string& title, std::string& author, std::string& year, std::string& pages, std::string& text) {
    std::string file_name = std::format("{}/{:07}.txt", data_path, idx);
    std::ifstream f(file_name);
    if (!f.is_open()) {
        std::cout << "Error: could not open file " << file_name << std::endl;
        return -1;
    }
    std::getline(f, title);
    std::getline(f, author);
    std::getline(f, year);
    std::getline(f, pages);
    text = std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    f.close();
    return 0;
}