#include "auth.h"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <vector>

namespace {
std::string hex(const unsigned char* data,int size){std::ostringstream o;for(int i=0;i<size;++i)o<<std::hex<<std::setw(2)<<std::setfill('0')<<static_cast<int>(data[i]);return o.str();}
std::vector<unsigned char> unhex(const std::string& s){if(s.size()%2)throw std::invalid_argument("Bad hash encoding");std::vector<unsigned char> v;for(size_t i=0;i<s.size();i+=2)v.push_back(static_cast<unsigned char>(std::stoul(s.substr(i,2),nullptr,16)));return v;}
}
std::string AuthService::hashPassword(const std::string& password){if(password.size()<10)throw std::invalid_argument("Password must be at least 10 characters");unsigned char salt[16],key[32];if(RAND_bytes(salt,sizeof(salt))!=1)throw std::runtime_error("Secure random generator unavailable");if(PKCS5_PBKDF2_HMAC(password.c_str(),static_cast<int>(password.size()),salt,sizeof(salt),210000,EVP_sha256(),sizeof(key),key)!=1)throw std::runtime_error("Password hashing failed");return "pbkdf2_sha256$210000$"+hex(salt,sizeof(salt))+"$"+hex(key,sizeof(key));}
bool AuthService::verifyPassword(const std::string& password,const std::string& encoded){try{std::stringstream ss(encoded);std::string scheme,iterations,saltHex,keyHex;std::getline(ss,scheme,'$');std::getline(ss,iterations,'$');std::getline(ss,saltHex,'$');std::getline(ss,keyHex,'$');if(scheme!="pbkdf2_sha256")return false;int rounds=std::stoi(iterations);auto salt=unhex(saltHex),expected=unhex(keyHex);std::vector<unsigned char> actual(expected.size());if(PKCS5_PBKDF2_HMAC(password.c_str(),static_cast<int>(password.size()),salt.data(),static_cast<int>(salt.size()),rounds,EVP_sha256(),static_cast<int>(actual.size()),actual.data())!=1)return false;return actual.size()==expected.size()&&CRYPTO_memcmp(actual.data(),expected.data(),actual.size())==0;}catch(...){return false;}}
void AuthService::bootstrap(const std::string& adminPassword,const std::string& demoPassword){
    std::lock_guard<std::mutex> lock(db_.mutex());
    Statement count(db_.handle(),"SELECT COUNT(*) FROM Users WHERE role='admin'");count.step();const bool needsAdmin=count.integer(0)==0;
    Statement dc(db_.handle(),"SELECT COUNT(*) FROM Doctors");dc.step();const bool needsDoctors=dc.integer(0)==0;
    if(needsAdmin&&adminPassword.size()<10)throw std::runtime_error("First startup: set MEDIQUEUE_ADMIN_PASSWORD to a value of at least 10 characters.");
    if(needsDoctors&&demoPassword.size()<10)throw std::runtime_error("First startup: set MEDIQUEUE_DEMO_PASSWORD to a value of at least 10 characters.");
    if(needsAdmin){Statement a(db_.handle(),"INSERT INTO Users(username,password_hash,role) VALUES('admin',?,'admin')");a.bind(1,hashPassword(adminPassword));a.step();}
    if(needsDoctors){const char* names[]={"Dr. Ananya Rao","Dr. Vikram Shah","Dr. Meera Nair"};const char* depts[]={"General Medicine","Cardiology","Orthopedics"};const char* specs[]={"Internal Medicine","Heart & Vascular Care","Bone & Joint Care"};const char* rooms[]={"101","204","305"};const char* users[]={"ananya","vikram","meera"};
        for(int i=0;i<3;++i){Statement d(db_.handle(),"INSERT INTO Doctors(name,department,specialization,room,phone) VALUES(?,?,?,?,?)");d.bind(1,names[i]);d.bind(2,depts[i]);d.bind(3,specs[i]);d.bind(4,rooms[i]);d.bind(5,"+91 900000000"+std::to_string(i+1));d.step();int id=static_cast<int>(sqlite3_last_insert_rowid(db_.handle()));Statement u(db_.handle(),"INSERT INTO Users(username,password_hash,role,doctor_id) VALUES(?,?,'doctor',?)");u.bind(1,users[i]);u.bind(2,hashPassword(demoPassword));u.bind(3,id);u.step();}
    }
}

std::string AuthService::login(const std::string& username,const std::string& password){
    std::lock_guard<std::mutex> lock(db_.mutex());Statement s(db_.handle(),"SELECT id,username,password_hash,role,COALESCE(doctor_id,0) FROM Users WHERE username=? AND (role!='doctor' OR EXISTS(SELECT 1 FROM Doctors d WHERE d.id=Users.doctor_id AND d.active=1))");s.bind(1,username);if(!s.step()||!verifyPassword(password,s.text(2)))throw std::invalid_argument("Invalid username or password");
    unsigned char raw[32];if(RAND_bytes(raw,sizeof(raw))!=1)throw std::runtime_error("Secure random generator unavailable");std::string token=hex(raw,sizeof(raw));Session session;session.userId=s.integer(0);session.username=s.text(1);session.role=s.text(3);session.doctorId=s.integer(4);session.expires=std::chrono::steady_clock::now()+std::chrono::hours(8);
    {std::lock_guard<std::mutex> guard(sessionsMutex_);sessions_[token]=session;}
    return "{\"token\":"+jsonEscape(token)+",\"username\":"+jsonEscape(session.username)+",\"role\":"+jsonEscape(session.role)+",\"doctorId\":"+std::to_string(session.doctorId)+"}";
}
bool AuthService::authenticate(const std::string& token,Session& session){std::lock_guard<std::mutex> lock(sessionsMutex_);auto it=sessions_.find(token);if(it==sessions_.end())return false;if(it->second.expires<std::chrono::steady_clock::now()){sessions_.erase(it);return false;}session=it->second;return true;}
void AuthService::logout(const std::string& token){std::lock_guard<std::mutex> lock(sessionsMutex_);sessions_.erase(token);}
