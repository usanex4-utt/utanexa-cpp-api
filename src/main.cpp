#include "http/response.hpp"
#include "routes/post_routes.hpp"
#include "routes/reel_routes.hpp"

#include <cstdlib>
#include <iostream>

namespace {

constexpr int kDefaultPort = 10000;

// Returns -1 when PORT is set but invalid.
int readPort() {
    const char* env = std::getenv("PORT");
    if (!env || !*env) return kDefaultPort;

    char* end = nullptr;
    const long port = std::strtol(env, &end, 10);

    if (*end != '\0' || port < 1 || port > 65535) return -1;

    return static_cast<int>(port);
}

} // namespace

int main() {
    const int port = readPort();

    if (port < 0) {
        std::cerr << "Invalid PORT environment variable" << std::endl;
        return 1;
    }

    httplib::Server server;

    server.Options(R"(.*)",
        [](const httplib::Request&, httplib::Response& res) {
            http::addCorsHeaders(res);
            res.status = 204;
        });

    server.Get("/health",
        [](const httplib::Request&, httplib::Response& res) {
            http::sendJson(
                res, R"({"status":"ok","service":"utanexa-cpp-api"})");
        });

    routes::registerPostRoutes(server);
    routes::registerReelRoutes(server);

    std::cout << "UtaNexa C++ API running on port " << port << std::endl;

    if (!server.listen("0.0.0.0", port)) {
        std::cerr << "Could not listen on port " << port << std::endl;
        return 1;
    }

    return 0;
}
