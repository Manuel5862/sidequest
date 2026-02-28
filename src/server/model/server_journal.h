#pragma once

#include "storage/database.h"
#include "server_journal_entry.h"
#include <json.hpp>

namespace Sidequest {
namespace Server {

class ServerJournal {
public:
    ServerJournal(Database* db, int user_id);
    void apply(const ServerJournalEntry& entry);
    // Gibt die neue Server-ID nach Create zurück (für Sync-Mapping)
    int apply_create_return_id(const ServerJournalEntry& entry);

private:
    Database* _database;
    int _user_id;
    void apply_create(const ServerJournalEntry& entry);
    void apply_update(const ServerJournalEntry& entry);
    void apply_delete(const ServerJournalEntry& entry);
    void bind_quest_fields_from_json(
        Query& query,
        nlohmann::json& q,
        int start_index);
};

} // namespace Server
} // namespace Sidequest