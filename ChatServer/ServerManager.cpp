#include "ServerManager.h"
#include "ConfigManager.h"

ServerManager::~ServerManager() {
	std::lock_guard<std::shared_mutex> lock(m_sh_mtx);
	for (auto& i : m_servers) {
		delete i.second;
	}
}

const asio::ip::tcp::endpoint* ServerManager::get_server_endpoint(const std::string& name) {
	std::shared_lock<std::shared_mutex> sh_lock(m_sh_mtx);
	auto it = m_servers.find(name);
	if (it == m_servers.end()) {
		return nullptr;
	}
	return &it->second->endpoint_;
}

ServerManager::ServerManager() {
	auto& cfg = ConfigManager::GetInstance();
	auto& server_list = cfg["PeerServer"]["servers"];

	std::vector<std::string> servers = split(server_list, ',');

	for (auto& i : servers) {
		if (cfg[i]["name"].empty()) {
			continue;
		}
		m_servers.emplace(cfg[i]["name"], new ChatServer(cfg[i]["name"], cfg[i]["host"], std::stoi(cfg[i]["port"])));
	}
	m_servers.emplace(cfg["SelfServer"]["name"], new ChatServer(cfg["SelfServer"]["name"], cfg["SelfServer"]["host"], std::stoi(cfg["SelfServer"]["port"])));
}
