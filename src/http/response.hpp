#pragma once

#include <httplib.h>

#include <string>

namespace http {

void addCorsHeaders(httplib::Response& res);

void sendJson(httplib::Response& res, const std::string& body);

// Sends {"detail": message} with the given status.
void sendError(httplib::Response& res, int status, const std::string& message);

std::string jsonEscape(const std::string& value);

} // namespace http
