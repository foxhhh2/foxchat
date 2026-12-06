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

bool MysqlManager::get_friend_apply_list(int to_uid, std::vector<std::shared_ptr<ApplyInfo>>& list) {
    Json::Value root;
    int cnt = m_dao.select(root, "friend_apply", { "from_uid","status","apply_msg"}, "to_uid=?", {to_uid});
    if (cnt<0) {
        return false;
    }
    for (int i = 0;i < cnt;i++) {
        int from_uid = root[i]["from_uid"].asInt();
        ApplyInfo ai;
        Json::Value user;
        if (!get_user_info(from_uid, ai)) {
            continue;
        }
        ai.status_ = root[i]["status"].asInt();
        ai.apply_msg_ = root[i]["apply_msg"].asString();
        list.emplace_back(std::make_shared<ApplyInfo>(std::move(ai)));
    }
    return true;
}

bool MysqlManager::get_friend_list(int uid, std::vector<std::shared_ptr<FriendInfo>>& friend_list) {
    Json::Value root;
    int cnt = m_dao.select(root, "friend", { "*" }, "self_uid=?", { uid });
    if (cnt < 0) {
        return false;
    }
    for (int i = 0;i < cnt;i++) {
        int friend_uid = root[i]["friend_uid"].asInt();
        FriendInfo fi;
        if (!get_friend_info(uid, friend_uid, fi)) {
            continue;
        }
        friend_list.emplace_back(std::make_shared<FriendInfo>(std::move(fi)));
    }
    return true;
}

bool MysqlManager::get_user_info(int uid, UserInfo& ui) {
    Json::Value root;
    if (m_dao.select(root, "user", { "uid,name,nick,icon,`desc`,sex" }, "uid=?", { uid }) != 1) {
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

bool MysqlManager::reg_friend_apply(int from_uid, int to_uid, int status, const std::string& apply_msg) {
    Json::Value root;
    int cnt = m_dao.select(root, "friend_apply", { "id" }, "from_uid=? and to_uid=?", { from_uid,to_uid });
    if (cnt == 1) {
        return true;
    }
    else if (!cnt) {
        if (m_dao.upsert("friend_apply", { "from_uid","to_uid","status","apply_msg"}, {from_uid,to_uid,status,apply_msg}) != 1) {
            return false;
        }
        return true;
    }
    else {
        return false;
    }
}

bool MysqlManager::add_friend_relation(int self_uid, int friend_uid, const std::string& back) {
    // 待通过的申请记录方向是 friend_uid 申请 self_uid，把它置为已通过；没有该记录(0行)不算失败
    if (m_dao.update("friend_apply", { "status" }, { 1 }, "from_uid=? and to_uid=?", { friend_uid, self_uid }) < 0) {
        return false;
    }
    if (m_dao.upsert("friend", { "self_uid","friend_uid","back" }, { self_uid,friend_uid,back }) < 0) {
        m_dao.del("friend_apply", "from_uid=? and to_uid=?", { friend_uid, self_uid });
        return false;
    }
    return true;
}

bool MysqlManager::del_friend_relation(int self_uid, int friend_uid) {
    if (m_dao.update("friend_apply", { "status" }, { 0 }, "from_uid=? and to_uid=?", { self_uid,friend_uid }) < 0 ||
        m_dao.update("friend_apply", { "status" }, { 0 }, "from_uid=? and to_uid=?", { friend_uid,self_uid }) < 0) {
        return false;
    }
    int cnt = m_dao.del("friend", "self_uid=? and friend_uid=?", { self_uid,friend_uid });
    if (cnt == 0 || cnt == 1) {
        return true;
    }
    m_dao.update("friend_apply", { "status" }, { 1 }, "from_uid=? and to_uid=?", { self_uid,friend_uid });
    m_dao.update("friend_apply", { "status" }, { 1 }, "from_uid=? and to_uid=?", { friend_uid,self_uid });
    return false;
}

bool MysqlManager::get_friend_info(int self_uid, int friend_uid, FriendInfo& fi) {
    Json::Value root;
    if (m_dao.select(root, "user", { "uid","name","nick","icon","`desc`","email","sex" }, "uid=?", { friend_uid }) != 1) {
        return false;
    }
    Json::Value back;
    if (m_dao.select(back, "friend", { "back" }, "self_uid=? and friend_uid=?", { self_uid,friend_uid }) != 1) {
        return false;
    }
    Json::Value user(std::move(root[0]));
    fi.name_ = user["name"].asString();
    fi.nick_ = user["nick"].asString();
    fi.icon_ = user["icon"].asString();
    fi.desc_ = user["desc"].asString();
    fi.email_ = user["email"].asString();
    fi.uid_ = user["uid"].asInt();
    fi.sex_ = user["sex"].asInt();
    fi.back_ = back[0]["back"].asString();
    return true;
}
