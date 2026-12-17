// Profile.cpp
#include "profile.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <spdlog/spdlog.h>

Profile& Profile::get_instance() {
    static Profile instance;
    return instance;
}

bool Profile::load(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open file for loading: " << filename << std::endl;
        return false;
    }

    std::string line;
    while (std::getline(file, line)) {
        trim(line);

        if (line.empty() || line[0] == ';' || line[0] == '#') {
            continue;
        }

        if (line[0] == '[' && line[line.size() - 1] == ']') {
            current_section = line.substr(1, line.size() - 2);
            trim(current_section);
            continue;
        }

        size_t equals_pos = line.find('=');
        if (equals_pos != std::string::npos) {
            std::string key = line.substr(0, equals_pos);
            std::string value = line.substr(equals_pos + 1);

            trim(key);
            trim(value);

            if (value.size() >= 2 &&
                ((value[0] == '"' && value[value.size() - 1] == '"') ||
                 (value[0] == '\'' && value[value.size() - 1] == '\''))) {
                value = value.substr(1, value.size() - 2);
            }

            sections[current_section][key] = value;
        }
    }
    return true;
}

bool Profile::save(const std::string& filename) const {
    errno = 0;
    std::ofstream file(filename);
    if (!file.is_open()) {
        spdlog::error("Configuration save failed: path={} operation=open error={}",
                      filename, errno ? std::strerror(errno) : "stream open failed");
        return false;
    }

    for (std::unordered_map<std::string, std::unordered_map<std::string, std::string>>::const_iterator
             section_it = sections.begin();
         section_it != sections.end();
         ++section_it) {
        file << "[" << section_it->first << "]\n";

        const std::unordered_map<std::string, std::string> &key_values = section_it->second;
        for (std::unordered_map<std::string, std::string>::const_iterator key_it = key_values.begin();
             key_it != key_values.end();
             ++key_it) {
            file << key_it->first << " = " << key_it->second << "\n";
        }

        file << "\n";
    }
    file.flush();
    file.close();
    if (file.fail()) {
        spdlog::error("Configuration save failed: path={} operation=write/close error={}",
                      filename, errno ? std::strerror(errno) : "stream write failed");
        return false;
    }
    return true;
}

void Profile::set_string(const std::string& section_name, const std::string& key, const std::string& value) {
    sections[section_name][key] = value;
}

void Profile::set_int(const std::string& section_name, const std::string& key, int value) {
    sections[section_name][key] = std::to_string(value);
}

void Profile::set_bool(const std::string& section_name, const std::string& key, bool value) {
    sections[section_name][key] = value ? "true" : "false";
}

void Profile::set_double(const std::string& section_name, const std::string& key, double value) {
    sections[section_name][key] = std::to_string(value);
}

void Profile::set_int_vector(const std::string& section_name, const std::string& key, const std::vector<int>& values) {
    std::string value_str;
    for (size_t i = 0; i < values.size(); ++i) {
        if (i > 0) value_str += ",";
        value_str += std::to_string(values[i]);
    }
    sections[section_name][key] = value_str;
}

std::string Profile::get_string(const std::string& section_name, const std::string& key, const std::string& default_value) const {
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>>::const_iterator section_it = sections.find(section_name);
    if (section_it == sections.end()) {
        return default_value;
    }

    std::unordered_map<std::string, std::string>::const_iterator key_it = section_it->second.find(key);
    if (key_it == section_it->second.end()) {
        return default_value;
    }

    return key_it->second;
}

int Profile::get_int(const std::string& section_name, const std::string& key, int default_value) const {
    std::string value = get_string(section_name, key, "");
    if (value.empty()) {
        return default_value;
    }

    try {
        return std::stoi(value);
    } catch (...) {
        return default_value;
    }
}

bool Profile::get_bool(const std::string& section_name, const std::string& key, bool default_value) const {
    std::string value = get_string(section_name, key, "");
    if (value.empty()) {
        return default_value;
    }

    std::string lower_value = to_lower(value);
    return (lower_value == "true" || lower_value == "yes" ||
            lower_value == "1" || lower_value == "on");
}

double Profile::get_double(const std::string& section_name, const std::string& key, double default_value) const {
    std::string value = get_string(section_name, key, "");
    if (value.empty()) {
        return default_value;
    }

    try {
        return std::stod(value);
    } catch (...) {
        return default_value;
    }
}

std::vector<int> Profile::get_int_vector(const std::string& section_name, const std::string& key, const std::vector<int>& default_value) const {
    std::string value_str = get_string(section_name, key, "");
    if (value_str.empty()) {
        return default_value;
    }

    std::vector<int> result;
    std::stringstream ss(value_str);
    std::string item;

    while (std::getline(ss, item, ',')) {
        try {
            trim(item);
            if (!item.empty()) {
                result.push_back(std::stoi(item));
            }
        } catch (...) {
            return default_value;
        }
    }

    return result;
}

bool Profile::remove_key(const std::string& section_name, const std::string& key) {
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>>::iterator section_it = sections.find(section_name);
    if (section_it == sections.end()) {
        return false;
    }
    return section_it->second.erase(key) > 0;
}

bool Profile::remove_section(const std::string& section_name) {
    return sections.erase(section_name) > 0;
}

bool Profile::has_section(const std::string& section_name) const {
    return sections.find(section_name) != sections.end();
}

bool Profile::has_key(const std::string& section_name, const std::string& key) const {
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>>::const_iterator section_it = sections.find(section_name);
    if (section_it == sections.end()) {
        return false;
    }
    return section_it->second.find(key) != section_it->second.end();
}

std::vector<std::string> Profile::get_sections() const {
    std::vector<std::string> result;
    result.reserve(sections.size());
    for (std::unordered_map<std::string, std::unordered_map<std::string, std::string>>::const_iterator
             section_it = sections.begin();
         section_it != sections.end();
         ++section_it) {
        result.push_back(section_it->first);
    }
    return result;
}

std::vector<std::string> Profile::get_keys(const std::string& section_name) const {
    std::vector<std::string> result;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>>::const_iterator section_it = sections.find(section_name);
    if (section_it != sections.end()) {
        result.reserve(section_it->second.size());
        for (std::unordered_map<std::string, std::string>::const_iterator key_it = section_it->second.begin();
             key_it != section_it->second.end();
             ++key_it) {
            result.push_back(key_it->first);
        }
    }
    return result;
}

void Profile::clear() {
    sections.clear();
    current_section.clear();
}

void Profile::trim(std::string& str) {
    std::string::iterator first = std::find_if(str.begin(), str.end(),
                                               [](unsigned char ch) { return !std::isspace(ch); });
    str.erase(str.begin(), first);

    std::string::reverse_iterator last = std::find_if(str.rbegin(), str.rend(),
                                                      [](unsigned char ch) { return !std::isspace(ch); });
    str.erase(last.base(), str.end());
}

std::string Profile::to_lower(const std::string& str) {
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(),
                  [](unsigned char c) { return std::tolower(c); });
    return result;
}
