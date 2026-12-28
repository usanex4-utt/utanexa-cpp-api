#include "db/database.hpp"

#include <cstdlib>

namespace db {

Connection connect() {
    Connection connection(nullptr, &PQfinish);

    const char* env = std::getenv("DATABASE_URL");
    if (!env || !*env) return connection;

    std::string url(env);

    // Accept the SQLAlchemy-style URL shared with the FastAPI service.
    const std::string sqlAlchemyScheme = "postgresql+psycopg://";

    if (url.rfind(sqlAlchemyScheme, 0) == 0) {
        url = "postgresql://" + url.substr(sqlAlchemyScheme.size());
    }

    connection.reset(PQconnectdb(url.c_str()));

    if (PQstatus(connection.get()) != CONNECTION_OK) connection.reset();

    return connection;
}

Result execute(
    const Connection& connection,
    const std::string& sql,
    const std::vector<std::string>& params
) {
    std::vector<const char*> values;
    values.reserve(params.size());

    for (const auto& param : params) values.push_back(param.c_str());

    return Result(
        PQexecParams(
            connection.get(), sql.c_str(), static_cast<int>(values.size()),
            nullptr, values.data(), nullptr, nullptr, 0),
        &PQclear);
}

std::optional<std::string> queryOne(
    const Connection& connection,
    const std::string& sql,
    const std::vector<std::string>& params
) {
    const Result result = execute(connection, sql, params);

    if (PQresultStatus(result.get()) != PGRES_TUPLES_OK ||
        PQntuples(result.get()) < 1) {
        return std::nullopt;
    }

    return std::string(PQgetvalue(result.get(), 0, 0));
}

} // namespace db
