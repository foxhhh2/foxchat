#pragma once

#include <memory>
#include <cstdint>
#include "const.h"
#include "CSession.h"

class CServer :public std::enable_shared_from_this<CServer> {
public:
	CServer(asio::io_context& ioc, uint16_t port);
	void start();
	void erase(const std::string& session_id);

private:
	tcp::acceptor m_acceptor;
	asio::io_context& m_ioc;
	std::map<std::string, std::shared_ptr<CSession>> m_sessions;
	std::mutex m_mtx;
	uint16_t m_port;

	void handle_accept(std::shared_ptr<CSession> session, const boost::system::error_code& err);
};
