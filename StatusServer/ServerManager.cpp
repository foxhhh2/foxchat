#include "ServerManager.h"
#include "ConfigManager.h"
#include "RedisManager.h"

ServerManager::~ServerManager() {
	std::lock_guard<std::mutex> lock(m_mtx);
	for (auto& i : m_servers) {
		delete i.second;
	}
	//删除redis中的服务器负载缓存
	RedisManager::GetInstance().get().del(LOGIN_COUNT);
}

const ChatServer* ServerManager::get_server(const std::string& name) {
	std::lock_guard<std::mutex> lock(m_mtx);
	auto it = m_servers.find(name);
	if (it == m_servers.end()) {
		return nullptr;
	}
	return it->second;
}

const ChatServer* ServerManager::get_min_count_server() {
	std::lock_guard<std::mutex> lock(m_mtx);
	return m_min_server;
}

void ServerManager::increase_load(const std::string& name) {
	std::lock_guard<std::mutex> lock(m_mtx);
	auto it = m_servers.find(name);
	if (it == m_servers.end()) {
		return;
	}
	it->second->conn_count_++;
	//更新redis中的负载缓存
	RedisManager::GetInstance().get().zincrby(LOGIN_COUNT, 1.0, name);
	if (name == m_min_server->name_) {
		update_min_server();
	}
}

void ServerManager::decrease_load(const std::string& name) {
	std::lock_guard<std::mutex> lock(m_mtx);
	auto it = m_servers.find(name);
	if (it == m_servers.end()) {
		return;
	}
	it->second->conn_count_--;
	//更新redis中的负载缓存
	RedisManager::GetInstance().get().zincrby(LOGIN_COUNT, -1.0, name);
	if (name != m_min_server->name_) {
		update_min_server();
	}
}

ServerManager::ServerManager() {
	auto& cfg = ConfigManager::GetInstance();
	auto& server_list = cfg["chatservers"]["name"];

	std::vector<std::string> servers = split(server_list, ',');

	for (auto& i : servers) {
		if (cfg[i]["name"].empty()) {
			continue;
		}
		m_servers.emplace(cfg[i]["name"], new ChatServer(cfg[i]["name"], cfg[i]["host"], std::stoi(cfg[i]["port"])));
	}
	m_min_server = m_servers.begin()->second;
}

void ServerManager::update_min_server() {
	for (auto& i : m_servers) {
		if (i.second->conn_count_ < m_min_server->conn_count_) {
			m_min_server = i.second;
		}
	}
}
