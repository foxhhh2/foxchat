#include "Servlet.h"
#include <fnmatch.h>
#include "VerifyGrpcClient.h"
#include "RedisManager.h"
#include "MysqlManager.h"
#include "StatusGrpcClient.h"

NotFoundServlet::NotFoundServlet(){
	m_response.result(http::status::not_found);
	m_response.reason("Not Found");
	m_response.set(http::field::content_type, "text/html");
	//设置body
	beast::ostream(m_response.body()) << RSP_BODY;
	m_response.prepare_payload();
}

void NotFoundServlet::handle_get(HttpConnection& connection){
	connection.response() = m_response;
}

void NotFoundServlet::handle_post(HttpConnection& connection){

}

FunctionServlet::FunctionServlet(call_back cb):m_cb(cb){}

void FunctionServlet::handle_get(HttpConnection& connection){
	m_cb(connection);
}

void FunctionServlet::handle_post(HttpConnection& connection){
	m_cb(connection);
}

void DispatchServlet::handle_get(HttpConnection& connection){
	get_get_matched_servlet(connection.path())->handle_get(connection);
}

void DispatchServlet::handle_post(HttpConnection& connection){
	get_post_matched_servlet(connection.path())->handle_post(connection);
}

void DispatchServlet::set_get(const fs::path& url, const std::shared_ptr<Servlet>& val){
	m_gets[url] = val;
}

const std::shared_ptr<Servlet>& DispatchServlet::get_get(const fs::path& url){
	auto it = m_gets.find(url);
	if (it != m_gets.end()) {
		return it->second;
	}
	return nullptr;
}

void DispatchServlet::del_get(const fs::path& url){
	m_gets.erase(url);
}

void DispatchServlet::set_post(const fs::path& url, const std::shared_ptr<Servlet>& val){
	m_posts[url] = val;
}

const std::shared_ptr<Servlet>& DispatchServlet::get_post(const fs::path& url){
	auto it = m_posts.find(url);
	if (it != m_posts.end()) {
		return it->second;
	}
	return nullptr;
}

void DispatchServlet::del_post(const fs::path& url){
	m_posts.erase(url);
}

void DispatchServlet::set_global(const fs::path& url, const std::shared_ptr<Servlet>& val){
	for (auto& i : m_globals) {
		if (i.first == url) {
			i.second = val;
			return;
		}
	}
	m_globals.emplace_back(url, val);
}

const std::shared_ptr<Servlet>& DispatchServlet::get_global(const fs::path& url){
	for (auto& i : m_globals) {
		if (i.first == url) {
			return i.second;
		}
	}
	return nullptr;
}

void DispatchServlet::del_global(const fs::path& url){
	for (auto it = m_globals.begin();it != m_globals.end();it++) {
		if (it->first == url) {
			m_globals.erase(it);
		}
	}
}

const std::shared_ptr<Servlet> DispatchServlet::get_get_matched_servlet(const fs::path& url){
	auto it = m_gets.find(url);
	if (it != m_gets.end()) {
		return it->second;
	}
	for (auto& i : m_globals) {
		if (fnmatch(i.first.c_str(), url.c_str(), 0) == 0) {
			return i.second;
		}
	}
	return m_default;
}

const std::shared_ptr<Servlet> DispatchServlet::get_post_matched_servlet(const fs::path& url) {
	auto it = m_posts.find(url);
	if (it != m_posts.end()) {
		return it->second;
	}
	for (auto& i : m_globals) {
		if (fnmatch(i.first.c_str(), url.c_str(), 0) == 0) {
			return i.second;
		}
	}
	return m_default;
}

DispatchServlet::DispatchServlet() :m_default(std::make_shared<NotFoundServlet>()) {
	m_posts.emplace("/get_verifycode", std::make_shared<FunctionServlet>([](HttpConnection& connection) {
		std::string body_str = beast::buffers_to_string(connection.request().body().data());
		std::cout << "receive body: " << body_str << std::endl;
		connection.response().set(http::field::content_type, "appliction/json");

		Json::Value root,src_root;
		Json::Reader reader;
		if (!reader.parse(body_str, src_root)) {
			std::cout << "parse json failed:" << std::endl;
			root["error"] = ErrCode::error_json;
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}

		GetVerifyRsp rsp = VerifyGrpcClient::GetInstance().get_verify_code(src_root["email"].asString());
		if (rsp.error()) {
			std::cout << "get verify code error:" << std::endl;
			root["error"] = rsp.error();
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}
		root["error"] = 0;
		root["email"] = src_root["email"];
		root["code"] = rsp.code();
		beast::ostream(connection.response().body()) << root.toStyledString();
		connection.response().prepare_payload();
		return true;
		}));

	m_posts.emplace("/user_register", std::make_shared<FunctionServlet>([](HttpConnection& connection) {
		std::string body_str = beast::buffers_to_string(connection.request().body().data());
		std::cout << "receive body: " << body_str << std::endl;
		connection.response().set(http::field::content_type, "appliction/json");
		Json::Value root, src_root;
		Json::Reader reader;
		bool b_ret = reader.parse(body_str, src_root);
		if (!b_ret) {
			std::cout << "parse json failed" << std::endl;
			root["error"] = ErrCode::error_json;
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}

		//查看验证码是否正确
		auto verify_rsp = RedisManager::GetInstance().get().get(CODEPREFIX + src_root["email"].asString());
		if (!verify_rsp) {
			std::cout << "get verify code expired" << std::endl;
			root["error"] = ErrCode::verify_expired;
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}
		if (src_root["verify_code"] != verify_rsp.value()) {
			std::cout << "get verify code error" << std::endl;
			root["error"] = ErrCode::verify_code_err;
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}

		//查看邮箱是否重复
		int uid = MysqlManager::GetInstance().reg_user(src_root["name"].asString(), src_root["email"].asString(), src_root["pwd"].asString(), src_root["sex"].asInt());
		if (uid < 0) {
			std::cout << "email exist" << std::endl;
			root["error"] = ErrCode::email_exist;
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}

		root = std::move(src_root);
		root["error"] = 0;
		root["nick"] = "";
		root["icon"] = "head_1.jpg";
		root["desc"] = "";
		beast::ostream(connection.response().body()) << root.toStyledString();
		connection.response().prepare_payload();
		return true;
		}));

	m_posts.emplace("/reset_pwd", std::make_shared<FunctionServlet>([](HttpConnection& connection) {
		std::string body_str = beast::buffers_to_string(connection.request().body().data());
		std::cout << "receive body: " << body_str << std::endl;
		connection.response().set(http::field::content_type, "appliction/json");
		Json::Value root, src_root;
		Json::Reader reader;
		bool b_ret = reader.parse(body_str, src_root);
		if (!b_ret) {
			std::cout << "parse json failed:" << std::endl;
			root["error"] = ErrCode::error_json;
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}

		auto redis_res = RedisManager::GetInstance().get().get(CODEPREFIX + src_root["email"].asString());
		if (!redis_res) {
			std::cout << "get verify code expired" << std::endl;
			root["error"] = ErrCode::verify_expired;
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}
		if (src_root["verify_code"] != redis_res.value()) {
			std::cout << "get verify code error" << std::endl;
			root["error"] = ErrCode::verify_code_err;
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}

		if (!MysqlManager::GetInstance().update_pwd(src_root["email"].asString(), src_root["pwd"].asString())) {
			std::cout << "update password failed" << std::endl;
			root["error"] = ErrCode::pwd_upfailed;
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}

		root["error"] = 0;
		root["email"] = src_root["email"];
		root["pwd"] = src_root["pwd"];
		root["verify_code"] = src_root["verify_code"];
		beast::ostream(connection.response().body()) << root.toStyledString();
		connection.response().prepare_payload();
		return true;
		}));

	m_posts.emplace("/user_login", std::make_shared<FunctionServlet>([](HttpConnection& connection) {
		std::string body_str = beast::buffers_to_string(connection.request().body().data());
		std::cout << "receive body: " << body_str << std::endl;
		connection.response().set(http::field::content_type, "appliction/json");
		Json::Value root, src_root;
		Json::Reader reader;
		bool b_ret = reader.parse(body_str, src_root);
		if (!b_ret) {
			std::cout << "parse json failed" << std::endl;
			root["error"] = ErrCode::error_json;
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}
		
		//查询密码是否匹配
		UserBaseInfo uinfo;
		if (!MysqlManager::GetInstance().check_pwd(src_root["email"].asString(), src_root["pwd"].asString(), uinfo)) {
			std::cout << "password error" << std::endl;
			root["error"] = ErrCode::pwd_err;
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}

		auto reply = StatusGrpcClient::GetInstance().get_chat_server(uinfo.uid_);
		if (reply.error()) {
			std::cout << "grpc get chat server failed, error: " << reply.error() << std::endl;
			root["error"] = reply.error();
			beast::ostream(connection.response().body()) << root.toStyledString();
			connection.response().prepare_payload();
			return true;
		}

		std::cout << "success to load userinfo uid: " << uinfo.uid_ << std::endl;
		root["error"] = 0;
		root["email"] = uinfo.email_;
		root["uid"] = uinfo.uid_;
		root["token"] = reply.token();
		root["host"] = reply.host();
		root["port"] = reply.port();
		beast::ostream(connection.response().body()) << root.toStyledString();
		connection.response().prepare_payload();
		return true;
		}));
}
