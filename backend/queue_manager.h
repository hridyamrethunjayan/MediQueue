#pragma once
#include "database.h"
#include <string>
class QueueManager {
public:
    explicit QueueManager(Database& db) : db_(db) {}
    std::string queueForDoctor(int doctorId);
    std::string allQueues();
    std::string callNext(int doctorId);
    bool complete(int queueEntryId, int doctorId, const std::string& notes);
    bool skip(int queueEntryId, int doctorId);
    bool recall(int queueEntryId, int doctorId);
    bool setPriority(int queueEntryId, int doctorId, bool emergency);
    std::string history(int doctorId = 0);
    std::string patientStatus(const std::string& token);
    std::string dashboardStats();
private: Database& db_;
};
