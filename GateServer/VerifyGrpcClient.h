#pragma once

#include <mutex>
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

using message::GetVerifyReq;
using message::GetVerifyRsp;
using message::VerifyService;

class VerifyGrpcClient :public Singleton<VerifyGrpcClient>{
public:
	GetVerifyRsp get_verify_code(const std::string& email);

private:
	friend Singleton<VerifyGrpcClient>;
	VerifyGrpcClient();

	std::unique_ptr<GrpcConnectionPool<VerifyService>> m_pool;
};
