#include "geo/geo.hpp"

#include <maxminddb.h>

#include <cstdlib>
#include <iostream>

namespace geo {

namespace {

struct Database {
    MMDB_s mmdb{};
    bool open = false;

    Database() {
        const char* env = std::getenv("GEOIP_DB_PATH");
        const std::string path = env && *env ? env : "geoip.mmdb";
        open = MMDB_open(path.c_str(), MMDB_MODE_MMAP, &mmdb) == MMDB_SUCCESS;
        if (!open) std::cerr << "GeoIP database not loaded: " << path << std::endl;
    }

    ~Database() {
        if (open) MMDB_close(&mmdb);
    }
};

std::string trim(const std::string& value) {
    const size_t start = value.find_first_not_of(" \t");
    if (start == std::string::npos) return {};
    return value.substr(start, value.find_last_not_of(" \t") - start + 1);
}

std::string text(MMDB_entry_s& entry, const char* const* path) {
    MMDB_entry_data_s data;
    if (MMDB_aget_value(&entry, &data, path) != MMDB_SUCCESS || !data.has_data ||
        data.type != MMDB_DATA_TYPE_UTF8_STRING) {
        return {};
    }
    return std::string(data.utf8_string, data.data_size);
}

} // namespace

std::string clientIp(const httplib::Request& req) {
    // Set by Cloudflare, which sits in front of Render.
    const std::string edge = trim(req.get_header_value("CF-Connecting-IP"));
    if (!edge.empty()) return edge;

    const std::string forwarded = req.get_header_value("X-Forwarded-For");
    const std::string first = trim(forwarded.substr(0, forwarded.find(',')));

    return first.empty() ? req.remote_addr : first;
}

std::optional<Place> lookup(const std::string& ip) {
    static Database database;
    if (!database.open || ip.empty()) return std::nullopt;

    // inet_pton-style parsing only: never resolve a header value through DNS.
    if (ip.find_first_not_of("0123456789abcdefABCDEF.:") != std::string::npos) {
        return std::nullopt;
    }

    int parseError = 0;
    int databaseError = 0;
    MMDB_lookup_result_s result = MMDB_lookup_string(
        &database.mmdb, ip.c_str(), &parseError, &databaseError);

    if (parseError != 0 || databaseError != MMDB_SUCCESS || !result.found_entry) {
        return std::nullopt;
    }

    const char* const city[] = {"city", "names", "en", nullptr};
    const char* const state[] = {"subdivisions", "0", "names", "en", nullptr};
    const char* const country[] = {"country", "names", "en", nullptr};

    Place place{
        text(result.entry, city),
        text(result.entry, state),
        text(result.entry, country)};

    if (place.country.empty()) return std::nullopt;

    return place;
}

} // namespace geo
