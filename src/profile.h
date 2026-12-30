// 模块说明：INI 格式的配置读取、类型转换和保存。
// Profile.h
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

/**
 * @brief A simple INI file parser and writer class.
 */
class Profile {

private:

    Profile() = default;

    ~Profile() = default;

    Profile(const Profile&) = delete;

    Profile& operator=(const Profile&) = delete;

    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> sections;
    std::string current_section;

public:

    static Profile& get_instance();

    bool load(const std::string& filename);

    bool save(const std::string& filename) const;

    void set_string(const std::string& section_name, const std::string& key, const std::string& value);
    void set_int(const std::string& section_name, const std::string& key, int value);
    void set_bool(const std::string& section_name, const std::string& key, bool value);
    void set_double(const std::string& section_name, const std::string& key, double value);
    void set_int_vector(const std::string& section_name, const std::string& key, const std::vector<int>& values);

    std::string get_string(const std::string& section_name, const std::string& key, const std::string& default_value = "") const;
    int get_int(const std::string& section_name, const std::string& key, int default_value = 0) const;
    bool get_bool(const std::string& section_name, const std::string& key, bool default_value = false) const;
    double get_double(const std::string& section_name, const std::string& key, double default_value = 0.0) const;
    std::vector<int> get_int_vector(const std::string& section_name, const std::string& key, const std::vector<int>& default_value = {}) const;

    bool remove_key(const std::string& section_name, const std::string& key);
    bool remove_section(const std::string& section_name);
    bool has_section(const std::string& section_name) const;
    bool has_key(const std::string& section_name, const std::string& key) const;
    std::vector<std::string> get_sections() const;
    std::vector<std::string> get_keys(const std::string& section_name) const;
    void clear();

private:
    static void trim(std::string& str);
    static std::string to_lower(const std::string& str);
};

#define gprofile (Profile::get_instance())
