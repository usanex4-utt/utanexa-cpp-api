#pragma once

#include <httplib.h>

#include <optional>
#include <string>

namespace geo {

struct Place {
    std::string city;
    std::string state;
    std::string country;
};

// Viewer's public address as reported by the hosting proxy.
std::string clientIp(const httplib::Request& req);

// Approximate place for an address, from the local GeoIP database.
// Nothing for private/unknown addresses or when the database is missing.
std::optional<Place> lookup(const std::string& ip);

} // namespace geo
