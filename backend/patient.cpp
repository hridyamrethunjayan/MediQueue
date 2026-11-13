#include "patient.h"
#include "linked_list.h"
#include <algorithm>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {
std::string trim(const std::string& s) { auto a=s.find_first_not_of(" \t\r\n"), b=s.find_last_not_of(" \t\r\n"); return a==std::string::npos ? "" : s.substr(a,b-a+1); }
std::string dateStamp() { std::time_t now=std::time(nullptr); std::tm tm{};
#ifdef _WIN32
localtime_s(&tm,&now);
#else
localtime_r(&now,&tm);
#endif
std::ostringstream out; out<<std::put_time(&tm,"%Y%m%d"); return out.str(); }
}
std::string PatientService::registerPatient(const PatientInput& in) {
    const std::string name=trim(in.name), phone=trim(in.phone);
    if (name.size()<2 || name.size()>80) throw std::invalid_argument("Patient name must contain 2 to 80 characters");
    if (in.age<1 || in.age>120) throw std::invalid_argument("Age must be between 1 and 120");
    if (phone.size()<7 || phone.size()>20 || !std::all_of(phone.begin(),phone.end(),[](unsigned char c){return std::isdigit(c)||c=='+'||c=='-'||c==' '||c=='('||c==')';})) throw std::invalid_argument("Enter a valid phone number");
    if (in.doctorId<=0) throw std::invalid_argument("Select a valid doctor");
    std::lock_guard<std::mutex> lock(db_.mutex());
    db_.execute("BEGIN IMMEDIATE");
    try {
        Statement doctor(db_.handle(),"SELECT department FROM Doctors WHERE id=? AND active=1"); doctor.bind(1,in.doctorId);
        if (!doctor.step()) throw std::invalid_argument("Selected doctor is unavailable");
        const std::string department=doctor.text(0);
        Statement seq(db_.handle(),"SELECT COALESCE(MAX(sequence_no),0)+1 FROM QueueEntries WHERE doctor_id=? AND date(created_at,'localtime')=date('now','localtime')"); seq.bind(1,in.doctorId); seq.step(); int number=seq.integer(0);
        Statement patientSeq(db_.handle(),"SELECT COALESCE(MAX(id),0)+1 FROM Patients"); patientSeq.step(); int nextPatientId=patientSeq.integer(0);
        std::ostringstream publicId, token; publicId<<"PT-"<<dateStamp()<<"-"<<std::setw(6)<<std::setfill('0')<<nextPatientId;
        token<<"MQ"<<std::setw(2)<<std::setfill('0')<<in.doctorId<<"-"<<dateStamp()<<"-"<<std::setw(3)<<number;
        Statement p(db_.handle(),"INSERT INTO Patients(public_id,name,age,phone) VALUES(?,?,?,?)"); p.bind(1,publicId.str()); p.bind(2,name); p.bind(3,in.age); p.bind(4,phone); p.step(); int patientId=static_cast<int>(sqlite3_last_insert_rowid(db_.handle()));
        Statement a(db_.handle(),"INSERT INTO Appointments(patient_id,doctor_id,department) VALUES(?,?,?)"); a.bind(1,patientId); a.bind(2,in.doctorId); a.bind(3,department); a.step(); int appointmentId=static_cast<int>(sqlite3_last_insert_rowid(db_.handle()));
        Statement q(db_.handle(),"INSERT INTO QueueEntries(appointment_id,doctor_id,token,sequence_no,priority,emergency_requested) VALUES(?,?,?,?,0,?)"); q.bind(1,appointmentId); q.bind(2,in.doctorId); q.bind(3,token.str()); q.bind(4,number); q.bind(5,in.emergency?1:0); q.step();
        db_.execute("COMMIT");
        return "{\"patientId\":"+std::to_string(patientId)+",\"publicId\":"+jsonEscape(publicId.str())+",\"token\":"+jsonEscape(token.str())+",\"position\":"+std::to_string(number)+",\"status\":\"waiting\"}";
    } catch (...) { db_.execute("ROLLBACK"); throw; }
}
std::string PatientService::listPatients(const std::string& search) {
    struct Record { int id; std::string publicId,name,phone,doctor,token,status,createdAt; int age; };
    std::lock_guard<std::mutex> lock(db_.mutex());
    Statement s(db_.handle(),"SELECT p.id,p.public_id,p.name,p.age,p.phone,d.name,q.token,q.status,p.created_at FROM Patients p JOIN Appointments a ON a.patient_id=p.id JOIN Doctors d ON d.id=a.doctor_id JOIN QueueEntries q ON q.appointment_id=a.id WHERE (?='' OR p.name LIKE ? OR p.public_id LIKE ? OR q.token LIKE ?) ORDER BY p.id DESC LIMIT 500");
    s.bind(1,search); std::string like="%"+search+"%"; s.bind(2,like); s.bind(3,like); s.bind(4,like);
    SinglyLinkedList<Record> records;
    while(s.step()) records.append(Record{s.integer(0),s.text(1),s.text(2),s.text(4),s.text(5),s.text(6),s.text(7),s.text(8),s.integer(3)});
    std::string out="["; bool first=true;
    records.forEach([&](const Record& r){if(!first)out+=",";first=false;out+="{\"id\":"+std::to_string(r.id)+",\"publicId\":"+jsonEscape(r.publicId)+",\"name\":"+jsonEscape(r.name)+",\"age\":"+std::to_string(r.age)+",\"phone\":"+jsonEscape(r.phone)+",\"doctor\":"+jsonEscape(r.doctor)+",\"token\":"+jsonEscape(r.token)+",\"status\":"+jsonEscape(r.status)+",\"createdAt\":"+jsonEscape(r.createdAt)+"}";});
    return out+"]";
}

