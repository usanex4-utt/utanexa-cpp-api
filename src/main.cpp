#include "httplib.h"
#include <cstdlib>
#include <iostream>

int main() {
    httplib::Server server;

    server.Get("/health", [](const httplib::Request& req,
                             httplib::Response& res) {
        res.set_content(
            R"({"status":"ok","service":"utanexa-cpp-api"})",
            "application/json"
        );
    });

    int port = 10000;
    if (const char* env_port = std::getenv("PORT")) {
        port = std::atoi(env_port);
    }

    std::cout << "UtaNexa C++ API running on port "
              << port << std::endl;

    server.listen("0.0.0.0", port);
    return 0;
}
