#pragma once

#include <libpq-fe.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace db {

using Connection = std::unique_ptr<PGconn, decltype(&PQfinish)>;
using Result = std::unique_ptr<PGresult, decltype(&PQclear)>;

// Connects using DATABASE_URL. Returns an empty handle on failure.
Connection connect();

// Runs a parameterised query. Check the status of the result before use.
Result execute(
    const Connection& connection,
    const std::string& sql,
    const std::vector<std::string>& params = {}
);

// First column of the first row, or nothing if there is no row.
std::optional<std::string> queryOne(
    const Connection& connection,
    const std::string& sql,
    const std::vector<std::string>& params = {}
);

} // namespace db
