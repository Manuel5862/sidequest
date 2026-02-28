
#include "journal_sync_command.h"
#include <json.hpp>
#include <iostream>
#include "model/server_journal.h"
#include "model/server_journal_entry.h"

using json = nlohmann::json;

namespace Sidequest::Server {

JournalSyncCommand::JournalSyncCommand(Database* db)
    : _database(db)
{}

void JournalSyncCommand::execute(const httplib::Request& request, httplib::Response& response)
{
    json body;
    try {
        body = json::parse(request.body);
    } catch (const std::exception& e) {
        response.status = 400;
        response.set_content("Invalid JSON", "text/plain");
        return;
    }

    if (!body.contains("user_id") || !body.contains("entries")) {
        response.status = 400;
        response.set_content("Missing fields", "text/plain");
        return;
    }

    int user_id = body["user_id"];
    ServerJournal journal(_database, user_id);

    try {
        json id_map = json::object();
        for (const auto& e : body["entries"]) {
            ServerJournalEntry entry;
            entry.user_id = user_id;
            entry.operation = Sidequest::Server::string_to_operation(e["operation"]);
            entry.quest_id = e["quest_id"];
            entry.timestamp = e["timestamp"];

            if (e.contains("quest_data_json") && !e["quest_data_json"].is_null()) {
                if (e["quest_data_json"].is_object()) {
                    entry.quest_data_json = e["quest_data_json"].dump();
                } else if (e["quest_data_json"].is_string()) {
                    entry.quest_data_json = e["quest_data_json"].get<std::string>();
                } else {
                    entry.quest_data_json = "{}";
                }
            } else {
                entry.quest_data_json = "{}";
            }

            // CREATE: assign new ID if needed
            if (entry.operation == Operation::Create && entry.quest_id < 0) {
                int old_id = entry.quest_id;
                int new_id = journal.apply_create_return_id(entry);
                id_map[std::to_string(old_id)] = new_id;
                entry.quest_id = new_id;
                //std::cerr << "[JOURNAL-SYNC] CREATE: old_id=" << old_id << ", new_id=" << new_id << std::endl;
                // Apply the entry to journal (should only create once)
                journal.apply(entry);
            } else if (entry.operation == Operation::Update) {
                // UPDATE: apply update and log
                journal.apply(entry);
                std::cerr << "[JOURNAL-SYNC] UPDATE: quest_id=" << entry.quest_id << ", user_id=" << entry.user_id << std::endl;
            } else if (entry.operation == Operation::Delete) {
                // DELETE: apply delete and log
                journal.apply(entry);
                std::cerr << "[JOURNAL-SYNC] DELETE: quest_id=" << entry.quest_id << ", user_id=" << entry.user_id << std::endl;
            } else {
                // Fallback: apply and log
                journal.apply(entry);
                std::cerr << "[JOURNAL-SYNC] " << operation_to_string(entry.operation) << ": quest_id=" << entry.quest_id << ", user_id=" << entry.user_id << std::endl;
            }
        }
        response.status = 200;
        json resp = json::object();
        resp["id_map"] = id_map;
        response.set_content(resp.dump(), "application/json");
    } catch (const std::exception& e) {
        std::cerr << "Error applying journal entry: " << e.what() << std::endl;
        response.status = 500;
        response.set_content(std::string("Error: ") + e.what(), "text/plain");
    }
}

} // namespace Sidequest::Server
