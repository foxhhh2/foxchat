#include "StatusGrpcClient.h"
#include "ConfigManager.h"

GetChatServerRsp StatusGrpcClient::get_chat_server(int uid) {
    GetChatServerRsp reply;
    ClientContext context;
    GetChatServerReq request;
    request.set_uid(uid);
    Status sta = m_pool->get_connection()->get_chat_server(&context, request, &reply);
    if (!sta.ok()) {
        reply.set_error(ErrCode::rpc_fail);
    }
    return reply;
}

StatusGrpcClient::StatusGrpcClient() {
    auto& conf = ConfigManager::GetInstance();
    m_pool.reset(new GrpcConnectionPool<StatusService>(conf["StatusServer"]["host"], std::stoi(conf["StatusServer"]["port"]), 5, 10));
}
