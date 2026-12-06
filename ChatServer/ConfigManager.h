#pragma once

#include <map>
#include <string>
#include <filesystem>
#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/ini_parser.hpp>

namespace fs = std::filesystem;

class ConfigManager{
	friend ConfigManager;
public:
	using SectionInfo = std::map<std::string, std::string>;
	ConfigManager(const ConfigManager& other)noexcept;
	ConfigManager& operator=(const ConfigManager& other)noexcept;
	ConfigManager(ConfigManager&& other)noexcept;
	ConfigManager& operator=(ConfigManager&& other)noexcept;

	SectionInfo& operator[](const std::string& key);

	static ConfigManager& GetInstance();

private:
	ConfigManager();

	std::map<std::string, SectionInfo> m_config;
	fs::path m_config_path;
};

