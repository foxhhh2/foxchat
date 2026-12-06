#pragma once

#include <vector>
#include "const.h"
#include "Singleton.h"

class AsioIOServicePool :public Singleton<AsioIOServicePool>{
public:
	using io_service = asio::io_context;
	using worker = std::unique_ptr<asio::executor_work_guard<io_service::executor_type>>;
	~AsioIOServicePool();

	//使用 round-robin 的方式返回一个 io_service
	io_service& get_io_service();
	void stop();

private:
	friend Singleton<AsioIOServicePool>;
	//std::thread::hardware_concurrency() 返回cpu核数
	AsioIOServicePool(size_t size = 2/*std::thread::hardware_concurrency()*/);

	std::vector<io_service> m_io_services;
	std::vector<worker> m_workers;
	std::vector<std::thread> m_threads;
	size_t m_next_io_service;
};

