#include "journal_pull_command.h"

#include <json.hpp>
#include "model/server_journal_entry.h"
#include "storage/query.h"
#include <vector>

using json = nlohmann::json;

namespace Sidequest::Server {

JournalPullCommand::JournalPullCommand(Database* db)
    : _database(db) {}

void JournalPullCommand::execute(const httplib::Request& request, httplib::Response& response)
{

    /*
    // DEBUG: Alle Einträge aus journal_entry ausgeben
    {
        Sidequest::Server::Query debug_q(_database, "SELECT id, user_id, operation, quest_id, quest_data_json, timestamp FROM journal_entry ORDER BY timestamp ASC;");
        debug_q.next_row();
        printf("DEBUG JOURNAL PULL: Alle journal_entry Einträge:\n");
        while (debug_q.has_rows()) {
            int id = debug_q.int_value("id");
            int user_id = debug_q.int_value("user_id");
            std::string operation = debug_q.text_value("operation");
            int quest_id = debug_q.int_value("quest_id");
            std::string quest_data_json = debug_q.text_value("quest_data_json");
            int timestamp = debug_q.int_value("timestamp");
            printf("id=%d, user_id=%d, operation=%s, quest_id=%d, quest_data_json=%s, timestamp=%d\n",
                   id, user_id, operation.c_str(), quest_id, quest_data_json.c_str(), timestamp);
            debug_q.next_row();
        }
    }
    */

    if (request.matches.size() <= 1) {
        response.status = 400;
        response.set_content(R"({\"error\":\"Missing or invalid user_id in URL\"})", "application/json");
        return;
    }
    std::string id_str = request.matches[1];
    int user_id = std::stoi(id_str);

    // Lade alle Journal-Einträge für diesen User (unabhängig vom Quest-Zustand)
    std::vector<ServerJournalEntry> entries;
    Sidequest::Server::Query q(_database,
        "SELECT id, user_id, operation, quest_id, quest_data_json, timestamp "
        "FROM journal_entry "
        "WHERE user_id = ? "
        "ORDER BY timestamp ASC;"
    );
    q.bind(1, user_id);
    q.next_row();
    while (q.has_rows()) {
        ServerJournalEntry entry;
        entry.id = q.int_value("id");
        entry.user_id = q.int_value("user_id");
        entry.operation = string_to_operation(q.text_value("operation"));
        entry.quest_id = q.int_value("quest_id");
        entry.quest_data_json = q.text_value("quest_data_json");
        entry.timestamp = q.int_value("timestamp");
        entries.push_back(entry);
        q.next_row();
    }
    json arr = json::array();
    for (const auto& e : entries) {
        json obj;
        obj["id"] = e.id;
        obj["operation"] = operation_to_string(e.operation);
        obj["quest_id"] = e.quest_id;
        obj["quest_data_json"] = e.quest_data_json;
        obj["timestamp"] = e.timestamp;
        arr.push_back(obj);
    }
    // Debug-Ausgabe: Alle gesendeten Journal-Entries anzeigen
    //std::cerr << "[JOURNAL-PULL-DEBUG] Sende folgende Journal-Entries an Client (user_id=" << user_id << "):\n" << arr.dump(2) << std::endl;
    response.status = 200;
    response.set_content(arr.dump(), "application/json");
}

} // namespace
