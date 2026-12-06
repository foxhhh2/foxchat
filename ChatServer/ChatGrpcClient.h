#pragma once

#include <deque>
#include <grpc/grpc.h>
#include <grpcpp/grpcpp.h>
#include "const.h"
#include "data.h"
#include "message.grpc.pb.h"
#include "message.pb.h"
#include "ConfigManager.h"
#include "ConnectionPoolBase.h"
#include "Singleton.h"

using grpc::Channel;
using grpc::Status;
using grpc::ClientContext;
using message::AddFriendReq;
using message::AddFriendRsp;
using message::ReplyFriendReq;
using message::ReplyFriendRsp;
using message::SendChatMsgReq;
using message::SendChatMsgRsp;
using message::AuthFriendReq;
using message::AuthFriendRsp;
using message::GetChatServerRsp;
using message::LoginReq;
using message::LoginRsp;
using message::ChatService;
using message::TextChatMsgReq;
using message::TextChatMsgRsp;
using message::TextChatData;

class ChatGrpcClient :public Singleton<ChatGrpcClient> {
public:
	AddFriendRsp notify_add_friend(int from_uid, int to_uid, const std::string& apply_msg);
	ReplyFriendRsp reply_add_friend(const std::string& server_name, const ReplyFriendReq& request);
	SendChatMsgRsp send_chat_msg(const std::string& server_name, const SendChatMsgReq& request);
	AuthFriendRsp notify_auth_friend(int from_uid, int to_uid);
	TextChatMsgRsp notify_text_chat_msg(const std::string& server_name, const TextChatMsgReq& request, const Json::Value& rtvalue);

	bool get_base_info(const std::string& base_key, int uid, std::shared_ptr<UserInfo>& ui);
	
private:
	friend Singleton<ChatGrpcClient>;
	ChatGrpcClient();

	std::unordered_map<std::string, std::unique_ptr<GrpcConnectionPool<ChatService>>> m_pools;
};
