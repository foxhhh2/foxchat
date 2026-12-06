#include "MysqlManager.h"
#include <iostream>

int MysqlManager::reg_user(const std::string& name, const std::string& email, const std::string& pwd, int sex, const std::string& nick, const std::string& icon, const std::string& desc) {
    Json::Value root;
    if (m_dao.select(root, "user", { "uid" }, "email=?", { email })) {
        return -1;
    }
    std::vector<std::string> out;
    // 过程：reg_user(IN name, IN email, IN pwd, ..., OUT result)，OUT 由会话变量 @result 带回
    // 注意：空 nick/icon/desc 要传 SQL NULL，不能用 "空 ? nullptr : 字符串" 这种三元，
    // 否则两分支统一成 std::string，会执行 std::string(nullptr) 触发访问违规崩溃。
    std::vector<SqlParam> params = {
        SqlParam(name), SqlParam(email), SqlParam(pwd), SqlParam(sex),
        nick.empty() ? SqlParam() : SqlParam(nick),
        icon.empty() ? SqlParam() : SqlParam(icon),
        desc.empty() ? SqlParam() : SqlParam(desc)
    };
    if (!m_dao.call_procedure_out("reg_user", params, { "@result" }, out) || out.empty()) {
        return -1;
    }
    return std::stoi(out[0]);
}

bool MysqlManager::update_pwd(const std::string& email, const std::string& pwd) {
    Json::Value root;
    if (m_dao.select(root, "user", { "uid" }, "email=?", { email })) {
        return false;
    }
    if (m_dao.update("user", { "pwd" }, { pwd }, "email=?", { email }) != 1) {
        return false;
    }
    return true;
}

bool MysqlManager::check_pwd(const std::string& email, const std::string& pwd, UserBaseInfo& uinfo) {
    Json::Value root;
    int rows = m_dao.select(root, "user", { "uid,pwd" }, "email=?", { email });
    if (rows != 1) {
        std::cout << "[check_pwd] email=" << email << " rows=" << rows << std::endl;
        return false;
    }
    Json::Value user(std::move(root[0]));
    // pwd 列若是数字类型，直接 != 会把 Int 与 String 判为不相等；统一用 asString() 比对
    if (user["pwd"].asString() != pwd) {
        std::cout << "[check_pwd] mismatch: db_pwd=[" << user["pwd"].asString() << "] in_pwd=[" << pwd << "]" << std::endl;
        return false;
    }
    uinfo.email_ = email;
    uinfo.uid_ = user["uid"].asInt();
    return true;
}

bool MysqlManager::get_base_info(int uid, UserBaseInfo& ubi) {
    Json::Value root;
    if (m_dao.select(root, "user", { "*" }, "uid=?", { uid }) != 1) {
        return false;
    }
    Json::Value user(std::move(root[0]));
    ubi.name_ = user["name"].asString();
    ubi.nick_ = user["nick"].asString();
    ubi.icon_ = user["icon"].asString();
    ubi.desc_ = user["desc"].asString();
    ubi.email_ = user["email"].asString();
    ubi.pwd_ = user["pwd"].asString();
    ubi.uid_ = user["uid"].asInt();
    ubi.sex_ = user["sex"].asInt();
    return true;
}

bool MysqlManager::get_friend_apply_info(int to_uid, std::vector<std::shared_ptr<ApplyInfo>>& list)
{
    return false;
}

bool MysqlManager::get_friend_list(int self_id, std::vector<std::shared_ptr<FriendInfo>>& user_list)
{
    return false;
}

bool MysqlManager::get_user_info(int uid, UserInfo& ui) {
    Json::Value root;
    if (m_dao.select(root, "user", { "name,nick,icon,desc,sex" }, "uid=?", { uid }) != 1) {
        return false;
    }
    Json::Value user(std::move(root[0]));
    ui.name_ = user["name"].asString();
    ui.nick_ = user["nick"].asString();
    ui.icon_ = user["icon"].asString();
    ui.desc_ = user["desc"].asString();
    ui.uid_ = user["uid"].asInt();
    ui.sex_ = user["sex"].asInt();
    return true;
}
