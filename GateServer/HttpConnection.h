#pragma once

#include <iostream>
#include <memory>
#include <cstdint>
#include <unordered_map>
#include "const.h"

class HttpConnection :public std::enable_shared_from_this<HttpConnection> {
	friend HttpConnection;
public:
	HttpConnection(tcp::socket&& sock) :m_sock(std::move(sock)) {}
	HttpConnection(asio::io_context& context) :m_sock(context){}
	HttpConnection(const HttpConnection&) = delete;
	HttpConnection& operator=(const HttpConnection&) = delete;
	HttpConnection(HttpConnection&& other)noexcept;
	HttpConnection& operator=(HttpConnection&& other)noexcept;

	operator bool() const { return m_sock.is_open(); }

	void start();
	void parse_params();

	http::request<http::dynamic_body>& request() { return m_request; }
	const http::request<http::dynamic_body>& request()const { return m_request; }
	http::response<http::dynamic_body>& response() { return m_response; }
	const http::response<http::dynamic_body>& response()const { return m_response; }
	const std::string& path()const { return m_path; }
	const std::unordered_map<std::string, std::string>& params()const { return m_params; }
	tcp::socket& socket() { return m_sock; }

private:
	tcp::socket m_sock;
	beast::flat_buffer m_buffer{ 8192 };
	http::request<http::dynamic_body> m_request;
	http::response<http::dynamic_body> m_response;
	asio::steady_timer m_timer{ m_sock.get_executor(), std::chrono::seconds(60) };
	std::string m_path;
	std::unordered_map<std::string, std::string> m_params;

	void check_deadline();
	void handle_request();
	void write_response();
};

