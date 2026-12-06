#include <iostream>
#include "AsioIOServicePool.h"

AsioIOServicePool::AsioIOServicePool(size_t size) :m_io_services(size), m_workers(size), m_next_io_service(0) {
    for (size_t i = 0;i < size;i++) {
        m_workers[i] = worker(new asio::executor_work_guard<io_service::executor_type>(m_io_services[i].get_executor()));
    }

    for (size_t i = 0;i < size;i++) {
        m_threads.emplace_back([this, i]() {
            m_io_services[i].run();
            });
    }
}

AsioIOServicePool::~AsioIOServicePool() {
    stop();
    std::cout << "AsioIOServicePool destruct: " << this << std::endl;
}

AsioIOServicePool::io_service& AsioIOServicePool::get_io_service(){
    auto& service = m_io_services[m_next_io_service++];
    if (m_next_io_service == m_io_services.size()) {
        m_next_io_service = 0;
    }
    return service;
}

void AsioIOServicePool::stop() {
    //仅仅执行work.reset并不能让io_context从run的状态退出
    //当io_context已经绑定了读或者写的监听事件后，还需要手动stop该服务
    for (size_t i = 0;i < m_io_services.size();i++) {
        m_io_services[i].stop();
        m_workers[i].reset();
    }
    for (auto& i : m_threads) {
        if (i.joinable()) i.join();
    }
}
