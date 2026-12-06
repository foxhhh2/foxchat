#pragma once

#include <string>
#include <vector>
#include "CSession.h"
#include "MsgNode.h"

struct UserInfo {
	UserInfo() = default;
	UserInfo(const std::string& name, const std::string& nick, const std::string& icon, const std::string& desc, int uid, int sex) :
		name_(name), nick_(nick), icon_(icon), desc_(desc), uid_(uid), sex_(sex) {}

	std::string name_;
	std::string nick_;
	std::string icon_;
	std::string desc_;
	int uid_;
	int sex_;
};

struct FriendInfo :public UserInfo {
	FriendInfo() = default;
	FriendInfo(const std::string& name, const std::string& nick, const std::string& icon, 
		const std::string& desc, int uid, int sex, const std::string& back, const std::string& email) :
		UserInfo(name, nick, icon, desc, uid, sex), back_(back), email_(email) {}
	FriendInfo(const UserInfo& uinfo, const std::string& back, const std::string& email) :
		UserInfo(uinfo), back_(back), email_(email) {}
	FriendInfo(UserInfo&& uinfo, const std::string& back, const std::string& email) :
		UserInfo(std::move(uinfo)), back_(back), email_(email) {}

	std::string back_;
	std::string email_;
};

struct UserBaseInfo :public UserInfo {
	UserBaseInfo() = default;
	UserBaseInfo(const std::string& name, const std::string& nick, const std::string& icon,
		const std::string& desc, int uid, int sex, const std::string& email, const std::string& pwd) :
		UserInfo(name, nick, icon, desc, uid, sex), email_(email), pwd_(pwd) {}
	UserBaseInfo(const UserInfo& uinfo, const std::string& email, const std::string& pwd) :
		UserInfo(uinfo), pwd_(pwd), email_(email) {}
	UserBaseInfo(UserInfo&& uinfo, const std::string& email, const std::string& pwd) :
		UserInfo(std::move(uinfo)), pwd_(pwd), email_(email) {}

	std::string email_;
	std::string pwd_;
};

struct ApplyInfo :public UserInfo {
	ApplyInfo() = default;
	ApplyInfo(const std::string& name, const std::string& nick, const std::string& icon, const std::string& desc,
		int uid, int sex, const std::string& apply_msg, int status) :
		UserInfo(name, nick, icon, desc, uid, sex), apply_msg_(apply_msg), status_(status) {}
	ApplyInfo(const UserInfo& uinfo, const std::string& apply_msg, int status) :
		UserInfo(uinfo), apply_msg_(apply_msg), status_(status) {}
	ApplyInfo(UserInfo&& uinfo, const std::string& apply_msg, int status) :
		UserInfo(std::move(uinfo)), apply_msg_(apply_msg), status_(status) {}

	std::string apply_msg_;
	int status_;
};

//聊天线程信息
struct ChatThreadInfo {
	int thread_id_;
	std::string type_;     // "private" or "group"
	int user1_id_;    // 私聊时对应 private_chat.user1_id；群聊时设为 0
	int user2_id_;    // 私聊时对应 private_chat.user2_id；群聊时设为 0
};

//聊天消息信息
struct ChatMessage {
	int message_id_;
	int thread_id_;
	int sender_id_;
	int recv_id_;
	std::string unique_id_;
	std::string content_;
	std::string chat_time_;
	int status_;
};

// 查询结果结构，增加next_cursor字段
struct PageResult {
	std::vector<ChatMessage> messages_;
	bool load_more_;
	int next_cursor_;  // 本页最后一条message_id，用于下次查询
};

struct LogicNode {
	LogicNode(std::shared_ptr<CSession> session, std::shared_ptr<RecvNode> node) :session_(session), recv_node_(node) {}

	std::shared_ptr<CSession> session_;
	std::shared_ptr<RecvNode> recv_node_;
};
