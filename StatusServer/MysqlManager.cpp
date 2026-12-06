#include "MysqlManager.h"

int MysqlManager::reg_user(const std::string& name, const std::string& email, const std::string& pwd, int sex, const std::string& nick, const std::string& icon, const std::string& desc) {
    Json::Value root;
    if (m_dao.select(root, "user", { "uid" }, "email=?", { email })) {
        return -1;
    }
    std::vector<std::string> out;
    // 过程：reg_user(IN name, IN email, IN pwd, OUT result)，OUT 由会话变量 @result 带回
    if (!m_dao.call_procedure_out("reg_user", { name, email, pwd, sex, nick.empty() ? nullptr : nick, icon.empty() ? nullptr : icon, desc.empty() ? nullptr : desc }, { "@result" }, out) || out.empty()) {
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
    if (m_dao.select(root, "user", { "uid,name" }, "email=?", { email }) != 1) {
        return false;
    }
    Json::Value user(std::move(root[0]));
    if (user["pwd"] != pwd) {
        return false;
    }
    uinfo.name_ = user["name"].asString();
    uinfo.email_ = email;
    uinfo.pwd_ = pwd;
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
