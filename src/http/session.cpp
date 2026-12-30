#include "http/session.hpp"
#include "http/response.hpp"

namespace http {

namespace {

// Reads the token from the Authorization header, else the session cookie.
std::string sessionToken(const httplib::Request& req) {
    const std::string header = req.get_header_value("Authorization");
    if (header.rfind("Bearer ", 0) == 0) return header.substr(7);

    const std::string cookie = req.get_header_value("Cookie");
    const std::string key = "usanex_session=";

    size_t start = cookie.find(key);
    if (start == std::string::npos) return {};

    start += key.size();
    const size_t end = cookie.find(';', start);

    return cookie.substr(
        start, end == std::string::npos ? std::string::npos : end - start);
}

std::optional<std::string> authenticate(
    const db::Connection& connection,
    const httplib::Request& req
) {
    const std::string token = sessionToken(req);
    if (token.empty()) return std::nullopt;

    const auto userId = db::queryOne(connection,
        "SELECT user_id::text FROM user_sessions "
        "WHERE session_token=$1 AND is_active=TRUE AND expires_at>NOW() "
        "LIMIT 1",
        {token});
    if (!userId) return std::nullopt;

    try {
        if (std::stoll(*userId) > 0) return userId;
    } catch (const std::exception&) {
    }

    return std::nullopt;
}

} // namespace

std::optional<Session> openSession(
    const httplib::Request& req,
    httplib::Response& res,
    const std::string& invalidIdMessage
) {
    std::string resourceId;

    try {
        resourceId = std::to_string(std::stoll(req.matches[1]));
    } catch (const std::exception&) {
        sendError(res, 400, invalidIdMessage);
        return std::nullopt;
    }

    db::Connection connection = db::connect();

    if (!connection) {
        sendError(res, 503, "Analytics database unavailable");
        return std::nullopt;
    }

    const auto userId = authenticate(connection, req);

    if (!userId) {
        sendError(res, 401, "Login required");
        return std::nullopt;
    }

    return Session{std::move(connection), resourceId, *userId};
}

std::optional<Session> openUserSession(
    const httplib::Request& req,
    httplib::Response& res
) {
    db::Connection connection = db::connect();

    if (!connection) {
        sendError(res, 503, "Analytics database unavailable");
        return std::nullopt;
    }

    const auto userId = authenticate(connection, req);

    if (!userId) {
        sendError(res, 401, "Login required");
        return std::nullopt;
    }

    return Session{std::move(connection), "", *userId};
}

} // namespace http
