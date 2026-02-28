#include "server_journal_entry.h"
#include <stdexcept>

namespace Sidequest {
namespace Server {


Operation string_to_operation(const std::string& s) {
    if (s == "create") return Operation::Create;
    if (s == "update") return Operation::Update;
    if (s == "delete") return Operation::Delete;
    throw std::runtime_error("Unknown operation");
}

std::string operation_to_string(Operation op) {
    switch (op) {
        case Operation::Create: return "create";
        case Operation::Update: return "update";
        case Operation::Delete: return "delete";
        default: throw std::runtime_error("Unknown operation enum");
    }
}

} // namespace Server
} // namespace Sidequest
