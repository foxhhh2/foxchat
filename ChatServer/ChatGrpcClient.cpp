#include "ChatGrpcClient.h"
#include "ConfigManager.h"
#include "UserManager.h"
#include "LogicSystem.h"
#include "StatusGrpcClient.h"
#include "MysqlManager.h"
#include "LogicSystem.h"

static const std::string g_self_name = ConfigManager::GetInstance()["SelfServer"]["name"];
static UserManager& g_user_mgr = UserManager::GetInstance();

AddFriendRsp ChatGrpcClient::notify_add_friend(int from_uid, int to_uid, const std::string& apply_msg) {
	AddFriendRsp reply;
	reply.set_error(ErrCode::success);
	UserInfo uinfo;
	if(!MysqlManager::GetInstance().get_user_info(from_uid, uinfo)) {
		reply.set_error(ErrCode::uid_invalid);
		return reply;
	}
	std::shared_ptr<CSession> session = g_user_mgr.get_session(to_uid);
	if (session) {
		//在本服务器
		Json::Value root;
		root["name"] = uinfo.name_;
		root["nick"] = uinfo.nick_;
		root["icon"] = uinfo.icon_;
		root["desc"] = uinfo.desc_;
		root["apply_msg"] = apply_msg;
		root["uid"] = from_uid;
		root["sex"] = uinfo.sex_;
		LogicSystem::GetInstance().post_msg_to_que(session, MsgId::id_notify_add_friend_req, root.toStyledString());
		return reply;
	}
	//不在本服务器
	GetUserServerRsp server = StatusGrpcClient::GetInstance().get_user_server(to_uid);
	if (server.error() != ErrCode::success) {
		reply.set_error(server.error());
		return reply;
	}
	ClientContext context;
	AddFriendReq request;
	request.set_from_uid(from_uid);
	request.set_to_uid(to_uid);
	request.set_name(uinfo.name_);
	request.set_nick(uinfo.nick_);
	request.set_icon(uinfo.icon_);
	request.set_desc(uinfo.desc_);
	request.set_apply_msg(apply_msg);
	request.set_sex(uinfo.sex_);
	auto conn = m_pools[server.name()]->get_connection();
	Status sta = conn->notify_add_friend(&context, request, &reply);
	if (!sta.ok()) {
		reply.set_error(ErrCode::rpc_fail);
	}
	return reply;
}

ReplyFriendRsp ChatGrpcClient::reply_add_friend(const std::string& server_name, const ReplyFriendReq& request)
{
	ClientContext context;
	ReplyFriendRsp reply;
	auto conn = m_pools[server_name]->get_connection();
	Status sta = conn->reply_add_friend(&context, request, &reply);
	if (!sta.ok()) {
		reply.set_error(ErrCode::rpc_fail);
	}
	return reply;
}

SendChatMsgRsp ChatGrpcClient::send_chat_msg(const std::string& server_name, const SendChatMsgReq& request)
{
	ClientContext context;
	SendChatMsgRsp reply;
	auto conn = m_pools[server_name]->get_connection();
	Status sta = conn->send_chat_msg(&context, request, &reply);
	if (!sta.ok()) {
		reply.set_error(ErrCode::rpc_fail);
	}
	return reply;
}

AuthFriendRsp ChatGrpcClient::notify_auth_friend(int from_uid, int to_uid) {
	AuthFriendRsp reply;
	reply.set_error(ErrCode::success);
	UserBaseInfo from_ubi;
	if(!MysqlManager::GetInstance().get_base_info(from_uid, from_ubi)) {
		reply.set_error(ErrCode::uid_invalid);
		return reply;
	}

	std::shared_ptr<CSession> session = UserManager::GetInstance().get_session(to_uid);
	if (session) {
		UserBaseInfo to_ubi;
		if (!MysqlManager::GetInstance().get_base_info(to_uid, to_ubi)) {
			reply.set_error(ErrCode::uid_invalid);
			return reply;
		}

		//在数据库中添加好友关系
		if (!MysqlManager::GetInstance().add_friend_relation(from_uid, to_uid)) {
			reply.set_error(ErrCode::uid_invalid);
			return reply;
		}
		//在数据库中添加好友关系
		if (!MysqlManager::GetInstance().add_friend_relation(to_uid, from_uid)) {
			reply.set_error(ErrCode::uid_invalid);
			return reply;
		}

		Json::Value root;
		root["name"] = from_ubi.name_;
		root["nick"] = from_ubi.nick_;
		root["icon"] = from_ubi.icon_;
		root["desc"] = from_ubi.desc_;
		root["uid"] = from_ubi.uid_;
		root["sex"] = from_ubi.sex_;
		root["email"] = from_ubi.email_;
		LogicSystem::GetInstance().post_msg_to_que(session, MsgId::id_notify_auth_friend_req, root.toStyledString());

		reply.set_uid(to_ubi.uid_);
		reply.set_name(to_ubi.name_);
		reply.set_nick(to_ubi.nick_);
		reply.set_icon(to_ubi.icon_);
		reply.set_desc(to_ubi.desc_);
		reply.set_email(to_ubi.email_);
		reply.set_sex(to_ubi.sex_);
		return reply;
	}

	GetUserServerRsp user_server = StatusGrpcClient::GetInstance().get_user_server(to_uid);
	if (user_server.error() != ErrCode::success) {
		reply.set_error(user_server.error());
		return reply;
	}

	//在数据库中添加好友关系
	if (!MysqlManager::GetInstance().add_friend_relation(from_uid, to_uid)) {
		reply.set_error(ErrCode::uid_invalid);
		return reply;
	}

	ClientContext context;
	AuthFriendReq request;
	request.set_from_uid(from_uid);
	request.set_to_uid(to_uid);
	request.set_name(from_ubi.name_);
	request.set_nick(from_ubi.nick_);
	request.set_icon(from_ubi.icon_);
	request.set_desc(from_ubi.desc_);
	request.set_email(from_ubi.email_);
	request.set_sex(from_ubi.sex_);
	auto conn = m_pools[user_server.name()]->get_connection();
	Status sta = conn->notify_auth_friend(&context, request, &reply);
	if (!sta.ok()) {
		reply.set_error(ErrCode::rpc_fail);
		MysqlManager::GetInstance().del_friend_relation(from_uid, to_uid);
	}
	return reply;
}

TextChatMsgRsp ChatGrpcClient::notify_text_chat_msg(const std::string& server_name, const TextChatMsgReq& request, const Json::Value& rtvalue)
{
	return TextChatMsgRsp();
}

bool ChatGrpcClient::get_base_info(const std::string& base_key, int uid, std::shared_ptr<UserInfo>& ui)
{
	return false;
}

ChatGrpcClient::ChatGrpcClient() {
	auto& conf = ConfigManager::GetInstance();
	auto& peers = conf["PeerServer"]["servers"];
	std::vector<std::string> servers=::split(peers);
	for (auto& i : servers) {
		if (conf[conf[i]["name"]].empty()) {
			continue;
		}
		m_pools[conf[i]["name"]].reset(new GrpcConnectionPool<ChatService>(conf[i]["host"], std::stoi(conf[i]["rpc_port"]), 5, 10));
	}
}