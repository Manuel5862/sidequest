#pragma once

#include <string>
#include <ctime>
#include "network/json_serialisable.h"

namespace Sidequest { class SerialisableQuest; }

enum class Operation {
    Create,
    Update,
    Delete
};

// Hilfsfunktionen Operation <-> String
std::string operation_to_string(Operation op);
Operation string_to_operation(const std::string& str);

class journalEntry {
public:
    int id;                     // DB ID, -1 = noch nicht gespeichert
    int quest_id;               // Quest-ID, temporär falls offline
    std::time_t timestamp;       // Zeitstempel der Aktion
    Operation operation;         // Create / Update / Delete
    std::string quest_data_json; // Serialisierte Quest-Daten
    bool synced = false;         // Ob bereits synchronisiert

    // Konstruktor für neue Einträge
    journalEntry(Operation op, Sidequest::SerialisableQuest& quest);

    // Standard-Konstruktor für DB-Lesevorgänge
    journalEntry();
    
private:
    static int generate_temp_id(); // für Offline-Quests ohne ID
};
