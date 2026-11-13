#pragma once
#include "database.h"
#include <string>
#include <vector>

struct PatientInput { std::string name; int age = 0; std::string phone; int doctorId = 0; bool emergency = false; };
class PatientService {
public:
    explicit PatientService(Database& db) : db_(db) {}
    std::string registerPatient(const PatientInput& input);
    std::string listPatients(const std::string& search = "");
private: Database& db_;
};
