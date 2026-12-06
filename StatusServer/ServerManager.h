#pragma once

#include "Singleton.h"
#include "const.h"

struct ChatServer {
	ChatServer(const std::string& name, const std::string& host, uint16_t port) :name_(name), endpoint_(asio::ip::make_address(host), port) {}

	std::string name_;
	asio::ip::tcp::endpoint endpoint_;
	int conn_count_ = 0;
};

class ServerManager :public Singleton<ServerManager> {
public:
	~ServerManager();

	const ChatServer* get_server(const std::string& name);
	const ChatServer* get_min_count_server();
	void increase_load(const std::string& name);
	void decrease_load(const std::string& name);

private:
	friend Singleton<ServerManager>;
	ServerManager();

	void update_min_server();

	std::unordered_map<std::string, ChatServer*> m_servers;
	std::mutex m_mtx;
	ChatServer* m_min_server;
};

