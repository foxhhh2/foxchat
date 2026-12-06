#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <boost/asio.hpp>
#include "ConfigManager.h"
#include "AsioIOServicePool.h"
#include "CServer.h"
#include "ChatServiceImpl.h"
#include "RedisManager.h"

bool g_stop = false;
std::condition_variable g_cv;
std::mutex g_mtx;

int main() {
    try {
        auto& conf = ConfigManager::GetInstance();
        auto& pool = AsioIOServicePool::GetInstance();
        std::string self_address(conf["SelfServer"]["host"] + ':' + conf["SelfServer"]["rpc_port"]);
        std::string self_name(conf["SelfServer"]["name"]);

        ChatServiceImpl service;
        grpc::ServerBuilder builder;
        builder.AddListeningPort(self_address, grpc::InsecureServerCredentials());
        builder.RegisterService(&service);
        //构建并启动grpc
        std::unique_ptr<grpc::Server> server(builder.BuildAndStart());
        std::cout << "Server:" << self_name << " listening on " << self_address << std::endl;

        boost::asio::io_context io_ctx;
        boost::asio::signal_set sigs(io_ctx, SIGINT, SIGTERM);
        sigs.async_wait([&io_ctx, &pool, &conf, &self_name, &server](const boost::system::error_code& ec, int sig) {
            if (ec) {
                return;
            }
            io_ctx.stop();
            pool.stop();
            server->Shutdown();
            RedisManager::GetInstance().get().zrem(LOGIN_COUNT, self_name);
            });
        CServer cs(io_ctx, std::stoi(conf["SelfServer"]["port"]));
        cs.start();
        io_ctx.run();
    }
    catch (const std::exception& e) {
        std::cerr << "exception: " << e.what() << std::endl;
    }
}
