#include <iostream>
#include "CServer.h"
#include "AsioIOServicePool.h"

CServer::CServer(asio::io_context& ioc, uint16_t port) :
	m_port(port), m_ioc(ioc), m_acceptor(ioc, tcp::endpoint(tcp::v4(), port)) {}

void CServer::start() {
	auto& io_ctx = AsioIOServicePool::GetInstance().get_io_service();
	std::shared_ptr<CSession> session(std::make_shared<CSession>(io_ctx, this));
	m_acceptor.async_accept(session->get_socket(), std::bind(&CServer::handle_accept, this, session, std::placeholders::_1));
}

void CServer::erase(const std::string& uuid) {
	std::lock_guard<std::mutex> lock(m_mtx);
	m_sessions.erase(uuid);
}

void CServer::handle_accept(std::shared_ptr<CSession> session, const boost::system::error_code& err) {
	if (err) {
		std::cout << "session accept failed, error: " << err.what() << std::endl;
	}
	else {
		std::cout << "client connected" << std::endl;
		session->start();
		std::lock_guard<std::mutex> lock(m_mtx);
		m_sessions.emplace(session->get_session_id(), session);
	}
	start();
}
