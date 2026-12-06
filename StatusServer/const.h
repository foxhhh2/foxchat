#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <sstream>
#include <json/json.h>
#include <boost/asio.hpp>
#include <boost/beast.hpp>

namespace beast = boost::beast;
namespace asio = boost::asio;
namespace http = beast::http;
using tcp = asio::ip::tcp;

// 十六进制字符 -> 数值(0~15)，非十六进制字符返回 -1
inline int HexToDec(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    else if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    else if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

// URL 百分号解码：%XX -> 对应字节，其余原样保留
inline std::string url_decode(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            int hi = HexToDec(s[i + 1]);
            int lo = HexToDec(s[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out += static_cast<char>((hi << 4) | lo);
                i += 2;
                continue;
            }
        }
        out += s[i];
    }
    return out;
}

// URL 百分号编码：保留 RFC 3986 的 unreserved 字符，其余编码为 %XX
inline std::string url_encode(std::string_view s) {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 3);
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '.' ||
            c == '_' || c == '~') {
            out += static_cast<char>(c);
        }
        else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 0x0F];
        }
    }
    return out;
}

inline std::vector<std::string> split(const std::string& s, char delim = ' ') {
    std::vector<std::string> res;
    std::stringstream ss(s);
    std::string buf;
    while (std::getline(ss, buf, delim)) {
        res.push_back(std::move(buf));
    }
    return res;
}

inline bool is_pure_digit(const std::string& str) {
    for (const char& c : str) {
        if (!std::isdigit(c)) {
            return false;
        }
    }
    return true;
}

enum ErrCode {
    success = 0,
    error_json = 1001,
    rpc_fail = 1002,
    verify_expired = 1003,
    verify_code_err = 1004,
    email_exist = 1005,
    pwd_err = 1006,
    email_notmatched = 1007,
    pwd_upfailed = 1008,
    pwd_invalid = 1009,
    token_invalid = 1010,
    uid_invalid = 1011,
    create_chat_failed = 1012,  //创建聊天失败
    load_chat_failed = 1013,    //加载聊天失败
    token_expired = 1014,
    chat_server_overload = 1015,
};

enum MsgId {
    msg_chat_login = 1005,      //用户登陆
    msg_chat_login_rsp = 1006,  //用户登陆回包
    id_search_user_req = 1007,  //用户搜索请求
    id_search_user_rsp = 1008,  //搜索用户回包
    id_add_friend_req = 1009,   //申请添加好友请求
    id_add_friend_rsp = 1010,   //申请添加好友回复
    id_notify_add_friend_req = 1011,    //通知用户添加好友申请
    id_auth_friend_req = 1013,          //认证好友请求
    id_auth_friend_rsp = 1014,          //认证好友回复
    id_notify_auth_friend_req = 1015,   //通知用户认证好友申请
    id_text_chat_msg_req = 1017,        //文本聊天信息请求
    id_text_chat_msg_rsp = 1018,        //文本聊天信息回复
    id_notify_text_chat_msg_req = 1019, //通知用户文本聊天信息
    id_notify_off_line_req = 1021,      //通知用户下线
    id_heart_beat_req = 1023,           //心跳请求
    id_heart_beat_rsp = 1024,           //心跳回复
    id_load_chat_thread_req = 1025,     //加载聊天线程请求
    id_load_chat_thread_rsp = 1026,     //加载聊天线程回复
    id_create_private_chat_req = 1027,  //创建私聊请求
    id_create_private_chat_rsp = 1028,  //创建私聊回复
    id_load_chat_msg_req = 1029,        //加载聊天消息
    id_load_chat_msg_rsp = 1030,        //加载聊天消息
    msg_chat_logout = 1031,     //用户登出
    msg_chat_logout_rsp = 1032, //用户登出回包
};

#define CODEPREFIX "code_"
#define USERIPPREFIX  "uip_"
#define USERTOKENPREFIX  "utoken_"
#define IPCOUNTPREFIX  "ipcount_"
#define USER_BASE_INFO "ubaseinfo_"
#define LOCK_PREFIX "lock_"
#define LOGIN_COUNT  "logincount"
#define LOCK_COUNT "lockcount"
//分布式锁的持有时间
#define LOCK_TIME_OUT 10
//分布式锁的重试时间
#define ACQUIRE_TIME_OUT 5

#define MAX_LENGTH  2048
//头部总长度
#define HEAD_TOTAL_LEN 4
//头部id长度
#define HEAD_ID_LEN 2
//头部数据长度
#define HEAD_DATA_LEN 2
#define MAX_RECVQUE  10000
#define MAX_SENDQUE 1000

class Defer {
public:
    Defer(std::function<void()> func) :m_func(func) {}
    ~Defer() { m_func(); }

private:
    std::function<void()> m_func;
};
