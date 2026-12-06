#include <iostream>
#include "StatusGrpcClient.h"
#include "ConfigManager.h"
#include "UserManager.h"
#include "RedisManager.h"
#include "ServerManager.h"

static const std::string g_self_name = ConfigManager::GetInstance()["SelfServer"]["name"];

GetChatServerRsp StatusGrpcClient::get_chat_server(int uid) {
    ClientContext context;
    GetChatServerRsp reply;
    GetChatServerReq request;
    request.set_uid(uid);
    Status sta = m_pool->get_connection()->get_chat_server(&context, request, &reply);
    if (!sta.ok()) {
        reply.set_error(ErrCode::rpc_fail);
    }
    return reply;
}

LoginRsp StatusGrpcClient::login(int uid, const std::string& token) {
    ClientContext context;
    LoginReq request;
    LoginRsp reply;
    request.set_uid(uid);
    request.set_token(token);
    request.set_server_name(g_self_name);
    auto conn = m_pool->get_connection();
    auto sta = conn->login(&context,request,&reply);
    if (!sta.ok()) {
        std::cout << "[grpc login] FAILED code=" << (int)sta.error_code()
            << " msg=" << sta.error_message() << std::endl;
        reply.set_error(ErrCode::rpc_fail);
    }
    return reply;
}

LogoutRsp StatusGrpcClient::logout(int uid) {
    ClientContext context;
    LogoutReq request;
    LogoutRsp reply;
    request.set_uid(uid);
    auto conn = m_pool->get_connection();
    auto sta = conn->logout(&context, request, &reply);
    if (!sta.ok()) {
        reply.set_error(ErrCode::rpc_fail);
    }
    return reply;
}

GetUserServerRsp StatusGrpcClient::get_user_server(int uid) {
    GetUserServerRsp reply;
    if (UserManager::GetInstance().in_this_server(uid)) {
        reply.set_error(ErrCode::success);
        static ConfigManager& s_conf_manager = ConfigManager::GetInstance();
        reply.set_host(s_conf_manager["SelfServer"]["host"]);
        reply.set_port(s_conf_manager["SelfServer"]["port"]);
        reply.set_name(g_self_name);
        return reply;
    }
    auto server = RedisManager::GetInstance().get().get(USERIPPREFIX + std::to_string(uid));
    if (server) {
        auto endpoint = ServerManager::GetInstance().get_server_endpoint(server.value());
        reply.set_error(ErrCode::success);
        reply.set_host(endpoint->address().to_string());
        reply.set_port(std::to_string(endpoint->port()));
        reply.set_name(server.value());
        return reply;
    }
    ClientContext context;
    GetUserServerReq request;
    request.set_uid(uid);
    auto conn = m_pool->get_connection();
    auto sta = conn->get_user_server(&context, request, &reply);
    if (!sta.ok()) {
        reply.set_error(ErrCode::rpc_fail);
    }
    return reply;
}

StatusGrpcClient::StatusGrpcClient() {
    auto& conf = ConfigManager::GetInstance();
    m_pool.reset(new GrpcConnectionPool<StatusService>(conf["StatusServer"]["host"], std::stoi(conf["StatusServer"]["port"]), 5, 10));
}
