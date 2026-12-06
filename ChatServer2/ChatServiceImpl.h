#pragma once

#include <grpc/grpc.h>
#include <grpcpp/grpcpp.h>
#include "message.grpc.pb.h"
#include "message.pb.h"
#include "data.h"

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

class ChatServiceImpl final :public ChatService::Service {
public:
	ChatServiceImpl();

	Status notify_add_friend(grpc::ServerContext* context, const AddFriendReq* request, AddFriendRsp* reply)override;
	Status reply_add_friend(grpc::ServerContext* context, const ReplyFriendReq* request, ReplyFriendRsp* reply)override;
	Status send_chat_msg(grpc::ServerContext* context, const SendChatMsgReq* request, SendChatMsgRsp* reply)override;
	Status notify_auth_friend(grpc::ServerContext* context, const AuthFriendReq* request, AuthFriendRsp* reply)override;
	Status notify_text_chat_msg(grpc::ServerContext* context, const TextChatMsgReq* request, TextChatMsgRsp* reply)override;

	bool get_base_info(const std::string& base_key, int uid, UserBaseInfo& ui);

private:

};

