#include "doctor.h"
#include "auth.h"
#include <stdexcept>
std::string DoctorService::listDoctors(bool activeOnly) {
    std::lock_guard<std::mutex> lock(db_.mutex());
    Statement s(db_.handle(),"SELECT d.id,d.name,d.department,d.specialization,d.room,d.phone,d.active,COALESCE(u.username,'') FROM Doctors d LEFT JOIN Users u ON u.doctor_id=d.id WHERE (?=0 OR d.active=1) ORDER BY d.name COLLATE NOCASE"); s.bind(1,activeOnly?1:0);
    std::string out="["; bool first=true; while(s.step()){if(!first)out+=",";first=false;out+="{\"id\":"+std::to_string(s.integer(0))+",\"name\":"+jsonEscape(s.text(1))+",\"department\":"+jsonEscape(s.text(2))+",\"specialization\":"+jsonEscape(s.text(3))+",\"room\":"+jsonEscape(s.text(4))+",\"phone\":"+jsonEscape(s.text(5))+",\"active\":"+(s.integer(6)?"true":"false")+",\"username\":"+jsonEscape(s.text(7))+"}";} return out+"]";
}
int DoctorService::createDoctor(const std::string& name,const std::string& department,const std::string& specialization,const std::string& room,const std::string& phone,const std::string& username,const std::string& password) {
    if(name.size()<2||name.size()>80||department.empty()||department.size()>80||username.size()<3||password.size()<10) throw std::invalid_argument("Check doctor details. Username must be 3+ characters and password 10+ characters.");
    std::lock_guard<std::mutex> lock(db_.mutex()); db_.execute("BEGIN IMMEDIATE");
    try { Statement d(db_.handle(),"INSERT INTO Doctors(name,department,specialization,room,phone) VALUES(?,?,?,?,?)"); d.bind(1,name);d.bind(2,department);d.bind(3,specialization);d.bind(4,room);d.bind(5,phone);d.step();int id=static_cast<int>(sqlite3_last_insert_rowid(db_.handle()));
        Statement u(db_.handle(),"INSERT INTO Users(username,password_hash,role,doctor_id) VALUES(?,?,'doctor',?)");u.bind(1,username);u.bind(2,AuthService::hashPassword(password));u.bind(3,id);u.step();db_.execute("COMMIT");return id;
    } catch(...) {db_.execute("ROLLBACK");throw;}
}
bool DoctorService::updateDoctor(int id,const std::string& name,const std::string& department,const std::string& specialization,const std::string& room,const std::string& phone,bool active) {
    if(id<=0||name.size()<2||department.empty()) throw std::invalid_argument("Invalid doctor details");
    std::lock_guard<std::mutex> lock(db_.mutex()); Statement s(db_.handle(),"UPDATE Doctors SET name=?,department=?,specialization=?,room=?,phone=?,active=? WHERE id=?");s.bind(1,name);s.bind(2,department);s.bind(3,specialization);s.bind(4,room);s.bind(5,phone);s.bind(6,active?1:0);s.bind(7,id);s.step();return sqlite3_changes(db_.handle())>0;
}
bool DoctorService::deleteDoctor(int id) {
    std::lock_guard<std::mutex> lock(db_.mutex()); Statement s(db_.handle(),"UPDATE Doctors SET active=0 WHERE id=?");s.bind(1,id);s.step();return sqlite3_changes(db_.handle())>0;
}
