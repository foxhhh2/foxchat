#pragma once

#include <deque>
#include <memory>
#include <grpc/grpc.h>
#include <grpcpp/grpcpp.h>
#include "message.grpc.pb.h"
#include "message.pb.h"
#include "const.h"
#include "Singleton.h"
#include "ConnectionPoolBase.h"

using grpc::Channel;
using grpc::Status;
using grpc::ClientContext;
using message::GetChatServerReq;
using message::GetChatServerRsp;
using message::GetUserServerReq;
using message::GetUserServerRsp;
using message::LoginReq;
using message::LoginRsp;
using message::LogoutReq;
using message::LogoutRsp;
using message::StatusService;

class StatusGrpcClient :public Singleton<StatusGrpcClient> {
public:
	~StatusGrpcClient() = default;

	GetChatServerRsp get_chat_server(int uid);
	LoginRsp login(int uid, const std::string& token);
	LogoutRsp logout(int uid);
	GetUserServerRsp get_user_server(int uid);

private:
	friend Singleton<StatusGrpcClient>;
	StatusGrpcClient();

	std::unique_ptr<GrpcConnectionPool<StatusService>> m_pool;
};