#include "routes/post_routes.hpp"
#include "analytics/analytics.hpp"
#include "http/response.hpp"
#include "http/session.hpp"

namespace routes {

namespace {

struct MetricQueries {
    std::string daily; // $1 post, $2 start date, $3 action (interactions only)
    std::string total; // $1 post, $2 action (interactions only)
    bool needsAction;
};

std::string dailySql(const std::string& table, const std::string& filter) {
    return "SELECT created_at::date::text, COUNT(*)::text FROM " + table +
           " WHERE post_id=$1 " + filter +
           "AND created_at::date >= $2::date "
           "GROUP BY created_at::date ORDER BY created_at::date";
}

MetricQueries queriesFor(const std::string& metric) {
    if (metric == "views") {
        return {
            "SELECT view_date::text, COUNT(*)::text FROM post_views "
            "WHERE post_id=$1 AND view_date >= $2::date "
            "GROUP BY view_date ORDER BY view_date",
            "SELECT COUNT(*)::text FROM post_views WHERE post_id=$1",
            false};
    }

    if (metric == "likes" || metric == "comments") {
        const std::string table = "post_" + metric;
        return {
            dailySql(table, ""),
            "SELECT COUNT(*)::text FROM " + table + " WHERE post_id=$1",
            false};
    }

    // share, repost and save share one table.
    return {
        dailySql("post_interactions", "AND action=$3 "),
        "SELECT COUNT(*)::text FROM post_interactions "
        "WHERE post_id=$1 AND action=$2",
        true};
}

// Creation date of the post, only if the caller owns it.
std::optional<std::string> ownedPostCreatedAt(const http::Session& session) {
    const auto owner = db::queryOne(session.db,
        "SELECT user_id::text FROM posts WHERE id=$1", {session.resourceId});

    if (!owner || *owner != session.userId) return std::nullopt;

    return db::queryOne(session.db,
        "SELECT created_at::date::text FROM posts WHERE id=$1",
        {session.resourceId});
}

void getAnalytics(const httplib::Request& req, httplib::Response& res) {
    const auto session = http::openSession(req, res, "Invalid post id");
    if (!session) return;

    const auto createdAt = ownedPostCreatedAt(*session);
    if (!createdAt) return http::sendError(res, 404, "Post not found");

    const std::string metric = req.get_param_value("metric");

    if (!analytics::isValidMetric(metric)) {
        return http::sendError(res, 400, "Invalid metric");
    }

    const std::string from = analytics::rangeStart(
        session->db, *createdAt, req.get_param_value("range"));
    const MetricQueries queries = queriesFor(metric);

    std::vector<std::string> dailyParams = {session->resourceId, from};
    std::vector<std::string> totalParams = {session->resourceId};

    if (queries.needsAction) {
        dailyParams.push_back(metric);
        totalParams.push_back(metric);
    }

    const db::Result rows =
        db::execute(session->db, queries.daily, dailyParams);

    if (PQresultStatus(rows.get()) != PGRES_TUPLES_OK) {
        return http::sendError(res, 503, "Could not read analytics");
    }

    const std::string total =
        db::queryOne(session->db, queries.total, totalParams).value_or("0");

    http::sendJson(res, analytics::toResponse(
        session->db, metric, from, total, analytics::toPoints(rows)));
}

// Records at most one view per user, post and day.
void recordView(const httplib::Request& req, httplib::Response& res) {
    const auto session = http::openSession(req, res, "Invalid post id");
    if (!session) return;

    if (!db::queryOne(session->db,
            "SELECT id::text FROM posts WHERE id=$1", {session->resourceId})) {
        return http::sendError(res, 404, "Post not found");
    }

    const db::Result result = db::execute(session->db,
        "INSERT INTO post_views(post_id,viewer_id,view_date) "
        "VALUES($1,$2,CURRENT_DATE) "
        "ON CONFLICT(post_id,viewer_id,view_date) DO NOTHING",
        {session->resourceId, session->userId});

    if (PQresultStatus(result.get()) != PGRES_COMMAND_OK) {
        return http::sendError(res, 503, "Could not record view");
    }

    const bool inserted = std::string(PQcmdTuples(result.get())) == "1";

    http::sendJson(res, inserted
        ? R"({"success":true,"recorded":true})"
        : R"({"success":true,"recorded":false})");
}

} // namespace

void registerPostRoutes(httplib::Server& server) {
    server.Get(R"(/api/posts/([0-9]+)/analytics)", getAnalytics);
    server.Post(R"(/api/posts/([0-9]+)/view)", recordView);
}

} // namespace routes
