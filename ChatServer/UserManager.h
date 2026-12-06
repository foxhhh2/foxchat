#pragma once

#include <unordered_map>
#include <mutex>
#include <atomic>
#include <memory>
#include "Singleton.h"

class CSession;
class UserManager :public Singleton<UserManager> {
public:
	~UserManager();

	std::shared_ptr<CSession> get_session(int uid);
	void set_user_session(int uid, std::shared_ptr<CSession> session);
	void remove_user_session(int uid);
	bool in_this_server(int uid);

private:
	friend Singleton<UserManager>;
	UserManager();

	std::mutex m_mtx;
	std::unordered_map<int, std::shared_ptr<CSession>> m_uid_to_sessions;
	std::atomic<bool> m_stop;
};

