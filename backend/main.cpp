#include "crow.h"

#ifdef DELETE
#undef DELETE
#endif

#include "database.h"
#include "patient.h"
#include "doctor.h"
#include "queue_manager.h"
#include "auth.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iostream>

namespace fs = std::filesystem;
namespace {
std::string env(const char* key,const std::string& fallback=""){const char* v=std::getenv(key);return v&&*v?v:fallback;}
std::string field(const crow::json::rvalue& body,const char* key,const std::string& fallback=""){try{if(body.has(key)&&body[key].t()==crow::json::type::String)return body[key].s();}catch(...){}return fallback;}
int intField(const crow::json::rvalue& body,const char* key,int fallback=0){try{if(body.has(key))return static_cast<int>(body[key].i());}catch(...){}return fallback;}
bool boolField(const crow::json::rvalue& body,const char* key,bool fallback=false){try{if(body.has(key))return body[key].b();}catch(...){}return fallback;}
crow::response json(int status,const std::string& body){crow::response r(status,body);r.set_header("Content-Type","application/json; charset=utf-8");r.set_header("Cache-Control","no-store");return r;}
crow::response error(int status,const std::string& message){return json(status,"{\"error\":"+jsonEscape(message)+"}");}
std::string bearer(const crow::request& req){
    auto h=req.get_header_value("Authorization");const std::string prefix="Bearer ";if(h.rfind(prefix,0)==0)return h.substr(prefix.size());
    const std::string cookies=req.get_header_value("Cookie"), key="mq_session=";auto pos=cookies.find(key);if(pos==std::string::npos)return "";pos+=key.size();auto end=cookies.find(';',pos);return cookies.substr(pos,end==std::string::npos?std::string::npos:end-pos);
}
bool requireRole(const crow::request& req,AuthService& auth,Session& s,const std::string& role=""){if(!auth.authenticate(bearer(req),s))return false;return role.empty()||s.role==role||s.role=="admin";}
crow::response staticFile(const std::string& relative,const std::string& type){fs::path base=fs::path(MEDIQUEUE_SOURCE_DIR)/"frontend";fs::path rel(relative);if(rel.string().find("..")!=std::string::npos)return error(400,"Invalid path");std::ifstream f(base/rel,std::ios::binary);if(!f)return error(404,"File not found");std::ostringstream data;data<<f.rdbuf();crow::response r(data.str());r.set_header("Content-Type",type);r.set_header("Cache-Control","no-cache");return r;}
}
int main(){
    try {
        const fs::path dataDir=env("MEDIQUEUE_DATA_DIR",(fs::current_path()/"database").string());fs::create_directories(dataDir);
        Database db((dataDir/"mediqueue.db").string());db.initialize((fs::path(MEDIQUEUE_SOURCE_DIR)/"database"/"schema.sql").string());
        AuthService auth(db);auth.bootstrap(env("MEDIQUEUE_ADMIN_PASSWORD"),env("MEDIQUEUE_DEMO_PASSWORD"));{std::ofstream marker(dataDir/".initialized",std::ios::trunc);if(marker)marker<<"MediQueue initialized\n";}
        PatientService patients(db);DoctorService doctors(db);QueueManager queues(db);
        crow::SimpleApp app;
        CROW_ROUTE(app,"/")([]{return staticFile("index.html","text/html; charset=utf-8");});
        CROW_ROUTE(app,"/css/<path>")([](const std::string& p){return staticFile("css/"+p,"text/css; charset=utf-8");});
        CROW_ROUTE(app,"/js/<path>")([](const std::string& p){return staticFile("js/"+p,"application/javascript; charset=utf-8");});
        CROW_ROUTE(app,"/api/health")([]{return json(200,"{\"status\":\"ok\",\"service\":\"MediQueue C++ API\",\"version\":\"1.0.0\"}");});
        CROW_ROUTE(app,"/api/auth/login").methods(crow::HTTPMethod::POST)([&](const crow::request& req){try{auto b=crow::json::load(req.body);if(!b)return error(400,"Invalid JSON body");auto data=crow::json::load(auth.login(field(b,"username"),field(b,"password")));const std::string token=data["token"].s();crow::response r=json(200,"{\"username\":"+jsonEscape(data["username"].s())+",\"role\":"+jsonEscape(data["role"].s())+",\"doctorId\":"+std::to_string(data["doctorId"].i())+"}");r.set_header("Set-Cookie","mq_session="+token+"; HttpOnly; SameSite=Strict; Path=/; Max-Age=28800");return r;}catch(const std::invalid_argument& e){return error(401,e.what());}catch(const std::exception& e){return error(500,e.what());}});
        CROW_ROUTE(app,"/api/auth/logout").methods(crow::HTTPMethod::POST)([&](const crow::request& req){auth.logout(bearer(req));auto r=json(200,"{\"ok\":true}");r.set_header("Set-Cookie","mq_session=; HttpOnly; SameSite=Strict; Path=/; Max-Age=0");return r;});
        CROW_ROUTE(app,"/api/auth/me")([&](const crow::request& req){Session s;if(!auth.authenticate(bearer(req),s))return error(401,"Please sign in");return json(200,"{\"userId\":"+std::to_string(s.userId)+",\"username\":"+jsonEscape(s.username)+",\"role\":"+jsonEscape(s.role)+",\"doctorId\":"+std::to_string(s.doctorId)+"}");});
        CROW_ROUTE(app,"/api/doctors")([&](const crow::request& req){Session s;bool admin=requireRole(req,auth,s,"admin");return json(200,doctors.listDoctors(!admin));});
        CROW_ROUTE(app,"/api/doctors").methods(crow::HTTPMethod::POST)([&](const crow::request& req){Session s;if(!requireRole(req,auth,s,"admin"))return error(403,"Administrator access required");try{auto b=crow::json::load(req.body);if(!b)return error(400,"Invalid JSON body");int id=doctors.createDoctor(field(b,"name"),field(b,"department"),field(b,"specialization"),field(b,"room"),field(b,"phone"),field(b,"username"),field(b,"password"));return json(201,"{\"id\":"+std::to_string(id)+"}");}catch(const std::exception& e){return error(400,e.what());}});
        CROW_ROUTE(app,"/api/doctors/<int>").methods(crow::HTTPMethod::PUT)([&](const crow::request& req,int id){Session s;if(!requireRole(req,auth,s,"admin"))return error(403,"Administrator access required");try{auto b=crow::json::load(req.body);if(!b)return error(400,"Invalid JSON body");bool ok=doctors.updateDoctor(id,field(b,"name"),field(b,"department"),field(b,"specialization"),field(b,"room"),field(b,"phone"),boolField(b,"active",true));return ok?json(200,"{\"ok\":true}"):error(404,"Doctor not found");}catch(const std::exception& e){return error(400,e.what());}});
        CROW_ROUTE(app,"/api/doctors/<int>").methods(crow::HTTPMethod::DELETE)([&](const crow::request& req,int id){Session s;if(!requireRole(req,auth,s,"admin"))return error(403,"Administrator access required");return doctors.deleteDoctor(id)?json(200,"{\"ok\":true}"):error(404,"Doctor not found");});
        CROW_ROUTE(app,"/api/patients/register").methods(crow::HTTPMethod::POST)([&](const crow::request& req){try{auto b=crow::json::load(req.body);if(!b)return error(400,"Invalid JSON body");PatientInput p{field(b,"name"),intField(b,"age"),field(b,"phone"),intField(b,"doctorId"),boolField(b,"emergency")};return json(201,patients.registerPatient(p));}catch(const std::invalid_argument& e){return error(400,e.what());}catch(const std::exception& e){return error(500,e.what());}});
        CROW_ROUTE(app,"/api/patients")([&](const crow::request& req){Session s;if(!requireRole(req,auth,s,"admin"))return error(403,"Administrator access required");return json(200,patients.listPatients(req.url_params.get("search")?req.url_params.get("search"):""));});
        CROW_ROUTE(app,"/api/patients/token/<string>/status")([&](const std::string& token){try{return json(200,queues.patientStatus(token));}catch(const std::exception& e){return error(404,e.what());}});
        CROW_ROUTE(app,"/api/dashboard/stats")([&](const crow::request& req){Session s;if(!requireRole(req,auth,s,"admin"))return error(403,"Administrator access required");return json(200,queues.dashboardStats());});
        CROW_ROUTE(app,"/api/queues")([&](const crow::request& req){Session s;if(!requireRole(req,auth,s,"admin"))return error(403,"Administrator access required");return json(200,queues.allQueues());});
        CROW_ROUTE(app,"/api/queues/<int>")([&](const crow::request& req,int doctorId){Session s;if(!requireRole(req,auth,s))return error(401,"Please sign in");if(s.role=="doctor"&&s.doctorId!=doctorId)return error(403,"You can only view your own queue");return json(200,queues.queueForDoctor(doctorId));});
        CROW_ROUTE(app,"/api/queues/<int>/call-next").methods(crow::HTTPMethod::POST)([&](const crow::request& req,int doctorId){Session s;if(!requireRole(req,auth,s))return error(401,"Please sign in");if(s.role!="admin"&&s.doctorId!=doctorId)return error(403,"Access denied");try{return json(200,queues.callNext(doctorId));}catch(const std::exception& e){return error(409,e.what());}});
        CROW_ROUTE(app,"/api/queues/<int>/complete/<int>").methods(crow::HTTPMethod::POST)([&](const crow::request& req,int doctorId,int entryId){Session s;if(!requireRole(req,auth,s))return error(401,"Please sign in");if(s.role!="admin"&&s.doctorId!=doctorId)return error(403,"Access denied");try{auto b=crow::json::load(req.body);std::string notes=b?field(b,"notes"):"";queues.complete(entryId,doctorId,notes);return json(200,"{\"ok\":true}");}catch(const std::exception& e){return error(409,e.what());}});
        CROW_ROUTE(app,"/api/queues/<int>/skip/<int>").methods(crow::HTTPMethod::POST)([&](const crow::request& req,int doctorId,int entryId){Session s;if(!requireRole(req,auth,s))return error(401,"Please sign in");if(s.role!="admin"&&s.doctorId!=doctorId)return error(403,"Access denied");return queues.skip(entryId,doctorId)?json(200,"{\"ok\":true}"):error(409,"Patient cannot be skipped from this state");});
        CROW_ROUTE(app,"/api/queues/<int>/recall/<int>").methods(crow::HTTPMethod::POST)([&](const crow::request& req,int doctorId,int entryId){Session s;if(!requireRole(req,auth,s))return error(401,"Please sign in");if(s.role!="admin"&&s.doctorId!=doctorId)return error(403,"Access denied");return queues.recall(entryId,doctorId)?json(200,"{\"ok\":true}"):error(409,"Patient cannot be recalled");});
        CROW_ROUTE(app,"/api/queues/<int>/priority/<int>").methods(crow::HTTPMethod::POST)([&](const crow::request& req,int doctorId,int entryId){Session s;if(!requireRole(req,auth,s))return error(401,"Please sign in");if(s.role!="admin"&&s.doctorId!=doctorId)return error(403,"Access denied");auto b=crow::json::load(req.body);if(!b||!b.has("emergency"))return error(400,"Emergency priority decision is required");return queues.setPriority(entryId,doctorId,boolField(b,"emergency"))?json(200,"{\"ok\":true}"):error(409,"Priority can only be changed for waiting or skipped patients");});
        CROW_ROUTE(app,"/api/history")([&](const crow::request& req){Session s;if(!requireRole(req,auth,s))return error(401,"Please sign in");return json(200,queues.history(s.role=="admin"?0:s.doctorId));});
        int port=18080;try{port=std::stoi(env("MEDIQUEUE_PORT","18080"));}catch(...){}
        std::cout<<"\n  MediQueue is running at http://127.0.0.1:"<<port<<"\n  Press Ctrl+C to stop.\n\n";
        app.bindaddr("127.0.0.1").port(static_cast<uint16_t>(port)).multithreaded().run();
    }catch(const std::exception& e){std::cerr<<"MediQueue startup failed: "<<e.what()<<"\n";return 1;}
    return 0;
}
