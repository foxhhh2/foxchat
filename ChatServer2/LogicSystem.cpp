#include <iostream>
#include "LogicSystem.h"
#include "StatusGrpcClient.h"
#include "RedisManager.h"
#include "MysqlManager.h"
#include "ConfigManager.h"
#include "UserManager.h"
#include "ChatGrpcClient.h"

static const std::string g_self_name = ConfigManager::GetInstance()["SelfServer"]["name"];
static MysqlManager& g_mysql = MysqlManager::GetInstance();
static UserManager& g_user_mgr = UserManager::GetInstance();

LogicSystem::LogicSystem() :m_stop(false) {
	register_call_backs();
	m_worker_thread = std::thread(&LogicSystem::deal_msg, this);
}

LogicSystem::~LogicSystem() {
	if (!m_stop) {

	}
}

void LogicSystem::post_msg_to_que(std::shared_ptr<CSession> cs, MsgId id, const std::string& msg) {
	std::shared_ptr<RecvNode> recv_node = std::make_shared<RecvNode>(msg.size(), id);
	recv_node->set_data(msg);
	std::lock_guard<std::mutex> lock(m_mtx);
	m_msg_que.emplace_back(std::make_shared<LogicNode>(cs, recv_node));
	m_cv.notify_one();
}

void LogicSystem::post_msg_to_que(std::shared_ptr<CSession> cs, MsgId id, const char* msg, uint16_t len) {
	std::shared_ptr<RecvNode> recv_node = std::make_shared<RecvNode>(len, id);
	recv_node->set_data(msg, len);
	std::lock_guard<std::mutex> lock(m_mtx);
	m_msg_que.emplace_back(std::make_shared<LogicNode>(cs, recv_node));
	m_cv.notify_one();
}

void LogicSystem::post_msg_to_que(std::shared_ptr<LogicNode> lnode) {
	std::lock_guard<std::mutex> lock(m_mtx);
	m_msg_que.emplace_back(lnode);
	m_cv.notify_one();
}

void LogicSystem::set_server(std::shared_ptr<CServer> cs) {
	
}

void LogicSystem::deal_msg() {
	while (true) {
		std::unique_lock<std::mutex> uq_lock(m_mtx);
		m_cv.wait(uq_lock, [this]() {
			return !m_msg_que.empty() || m_stop;
			});
		if (m_stop && m_msg_que.empty()) {
			return;
		}

		std::shared_ptr<LogicNode> msg_node = m_msg_que.front();
		auto it = m_cbs.find(msg_node->recv_node_->msg_id_);
		if (it != m_cbs.end()) {
			try {
				it->second(msg_node->session_, msg_node->recv_node_->msg_id_, std::string(msg_node->recv_node_->data(), msg_node->recv_node_->size()));
			}
			catch (const std::exception& e) {
				std::cerr << "handler exception: " << e.what() << std::endl;
			}
			catch (...) {
				std::cerr << "handler exception: unknown" << std::endl;
			}
		}
		m_msg_que.pop_front();
	}
}

void LogicSystem::register_call_backs() {
	m_cbs[MsgId::msg_chat_login] = std::bind(&LogicSystem::login_handler, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
	m_cbs[MsgId::msg_chat_logout] = std::bind(&LogicSystem::logout_handler, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
	m_cbs[MsgId::id_add_friend_req] = std::bind(&LogicSystem::add_friend_handler, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
	m_cbs[MsgId::id_search_user_req] = std::bind(&LogicSystem::search_user_handler, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
	m_cbs[MsgId::id_notify_add_friend_req] = std::bind(&LogicSystem::notify_friend_apply_handler, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
	m_cbs[MsgId::id_notify_auth_friend_req] = std::bind(&LogicSystem::notify_authed_apply_handler, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
	m_cbs[MsgId::id_auth_friend_req] = std::bind(&LogicSystem::auth_friend_handler, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
}

void LogicSystem::login_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {
	Json::Reader reader;
	Json::Value root;
	reader.parse(msg_data, root);
	std::cout << "user login uid: " << root["uid"] << " user token: " << root["token"] << std::endl;

	auto rsp = StatusGrpcClient::GetInstance().login(root["uid"].asInt(), root["token"].asString());
	Json::Value rtvalue;
	rtvalue["error"] = ErrCode::success;
	Defer df([this, &rtvalue, session]() {
		session->send(rtvalue.toStyledString(), MsgId::msg_chat_login_rsp);
		});

	if (rsp.error() != ErrCode::success) {
		std::cout << "status login error" << std::endl;
		rtvalue["error"] = rsp.error();
		return;
	}

	auto& redis = RedisManager::GetInstance().get();
	//数据库查询用户的基本信息
	UserBaseInfo ubi;
	if (!get_base_info(root["uid"].asInt(), ubi)) {
		rtvalue["error"] = ErrCode::uid_invalid;
		return;
	}
	rtvalue["uid"] = ubi.uid_;
	rtvalue["pwd"] = ubi.pwd_;
	rtvalue["name"] = ubi.name_;
	rtvalue["email"] = ubi.email_;
	rtvalue["nick"] = ubi.nick_;
	rtvalue["desc"] = ubi.desc_;
	rtvalue["sex"] = ubi.sex_;
	rtvalue["icon"] = ubi.icon_;

	//数据库查询用户的申请列表
	std::vector<std::shared_ptr<ApplyInfo>> applys;
	if (!get_friend_apply_info(root["uid"].asInt(), applys)) {
		rtvalue["error"] = ErrCode::uid_invalid;
		return;
	}
	Json::Value apply_item;
	for (auto& i : applys) {
		Json::Value apply;
		apply["uid"] = i->uid_;
		apply["name"] = i->name_;
		apply["desc"] = i->desc_;
		apply["icon"] = i->icon_;
		apply["nick"] = i->nick_;
		apply["sex"] = i->sex_;
		apply["status"] = i->status_;
		apply["apply_msg"] = i->apply_msg_;
		apply_item.append(std::move(apply));
	}
	rtvalue["apply_list"] = apply_item;

	//数据库查询用户的好友列表
	std::vector<std::shared_ptr<FriendInfo>> friends;
	if (!get_friend_list(root["uid"].asInt(), friends)) {
		rtvalue["error"] = ErrCode::uid_invalid;
		return;
	}
	Json::Value friend_item;
	for (auto& i : friends) {
		Json::Value frd;
		frd["uid"] = i->uid_;
		frd["name"] = i->name_;
		frd["email"] = i->email_;
		frd["nick"] = i->nick_;
		frd["desc"] = i->desc_;
		frd["sex"] = i->sex_;
		frd["back"] = i->back_;
		frd["icon"] = i->icon_;
		friend_item.append(std::move(frd));
	}
	rtvalue["friend_list"] = friend_item;

	//绑定uid和session
	session->set_user_id(ubi.uid_);
	//uid和session绑定管理，方便以后踢人管理
	UserManager::GetInstance().set_user_session(ubi.uid_, session);
}

void LogicSystem::logout_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {
	session->close();
}

void LogicSystem::add_friend_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {
	Json::Reader reader;
	Json::Value root;
	reader.parse(msg_data, root);
	std::cout << "user: " << root["from_uid"] << " add user: " << root["to_uid"] << std::endl;

	Json::Value rtvalue;
	rtvalue["error"] = ErrCode::success;
	Defer defer([&rtvalue, &session] {
		session->send(rtvalue.toStyledString(), MsgId::id_add_friend_rsp);
		});

	int from_uid = root["from_uid"].asInt();
	int to_uid = root["to_uid"].asInt();
	std::string apply_msg = root["apply_msg"].asString();

	//在数据库中插入申请信息
	if(!reg_friend_apply(from_uid, to_uid, apply_msg)) {
		rtvalue["error"] = ErrCode::uid_invalid;
		return;
	}
	AddFriendRsp reply = ChatGrpcClient::GetInstance().notify_add_friend(from_uid, to_uid, apply_msg);
	if (reply.error() != ErrCode::success) {
		rtvalue["error"] = reply.error();
		return;
	}
}

void LogicSystem::auth_friend_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {
	Json::Reader reader;
	Json::Value root;
	reader.parse(msg_data, root);
	std::cout << "user: " << root["from_uid"] << " auth user: " << root["to_uid"] << std::endl;

	Json::Value rtvalue;
	rtvalue["error"] = ErrCode::success;
	Defer defer([&rtvalue, &session] {
		session->send(rtvalue.toStyledString(), MsgId::id_auth_friend_rsp);
		});

	AuthFriendRsp reply = ChatGrpcClient::GetInstance().notify_auth_friend(root["from_uid"].asInt(), root["to_uid"].asInt());
	if (reply.error() != ErrCode::success) {
		rtvalue["error"] = reply.error();
		return;
	}
	rtvalue["name"] = reply.name();
	rtvalue["nick"] = reply.nick();
	rtvalue["icon"] = reply.icon();
	rtvalue["desc"] = reply.desc();
	rtvalue["email"] = reply.email();
	rtvalue["sex"] = reply.sex();
	rtvalue["uid"] = reply.uid();
}

void LogicSystem::search_user_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {
	Json::Reader reader;
	Json::Value root;
	reader.parse(msg_data, root);
	std::cout << "search user: " << root["uid"] << std::endl;

	Json::Value rtvalue;
	Defer df([this, &rtvalue, session]() {
		session->send(rtvalue.toStyledString(), MsgId::id_search_user_rsp);
		});

	UserInfo ui;
	if (!get_user_info(root["uid"].asInt(), ui)) {
		rtvalue["error"] = ErrCode::uid_invalid;
		return;
	}
	rtvalue["error"] = ErrCode::success;
	rtvalue["name"] = ui.name_;
	rtvalue["nick"] = ui.nick_;
	rtvalue["icon"] = ui.icon_;
	rtvalue["desc"] = ui.desc_;
	rtvalue["uid"] = ui.uid_;
	rtvalue["sex"] = ui.sex_;
}

void LogicSystem::notify_friend_apply_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {
	session->send(msg_data, MsgId::id_notify_add_friend_req);
}

void LogicSystem::notify_authed_apply_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {
	session->send(msg_data, MsgId::id_notify_auth_friend_req);
}

void LogicSystem::deal_chat_text_msg(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {

}

void LogicSystem::heart_beat_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {

}

bool LogicSystem::reg_friend_apply(int from_uid, int to_uid, const std::string& apply_msg) {
	return g_mysql.reg_friend_apply(from_uid, to_uid, 0, apply_msg);
}

bool LogicSystem::get_user_info(int uid, UserInfo& ui) {
	try {
		auto& redis = RedisManager::GetInstance().get();
		std::string base_key(USER_BASE_INFO + std::to_string(uid));
		auto user = redis.get(base_key);
		if (!user) {
			UserBaseInfo ubi;
			if (!MysqlManager::GetInstance().get_base_info(uid, ubi)) {
				return false;
			}
			Json::Value redis_root;
			redis_root["uid"] = ubi.uid_;
			redis_root["pwd"] = ubi.pwd_;
			redis_root["name"] = ubi.name_;
			redis_root["email"] = ubi.email_;
			redis_root["nick"] = ubi.nick_;
			redis_root["desc"] = ubi.desc_;
			redis_root["sex"] = ubi.sex_;
			redis_root["icon"] = ubi.icon_;
			redis.set(base_key, redis_root.toStyledString());

			ui.uid_ = ubi.uid_;
			ui.name_ = ubi.name_;
			ui.nick_ = ubi.nick_;
			ui.icon_ = ubi.icon_;
			ui.desc_ = ubi.desc_;
			ui.sex_ = ubi.sex_;
			return true;
		}
		Json::Reader reader;
		Json::Value redis_root;
		reader.parse(user.value(), redis_root);
		ui.uid_ = redis_root["uid"].asInt();
		ui.name_ = redis_root["name"].asString();
		ui.nick_ = redis_root["nick"].asString();
		ui.desc_ = redis_root["desc"].asString();
		ui.sex_ = redis_root["sex"].asInt();
		ui.icon_ = redis_root["icon"].asString();
		return true;
	}
	catch (const std::exception& e) {
		std::cerr << "get_user_info exception: " << e.what() << std::endl;
		return false;
	}
}

bool LogicSystem::get_base_info(int uid, UserBaseInfo& ubi) {
	try{
		sw::redis::Redis& redis = RedisManager::GetInstance().get();
		std::string base_key(USER_BASE_INFO + std::to_string(uid));
		auto user = redis.get(base_key);
		if (!user) {
			if (!MysqlManager::GetInstance().get_base_info(uid, ubi)) {
				return false;
			}
			Json::Value redis_root;
			redis_root["uid"] = ubi.uid_;
			redis_root["pwd"] = ubi.pwd_;
			redis_root["name"] = ubi.name_;
			redis_root["email"] = ubi.email_;
			redis_root["nick"] = ubi.nick_;
			redis_root["desc"] = ubi.desc_;
			redis_root["sex"] = ubi.sex_;
			redis_root["icon"] = ubi.icon_;
			redis.set(base_key, redis_root.toStyledString());
			return true;
		}
		Json::Reader reader;
		Json::Value redis_root;
		reader.parse(user.value(), redis_root);
		ubi.uid_ = redis_root["uid"].asInt();
		ubi.pwd_ = redis_root["pwd"].asString();
		ubi.name_ = redis_root["name"].asString();
		ubi.email_ = redis_root["email"].asString();
		ubi.nick_ = redis_root["nick"].asString();
		ubi.desc_ = redis_root["desc"].asString();
		ubi.sex_ = redis_root["sex"].asInt();
		ubi.icon_ = redis_root["icon"].asString();
		return true;
	}
	catch (const std::exception& e) {
		std::cerr << "get_base_info exception: " << e.what() << std::endl;
		return false;
	}
}

bool LogicSystem::get_friend_apply_info(int to_uid, std::vector<std::shared_ptr<ApplyInfo>>& list) {
	return MysqlManager::GetInstance().get_friend_apply_list(to_uid, list);
}

bool LogicSystem::get_friend_list(int self_id, std::vector<std::shared_ptr<FriendInfo>>& friend_list) {
	return MysqlManager::GetInstance().get_friend_list(self_id, friend_list);
}

void LogicSystem::get_user_threads_handler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {

}

bool LogicSystem::get_user_threads(int64_t userId, int64_t lastId, int pageSize, std::vector<std::shared_ptr<ChatThreadInfo>>& threads, bool loadMore, int nextLastId) {
	return false;
}

void LogicSystem::create_private_chat(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {

}

void LogicSystem::load_chat_msg(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data) {

}
