#include "MysqlDao.h"
#include "ConfigManager.h"
#include <json/json.h>

std::chrono::nanoseconds SqlConnection::get_expire()const {
    return std::chrono::steady_clock::now() - m_last_time;
}

void SqlConnection::refresh(){
    m_last_time = std::chrono::steady_clock::now();
}

sql::PreparedStatement* SqlConnection::get_prepared(const std::string& sql) {
    auto it = m_stmt_cache.find(sql);
    if (it != m_stmt_cache.end()) {
        return it->second.get();
    }
    std::unique_ptr<sql::PreparedStatement> stmt(m_conn->prepareStatement(sql));
    sql::PreparedStatement* raw = stmt.get();
    m_stmt_cache.emplace(sql, std::move(stmt));
    return raw;
}

MysqlDao::MysqlDao(){
    ConfigManager& conf = ConfigManager::GetInstance();
    const std::string& host = conf["Mysql"]["host"];
    const std::string& user = conf["Mysql"]["user"];
    const std::string& port = conf["Mysql"]["port"];
    const std::string& password = conf["Mysql"]["password"];
    const std::string& schema = conf["Mysql"]["schema"];

    m_pool.reset(new MysqlPool(host, std::stoi(port), user, password, schema, 5, 10, 1000 * 60));
}

MysqlDao::~MysqlDao(){
    m_pool->close();
}

void MysqlDao::log_error(const sql::SQLException& e) {
    std::cerr << "SQLException: " << e.what();
    std::cerr << " (MySQL error: " << e.getErrorCode();
    std::cerr << ", SQLState: " << e.getSQLState() << ")" << std::endl;
}

void MysqlDao::append_fields(std::string& sql, const std::vector<std::string_view>& fields) {
    if (fields.empty()) {
        sql.append("*");
        return;
    }
    for (size_t i = 0; i < fields.size(); ++i) {
        if (i) {
            sql.append(", ");
        }
        sql.append(fields[i]);
    }
}

std::string MysqlDao::join_placeholders(size_t groups, size_t per_group) {
    std::string out;
    out.reserve(groups * (per_group * 2 + 1));
    for (size_t g = 0; g < groups; ++g) {
        if (g) {
            out.append(",");
        }
        out.append("(");
        for (size_t c = 0; c < per_group; ++c) {
            if (c) {
                out.append(",");
            }
            out.append("?");
        }
        out.append(")");
    }
    return out;
}

void MysqlDao::bind_all(sql::PreparedStatement* stmt, int& idx, const std::vector<SqlParam>& params) {
    for (const auto& p : params) {
        switch (p.type) {
        case SqlParam::Type::Null:   stmt->setNull(idx++, sql::DataType::SQLNULL); break;
        case SqlParam::Type::Int:    stmt->setInt64(idx++, p.i); break;
        case SqlParam::Type::Double: stmt->setDouble(idx++, p.d); break;
        case SqlParam::Type::Bool:   stmt->setBoolean(idx++, p.b); break;
        case SqlParam::Type::Str:    stmt->setString(idx++, p.s); break;
        }
    }
}

// 把结果集全部读进 result（JSON 数组），返回行数
int MysqlDao::read_result_set(Json::Value& result, sql::ResultSet* res) {
    sql::ResultSetMetaData* meta = res->getMetaData();
    unsigned int col_count = meta->getColumnCount();

    // 列名/类型提到循环外，避免每行重复取元数据
    std::vector<std::string> col_names(col_count);
    std::vector<int> col_types(col_count);
    for (unsigned int c = 1; c <= col_count; ++c) {
        col_names[c - 1] = meta->getColumnName(c).asStdString();
        col_types[c - 1] = meta->getColumnType(c);
    }

    int rows = 0;
    while (res->next()) {
        Json::Value row;
        for (unsigned int c = 1; c <= col_count; ++c) {
            const std::string& col_name = col_names[c - 1];
            if (res->isNull(c)) {
                row[col_name] = Json::Value();
                continue;
            }
            switch (col_types[c - 1]) {
            case sql::DataType::TINYINT:
            case sql::DataType::SMALLINT:
            case sql::DataType::MEDIUMINT:
            case sql::DataType::INTEGER:
            case sql::DataType::BIGINT:
                row[col_name] = static_cast<Json::Int64>(res->getInt64(c));
                break;
            case sql::DataType::REAL:
            case sql::DataType::DOUBLE:
            case sql::DataType::DECIMAL:
            case sql::DataType::NUMERIC:
                row[col_name] = static_cast<double>(res->getDouble(c));
                break;
            case sql::DataType::BIT:
                row[col_name] = res->getBoolean(c);
                break;
            default:
                row[col_name] = res->getString(c).asStdString();
                break;
            }
        }
        result.append(std::move(row));
        ++rows;
    }
    return rows;
}

// select：返回行数，失败 -1。where 用 ? 占位，值走 where_values
int MysqlDao::select(Json::Value& result, const std::string_view& table,
    const std::vector<std::string_view>& fields, const std::string_view& where, const std::vector<SqlParam>& where_values) {
    auto conn = m_pool->get_connection();
    if (!conn) {
        return -1;
    }
    try {
        std::string sql;
        sql.reserve(32 + table.size() + where.size() + fields.size() * 8);
        sql.append("select ");
        append_fields(sql, fields);
        sql.append(" from ").append(table);
        if (!where.empty()) {
            sql.append(" where ").append(where);
        }

        sql::PreparedStatement* stmt = conn->get_prepared(sql);
        int idx = 1;
        bind_all(stmt, idx, where_values);
        std::unique_ptr<sql::ResultSet> res(stmt->executeQuery());
        return read_result_set(result, res.get());
    }
    catch (const sql::SQLException& e) {
        log_error(e);
        return -1;
    }
}

// insert：fields 是列名，values 是值（? 绑定）
int MysqlDao::insert(const std::string_view& table, const std::vector<std::string_view>& fields, const std::vector<SqlParam>& values) {
    auto conn = m_pool->get_connection();
    if (!conn) {
        return -1;
    }
    try {
        std::string sql;
        sql.reserve(32 + table.size() + fields.size() * 8 + values.size() * 2);
        sql.append("insert into ").append(table).append(" (");
        append_fields(sql, fields);
        sql.append(") values (");
        for (size_t i = 0; i < values.size(); ++i) {
            if (i) {
                sql.append(", ");
            }
            sql.append("?");
        }
        sql.append(")");

        sql::PreparedStatement* stmt = conn->get_prepared(sql);
        int idx = 1;
        bind_all(stmt, idx, values);
        return stmt->executeUpdate();
    }
    catch (const sql::SQLException& e) {
        log_error(e);
        return -1;
    }
}

int MysqlDao::insert_batch(const std::string_view& table, const std::vector<std::string_view>& fields, const std::vector<SqlParam>& values, size_t row_count) {
    auto conn = m_pool->get_connection();
    if (!conn || row_count == 0 || fields.empty()) {
        return -1;
    }
    try {
        std::string sql;
        sql.reserve(32 + table.size() + fields.size() * 8 + values.size() * 2);
        sql.append("insert into ").append(table).append(" (");
        append_fields(sql, fields);
        sql.append(") values ").append(join_placeholders(row_count, fields.size()));

        sql::PreparedStatement* stmt = conn->get_prepared(sql);
        int idx = 1;
        bind_all(stmt, idx, values);
        return stmt->executeUpdate();
    }
    catch (const sql::SQLException& e) {
        log_error(e);
        return -1;
    }
}

int MysqlDao::upsert(const std::string_view& table, const std::vector<std::string_view>& fields, const std::vector<SqlParam>& values) {
    auto conn = m_pool->get_connection();
    if (!conn || fields.empty()) {
        return -1;
    }
    try {
        std::string sql;
        sql.reserve(48 + table.size() + fields.size() * 16 + values.size() * 2);
        sql.append("insert into ").append(table).append(" (");
        append_fields(sql, fields);
        sql.append(") values (");
        for (size_t i = 0; i < values.size(); ++i) {
            if (i) {
                sql.append(", ");
            }
            sql.append("?");
        }
        // values(col) 自 8.0.20 起废弃但仍可用；为兼容老版本保留
        sql.append(") on duplicate key update ");
        for (size_t i = 0; i < fields.size(); ++i) {
            if (i) {
                sql.append(", ");
            }
            sql.append(fields[i]).append(" = values(").append(fields[i]).append(")");
        }

        sql::PreparedStatement* stmt = conn->get_prepared(sql);
        int idx = 1;
        bind_all(stmt, idx, values);
        return stmt->executeUpdate();
    }
    catch (const sql::SQLException& e) {
        log_error(e);
        return -1;
    }
}

int MysqlDao::update(const std::string_view& table, const std::vector<std::string_view>& fields,
    const std::vector<SqlParam>& values, const std::string_view& where, const std::vector<SqlParam>& where_values) {
    auto conn = m_pool->get_connection();
    if (!conn) {
        return -1;
    }
    try {
        std::string sql;
        sql.reserve(32 + table.size() + where.size() + fields.size() * 8);
        sql.append("update ").append(table).append(" set ");
        for (size_t i = 0; i < fields.size(); ++i) {
            if (i) {
                sql.append(", ");
            }
            sql.append(fields[i]).append(" = ?");
        }
        if (!where.empty()) {
            sql.append(" where ").append(where);
        }

        sql::PreparedStatement* stmt = conn->get_prepared(sql);
        int idx = 1;
        bind_all(stmt, idx, values);       // 先绑 SET 的值
        bind_all(stmt, idx, where_values); // 再绑 WHERE 的值
        return stmt->executeUpdate();
    }
    catch (const sql::SQLException& e) {
        log_error(e);
        return -1;
    }
}

int MysqlDao::del(const std::string_view& table, const std::string_view& where, const std::vector<SqlParam>& where_values) {
    auto conn = m_pool->get_connection();
    if (!conn) {
        return -1;
    }
    try {
        std::string sql;
        sql.reserve(24 + table.size() + where.size());
        sql.append("delete from ").append(table);
        if (!where.empty()) {
            sql.append(" where ").append(where);
        }

        sql::PreparedStatement* stmt = conn->get_prepared(sql);
        int idx = 1;
        bind_all(stmt, idx, where_values);
        return stmt->executeUpdate();
    }
    catch (const sql::SQLException& e) {
        log_error(e);
        return -1;
    }
}

bool MysqlDao::call_procedure(const std::string_view& proc_name, const std::vector<SqlParam>& params) {
    auto conn = m_pool->get_connection();
    if (!conn) {
        return false;
    }
    try {
        std::string sql;
        sql.reserve(16 + proc_name.size() + params.size() * 2);
        sql.append("call ").append(proc_name).append("(");
        for (size_t i = 0; i < params.size(); ++i) {
            if (i) {
                sql.append(", ");
            }
            sql.append("?");
        }
        sql.append(")");

        sql::PreparedStatement* stmt = conn->get_prepared(sql);
        int idx = 1;
        bind_all(stmt, idx, params);
        stmt->execute();
        return true;
    }
    catch (const sql::SQLException& e) {
        log_error(e);
        return false;
    }
}

bool MysqlDao::call_function(const std::string_view& func_name, const std::vector<SqlParam>& params, std::string& result) {
    auto conn = m_pool->get_connection();
    if (!conn) {
        return false;
    }
    try {
        std::string sql;
        sql.reserve(16 + func_name.size() + params.size() * 2);
        sql.append("select ").append(func_name).append("(");
        for (size_t i = 0; i < params.size(); ++i) {
            if (i) {
                sql.append(", ");
            }
            sql.append("?");
        }
        sql.append(")");

        sql::PreparedStatement* stmt = conn->get_prepared(sql);
        int idx = 1;
        bind_all(stmt, idx, params);
        std::unique_ptr<sql::ResultSet> res(stmt->executeQuery());
        if (res->next()) {
            result = res->getString(1).asStdString();
            return true;
        }
        return false;
    }
    catch (const sql::SQLException& e) {
        log_error(e);
        return false;
    }
}

// 调用带结果集返回的过程（过程末尾 SELECT），结果读进 result，返回行数，失败 -1
int MysqlDao::call_procedure_query(Json::Value& result, const std::string_view& proc_name, const std::vector<SqlParam>& params) {
    auto conn = m_pool->get_connection();
    if (!conn) {
        return -1;
    }
    try {
        std::string sql;
        sql.reserve(16 + proc_name.size() + params.size() * 2);
        sql.append("call ").append(proc_name).append("(");
        for (size_t i = 0; i < params.size(); ++i) {
            if (i) {
                sql.append(", ");
            }
            sql.append("?");
        }
        sql.append(")");

        sql::PreparedStatement* stmt = conn->get_prepared(sql);
        int idx = 1;
        bind_all(stmt, idx, params);
        std::unique_ptr<sql::ResultSet> res(stmt->executeQuery());
        int rows = read_result_set(result, res.get());
        // 排空可能残留的多余结果集，避免下次用连接时 commands out of sync
        while (stmt->getMoreResults()) {
            // 只消费不读取
        }
        return rows;
    }
    catch (const sql::SQLException& e) {
        log_error(e);
        return -1;
    }
}

// 调用带 OUT 参数的过程：OUT 用会话变量接收，执行后 SELECT 读回
bool MysqlDao::call_procedure_out(const std::string_view& proc_name, const std::vector<SqlParam>& in_params,
    const std::vector<std::string_view>& out_vars, std::vector<std::string>& out_values) {
    auto conn = m_pool->get_connection();
    if (!conn) {
        return false;
    }
    try {
        // 1. 拼 CALL：IN 用 ?，OUT 用会话变量 @xx
        std::string sql;
        sql.reserve(32 + proc_name.size() + in_params.size() * 2 + out_vars.size() * 8);
        sql.append("call ").append(proc_name).append("(");
        for (size_t i = 0; i < in_params.size(); ++i) {
            if (i) {
                sql.append(", ");
            }
            sql.append("?");
        }
        for (size_t i = 0; i < out_vars.size(); ++i) {
            if (!in_params.empty() || i > 0) {
                sql.append(", ");
            }
            sql.append(out_vars[i]);
        }
        sql.append(")");

        sql::PreparedStatement* stmt = conn->get_prepared(sql);
        int idx = 1;
        bind_all(stmt, idx, in_params);
        stmt->execute();
        while (stmt->getMoreResults()) {
            // 排空过程可能产生的多余结果集
        }

        // 2. SELECT @xx 读回 OUT 值
        out_values.clear();
        if (out_vars.empty()) {
            return true;
        }
        std::string sel;
        sel.reserve(16 + out_vars.size() * 8);
        sel.append("select ");
        for (size_t i = 0; i < out_vars.size(); ++i) {
            if (i) {
                sel.append(", ");
            }
            sel.append(out_vars[i]);
        }

        sql::PreparedStatement* stmt2 = conn->get_prepared(sel);
        std::unique_ptr<sql::ResultSet> res(stmt2->executeQuery());
        if (res->next()) {
            for (size_t i = 0; i < out_vars.size(); ++i) {
                unsigned int col = static_cast<unsigned int>(i) + 1;
                out_values.push_back(res->isNull(col) ? std::string() : res->getString(col).asStdString());
            }
        }
        return true;
    }
    catch (const sql::SQLException& e) {
        log_error(e);
        return false;
    }
}

MysqlPool::MysqlPool(const std::string& host, uint16_t port, const std::string& user, const std::string& pwd, const std::string& schema, int min_size, int max_total, int64_t expire) :
    ConnectionPoolBase(host, port, min_size, max_total), m_url(host + ':' + std::to_string(port)), m_user(user), m_pwd(pwd), m_schema(schema), m_expire(expire) {
    this->create();
}

MysqlPool::conn_ptr_t MysqlPool::get_connection() {
    std::unique_lock<std::mutex> uq_lock(this->m_mtx);
    if (this->m_connections.empty() && this->m_pool_size < this->m_max_total) {
        this->create();
    }
    while (!this->m_connections.empty() && (this->m_connections.front()->get_expire() >= m_expire || !this->m_connections.front()->conn())) {
        this->destroy(this->m_connections.front());
        this->m_connections.pop_front();
    }
    if (this->m_connections.empty()) {
        if (this->m_pool_size >= this->m_max_total) {
            this->m_cv.wait(uq_lock, [this]() {return !this->m_connections.empty() || this->m_stop;});
            if (this->m_stop) {
                return nullptr;
            }
        }
        else {
            this->create();
        }
    }
    conn_ptr_t ret = conn_ptr_t(this->m_connections.front(), m_deletor);
    this->m_connections.pop_front();
    return ret;
}

void MysqlPool::release_connection(SqlConnection* conn) {
    if (this->m_pool_size >= this->m_max_total || this->m_stop) {
        this->destroy(conn);
        return;
    }
    std::unique_lock<std::mutex> uq_lock(this->m_mtx);
    this->m_connections.emplace_back(conn);
    this->m_connections.back()->refresh();
    this->m_cv.notify_one();
}

SqlConnection* MysqlPool::create_connection() {
    sql::mysql::MySQL_Driver* driver = sql::mysql::get_mysql_driver_instance();
    sql::Connection* conn = driver->connect(m_url, m_user, m_pwd);
    conn->setSchema(m_schema);
    return new SqlConnection(conn);
}
