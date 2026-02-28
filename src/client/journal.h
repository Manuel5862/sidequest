#pragma once

#include <vector>
#include "journal_entry.h"
#include "storage/database.h"

class journal {
public:
    journal(int user_id, Sidequest::Server::Database* db);  // jeder User hat ein Journal

    void add_entry(const journalEntry& entry);
    std::vector<journalEntry> get_unsynced_entries();

    int user_id;  // aktuell angemeldeter Benutzer
    Sidequest::Server::Database* database; // jetzt public für Testzugriff

private:
    std::vector<journalEntry> entries;
};