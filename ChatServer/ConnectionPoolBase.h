#pragma once

#include <deque>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <algorithm>
#include <cstdint>
#include <format>
#include <grpc/grpc.h>
#include <grpcpp/grpcpp.h>
#include "message.grpc.pb.h"
#include "message.pb.h"

template<class T>
class ConnectionPoolBase {
public:
	using conn_ptr_t = std::unique_ptr<T, std::function<void(T*)>>;
	ConnectionPoolBase(const std::string& host, uint16_t port, int min_size, int max_total) :
		m_host(host), m_port(port), m_min_size(min_size), m_max_total(max_total), m_stop(false) {
	}
	virtual ~ConnectionPoolBase() {
		close();
	}

	virtual conn_ptr_t get_connection() {
		std::unique_lock<std::mutex> uq_lock(m_mtx);
		if (m_connections.empty()) {
			if (m_pool_size < m_max_total) {
				create();
			}
		}
		m_cv.wait(uq_lock, [this]() {return !m_connections.empty() || m_stop;});
		if (m_stop) {
			return nullptr;
		}
		conn_ptr_t ret(m_connections.front(), m_deletor);
		m_connections.pop_front();
		return ret;
	}
	virtual void release_connection(T* conn) {
		std::unique_lock<std::mutex> uq_lock(m_mtx);
		if (m_pool_size >= m_max_total || m_stop) {
			destroy(conn);
		}
		m_connections.emplace_back(conn);
		m_cv.notify_one();
	}
	void close() {
		if (m_stop) {
			return;
		}
		m_stop = true;
		m_cv.notify_all();
		std::lock_guard<std::mutex> lock(m_mtx);
		m_connections.clear();
	}

protected:
	void create() {
		int now_size = m_connections.size();
		while (m_connections.size() < m_min_size) {
			m_connections.emplace_back(create_connection());
		}
		m_pool_size += std::max(m_min_size - now_size, 0);
	}
	virtual T* create_connection() = 0;
	void destroy(T* conn) {
		delete conn;
		m_pool_size--;
	}

	std::mutex m_mtx;
	std::condition_variable m_cv;
	std::deque<T*> m_connections;
	int m_min_size;
	int m_max_total;
	std::atomic<int> m_pool_size;
	std::string m_host;
	uint16_t m_port;
	std::atomic<bool> m_stop;
	std::function<void(T*)> m_deletor = std::bind(&ConnectionPoolBase::release_connection, this, std::placeholders::_1);
};

template<class T>
class GrpcConnectionPool : public ConnectionPoolBase<typename T::Stub> {
public:
	GrpcConnectionPool(const std::string& host, uint16_t port, int min_size, int max_total) :
		ConnectionPoolBase<typename T::Stub>(host, port, min_size, max_total) {
		this->create();
	}

protected:
	typename T::Stub* create_connection() override {
		std::shared_ptr<grpc::Channel> channel = grpc::CreateChannel(
			this->m_host + ":" + std::format("{}", this->m_port), grpc::InsecureChannelCredentials());
		return T::NewStub(channel).release();
	}
};
