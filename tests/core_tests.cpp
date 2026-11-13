#include "database.h"
#include "patient.h"
#include "queue_manager.h"
#include "doctor.h"
#include "auth.h"
#include "linked_list.h"
#include <cassert>
#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(){
    SinglyLinkedList<int> list;list.append(4);list.append(9);int listSum=0;list.forEach([&](int n){listSum+=n;});assert(list.size()==2&&listSum==13);
    const auto dbPath=std::filesystem::current_path()/"mediqueue_test.db";
    std::filesystem::remove(dbPath);
    try {
        {
            Database db(dbPath.string());db.initialize((std::filesystem::path(MEDIQUEUE_SOURCE_DIR)/"database"/"schema.sql").string());
            AuthService auth(db);auth.bootstrap("AdminTest!2026","DoctorTest!2026");
            assert(AuthService::verifyPassword("AdminTest!2026",AuthService::hashPassword("AdminTest!2026")));
            assert(auth.login("admin","AdminTest!2026").find("admin")!=std::string::npos);
            assert(auth.login("ananya","DoctorTest!2026").find("doctor")!=std::string::npos);
            DoctorService doctors(db);int newDoctor=doctors.createDoctor("Dr. Test Person","Dermatology","Skin Care","410","9876543219","testdoctor","DoctorCreate!2026");
            assert(newDoctor>0&&auth.login("testdoctor","DoctorCreate!2026").find("doctor")!=std::string::npos);
            assert(doctors.deleteDoctor(newDoctor));bool inactiveLogin=false;try{auth.login("testdoctor","DoctorCreate!2026");}catch(const std::invalid_argument&){inactiveLogin=true;}assert(inactiveLogin);
            bool badLogin=false;try{auth.login("admin","wrong-password");}catch(const std::invalid_argument&){badLogin=true;}assert(badLogin);
            PatientService patients(db);QueueManager queue(db);
            auto p1=patients.registerPatient({"Aarav Kumar",22,"9876543210",1,false});
            auto p2=patients.registerPatient({"Diya Sharma",30,"9876543211",1,true});
            auto p3=patients.registerPatient({"Kabir Das",34,"9876543212",2,false});
            assert(p1.find("MQ01-")!=std::string::npos&&p2.find("MQ01-")!=std::string::npos&&p3.find("MQ02-")!=std::string::npos);
            assert(p1.find("publicId")!=std::string::npos&&p2.find("publicId")!=std::string::npos);
            assert(queue.setPriority(2,1,true));
            auto first=queue.callNext(1);assert(first.find("token")!=std::string::npos);
            assert(first.find("-002")!=std::string::npos);
            const auto pos=first.find("\"id\":");assert(pos!=std::string::npos);int id=std::stoi(first.substr(pos+5));
            assert(queue.complete(id,1,"Test consultation note"));
            auto second=queue.callNext(1);assert(second.find("-001")!=std::string::npos);
            const auto pos2=second.find("\"id\":");int id2=std::stoi(second.substr(pos2+5));
            assert(queue.skip(id2,1));assert(queue.recall(id2,1));
            auto stats=queue.dashboardStats();assert(stats.find("\"waiting\":2")!=std::string::npos);
            bool rejected=false;try{patients.registerPatient({"X",0,"1234567",1,false});}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
        }
        {
            Database reopened(dbPath.string());reopened.initialize((std::filesystem::path(MEDIQUEUE_SOURCE_DIR)/"database"/"schema.sql").string());
            PatientService patients(reopened);auto all=patients.listPatients();assert(all.find("Aarav Kumar")!=std::string::npos&&all.find("Diya Sharma")!=std::string::npos);
        }
        std::filesystem::remove(dbPath);std::cout<<"All MediQueue core tests passed.\n";return 0;
    } catch(const std::exception& e){std::cerr<<"Test failed: "<<e.what()<<"\n";return 1;}
}
