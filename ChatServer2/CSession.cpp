#include <iostream>
#include "CSession.h"
#include "CServer.h"
#include "LogicSystem.h"
#include "RedisManager.h"
#include "UserManager.h"
#include "ConfigManager.h"
#include "StatusGrpcClient.h"

static const std::string g_self_name = ConfigManager::GetInstance()["SelfServer"]["name"];

CSession::CSession(asio::io_context& io_ctx, CServer* cs) :m_socket(io_ctx), m_server(cs), m_close(false), m_head_parse(false), m_user_id(0) {
	boost::uuids::uuid a_uuid = boost::uuids::random_generator()();
	m_session_id = boost::uuids::to_string(a_uuid);
	m_recv_head_node = std::make_shared<MsgNode>(HEAD_TOTAL_LEN);
	m_last_heartbeat = std::time(nullptr);
}

CSession::~CSession() {
	close();
}

void CSession::start() {
	async_read_head(HEAD_TOTAL_LEN);
}

void CSession::close() {
	if (m_close) {
		return;
	}
	std::lock_guard<std::mutex> lock(m_session_mtx);
	m_server->erase(m_session_id);
	//解除UserManager中的uid和server的对应关系
	UserManager::GetInstance().remove_user_session(m_user_id);

	StatusGrpcClient::GetInstance().logout(m_user_id);
	m_socket.close();
	m_close = true;
}

void CSession::send(const char* msg, uint16_t len, uint16_t id) {
	std::lock_guard<std::mutex> lock(m_send_mtx);
	m_send_que.emplace_back(std::make_shared<SendNode>(msg, len, id));
	if (m_send_que.size() > 1) {
		return;
	}

	asio::async_write(m_socket, asio::buffer(m_send_que.front()->data(), m_send_que.front()->size()),
		std::bind(&CSession::handle_write, this, std::placeholders::_1, shared_from_this()));
}

void CSession::send(const std::string& msg, uint16_t id) {
	std::lock_guard<std::mutex> lock(m_send_mtx);
	m_send_que.emplace_back(std::make_shared<SendNode>(msg.c_str(), msg.size(), id));
	if (m_send_que.size() > 1) {
		return;
	}

	asio::async_write(m_socket, asio::buffer(m_send_que.front()->data(), m_send_que.front()->size()),
		std::bind(&CSession::handle_write, this, std::placeholders::_1, shared_from_this()));
}

void CSession::async_read_head(uint16_t head_len) {
	auto self = shared_from_this();
	try {
		async_read_full(head_len, [self, this, head_len](const boost::system::error_code& ec, size_t rd_len) {
			if (ec) {
				std::cout << "handle read failed, error: " << ec.what() << std::endl;
				close();
				return;
			}
			if (rd_len != head_len) {
				std::cout << "read length not match, read[" << rd_len << "], total[" << HEAD_TOTAL_LEN << "]" << std::endl;
				close();
				return;
			}
			m_recv_head_node->clear();
			m_recv_head_node->set_data(m_data, rd_len);

			//获取头部msgid数据
			uint16_t msg_id;
			memcpy(&msg_id, m_recv_head_node->data(), HEAD_ID_LEN);
			msg_id = asio::detail::socket_ops::network_to_host_short(msg_id);
			std::cout << "msgid: " << msg_id << std::endl;
			
			uint16_t msg_len;
			memcpy(&msg_len, m_recv_head_node->data() + HEAD_ID_LEN, HEAD_DATA_LEN);
			msg_len = asio::detail::socket_ops::network_to_host_short(msg_len);
			std::cout << "msg len: " << msg_len << std::endl;
			if (msg_len > MAX_LENGTH) {
				std::cout << "invalid msg len: " << msg_len << std::endl;
				close();
				return;
			}

			m_recv_msg_node = std::make_shared<RecvNode>(msg_len, msg_id);
			async_read_body(msg_len);
			});
	}
	catch (const boost::system::error_code& ec) {
		std::cerr << "exception: " << ec.what() << std::endl;
	}
}

void CSession::async_read_body(uint16_t body_len) {
	auto self = shared_from_this();
	try {
		async_read_full(body_len, [self, this, body_len](const boost::system::error_code& ec, size_t rd_len) {
			if (ec) {
				std::cout << "handle read failed, error: " << ec.what() << std::endl;
				close();
				return;
			}
			if (rd_len != body_len) {
				std::cout << "read length not match, read[" << rd_len << "], total[" << HEAD_TOTAL_LEN << "]" << std::endl;
				close();
				return;
			}
			m_recv_msg_node->clear();
			m_recv_msg_node->set_data(m_data, rd_len);
			LogicSystem::GetInstance().post_msg_to_que(std::make_shared<LogicNode>(self, m_recv_msg_node));

			update_heartbeat();
			async_read_head(HEAD_TOTAL_LEN);
			});
	}
	catch (const boost::system::error_code& ec) {
		std::cerr << "exception: " << ec.what() << std::endl;
	}
}

void CSession::update_heartbeat() {
	m_last_heartbeat = std::time(nullptr);
}

bool CSession::is_heartbeat_expired(const std::time_t& now) {
	if (std::difftime(now, m_last_heartbeat) > 20) {
		std::cout << "heartbeat expired, session id: " << m_session_id << std::endl;
		return true;
	}
	return false;
}

void CSession::deal_exception_session() {
	auto lock_key = LOCK_PREFIX + std::to_string(m_user_id);
	
}

void CSession::async_read_len(size_t read_len, size_t total_len, std::function<void(const boost::system::error_code&, size_t)> handler) {
	auto self = shared_from_this();
	m_socket.async_read_some(asio::buffer(m_data + read_len, total_len - read_len),
		[read_len, total_len, handler, self](const boost::system::error_code& ec, size_t rd_len) {
			if (ec) {
				handler(ec, rd_len + read_len);
				return;
			}
			if (rd_len + read_len >= total_len) {
				handler(ec, rd_len + read_len);
				return;
			}
			self->async_read_len(read_len + rd_len, total_len, handler);
		});
}

void CSession::async_read_full(size_t max_len, std::function<void(const boost::system::error_code&, size_t)> handler) {
	::memset(m_data, 0, MAX_LENGTH);
	async_read_len(0, max_len, handler);
}

void CSession::handle_write(const boost::system::error_code& ec, std::shared_ptr<CSession> self) {
	try {
		if (ec) {
			std::cout << "send message error: " << ec.what() << std::endl;
			close();
			deal_exception_session();
			return;
		}
		std::lock_guard<std::mutex> lock(m_send_mtx);
		m_send_que.pop_front();
		if (!m_send_que.empty()) {
			asio::async_write(m_socket, asio::buffer(m_send_que.front()->data(), m_send_que.front()->max_size()),
				std::bind(&CSession::handle_write, this, std::placeholders::_1, shared_from_this()));
		}
	}
	catch (const boost::system::error_code& ec) {
		std::cout << "exception: " << ec.what() << std::endl;
	}
}
