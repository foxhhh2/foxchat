#include <climits>
#include <boost/uuid/uuid_io.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include "StatusServiceImpl.h"
#include "ConfigManager.h"
#include "const.h"
#include "RedisManager.h"

static std::string generate_unique_string() {
	// 创建UUID对象
	boost::uuids::uuid uuid = boost::uuids::random_generator()();
	// 将UUID转换为字符串
	std::string unique_string = boost::uuids::to_string(uuid);
	return unique_string;
}

Status StatusServiceImpl::get_chat_server(ServerContext* context, const GetChatServerReq* request, GetChatServerRsp* reply) {
	const ChatServer* server = ServerManager::GetInstance().get_min_count_server();
	if (server->conn_count_ == INT_MAX) {
		reply->set_error(ErrCode::chat_server_overload);
		return Status::OK;
	}
	reply->set_host(server->endpoint_.address().to_string());
	reply->set_port(std::to_string(server->endpoint_.port()));
	reply->set_error(ErrCode::success);
	reply->set_token(generate_unique_string());
	insert_token(request->uid(), reply->token());
	return Status::OK;
}

Status StatusServiceImpl::login(ServerContext* context, const LoginReq* request, LoginRsp* reply) {
	auto uid = request->uid();
	auto& token = request->token();
	auto& server_name = request->server_name();

	std::string token_key = USERTOKENPREFIX + std::to_string(uid);
	std::cout << "[login] called uid=" << uid << " token=[" << token << "]" << std::endl;
	auto token_value = RedisManager::GetInstance().get().get(token_key);
	if (!token_value) {
		std::cout << "redis get token error" << std::endl;
		reply->set_error(ErrCode::token_expired);
		return Status::OK;
	}
	if (token_value.value() != token) {
		std::cout << "token error" << std::endl;
		reply->set_error(ErrCode::token_invalid);
		return Status::OK;
	}
	try {
		UserManager::GetInstance().online(uid, server_name);
	}
	catch (const std::exception& e) {
		std::cout << "[login] online exception: " << e.what() << std::endl;
		reply->set_error(ErrCode::rpc_fail);
		return Status::OK;
	}
	reply->set_error(ErrCode::success);
	return Status::OK;
}

Status StatusServiceImpl::logout(ServerContext* context, const LogoutReq* request, LogoutRsp* reply) {
	auto uid = request->uid();

	UserManager::GetInstance().offline(uid);
	reply->set_error(ErrCode::success);
	return Status::OK;
}

Status StatusServiceImpl::get_user_server(ServerContext* context, const GetUserServerReq* request, GetUserServerRsp* reply) {
	int uid = request->uid();

	auto server = UserManager::GetInstance().user_to_server(uid);
	if (!server) {
		reply->set_error(ErrCode::uid_invalid);
		return Status::OK;
	}
	reply->set_error(ErrCode::success);
	reply->set_host(server->endpoint_->address().to_string());
	reply->set_port(std::to_string(server->endpoint_->port()));
	reply->set_name(*server->server_name_);
	return Status::OK;
}

void StatusServiceImpl::insert_token(int uid, std::string token) {
	std::string token_key = USERTOKENPREFIX + std::to_string(uid);
	RedisManager::GetInstance().get().set(token_key, token);
}