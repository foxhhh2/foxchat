#pragma once

#include <grpc/grpc.h>
#include <grpcpp/grpcpp.h>
#include "message.grpc.pb.h"
#include "message.pb.h"
#include "Singleton.h"
#include "ConnectionPoolBase.h"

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

class ChatGrpcClent :public Singleton<ChatGrpcClent> {
public:
	AddFriendRsp notify_add_friend(const AddFriendReq& request);

private:
	friend Singleton<ChatGrpcClent>;
	ChatGrpcClent();

	std::unordered_map<std::string, std::unique_ptr<GrpcConnectionPool<ChatService>>> m_pools;
};

