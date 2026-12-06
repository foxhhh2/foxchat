#include <iostream>
#include <string>
#include <json/json.h>
#include <json/value.h>
#include <json/reader.h>
#include "CServer.h"
#include "ConfigManager.h"
#include "const.h"

using namespace std;

int main(){
    try {
        ConfigManager& g_conf_mgr = ConfigManager::GetInstance();
        uint16_t port = std::stoi(g_conf_mgr["GateServer"]["port"]);
        asio::io_context ioc(std::stoi(g_conf_mgr["GateServer"]["thread_size"]));
        asio::signal_set signals(ioc, SIGINT, SIGTERM);
        signals.async_wait([&](const boost::system::error_code& ec, int sig) {
            if (ec) {
                return;
            }
            ioc.stop();
            });

        std::make_shared<CServer>(ioc, port)->start();
        ioc.run();
    }
    catch (const std::exception& e) {
        std::cout << "error: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return 0;
}
