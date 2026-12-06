#pragma once

#include <memory>
#include <cstdint>
#include "const.h"

class CServer :public std::enable_shared_from_this<CServer> {
public:
	CServer(asio::io_context& ioc, uint16_t port);
	void start();

private:
	tcp::acceptor m_acceptor;
	asio::io_context& m_ioc;
};

