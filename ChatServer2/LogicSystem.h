#pragma once

#include "const.h"
#include "Singleton.h"
#include "data.h"
#include "CSession.h"
#include "CServer.h"

class LogicSystem :public Singleton<LogicSystem> {
public:
	~LogicSystem();

	void post_msg_to_que(std::shared_ptr<CSession> cs, MsgId id, const std::string& msg);
	void post_msg_to_que(std::shared_ptr<CSession> cs, MsgId id, const char* msg, uint16_t len);
	void post_msg_to_que(std::shared_ptr<LogicNode> lnode);
	void set_server(std::shared_ptr<CServer> cs);

private:
	friend Singleton<LogicSystem>;
	LogicSystem();

	void deal_msg();
	void register_call_backs();

	void login_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);
	void logout_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);
	void add_friend_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);
	void auth_friend_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);
	void search_user_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);
	void notify_friend_apply_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);
	void notify_authed_apply_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);
	void deal_chat_text_msg(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);
	void heart_beat_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);

	bool reg_friend_apply(int from_uid, int to_uid, const std::string& apply_msg);
	bool get_user_info(int uid, UserInfo& ui);
	bool get_base_info(int uid, UserBaseInfo& ubi);
	bool get_friend_apply_info(int to_uid, std::vector<std::shared_ptr<ApplyInfo>>& list);
	bool get_friend_list(int self_id, std::vector<std::shared_ptr<FriendInfo>>& user_list);
	void get_user_threads_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);
	bool get_user_threads(int64_t userId, int64_t lastId, int pageSize, std::vector<std::shared_ptr<ChatThreadInfo>>& threads, bool loadMore, int nextLastId);
	void create_private_chat(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);
	void load_chat_msg(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);

	std::thread m_worker_thread;
	std::deque<std::shared_ptr<LogicNode>> m_msg_que;
	std::mutex m_mtx;
	std::condition_variable m_cv;
	std::atomic<bool> m_stop;
	std::map<uint16_t, std::function<void(std::shared_ptr<CSession>, uint16_t, const std::string&)>> m_cbs;
};