
#include "routes/reel_routes.hpp"
#include "analytics/analytics.hpp"
#include "geo/geo.hpp"
#include "http/response.hpp"
#include "http/session.hpp"

#include <iostream>

namespace routes {

namespace {

std::optional<std::string> reelOwner(const http::Session& session) {
    return db::queryOne(session.db,
        "SELECT user_id::text FROM reels WHERE id=$1",
        {session.resourceId});
}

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

// Best-effort GeoIP tracking. It must not break normal view recording.
void recordPlayLocation(
    const httplib::Request& req,
    const http::Session& session
) {
    const auto place = geo::lookup(geo::clientIp(req));
    if (!place) return;

    const db::Result result = db::execute(session.db,
        "INSERT INTO reel_play_events "
        "(reel_id,viewer_id,city,state,country) "
        "SELECT $1::int,$2::int,LEFT($3,120),LEFT($4,120),LEFT($5,120) "
        "WHERE NOT EXISTS ("
        "SELECT 1 FROM reel_play_events "
        "WHERE reel_id=$1::int AND viewer_id=$2::int "
        "AND created_at > NOW() - INTERVAL '30 seconds'"
        ")",
        {
            session.resourceId,
            session.userId,
            place->city,
            place->state,
            place->country
        });

    if (PQresultStatus(result.get()) != PGRES_COMMAND_OK) {
        std::cerr << "Could not record play location: "
                  << PQresultErrorMessage(result.get())
                  << std::endl;
    }
}

// Returns live viewers (last 5 minutes) and top locations.
void sendLocations(
    httplib::Response& res,
    const db::Connection& connection,
    const std::string& filter,
    const std::string& id
) {
    const std::string sql =
        "WITH e AS ("
        "SELECT p.* FROM reel_play_events p "
        "JOIN reels r ON r.id=p.reel_id WHERE " + filter +
        "), "
        "live AS ("
        "SELECT city,state,country,"
        "COUNT(DISTINCT viewer_id) AS viewers "
        "FROM e "
        "WHERE created_at > NOW() - INTERVAL '5 minutes' "
        "GROUP BY city,state,country "
        "ORDER BY viewers DESC,country,state,city LIMIT 10"
        "), "
        "top AS ("
        "SELECT city,state,country,"
        "COUNT(*) AS plays,"
        "COUNT(DISTINCT viewer_id) AS viewers "
        "FROM e "
        "GROUP BY city,state,country "
        "ORDER BY plays DESC,country,state,city LIMIT 10"
        "), "
        "per AS ("
        "SELECT reel_id,city,state,country,COUNT(*) AS plays "
        "FROM e GROUP BY reel_id,city,state,country"
        "), "
        "per_reel AS ("
        "SELECT reel_id,SUM(plays) AS plays,"
        "(SELECT COUNT(DISTINCT x.viewer_id) FROM e x "
        "WHERE x.reel_id=per.reel_id "
        "AND x.created_at > NOW() - INTERVAL '5 minutes') AS live,"
        "json_agg(json_build_object('city',city,'state',state,"
        "'country',country,'plays',plays) "
        "ORDER BY plays DESC,country,state,city) AS places "
        "FROM per GROUP BY reel_id"
        ") "
        "SELECT json_build_object("
        "'success',true,"
        "'live_window_minutes',5,"
        "'live_total',("
        "SELECT COUNT(DISTINCT viewer_id) FROM e "
        "WHERE created_at > NOW() - INTERVAL '5 minutes'"
        "),"
        "'total_plays',(SELECT COUNT(*) FROM e),"
        "'live',COALESCE(("
        "SELECT json_agg(live ORDER BY viewers DESC,country,state,city) "
        "FROM live"
        "),'[]'::json),"
        "'top',COALESCE(("
        "SELECT json_agg(top ORDER BY plays DESC,country,state,city) "
        "FROM top"
        "),'[]'::json),"
        "'reels',COALESCE(("
        "SELECT json_agg(per_reel) FROM per_reel"
        "),'[]'::json)"
        ")::text";

    const auto body = db::queryOne(connection, sql, {id});

    if (!body) {
        return http::sendError(res, 503, "Could not read play locations");
    }

    http::sendJson(res, *body);
}

// GET /api/reels/{id}/locations
void getReelLocations(
    const httplib::Request& req,
    httplib::Response& res
) {
    const auto session = http::openSession(req, res, "Invalid reel id");
    if (!session) return;

    const auto owner = reelOwner(*session);
    if (!owner || *owner != session->userId) {
        return http::sendError(res, 404, "Reel not found");
    }

    sendLocations(
        res,
        session->db,
        "p.reel_id=$1",
        session->resourceId
    );
}

// GET /api/reels/locations
void getMyLocations(
    const httplib::Request& req,
    httplib::Response& res
) {
    const auto session = http::openUserSession(req, res);
    if (!session) return;

    sendLocations(
        res,
        session->db,
        "r.user_id=$1",
        session->userId
    );
}

void recordView(
    const httplib::Request& req,
    httplib::Response& res
) {
    const auto session = http::openSession(req, res, "Invalid reel id");
    if (!session) return;

    const auto owner = reelOwner(*session);
    if (!owner) {
        return http::sendError(res, 404, "Reel not found");
    }

    // Do not count the creator's own view.
    if (*owner == session->userId) {
        return http::sendJson(res, R"({"success":true,"recorded":false})");
    }

    // Preserve existing feed behavior.
    if (req.get_param_value("source") != "feed") {
        const db::Result result = db::execute(session->db,
            "INSERT INTO reel_interactions"
            "(user_id,reel_id,creator_id,event_type,created_at) "
            "VALUES($1,$2,$3,'view',NOW())",
            {session->userId, session->resourceId, *owner});

        if (PQresultStatus(result.get()) != PGRES_COMMAND_OK) {
            return http::sendError(res, 503, "Could not record Reel view");
        }
    }

    // Store the viewer's existing profile location once per Reel.
    const db::Result location = db::execute(session->db,
        "INSERT INTO reel_view_locations "
        "(reel_id,viewer_id,district,state,country,first_viewed_at) "
        "SELECT $1,id,NULLIF(BTRIM(district),''),NULLIF(BTRIM(state),''),"
        "COALESCE(NULLIF(BTRIM(country),''),'India'),NOW() "
        "FROM users WHERE id=$2 "
        "ON CONFLICT (reel_id,viewer_id) DO NOTHING",
        {session->resourceId, session->userId});

    if (PQresultStatus(location.get()) != PGRES_COMMAND_OK) {
        return http::sendError(res, 503, "Could not record viewer location");
    }

    // Store approximate GeoIP location as a separate play event.
    recordPlayLocation(req, *session);

    http::sendJson(res, R"({"success":true,"recorded":true})");
}

void recordProfileVisit(
    const httplib::Request& req,
    httplib::Response& res
) {
    const auto session = http::openSession(req, res, "Invalid reel id");
    if (!session) return;

    const auto owner = reelOwner(*session);
    if (!owner) {
        return http::sendError(res, 404, "Reel not found");
    }

    if (*owner == session->userId) {
        return http::sendJson(res, R"({"success":true,"recorded":false})");
    }

    const db::Result result = db::execute(session->db,
        "INSERT INTO reel_profile_visits "
        "(reel_id,viewer_id,creator_id,created_at) "
        "VALUES($1,$2,$3,NOW()) "
        "ON CONFLICT (reel_id,viewer_id) DO NOTHING",
        {session->resourceId, session->userId, *owner});

    if (PQresultStatus(result.get()) != PGRES_COMMAND_OK) {
        return http::sendError(res, 503, "Could not record profile visit");
    }

    http::sendJson(res, R"({"success":true,"recorded":true})");
}

void getAudienceAnalytics(
    const httplib::Request& req,
    httplib::Response& res
) {
    const auto session = http::openSession(req, res, "Invalid reel id");
    if (!session) return;

    const auto owner = reelOwner(*session);
    if (!owner || *owner != session->userId) {
        return http::sendError(res, 404, "Reel not found");
    }

    const std::string followers = db::queryOne(session->db,
        "SELECT COUNT(DISTINCT v.viewer_id)::text "
        "FROM reel_view_locations v JOIN user_follows f "
        "ON f.follower_id=v.viewer_id AND f.following_id=$2 "
        "AND f.created_at>=v.first_viewed_at WHERE v.reel_id=$1",
        {session->resourceId, *owner}).value_or("0");

    const std::string connections = db::queryOne(session->db,
        "SELECT COUNT(DISTINCT v.viewer_id)::text "
        "FROM reel_view_locations v JOIN user_connections c "
        "ON c.status='connected' AND c.created_at>=v.first_viewed_at "
        "AND ((c.user_one_id=$2 AND c.user_two_id=v.viewer_id) "
        "OR (c.user_two_id=$2 AND c.user_one_id=v.viewer_id)) "
        "WHERE v.reel_id=$1",
        {session->resourceId, *owner}).value_or("0");

    const std::string visits = db::queryOne(session->db,
        "SELECT COUNT(DISTINCT viewer_id)::text FROM reel_profile_visits "
        "WHERE reel_id=$1 AND creator_id=$2",
        {session->resourceId, *owner}).value_or("0");

    const db::Result rows = db::execute(session->db,
        "SELECT COALESCE(NULLIF(district,''),'Location unavailable'),"
        "COALESCE(NULLIF(state,''),'State unavailable'),"
        "COALESCE(NULLIF(country,''),'Country unavailable'),"
        "COUNT(DISTINCT viewer_id)::text "
        "FROM reel_view_locations WHERE reel_id=$1 "
        "GROUP BY district,state,country "
        "ORDER BY COUNT(DISTINCT viewer_id) DESC LIMIT 20",
        {session->resourceId});

    if (PQresultStatus(rows.get()) != PGRES_TUPLES_OK) {
        return http::sendError(res, 503, "Could not read viewer locations");
    }

    std::string locations = "[";
    for (int i = 0; i < PQntuples(rows.get()); ++i) {
        if (i) locations += ",";

        locations += "{\"district\":\"" +
            http::jsonEscape(PQgetvalue(rows.get(), i, 0)) +
            "\",\"state\":\"" +
            http::jsonEscape(PQgetvalue(rows.get(), i, 1)) +
            "\",\"country\":\"" +
            http::jsonEscape(PQgetvalue(rows.get(), i, 2)) +
            "\",\"viewers\":" +
            std::string(PQgetvalue(rows.get(), i, 3)) + "}";
    }
    locations += "]";

    const std::string body =
        "{\"success\":true,\"summary\":{\"followers_gained\":" +
        followers +
        ",\"connections_made\":" +
        connections +
        ",\"profile_visits\":" +
        visits +
        "},\"viewer_locations\":" +
        locations + "}";

    http::sendJson(res, body);
}

} // namespace

void registerReelRoutes(httplib::Server& server) {
    server.Get("/api/reels/locations", getMyLocations);

    server.Get(
        R"(/api/reels/([0-9]+)/locations)",
        getReelLocations
    );

    server.Get(
        R"(/api/reels/([0-9]+)/analytics)",
        getAnalytics
    );

    server.Post(
        R"(/api/reels/([0-9]+)/view)",
        recordView
    );

    server.Post(
        R"(/api/reels/([0-9]+)/profile-visit)",
        recordProfileVisit
    );

    server.Get(
        R"(/api/reels/([0-9]+)/audience)",
        getAudienceAnalytics
    );
}

} // namespace routes
