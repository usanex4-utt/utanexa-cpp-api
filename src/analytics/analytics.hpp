#pragma once

#include "db/database.hpp"

#include <string>

namespace analytics {

// views, likes, comments, share, repost or save.
bool isValidMetric(const std::string& metric);

// Start date for range "7", "30" or "90", never before createdAt.
// Any other range starts at createdAt.
std::string rangeStart(
    const db::Connection& connection,
    const std::string& createdAt,
    const std::string& range
);

// Converts (date, count) rows into the items of the graph points array.
std::string toPoints(const db::Result& rows);

// Builds the analytics response; range_end is today's database date.
std::string toResponse(
    const db::Connection& connection,
    const std::string& metric,
    const std::string& from,
    const std::string& total,
    const std::string& points
);

} // namespace analytics
