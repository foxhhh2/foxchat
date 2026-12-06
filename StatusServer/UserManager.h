#pragma once

#include <unordered_map>
#include <shared_mutex>
#include "Singleton.h"
#include "const.h"

struct UserToServer {
	const asio::ip::tcp::endpoint* endpoint_;
	const std::string* server_name_;
	int uid_;
	bool online_;
};

class UserManager :public Singleton<UserManager> {
public:
	void online(int uid, const std::string& name);
	void offline(int uid);

	const UserToServer* user_to_server(int uid);

private:
	friend Singleton<UserManager>;
	UserManager() = default;

	std::shared_mutex m_sh_mtx;
	std::unordered_map<int, UserToServer> m_user_to_server;
};

