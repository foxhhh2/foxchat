#include "UserManager.h"
#include "CSession.h"

UserManager::~UserManager() {
	if (!m_stop) {
		std::lock_guard<std::mutex> lock(m_mtx);
		m_stop = true;
		m_uid_to_sessions.clear();
	}
}

std::shared_ptr<CSession> UserManager::get_session(int uid)
{
	std::lock_guard<std::mutex> lock(m_mtx);
	if (auto it = m_uid_to_sessions.find(uid);it == m_uid_to_sessions.end()) {
		return nullptr;
	}
	else {
		return it->second;
	}
}

void UserManager::set_user_session(int uid, std::shared_ptr<CSession> session) {
	std::lock_guard<std::mutex> lock(m_mtx);
	if (m_stop) {
		return;
	}
	m_uid_to_sessions[uid] = session;
}

void UserManager::remove_user_session(int uid) {
	std::lock_guard<std::mutex> lock(m_mtx);
	m_uid_to_sessions.erase(uid);
}

bool UserManager::in_this_server(int uid) {
	return m_uid_to_sessions.find(uid) != m_uid_to_sessions.end();
}

UserManager::UserManager() :m_stop(false) {

}