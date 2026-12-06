#pragma once

#include <grpc/grpc.h>
#include <grpcpp/grpcpp.h>
#include "message.grpc.pb.h"
#include "message.pb.h"
#include "data.h"
#include "Singleton.h"
#include "MysqlDao.h"

class MysqlManager :public Singleton<MysqlManager> {
public:
	//注册模块
	int reg_user(const std::string& name, const std::string& email, const std::string& pwd, int sex, 
		const std::string& nick = "", const std::string& icon = "", const std::string& desc = "");
	//重置密码模块
	bool update_pwd(const std::string& email, const std::string& pwd);
	//登录模块
	bool check_pwd(const std::string& email, const std::string& pwd, UserBaseInfo& uinfo);
	bool get_base_info(int uid, UserBaseInfo& ubi);
	bool get_friend_apply_list(int to_uid, std::vector<std::shared_ptr<ApplyInfo>>& list);
	bool get_friend_list(int uid, std::vector<std::shared_ptr<FriendInfo>>& friend_list);
	//好友申请模块
	bool get_user_info(int uid, UserInfo& ui);
	bool reg_friend_apply(int from_uid, int to_uid, int status, const std::string& apply_msg);
	bool add_friend_relation(int self_uid, int friend_uid, const std::string& back = "");
	bool del_friend_relation(int self_uid, int friend_uid);
	bool get_friend_info(int self_uid, int friend_uid, FriendInfo& fi);

private:
	friend Singleton<MysqlManager>;
	MysqlManager() {}

	MysqlDao m_dao;
};

