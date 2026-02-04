#pragma once

#include <vector>
#include "journal_entry.h"
#include "storage/database.h"

class journal {
public:
    journal(int user_id, Sidequest::Server::Database* db);  // jeder User hat ein Journal

    void add_entry(const journalEntry& entry);
    std::vector<journalEntry> get_unsynced_entries();
    void mark_synced(const journalEntry& entry);

private:
    int user_id;  // aktuell angemeldeter Benutzer
    std::vector<journalEntry> entries;
    Sidequest::Server::Database* database; 
};