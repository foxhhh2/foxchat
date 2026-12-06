#include "VerifyGrpcClient.h"
#include "ConfigManager.h"

#include <chrono>

GetVerifyRsp VerifyGrpcClient::get_verify_code(const std::string& email){
    ClientContext context;
    // 设置 10s 截止时间，避免同步 gRPC 在 VerifyServer 慢（发邮件）或不可达时无限阻塞 io 线程
    context.set_deadline(std::chrono::system_clock::now() + std::chrono::seconds(10));
    GetVerifyRsp reply;
    GetVerifyReq request;

    request.set_email(email);
    Status sta = m_pool->get_connection()->get_verify_code(&context, request, &reply);
    if (!sta.ok()) {
        reply.set_error(ErrCode::rpc_fail);
    }
    return reply;
}

VerifyGrpcClient::VerifyGrpcClient() {
    ConfigManager& conf_mgr = ConfigManager::GetInstance();
    m_pool = std::make_unique<GrpcConnectionPool<VerifyService>>(conf_mgr["VerifyServer"]["host"], 
        std::stoi(conf_mgr["VerifyServer"]["port"]), 
        std::stoull(conf_mgr["VerifyServer"]["min_size"]), 
        std::stoull(conf_mgr["VerifyServer"]["max_size"]));
}
