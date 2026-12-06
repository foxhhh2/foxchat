#pragma once

#include <deque>
#include <thread>
#include <mutex>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <cstdint>
#include <cstddef>
#include <mysql-cppconn/jdbc/mysql_driver.h>
#include <mysql-cppconn/jdbc/mysql_connection.h>
#include <mysql-cppconn/jdbc/cppconn/prepared_statement.h>
#include <mysql-cppconn/jdbc/cppconn/resultset.h>
#include <mysql-cppconn/jdbc/cppconn/statement.h>
#include <mysql-cppconn/jdbc/cppconn/exception.h>
#include <json/json.h>
#include "const.h"
#include "data.h"
#include "ConnectionPoolBase.h"

// 类型化 SQL 参数：数字用 int64/double 绑定，避免全走字符串（字符串与数字比较会隐式转换、可能废索引）
struct SqlParam {
    enum class Type { Null, Int, Double, Bool, Str };
    Type type = Type::Null;
    int64_t i = 0;
    double d = 0.0;
    bool b = false;
    std::string s;

    SqlParam() = default;
    SqlParam(std::nullptr_t) : type(Type::Null) {}
    SqlParam(int v) : type(Type::Int), i(v) {}
    SqlParam(int64_t v) : type(Type::Int), i(v) {}
    SqlParam(double v) : type(Type::Double), d(v) {}
    SqlParam(bool v) : type(Type::Bool), b(v) {}
    SqlParam(const std::string& v) : type(Type::Str), s(v) {}
    SqlParam(const char* v) : type(Type::Str), s(v) {}
};

class SqlConnection {
public:
    SqlConnection(sql::Connection* conn) :m_conn(conn), m_last_time(std::chrono::steady_clock::now()) {}

    std::chrono::nanoseconds get_expire()const;
    void refresh();
    const std::unique_ptr<sql::Connection>& conn()const { return m_conn; }

    // 取（或创建）预编译语句：按 SQL 文本缓存，prepare 一次、反复 execute
    sql::PreparedStatement* get_prepared(const std::string& sql);

private:
    std::unique_ptr<sql::Connection> m_conn;
    std::chrono::steady_clock::time_point m_last_time;
    // 预编译语句缓存（每连接一份）。热点模板固定、数量有限，暂不做淘汰；
    // 若模板数量可能无界，可换成 LRU。
    std::unordered_map<std::string, std::unique_ptr<sql::PreparedStatement>> m_stmt_cache;
};

class MysqlPool :public ConnectionPoolBase<SqlConnection> {
public:
    MysqlPool(const std::string& host, uint16_t port, const std::string& user, const std::string& pwd, const std::string& schema, int min_size, int max_total, int64_t expire);

    conn_ptr_t get_connection()override;
    void release_connection(SqlConnection* conn)override;

protected:
    SqlConnection* create_connection()override;

private:
    std::string m_url;
    std::string m_user;
    std::string m_pwd;
    std::string m_schema;
    std::chrono::milliseconds m_expire;
};

class MysqlDao{
public:
    MysqlDao();
    ~MysqlDao();

    // ===== 增删改查 =====
    // where 用 ? 占位，值走类型化参数（where_values 顺序对应 ?）。
    // select 返回行数、写操作返回受影响行数，失败返回 -1。
    int select(Json::Value& result, const std::string_view& table, const std::vector<std::string_view>& fields,
        const std::string_view& where = {}, const std::vector<SqlParam>& where_values = {});
    int insert(const std::string_view& table, const std::vector<std::string_view>& fields, const std::vector<SqlParam>& values);
    // 多行批量插入：values 是扁平化的参数列表，每行 fields.size() 个
    int insert_batch(const std::string_view& table, const std::vector<std::string_view>& fields,
        const std::vector<SqlParam>& values, size_t row_count);
    // 插入或更新：主键/唯一键冲突时更新所有字段
    int upsert(const std::string_view& table, const std::vector<std::string_view>& fields, const std::vector<SqlParam>& values);
    int update(const std::string_view& table, const std::vector<std::string_view>& fields, const std::vector<SqlParam>& values,
        const std::string_view& where = {}, const std::vector<SqlParam>& where_values = {});
    int del(const std::string_view& table, const std::string_view& where = {}, const std::vector<SqlParam>& where_values = {});

    // 存储过程 / 存储函数（参数同样类型化）
    bool call_procedure(const std::string_view& proc_name, const std::vector<SqlParam>& params);
    // 调用带结果集返回的过程（过程末尾 SELECT），结果读进 result，返回行数
    int call_procedure_query(Json::Value& result, const std::string_view& proc_name, const std::vector<SqlParam>& params);
    // 调用带 OUT 参数的过程：OUT 用会话变量接收，执行后 SELECT 读回。
    // in_params 只含 IN 参数；out_vars 是 OUT 对应的会话变量名（如 "@result"），读回值写入 out_values（同序）
    bool call_procedure_out(const std::string_view& proc_name, const std::vector<SqlParam>& in_params,
        const std::vector<std::string_view>& out_vars, std::vector<std::string>& out_values);
    bool call_function(const std::string_view& func_name, const std::vector<SqlParam>& params, std::string& result);

private:
    // 把字段列表追加成 "a, b, c"（空则追加 "*"）
    static void append_fields(std::string& sql, const std::vector<std::string_view>& fields);
    // 生成 groups 组、每组 per_group 个占位： "(?,?),(?,?)..."
    static std::string join_placeholders(size_t groups, size_t per_group);
    // 按顺序绑定一组类型化参数
    static void bind_all(sql::PreparedStatement* stmt, int& idx, const std::vector<SqlParam>& params);
    // 把结果集全部读进 result（JSON 数组），返回行数
    static int read_result_set(Json::Value& result, sql::ResultSet* res);
    static void log_error(const sql::SQLException& e);

    std::unique_ptr<MysqlPool> m_pool;
};
