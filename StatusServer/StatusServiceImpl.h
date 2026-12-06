#pragma once

#include <mutex>
#include <grpcpp/grpcpp.h>
#include "message.grpc.pb.h"
#include "message.pb.h"
#include "const.h"
#include "UserManager.h"
#include "ServerManager.h"

using grpc::Server;
using grpc::ServerBuilder;
using grpc::ServerContext;
using grpc::Status;
using message::GetChatServerReq;
using message::GetChatServerRsp;
using message::GetUserServerReq;
using message::GetUserServerRsp;
using message::LoginReq;
using message::LoginRsp;
using message::LogoutReq;
using message::LogoutRsp;
using message::StatusService;

class StatusServiceImpl final :public StatusService::Service {
public:
	StatusServiceImpl() = default;

	Status get_chat_server(ServerContext* context, const GetChatServerReq* request, GetChatServerRsp* reply) override;
	Status login(ServerContext* context, const LoginReq* request, LoginRsp* reply) override;
	Status logout(ServerContext* context, const LogoutReq* request, LogoutRsp* reply) override;
	Status get_user_server(ServerContext* context, const GetUserServerReq* request, GetUserServerRsp* reply) override;

private:
	void insert_token(int uid, std::string token);
};