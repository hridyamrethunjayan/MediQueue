#include "queue_manager.h"
#include <stdexcept>
std::string QueueManager::queueForDoctor(int doctorId) {
    std::lock_guard<std::mutex> lock(db_.mutex());
    Statement s(db_.handle(),"SELECT q.id,q.token,q.status,q.sequence_no,q.priority,q.emergency_requested,p.name,p.age,p.phone,d.name FROM QueueEntries q JOIN Appointments a ON a.id=q.appointment_id JOIN Patients p ON p.id=a.patient_id JOIN Doctors d ON d.id=q.doctor_id WHERE q.doctor_id=? AND q.status IN ('waiting','serving','skipped') ORDER BY CASE q.status WHEN 'serving' THEN 0 WHEN 'waiting' THEN 1 ELSE 2 END,q.priority DESC,q.sequence_no ASC");s.bind(1,doctorId);
    std::string out="[";bool first=true;while(s.step()){if(!first)out+=",";first=false;out+="{\"id\":"+std::to_string(s.integer(0))+",\"token\":"+jsonEscape(s.text(1))+",\"status\":"+jsonEscape(s.text(2))+",\"sequence\":"+std::to_string(s.integer(3))+",\"priority\":"+std::to_string(s.integer(4))+",\"emergencyRequested\":"+(s.integer(5)?"true":"false")+",\"patient\":"+jsonEscape(s.text(6))+",\"age\":"+std::to_string(s.integer(7))+",\"phone\":"+jsonEscape(s.text(8))+",\"doctor\":"+jsonEscape(s.text(9))+"}";}return out+"]";
}
std::string QueueManager::allQueues() {
    std::lock_guard<std::mutex> lock(db_.mutex());
    Statement s(db_.handle(),"SELECT d.id,d.name,d.department,COALESCE(SUM(CASE WHEN q.status='waiting' THEN 1 ELSE 0 END),0),COALESCE(SUM(CASE WHEN q.status='serving' THEN 1 ELSE 0 END),0),COALESCE(SUM(CASE WHEN q.status='completed' THEN 1 ELSE 0 END),0),COALESCE(MAX(CASE WHEN q.status='serving' THEN q.token END),'') FROM Doctors d LEFT JOIN QueueEntries q ON q.doctor_id=d.id AND date(q.created_at,'localtime')=date('now','localtime') GROUP BY d.id ORDER BY d.name");
    std::string out="[";bool first=true;while(s.step()){if(!first)out+=",";first=false;out+="{\"doctorId\":"+std::to_string(s.integer(0))+",\"doctor\":"+jsonEscape(s.text(1))+",\"department\":"+jsonEscape(s.text(2))+",\"waiting\":"+std::to_string(s.integer(3))+",\"serving\":"+std::to_string(s.integer(4))+",\"completed\":"+std::to_string(s.integer(5))+",\"currentToken\":"+jsonEscape(s.text(6))+"}";}return out+"]";
}
std::string QueueManager::callNext(int doctorId) {
    std::lock_guard<std::mutex> lock(db_.mutex());db_.execute("BEGIN IMMEDIATE");
    try { Statement active(db_.handle(),"SELECT id FROM QueueEntries WHERE doctor_id=? AND status='serving'");active.bind(1,doctorId);if(active.step())throw std::invalid_argument("Complete the currently serving patient first");
        Statement next(db_.handle(),"SELECT id,token FROM QueueEntries WHERE doctor_id=? AND status='waiting' ORDER BY priority DESC,sequence_no ASC LIMIT 1");next.bind(1,doctorId);if(!next.step())throw std::invalid_argument("No waiting patients in this queue");int id=next.integer(0);std::string token=next.text(1);
        Statement update(db_.handle(),"UPDATE QueueEntries SET status='serving',called_at=datetime('now') WHERE id=? AND status='waiting'");update.bind(1,id);update.step();db_.execute("COMMIT");return "{\"id\":"+std::to_string(id)+",\"token\":"+jsonEscape(token)+",\"status\":\"serving\"}";
    }catch(...){db_.execute("ROLLBACK");throw;}
}
bool QueueManager::complete(int id,int doctorId,const std::string& notes) {
    std::lock_guard<std::mutex> lock(db_.mutex());db_.execute("BEGIN IMMEDIATE");try{
        Statement q(db_.handle(),"SELECT a.patient_id,q.called_at FROM QueueEntries q JOIN Appointments a ON a.id=q.appointment_id WHERE q.id=? AND q.doctor_id=? AND q.status='serving'");q.bind(1,id);q.bind(2,doctorId);if(!q.step())throw std::invalid_argument("Only the currently serving patient can be completed");int patientId=q.integer(0);std::string started=q.text(1);
        Statement c(db_.handle(),"INSERT INTO Consultations(queue_entry_id,doctor_id,patient_id,notes,started_at) VALUES(?,?,?,?,?)");c.bind(1,id);c.bind(2,doctorId);c.bind(3,patientId);c.bind(4,notes.substr(0,2000));c.bind(5,started);c.step();
        Statement u(db_.handle(),"UPDATE QueueEntries SET status='completed',completed_at=datetime('now') WHERE id=?");u.bind(1,id);u.step();db_.execute("COMMIT");return true;
    }catch(...){db_.execute("ROLLBACK");throw;}
}
bool QueueManager::skip(int id,int doctorId) {
    std::lock_guard<std::mutex> lock(db_.mutex());Statement s(db_.handle(),"UPDATE QueueEntries SET status='skipped' WHERE id=? AND doctor_id=? AND status IN ('waiting','serving')");s.bind(1,id);s.bind(2,doctorId);s.step();return sqlite3_changes(db_.handle())>0;
}
bool QueueManager::recall(int id,int doctorId) {
    std::lock_guard<std::mutex> lock(db_.mutex());Statement s(db_.handle(),"UPDATE QueueEntries SET status='waiting' WHERE id=? AND doctor_id=? AND status='skipped'");s.bind(1,id);s.bind(2,doctorId);s.step();return sqlite3_changes(db_.handle())>0;
}
bool QueueManager::setPriority(int id,int doctorId,bool emergency) {
    std::lock_guard<std::mutex> lock(db_.mutex());Statement s(db_.handle(),"UPDATE QueueEntries SET priority=? WHERE id=? AND doctor_id=? AND status IN ('waiting','skipped')");s.bind(1,emergency?1:0);s.bind(2,id);s.bind(3,doctorId);s.step();return sqlite3_changes(db_.handle())>0;
}
std::string QueueManager::history(int doctorId) {
    std::lock_guard<std::mutex> lock(db_.mutex());Statement s(db_.handle(),"SELECT c.id,q.token,p.name,d.name,c.notes,c.outcome,c.started_at,c.ended_at FROM Consultations c JOIN QueueEntries q ON q.id=c.queue_entry_id JOIN Patients p ON p.id=c.patient_id JOIN Doctors d ON d.id=c.doctor_id WHERE (?=0 OR c.doctor_id=?) ORDER BY c.id DESC LIMIT 500");s.bind(1,doctorId);s.bind(2,doctorId);
    std::string out="[";bool first=true;while(s.step()){if(!first)out+=",";first=false;out+="{\"id\":"+std::to_string(s.integer(0))+",\"token\":"+jsonEscape(s.text(1))+",\"patient\":"+jsonEscape(s.text(2))+",\"doctor\":"+jsonEscape(s.text(3))+",\"notes\":"+jsonEscape(s.text(4))+",\"outcome\":"+jsonEscape(s.text(5))+",\"startedAt\":"+jsonEscape(s.text(6))+",\"endedAt\":"+jsonEscape(s.text(7))+"}";}return out+"]";
}
std::string QueueManager::patientStatus(const std::string& token) {
    std::lock_guard<std::mutex> lock(db_.mutex());Statement s(db_.handle(),"SELECT q.id,q.token,q.status,q.sequence_no,d.name,COALESCE((SELECT q2.token FROM QueueEntries q2 WHERE q2.doctor_id=q.doctor_id AND q2.status='serving' ORDER BY q2.called_at LIMIT 1),''),COALESCE((SELECT COUNT(*) FROM QueueEntries q3 WHERE q3.doctor_id=q.doctor_id AND q3.status='waiting' AND (q3.priority>q.priority OR (q3.priority=q.priority AND q3.sequence_no<q.sequence_no))),0)+CASE WHEN q.status='waiting' AND EXISTS(SELECT 1 FROM QueueEntries q4 WHERE q4.doctor_id=q.doctor_id AND q4.status='serving') THEN 1 ELSE 0 END FROM QueueEntries q JOIN Doctors d ON d.id=q.doctor_id WHERE q.token=?");s.bind(1,token);if(!s.step())throw std::invalid_argument("Token not found");return "{\"id\":"+std::to_string(s.integer(0))+",\"token\":"+jsonEscape(s.text(1))+",\"status\":"+jsonEscape(s.text(2))+",\"sequence\":"+std::to_string(s.integer(3))+",\"doctor\":"+jsonEscape(s.text(4))+",\"currentlyServing\":"+jsonEscape(s.text(5))+",\"ahead\":"+std::to_string(s.integer(6))+"}";
}
std::string QueueManager::dashboardStats() {
    std::lock_guard<std::mutex> lock(db_.mutex());Statement s(db_.handle(),"SELECT (SELECT COUNT(*) FROM Patients),(SELECT COUNT(*) FROM QueueEntries WHERE status='waiting'),(SELECT COUNT(*) FROM QueueEntries WHERE status='serving'),(SELECT COUNT(*) FROM Consultations),(SELECT COUNT(*) FROM Doctors WHERE active=1)");s.step();return "{\"totalPatients\":"+std::to_string(s.integer(0))+",\"waiting\":"+std::to_string(s.integer(1))+",\"serving\":"+std::to_string(s.integer(2))+",\"completed\":"+std::to_string(s.integer(3))+",\"doctors\":"+std::to_string(s.integer(4))+"}";
}
