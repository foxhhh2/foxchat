#include "HttpConnection.h"
#include "Servlet.h"

HttpConnection::HttpConnection(HttpConnection&& other)noexcept :m_sock(std::move(other.m_sock)) {}

HttpConnection& HttpConnection::operator=(HttpConnection&& other)noexcept {
	if (m_sock.is_open()) {
		m_sock.close();
	}
	m_sock = std::move(other.m_sock);
	return *this;
}

void HttpConnection::start(){
	auto self = shared_from_this();
	http::async_read(m_sock, m_buffer, m_request, [self](beast::error_code ec, std::size_t bytes_transfered) {
		try {
			if (!ec || ec != asio::error::operation_aborted) {
				self->m_timer.cancel();
			}
			if (ec) {
				std::cout << "http read error: " << ec.what() << std::endl;
				return;
			}

			boost::ignore_unused(bytes_transfered);
			self->handle_request();
			self->write_response();
		}
		catch (const std::exception& exp) {
			std::cout << "http read exception: " << exp.what() << std::endl;
		}
		});
	check_deadline();
}

void HttpConnection::check_deadline(){
	m_timer.expires_after(std::chrono::seconds(60));
	auto self = shared_from_this();
	m_timer.async_wait([self](boost::system::error_code ec) {
		if (!ec) {
			self->m_sock.close(ec);
		}
		});
}

void HttpConnection::handle_request(){
	//处理request
	parse_params();
	if (m_request.method() == http::verb::get) {
		DispatchServlet::GetInstance().handle_get(*this);
	}
	else if (m_request.method() == http::verb::post) {
		DispatchServlet::GetInstance().handle_post(*this);
	}
	m_response.set(http::field::server, "GateServer");
	m_response.version(m_request.version());
	m_response.keep_alive(false);
}

void HttpConnection::parse_params() {
	std::string_view target = m_request.target();
	std::size_t q = target.find('?');
	m_path = target.substr(0, q);
	if (q == std::string_view::npos) {
		return;
	}
	std::string_view query = target.substr(q + 1);
	while (!query.empty()) {
		std::size_t amp = query.find('&');
		std::string_view kv = query.substr(0, amp);
		if (!kv.empty()) {
			std::size_t eq = kv.find('=');
			if (eq == std::string_view::npos) {
				m_params[url_decode(kv)] = "";
			}
			else {
				m_params[url_decode(kv.substr(0, eq))] = url_decode(kv.substr(eq + 1));
			}
		}
		if (amp == std::string_view::npos) {
			break;
		}
		query.remove_prefix(amp + 1);
	}
}

void HttpConnection::write_response(){
	auto self = shared_from_this();
	std::cout<<beast::buffers_to_string(m_response.body().cdata())<<std::endl;
	http::async_write(m_sock, m_response, [self](beast::error_code ec, std::size_t bytes_transfered) {
		std::cout<<"http send data finished"<<std::endl;
		self->m_sock.shutdown(tcp::socket::shutdown_send, ec);
		if (!ec || ec != asio::error::operation_aborted) {
			self->m_timer.cancel();
		}
		});
}
