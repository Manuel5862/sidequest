#include "journal_entry.h"
#include <stdexcept>
#include <json.hpp>
#include <ctime>
#include "network/serialisable_quest.h"

using json = nlohmann::json;

std::string operation_to_string(Operation op) {
    switch(op) {
        case Operation::Create: return "create";
        case Operation::Update: return "update";
        case Operation::Delete: return "delete";
    }
    return "unknown";
}

Operation string_to_operation(const std::string& str) {
    if(str == "create") return Operation::Create;
    if(str == "update") return Operation::Update;
    if(str == "delete") return Operation::Delete;
    throw std::runtime_error("Unknown operation string: " + str);
}

// Temporäre Offline-ID erzeugen (negativ)
int journalEntry::generate_temp_id() {
    static int temp_id_counter = -1;
    return temp_id_counter--;
}

// Konstruktor für neue Einträge
journalEntry::journalEntry(Operation op, Sidequest::SerialisableQuest& quest)
    : id(generate_temp_id()), operation(op), timestamp(std::time(nullptr))
{
    quest_id = (quest.id != 0) ? quest.id : generate_temp_id();
    quest_data_json = quest.to_json(true).dump();
}

// Standard-Konstruktor für DB-Lesevorgänge
journalEntry::journalEntry()
     : id(-1), quest_id(-1), timestamp(0), operation(Operation::Create), synced(false)
{}
