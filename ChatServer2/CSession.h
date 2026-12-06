#pragma once

#include <boost/uuid/uuid_io.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include "const.h"
#include "MsgNode.h"

class CSession :public std::enable_shared_from_this<CSession> {
public:
	CSession(asio::io_context& io_ctx, class CServer* cs);
	~CSession();

	tcp::socket& get_socket() { return m_socket; }
	const tcp::socket& get_socket()const { return m_socket; }
	int get_user_id()const { return m_user_id; }
	const std::string& get_session_id()const { return m_session_id; }
	void set_user_id(int uid) { m_user_id = uid; }

	void start();
	void close();
	void send(const char* msg, uint16_t len, uint16_t id);
	void send(const std::string& msg, uint16_t id);
	void async_read_head(uint16_t head_len);
	void async_read_body(uint16_t body_len);
	void update_heartbeat();
	bool is_heartbeat_expired(const std::time_t& now);
	void deal_exception_session();

private:
	tcp::socket m_socket;
	std::string m_session_id;
	char m_data[MAX_LENGTH];
	CServer* m_server;
	std::deque<std::shared_ptr<SendNode>> m_send_que;
	std::mutex m_send_mtx;
	//收到的消息结构
	std::shared_ptr<RecvNode> m_recv_msg_node;
	//收到的头部结构
	std::shared_ptr<MsgNode> m_recv_head_node;
	//记录上次接受数据的时间
	std::atomic<time_t> m_last_heartbeat;
	//session 锁
	std::mutex m_session_mtx;
	int m_user_id;
	std::atomic<bool> m_close;
	bool m_head_parse;

	//读取指定的字节数
	void async_read_len(size_t read_len, size_t total_len, std::function<void(const boost::system::error_code&, size_t)> handler);
	//只有在读到 max_len 字节数或者有错误才调用回调函数
	void async_read_full(size_t max_len, std::function<void(const boost::system::error_code&, size_t)> handler);
	void handle_write(const boost::system::error_code& ec, std::shared_ptr<CSession> self);
};

