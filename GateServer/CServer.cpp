#include "CServer.h"
#include "HttpConnection.h"
#include "AsioIOServicePool.h"

CServer::CServer(asio::io_context& ioc, uint16_t port) :
	m_ioc(ioc), m_acceptor(ioc, tcp::endpoint(tcp::v4(), port)) {}

void CServer::start(){
	auto self = shared_from_this();
	auto& service = AsioIOServicePool::GetInstance().get_io_service();
	//创建新连接，HttpConnection管理该连接
	auto conn = std::make_shared<HttpConnection>(service);
	m_acceptor.async_accept(conn->socket(), [self, conn](beast::error_code ec) {
		try {
			//出错放弃连接，继续监听其他连接
			if (ec) {
				self->start();
				return;
			}

			conn->start();
			self->start();
		}
		catch (const std::exception& exp) {
			std::cout << "accept error: " << exp.what() << std::endl;
		}
		});
}
