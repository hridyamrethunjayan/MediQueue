#pragma once
#include "database.h"
#include <string>
class DoctorService {
public:
    explicit DoctorService(Database& db) : db_(db) {}
    std::string listDoctors(bool activeOnly = false);
    int createDoctor(const std::string& name, const std::string& department, const std::string& specialization, const std::string& room, const std::string& phone, const std::string& username, const std::string& password);
    bool updateDoctor(int id, const std::string& name, const std::string& department, const std::string& specialization, const std::string& room, const std::string& phone, bool active);
    bool deleteDoctor(int id);
private: Database& db_;
};
