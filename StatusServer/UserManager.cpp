#include <iostream>
#include "UserManager.h"
#include "ServerManager.h"
#include "RedisManager.h"

void UserManager::online(int uid, const std::string& name) {
	std::lock_guard<std::shared_mutex> lock(m_sh_mtx);
	static ServerManager& s_server_manager = ServerManager::GetInstance();
	auto server = s_server_manager.get_server(name);
	if (!server) {
		return;
	}
	auto it = m_user_to_server.find(uid);
	if (it == m_user_to_server.end()) {
		//第一次登录该服务器
		m_user_to_server.emplace(uid, UserToServer{ &server->endpoint_, &server->name_, uid, true });
	}
	else {
		//不是第一次登录服务器的话就只需要改标志位
		it->second.endpoint_ = &server->endpoint_;
		it->second.server_name_ = &server->name_;
		it->second.online_ = true;
	}
	//设置redis中的uid和server对应关系
	RedisManager::GetInstance().get().set(USERIPPREFIX + std::to_string(uid), name);
	ServerManager::GetInstance().increase_load(name);
}

void UserManager::offline(int uid) {
	std::cout << "user: " << uid << " offlined" << std::endl;
	std::lock_guard<std::shared_mutex> lock(m_sh_mtx);
	auto it = m_user_to_server.find(uid);
	if (it == m_user_to_server.end()) {
		return;
	}
	it->second.online_ = false;
	//删除redis中的uid和server对应关系
	RedisManager::GetInstance().get().del(USERIPPREFIX + std::to_string(uid));
	ServerManager::GetInstance().decrease_load(*it->second.server_name_);
}

const UserToServer* UserManager::user_to_server(int uid) {
	std::shared_lock<std::shared_mutex> sh_lock(m_sh_mtx);
	auto it = m_user_to_server.find(uid);
	if (it == m_user_to_server.end()) {
		return nullptr;
	}
	if (!it->second.online_) {
		return nullptr;
	}
	return &it->second;
}
