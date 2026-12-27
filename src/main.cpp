#include "httplib.h"
#include <libpq-fe.h>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <regex>
#include <algorithm>

static std::string jsonEscape(const std::string& s) {
    std::ostringstream o;
    for (unsigned char c : s) {
        switch (c) {
            case '"': o << "\\\""; break;
            case '\\': o << "\\\\"; break;
            case '\n': o << "\\n"; break;
            case '\r': o << "\\r"; break;
            case '\t': o << "\\t"; break;
            default: if (c < 0x20) { const char* h="0123456789abcdef"; o << "\\u00" << h[c>>4] << h[c&15]; } else o << c;
        }
    }
    return o.str();
}
static std::string bearer(const httplib::Request& req) {
    auto h=req.get_header_value("Authorization");
    if (h.rfind("Bearer ",0)==0) return h.substr(7);
    auto c=req.get_header_value("Cookie");
    const std::string key="usanex_session=";
    auto p=c.find(key);
    if(p==std::string::npos) return {};
    p+=key.size(); auto e=c.find(';',p);
    return c.substr(p,e==std::string::npos?std::string::npos:e-p);
}
static PGconn* connectDb() {
    const char* env=std::getenv("DATABASE_URL");
    if(!env || !*env) return nullptr;
    std::string url(env);
    const std::string old="postgresql+psycopg://";
    if(url.rfind(old,0)==0) url="postgresql://"+url.substr(old.size());
    PGconn* c=PQconnectdb(url.c_str());
    if(PQstatus(c)!=CONNECTION_OK){ PQfinish(c); return nullptr; }
    return c;
}
static bool queryOne(PGconn* c,const char* sql,const std::vector<std::string>& params,std::string& value) {
    std::vector<const char*> p; for(auto& x:params)p.push_back(x.c_str());
    PGresult* r=PQexecParams(c,sql,(int)p.size(),nullptr,p.data(),nullptr,nullptr,0);
    if(PQresultStatus(r)!=PGRES_TUPLES_OK || PQntuples(r)<1){PQclear(r);return false;}
    value=PQgetvalue(r,0,0); PQclear(r); return true;
}
static bool auth(PGconn* c,const httplib::Request& req,long long& uid) {
    auto token=bearer(req); if(token.empty()) return false;
    std::string id;
    if(!queryOne(c,"SELECT user_id::text FROM user_sessions WHERE session_token=$1 AND is_active=TRUE AND expires_at>NOW() LIMIT 1",{token},id)) return false;
    try {uid=std::stoll(id); return uid>0;} catch(...) {return false;}
}
static void cors(httplib::Response& res) {
    res.set_header("Access-Control-Allow-Origin","*");
    res.set_header("Access-Control-Allow-Headers","Authorization, Content-Type");
    res.set_header("Access-Control-Allow-Methods","GET, POST, OPTIONS");
}
static void fail(httplib::Response& res,int status,const std::string& message) {
    res.status=status; res.set_content("{\"detail\":\""+jsonEscape(message)+"\"}","application/json"); cors(res);
}
static bool ownerPost(PGconn* c,long long postId,long long uid,std::string& createdAt) {
    std::string owner;
    if(!queryOne(c,"SELECT user_id::text FROM posts WHERE id=$1",{std::to_string(postId)},owner)) return false;
    if(owner!=std::to_string(uid)) return false;
    return queryOne(c,"SELECT created_at::date::text FROM posts WHERE id=$1",{std::to_string(postId)},createdAt);
}
static std::string metricSql(const std::string& metric) {
    if(metric=="views") return "SELECT view_date::text, COUNT(*)::text FROM post_views WHERE post_id=$1 AND view_date >= $2::date GROUP BY view_date ORDER BY view_date";
    if(metric=="likes") return "SELECT created_at::date::text, COUNT(*)::text FROM post_likes WHERE post_id=$1 AND created_at::date >= $2::date GROUP BY created_at::date ORDER BY created_at::date";
    if(metric=="comments") return "SELECT created_at::date::text, COUNT(*)::text FROM post_comments WHERE post_id=$1 AND created_at::date >= $2::date GROUP BY created_at::date ORDER BY created_at::date";
    return "SELECT created_at::date::text, COUNT(*)::text FROM post_interactions WHERE post_id=$1 AND action=$3 AND created_at::date >= $2::date GROUP BY created_at::date ORDER BY created_at::date";
}
int main() {
    httplib::Server server;
    server.Options(R"(.*)",[](const httplib::Request&,httplib::Response& res){cors(res);res.status=204;});
    server.Get("/health",[](const httplib::Request&,httplib::Response& res){
        res.set_content(R"({"status":"ok","service":"utanexa-cpp-api"})","application/json");cors(res);
    });
    server.Get(R"(/api/posts/([0-9]+)/analytics)",[](const httplib::Request& req,httplib::Response& res){
        long long postId=0,uid=0;
        try{postId=std::stoll(req.matches[1]);}catch(...){fail(res,400,"Invalid post id");return;}
        PGconn* c=connectDb(); if(!c){fail(res,503,"Analytics database unavailable");return;}
        if(!auth(c,req,uid)){PQfinish(c);fail(res,401,"Login required");return;}
        std::string created;
        if(!ownerPost(c,postId,uid,created)){PQfinish(c);fail(res,404,"Post not found");return;}
        std::string metric=req.get_param_value("metric");
        if(metric!="views"&&metric!="likes"&&metric!="share"&&metric!="comments"&&metric!="repost"&&metric!="save"){PQfinish(c);fail(res,400,"Invalid metric");return;}
        std::string range=req.get_param_value("range");
        std::string from=created;
        int days=0;
        if(range=="7")days=7;else if(range=="30")days=30;else if(range=="90")days=90;
        if(days>0){
            std::string candidate;
            queryOne(c,"SELECT GREATEST($1::date, CURRENT_DATE - ($2::int - 1))::text",{created,std::to_string(days)},candidate);
            if(!candidate.empty())from=candidate;
        }
        std::string action=metric;
        if(metric=="share")action="share";
        std::string sql=metricSql(metric);
        std::vector<std::string> params={std::to_string(postId),from};
        if(metric=="share"||metric=="repost"||metric=="save")params.push_back(action);
        std::vector<const char*> pp;for(auto& x:params)pp.push_back(x.c_str());
        PGresult* r=PQexecParams(c,sql.c_str(),(int)pp.size(),nullptr,pp.data(),nullptr,nullptr,0);
        if(PQresultStatus(r)!=PGRES_TUPLES_OK){PQclear(r);PQfinish(c);fail(res,503,"Could not read analytics");return;}
        std::ostringstream points; long long total=0; bool first=true;
        for(int i=0;i<PQntuples(r);++i){
            std::string date=PQgetvalue(r,i,0), value=PQgetvalue(r,i,1);
            try{total+=std::stoll(value);}catch(...){}
            if(!first)points<<",";first=false;
            points<<"{\"date\":\""<<jsonEscape(date)<<"\",\"value\":"<<value<<"}";
        }
        PQclear(r);
        std::string count;
        if(metric=="views") queryOne(c,"SELECT COUNT(*)::text FROM post_views WHERE post_id=$1",{std::to_string(postId)},count);
        else if(metric=="likes") queryOne(c,"SELECT COUNT(*)::text FROM post_likes WHERE post_id=$1",{std::to_string(postId)},count);
        else if(metric=="comments") queryOne(c,"SELECT COUNT(*)::text FROM post_comments WHERE post_id=$1",{std::to_string(postId)},count);
        else queryOne(c,"SELECT COUNT(*)::text FROM post_interactions WHERE post_id=$1 AND action=$2",{std::to_string(postId),action},count);
        std::string today; queryOne(c,"SELECT CURRENT_DATE::text",{},today);
        PQfinish(c);
        std::ostringstream out;
        out<<"{\"success\":true,\"metric\":\""<<metric<<"\",\"range_start\":\""<<from<<"\",\"range_end\":\""<<today<<"\",\"summary\":{\""<<metric<<"\":"<<(count.empty()?"0":count)<<"},\"graph\":{\"points\":["<<points.str()<<"]}}";
        res.set_content(out.str(),"application/json");cors(res);
    });
    server.Get(R"(/api/reels/([0-9]+)/analytics)",[](const httplib::Request& req,httplib::Response& res){
        long long reelId=0,uid=0;
        try{reelId=std::stoll(req.matches[1]);}catch(...){fail(res,400,"Invalid reel id");return;}
        PGconn* c=connectDb(); if(!c){fail(res,503,"Analytics database unavailable");return;}
        if(!auth(c,req,uid)){PQfinish(c);fail(res,401,"Login required");return;}
        std::string owner;
        if(!queryOne(c,"SELECT user_id::text FROM reels WHERE id=$1",{std::to_string(reelId)},owner) || owner!=std::to_string(uid)){
            PQfinish(c);fail(res,404,"Reel not found");return;
        }
        std::string metric=req.get_param_value("metric");
        if(metric!="views"&&metric!="likes"&&metric!="comments"&&metric!="repost"&&metric!="save"&&metric!="share"){
            PQfinish(c);fail(res,400,"Invalid metric");return;
        }
        std::string created;queryOne(c,"SELECT created_at::date::text FROM reels WHERE id=$1",{std::to_string(reelId)},created);
        std::string range=req.get_param_value("range");int days=0;
        if(range=="7")days=7;else if(range=="30")days=30;else if(range=="90")days=90;
        std::string from=created;
        if(days>0){std::string candidate;queryOne(c,"SELECT GREATEST($1::date,CURRENT_DATE-($2::int-1))::text",{created,std::to_string(days)},candidate);if(!candidate.empty())from=candidate;}
        std::string event=metric=="views"?"view":metric=="likes"?"like":metric=="comments"?"comment":metric;
        std::string sql;
        std::vector<std::string> params;
        if(metric=="views") {
            sql="SELECT created_at::date::text,COUNT(*)::text FROM reel_interactions WHERE reel_id=$1 AND event_type IN ('watch','complete','replay','view') AND created_at::date >= $2::date GROUP BY created_at::date ORDER BY created_at::date";
            params={std::to_string(reelId),from};
        } else {
            sql="SELECT created_at::date::text,COUNT(*)::text FROM reel_interactions WHERE reel_id=$1 AND event_type=$2 AND created_at::date >= $3::date GROUP BY created_at::date ORDER BY created_at::date";
            params={std::to_string(reelId),event,from};
        }std::vector<const char*> pp;for(auto& x:params)pp.push_back(x.c_str());
        PGresult* r=PQexecParams(c,sql.c_str(),(int)pp.size(),nullptr,pp.data(),nullptr,nullptr,0);
        if(PQresultStatus(r)!=PGRES_TUPLES_OK){PQclear(r);PQfinish(c);fail(res,503,"Could not read Reel analytics");return;}
        std::ostringstream points;bool first=true;
        for(int i=0;i<PQntuples(r);++i){if(!first)points<<",";first=false;points<<"{\"date\":\""<<jsonEscape(PQgetvalue(r,i,0))<<"\",\"value\":"<<PQgetvalue(r,i,1)<<"}";}
        PQclear(r);
        std::string countSql;
        if(metric=="views")countSql="SELECT COALESCE(views_count,0)::text FROM reels WHERE id=$1";
        else if(metric=="likes")countSql="SELECT COUNT(*)::text FROM reel_likes WHERE reel_id=$1";
        else if(metric=="comments")countSql="SELECT COUNT(*)::text FROM reel_comments WHERE reel_id=$1 AND is_deleted=FALSE";
        else if(metric=="repost")countSql="SELECT COUNT(*)::text FROM reel_reposts WHERE reel_id=$1";
        else if(metric=="save")countSql="SELECT COALESCE(save_count,0)::text FROM reels WHERE id=$1";
        else countSql="SELECT COALESCE(share_count,0)::text FROM reels WHERE id=$1";
        std::string count="0",today;queryOne(c,countSql.c_str(),{std::to_string(reelId)},count);queryOne(c,"SELECT CURRENT_DATE::text",{},today);PQfinish(c);
        std::ostringstream out;out<<"{\"success\":true,\"metric\":\""<<metric<<"\",\"range_start\":\""<<jsonEscape(from)<<"\",\"range_end\":\""<<today<<"\",\"summary\":{\""<<metric<<"\":"<<(count.empty()?"0":count)<<"},\"graph\":{\"points\":["<<points.str()<<"]}}";
        res.set_content(out.str(),"application/json");cors(res);
    });
    server.Post(R"(/api/reels/([0-9]+)/view)",[](const httplib::Request& req,httplib::Response& res){
        long long reelId=0,uid=0;try{reelId=std::stoll(req.matches[1]);}catch(...){fail(res,400,"Invalid reel id");return;}
        PGconn* c=connectDb();if(!c){fail(res,503,"Analytics database unavailable");return;}
        if(!auth(c,req,uid)){PQfinish(c);fail(res,401,"Login required");return;}
        std::string owner;if(!queryOne(c,"SELECT user_id::text FROM reels WHERE id=$1",{std::to_string(reelId)},owner)){PQfinish(c);fail(res,404,"Reel not found");return;}
        std::string reel=std::to_string(reelId),user=std::to_string(uid);
        const char* p[]={user.c_str(),reel.c_str(),owner.c_str()};
        PGresult* r=PQexecParams(c,"INSERT INTO reel_interactions(user_id,reel_id,creator_id,event_type,created_at) VALUES($1,$2,$3,'view',NOW())",3,nullptr,p,nullptr,nullptr,0);
        if(PQresultStatus(r)!=PGRES_COMMAND_OK){PQclear(r);PQfinish(c);fail(res,503,"Could not record Reel view");return;}
        PQclear(r);PQfinish(c);res.set_content("{\"success\":true,\"recorded\":true}","application/json");cors(res);
    });
    server.Post(R"(/api/posts/([0-9]+)/view)",[](const httplib::Request& req,httplib::Response& res){
        long long postId=0,uid=0;
        try{postId=std::stoll(req.matches[1]);}catch(...){fail(res,400,"Invalid post id");return;}
        PGconn* c=connectDb();if(!c){fail(res,503,"Analytics database unavailable");return;}
        if(!auth(c,req,uid)){PQfinish(c);fail(res,401,"Login required");return;}
        std::string ignored;
        if(!queryOne(c,"SELECT id::text FROM posts WHERE id=$1",{std::to_string(postId)},ignored)){PQfinish(c);fail(res,404,"Post not found");return;}
        std::string postIdText=std::to_string(postId), userIdText=std::to_string(uid);
        const char* viewParams[]={postIdText.c_str(),userIdText.c_str()};
        PGresult* r=PQexecParams(c,"INSERT INTO post_views(post_id,viewer_id,view_date) VALUES($1,$2,CURRENT_DATE) ON CONFLICT(post_id,viewer_id,view_date) DO NOTHING",2,nullptr,viewParams,nullptr,nullptr,0);
        if(PQresultStatus(r)!=PGRES_COMMAND_OK){PQclear(r);PQfinish(c);fail(res,503,"Could not record view");return;}
        bool inserted=std::string(PQcmdTuples(r))=="1";PQclear(r);PQfinish(c);
        res.set_content(inserted?"{\"success\":true,\"recorded\":true}":"{\"success\":true,\"recorded\":false}","application/json");cors(res);
    });
    int port=10000;if(const char* p=std::getenv("PORT"))port=std::atoi(p);
    std::cout<<"UtaNexa C++ API running on port "<<port<<std::endl;
    server.listen("0.0.0.0",port);return 0;
}
