#include "analytics/analytics.hpp"
#include "http/response.hpp"

#include <sstream>

namespace analytics {

bool isValidMetric(const std::string& metric) {
    return metric == "views" || metric == "likes" || metric == "comments" ||
           metric == "share" || metric == "repost" || metric == "save";
}

std::string rangeStart(
    const db::Connection& connection,
    const std::string& createdAt,
    const std::string& range
) {
    if (range != "7" && range != "30" && range != "90") return createdAt;

    const std::string start = db::queryOne(connection,
        "SELECT GREATEST($1::date, CURRENT_DATE - ($2::int - 1))::text",
        {createdAt, range}).value_or("");

    return start.empty() ? createdAt : start;
}

std::string toPoints(const db::Result& rows) {
    std::ostringstream points;

    for (int i = 0; i < PQntuples(rows.get()); ++i) {
        if (i > 0) points << ",";

        points << "{\"date\":\""
               << http::jsonEscape(PQgetvalue(rows.get(), i, 0))
               << "\",\"value\":" << PQgetvalue(rows.get(), i, 1) << "}";
    }

    return points.str();
}

std::string toResponse(
    const db::Connection& connection,
    const std::string& metric,
    const std::string& from,
    const std::string& total,
    const std::string& points
) {
    const std::string today =
        db::queryOne(connection, "SELECT CURRENT_DATE::text").value_or("");

    return "{\"success\":true,\"metric\":\"" + metric +
           "\",\"range_start\":\"" + http::jsonEscape(from) +
           "\",\"range_end\":\"" + today +
           "\",\"summary\":{\"" + metric + "\":" +
           (total.empty() ? "0" : total) +
           "},\"graph\":{\"points\":[" + points + "]}}";
}

} // namespace analytics
