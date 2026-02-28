#pragma once

#include <string>
#include <ctime>

#include "sidequest/model/id.h"

namespace Sidequest {
namespace Server {

enum class Operation {
    Create,
    Update,
    Delete
};


Operation string_to_operation(const std::string& s);
std::string operation_to_string(Operation op);

class ServerJournalEntry {
public:
    int id;
    int user_id;
    int quest_id;
    Operation operation;
    std::string quest_data_json;
    std::time_t timestamp;
};

} // namespace Server
} // namespace Sidequest
