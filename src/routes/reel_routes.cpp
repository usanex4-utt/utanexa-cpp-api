#include "routes/reel_routes.hpp"
#include "analytics/analytics.hpp"
#include "http/response.hpp"
#include "http/session.hpp"

namespace routes {

namespace {

std::optional<std::string> reelOwner(const http::Session& session) {
    return db::queryOne(session.db,
        "SELECT user_id::text FROM reels WHERE id=$1", {session.resourceId});
}

// Value stored in reel_interactions.event_type for a metric.
std::string eventType(const std::string& metric) {
    if (metric == "likes") return "like";
    if (metric == "comments") return "comment";
    return metric;
}

db::Result dailyCounts(
    const http::Session& session,
    const std::string& metric,
    const std::string& from
) {
    if (metric == "views") {
        return db::execute(session.db,
            "SELECT created_at::date::text,COUNT(*)::text "
            "FROM reel_interactions WHERE reel_id=$1 "
            "AND event_type IN ('watch','complete','replay','view') "
            "AND created_at::date >= $2::date "
            "GROUP BY created_at::date ORDER BY created_at::date",
            {session.resourceId, from});
    }

    return db::execute(session.db,
        "SELECT created_at::date::text,COUNT(*)::text "
        "FROM reel_interactions WHERE reel_id=$1 AND event_type=$2 "
        "AND created_at::date >= $3::date "
        "GROUP BY created_at::date ORDER BY created_at::date",
        {session.resourceId, eventType(metric), from});
}

std::string totalSql(const std::string& metric) {
    if (metric == "views") {
        return "SELECT COALESCE(views_count,0)::text FROM reels WHERE id=$1";
    }
    if (metric == "likes") {
        return "SELECT COUNT(*)::text FROM reel_likes WHERE reel_id=$1";
    }
    if (metric == "comments") {
        return "SELECT COUNT(*)::text FROM reel_comments "
               "WHERE reel_id=$1 AND is_deleted=FALSE";
    }
    if (metric == "repost") {
        return "SELECT COUNT(*)::text FROM reel_reposts WHERE reel_id=$1";
    }
    if (metric == "save") {
        return "SELECT COALESCE(save_count,0)::text FROM reels WHERE id=$1";
    }
    return "SELECT COALESCE(share_count,0)::text FROM reels WHERE id=$1";
}

void getAnalytics(const httplib::Request& req, httplib::Response& res) {
    const auto session = http::openSession(req, res, "Invalid reel id");
    if (!session) return;

    const auto owner = reelOwner(*session);

    if (!owner || *owner != session->userId) {
        return http::sendError(res, 404, "Reel not found");
    }

    const std::string metric = req.get_param_value("metric");

    if (!analytics::isValidMetric(metric)) {
        return http::sendError(res, 400, "Invalid metric");
    }

    const std::string createdAt = db::queryOne(session->db,
        "SELECT created_at::date::text FROM reels WHERE id=$1",
        {session->resourceId}).value_or("");
    const std::string from = analytics::rangeStart(
        session->db, createdAt, req.get_param_value("range"));

    const db::Result rows = dailyCounts(*session, metric, from);

    if (PQresultStatus(rows.get()) != PGRES_TUPLES_OK) {
        return http::sendError(res, 503, "Could not read Reel analytics");
    }

    const std::string total = db::queryOne(
        session->db, totalSql(metric), {session->resourceId}).value_or("0");

    http::sendJson(res, analytics::toResponse(
        session->db, metric, from, total, analytics::toPoints(rows)));
}

void recordView(const httplib::Request& req, httplib::Response& res) {
    const auto session = http::openSession(req, res, "Invalid reel id");
    if (!session) return;

    const auto owner = reelOwner(*session);
    if (!owner) return http::sendError(res, 404, "Reel not found");

    const db::Result result = db::execute(session->db,
        "INSERT INTO reel_interactions"
        "(user_id,reel_id,creator_id,event_type,created_at) "
        "VALUES($1,$2,$3,'view',NOW())",
        {session->userId, session->resourceId, *owner});

    if (PQresultStatus(result.get()) != PGRES_COMMAND_OK) {
        return http::sendError(res, 503, "Could not record Reel view");
    }

    http::sendJson(res, R"({"success":true,"recorded":true})");
}

} // namespace

void registerReelRoutes(httplib::Server& server) {
    server.Get(R"(/api/reels/([0-9]+)/analytics)", getAnalytics);
    server.Post(R"(/api/reels/([0-9]+)/view)", recordView);
}

} // namespace routes
