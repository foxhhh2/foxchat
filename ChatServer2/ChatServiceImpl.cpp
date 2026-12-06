#include "ChatServiceImpl.h"
#include "MysqlManager.h"
#include "RedisManager.h"
#include "LogicSystem.h"
#include "UserManager.h"
#include "const.h"
#include "StatusGrpcClient.h"

static MysqlManager& g_mysql = MysqlManager::GetInstance();
static UserManager& g_user_mgr = UserManager::GetInstance();

ChatServiceImpl::ChatServiceImpl() {

}

Status ChatServiceImpl::notify_add_friend(grpc::ServerContext* context, const AddFriendReq* request, AddFriendRsp* reply) {
	int from_uid = request->from_uid();
	int to_uid = request->to_uid();
	int sex = request->sex();
	auto& name = request->name();
	auto& nick = request->nick();
	auto& icon = request->icon();
	auto& desc = request->desc();
	auto& apply_msg = request->apply_msg();

	std::shared_ptr<CSession> session;
	if (session = g_user_mgr.get_session(to_uid);!session) {
		reply->set_error(ErrCode::uid_invalid);
		return Status::OK;
	}
	Json::Value root;
	root["error"] = ErrCode::success;
	root["uid"] = from_uid;
	root["name"] = name;
	root["nick"] = nick;
	root["icon"] = icon;
	root["desc"] = desc;
	root["apply_msg"] = apply_msg;
	root["sex"] = sex;
	LogicSystem::GetInstance().post_msg_to_que(session, MsgId::id_notify_add_friend_req, root.toStyledString());
	reply->set_error(ErrCode::success);
	reply->set_from_uid(from_uid);
	reply->set_to_uid(to_uid);
	return Status::OK;
}

Status ChatServiceImpl::reply_add_friend(grpc::ServerContext* context, const ReplyFriendReq* request, ReplyFriendRsp* reply)
{
	return Status();
}

Status ChatServiceImpl::send_chat_msg(grpc::ServerContext* context, const SendChatMsgReq* request, SendChatMsgRsp* reply)
{
	return Status();
}

Status ChatServiceImpl::notify_auth_friend(grpc::ServerContext* context, const AuthFriendReq* request, AuthFriendRsp* reply) {
	int from_uid = request->from_uid();
	int to_uid = request->to_uid();

	UserBaseInfo to_ubi;
	if (!MysqlManager::GetInstance().get_base_info(to_uid, to_ubi)) {
		reply->set_error(ErrCode::uid_invalid);
		return Status::OK;
	}

	std::shared_ptr<CSession> session = UserManager::GetInstance().get_session(to_uid);
	if (!session) {
		reply->set_error(ErrCode::uid_invalid);
		return Status::OK;
	}

	//在数据库中添加好友关系
	if (!MysqlManager::GetInstance().add_friend_relation(to_uid, from_uid)) {
		reply->set_error(ErrCode::uid_invalid);
		return Status::OK;
	}

	Json::Value root;
	root["error"] = ErrCode::success;
	root["name"] = request->name();
	root["nick"] = request->nick();
	root["icon"] = request->icon();
	root["desc"] = request->desc();
	root["uid"] = from_uid;
	root["sex"] = request->sex();
	root["email"] = request->email();
	LogicSystem::GetInstance().post_msg_to_que(session, MsgId::id_notify_auth_friend_req, root.toStyledString());

	reply->set_error(ErrCode::success);
	reply->set_name(to_ubi.name_);
	reply->set_nick(to_ubi.nick_);
	reply->set_icon(to_ubi.icon_);
	reply->set_desc(to_ubi.desc_);
	reply->set_email(to_ubi.email_);
	reply->set_sex(to_ubi.sex_);
	reply->set_uid(to_uid);
	return Status::OK;
}

Status ChatServiceImpl::notify_text_chat_msg(grpc::ServerContext* context, const TextChatMsgReq* request, TextChatMsgRsp* reply)
{
	return Status();
}

bool ChatServiceImpl::get_base_info(const std::string& base_key, int uid, UserBaseInfo& ui)
{
	auto& redis = RedisManager::GetInstance().get();
	auto& sql = MysqlManager::GetInstance();
	auto info = redis.get(base_key);
	if (!info) {
		if (!sql.get_base_info(uid, ui)) {
			return false;
		}
		Json::Value root;
		root["name"] = ui.name_;
		root["nick"] = ui.nick_;
		root["icon"] = ui.icon_;
		root["desc"] = ui.desc_;
		root["email"] = ui.email_;
		root["uid"] = ui.uid_;
		root["sex"] = ui.sex_;
		redis.set(base_key, root.toStyledString());
		return true;
	}
	Json::Value root;
	Json::Reader reader;
	reader.parse(info.value(), root);
	ui.name_ = root["name"].asString();
	ui.nick_ = root["nick"].asString();
	ui.icon_ = root["icon"].asString();
	ui.desc_ = root["desc"].asString();
	ui.email_ = root["email"].asString();
	ui.uid_ = root["uid"].asInt();
	ui.sex_ = root["sex"].asInt();
	return true;
}