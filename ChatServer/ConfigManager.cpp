#include <iostream>
#include <format>
#include "ConfigManager.h"

ConfigManager& ConfigManager::GetInstance() {
    static ConfigManager s_conf_mgr;
    return s_conf_mgr;
}

ConfigManager::ConfigManager(){
    m_config_path = fs::read_symlink(std::format("/proc/{}/exe", getpid())).parent_path().parent_path() / "config.ini";
    std::cout << "config_path: " << m_config_path << std::endl;

    boost::property_tree::ptree pt;
    boost::property_tree::read_ini(m_config_path.string(), pt);

    for (const auto& i : pt) {
        SectionInfo info;
        for (const auto& j : i.second) {
            info.emplace(j.first, j.second.get_value<std::string>());
        }
        m_config.emplace(i.first, info);
    }

    for (const auto& i : m_config) {
        std::cout << "[" << i.first << "]" << std::endl;
        for (const auto& j : i.second) {
            std::cout << j.first << "=" << j.second << std::endl;
        }
    }
}

ConfigManager::ConfigManager(const ConfigManager& other) noexcept :m_config(other.m_config) {}

ConfigManager& ConfigManager::operator=(const ConfigManager& other)noexcept {
    if (&other == this) {
        return *this;
    }
    m_config = other.m_config;
    return *this;
}

ConfigManager::ConfigManager(ConfigManager&& other) noexcept :m_config(std::move(other.m_config)) {}

ConfigManager& ConfigManager::operator=(ConfigManager&& other)noexcept {
    if (&other == this) {
        return *this;
    }
    m_config = std::move(other.m_config);
    return *this;
}

ConfigManager::SectionInfo& ConfigManager::operator[](const std::string& key) {
    return m_config.find(key)->second;
}
