#include "http/response.hpp"

#include <sstream>

namespace http {

void addCorsHeaders(httplib::Response& res) {
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Headers", "Authorization, Content-Type");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
}

void sendJson(httplib::Response& res, const std::string& body) {
    res.set_content(body, "application/json");
    addCorsHeaders(res);
}

void sendError(httplib::Response& res, int status, const std::string& message) {
    res.status = status;
    sendJson(res, "{\"detail\":\"" + jsonEscape(message) + "\"}");
}

std::string jsonEscape(const std::string& value) {
    std::ostringstream out;

    for (const unsigned char c : value) {
        switch (c) {
            case '"':  out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20) {
                    const char* hex = "0123456789abcdef";
                    out << "\\u00" << hex[c >> 4] << hex[c & 15];
                } else {
                    out << c;
                }
        }
    }

    return out.str();
}

} // namespace http
