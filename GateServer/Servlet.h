#pragma once

#include <map>
#include <functional>
#include <filesystem>
#include <shared_mutex>
#include "const.h"
#include "Singleton.h"
#include "HttpConnection.h"

namespace fs = std::filesystem;

class Servlet{
public:
	virtual ~Servlet() = default;
	virtual void handle_get(HttpConnection& connection) {}
	virtual void handle_post(HttpConnection& connection) {}
};

class NotFoundServlet :public Servlet {
public:
	NotFoundServlet();

	void handle_get(HttpConnection& connection)override;
	void handle_post(HttpConnection& connection)override;

private:
	http::response<http::dynamic_body> m_response;
	const std::string RSP_BODY = "<html><head><title>404 Not Found"
		"</title></head><body><center><h1>404 Not Found</h1></center>"
		"<hr><center>fox</center></body></html>";
};

class FunctionServlet :public Servlet {
public:
	using call_back = std::function<bool(HttpConnection&)>;
	FunctionServlet(call_back cb);

	void handle_get(HttpConnection& connection)override;
	void handle_post(HttpConnection& connection)override;

private:
	call_back m_cb;
};

class DispatchServlet :public Singleton<DispatchServlet> {
public:
	void handle_get(HttpConnection& connection);
	void handle_post(HttpConnection& connection);

	void set_get(const fs::path& url, const std::shared_ptr<Servlet>& val);
	const std::shared_ptr<Servlet>& get_get(const fs::path& url);
	void del_get(const fs::path& url);
	void set_post(const fs::path& url, const std::shared_ptr<Servlet>& val);
	const std::shared_ptr<Servlet>& get_post(const fs::path& url);
	void del_post(const fs::path& url);
	void set_global(const fs::path& url, const std::shared_ptr<Servlet>& val);
	const std::shared_ptr<Servlet>& get_global(const fs::path& url);
	void del_global(const fs::path& url);

	const std::shared_ptr<Servlet> get_get_matched_servlet(const fs::path& url);
	const std::shared_ptr<Servlet> get_post_matched_servlet(const fs::path& url);

private:
	std::shared_mutex m_sh_mtx;
	std::unordered_map<fs::path, std::shared_ptr<Servlet>> m_gets;
	std::unordered_map<fs::path, std::shared_ptr<Servlet>> m_posts;
	std::vector<std::pair<fs::path, std::shared_ptr<Servlet>>> m_globals;
	std::shared_ptr<Servlet> m_default;

	friend Singleton<DispatchServlet>;
	DispatchServlet();
};