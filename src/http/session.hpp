#pragma once

#include "db/database.hpp"

#include <httplib.h>

#include <optional>
#include <string>

namespace http {

struct Session {
    db::Connection db;
    std::string resourceId; // id taken from the URL
    std::string userId;     // authenticated user
};

// Parses the URL id, connects to the database and authenticates the caller.
// On failure the error response is already written and nothing is returned.
std::optional<Session> openSession(
    const httplib::Request& req,
    httplib::Response& res,
    const std::string& invalidIdMessage
);

// Same checks for routes that have no resource id in the path.
std::optional<Session> openUserSession(
    const httplib::Request& req,
    httplib::Response& res
);

} // namespace http
