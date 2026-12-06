#pragma once

#include <shared_mutex>
#include <unordered_map>
#include "Singleton.h"
#include "const.h"

struct ChatServer {
	ChatServer(const std::string& name, const std::string& host, uint16_t port) :name_(name), endpoint_(asio::ip::make_address(host), port) {}

	std::string name_;
	asio::ip::tcp::endpoint endpoint_;
};

class ServerManager :public Singleton<ServerManager> {
public:
	~ServerManager();

	const asio::ip::tcp::endpoint* get_server_endpoint(const std::string& name);

private:
	friend Singleton<ServerManager>;
	ServerManager();

	std::shared_mutex m_sh_mtx;
	std::unordered_map<std::string, ChatServer*> m_servers;
};

