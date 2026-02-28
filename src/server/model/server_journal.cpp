
#include <iostream>
#include "server_journal.h"

#include <json.hpp>
#include "storage/query.h"

#include "server_user.h"
#include "server_quest.h"

using json = nlohmann::json;

namespace Sidequest {
namespace Server {

ServerJournal::ServerJournal(Database* db, int user_id)
    : _database(db), _user_id(user_id)
{}

void ServerJournal::apply(const ServerJournalEntry& entry)
{
    {
        Query insert_journal(_database,
            "INSERT INTO journal_entry (user_id, operation, quest_id, quest_data_json, timestamp) "
            "VALUES (?, ?, ?, ?, ?);"
        );
        insert_journal.bind(1, entry.user_id);
        insert_journal.bind(2, operation_to_string(entry.operation));
        insert_journal.bind(3, entry.quest_id);
        insert_journal.bind(4, entry.quest_data_json);
        insert_journal.bind(5, entry.timestamp);
        insert_journal.next_row();
    }

    switch (entry.operation) {
        case Operation::Create:
            std::cout << "[ServerJournal] apply: Operation::Create for quest id=" << entry.quest_id << std::endl;
            apply_create(entry);
            break;
        case Operation::Update:
            std::cout << "[ServerJournal] apply: Operation::Update for quest id=" << entry.quest_id << std::endl;
            apply_update(entry);
            break;
        case Operation::Delete:
            std::cout << "[ServerJournal] apply: Operation::Delete for quest id=" << entry.quest_id << std::endl;
            apply_delete(entry);
            break;
        default:
            std::cout << "[ServerJournal] apply: Unknown operation for quest id=" << entry.quest_id << std::endl;
            break;
    }
}



void ServerJournal::apply_create(const ServerJournalEntry& entry)
{
    json q = json::parse(entry.quest_data_json);
    const int ts = entry.timestamp;
    int new_id = entry.quest_id;
    Query check(_database, "SELECT id FROM quest WHERE id = ? AND owner = ?;");
    check.bind(1, entry.quest_id);
    check.bind(2, entry.user_id);
    check.next_row();
    if (check.has_rows()) {
        return;
    }
    // Parent-Mapping: Falls Parent eine temporäre ID ist, muss sie auf neue Server-ID gemappt werden (Client muss Mapping liefern)
    if (q.contains("parent") && q["parent"].is_number_integer() && q["parent"] < 0) {
        q["parent"] = 0; // Fallback: Parent auf 0 setzen, falls kein Mapping vorhanden
    }
    if (entry.quest_id < 0) {
        Query query(
            _database,
            "INSERT INTO quest "
            "(title, description, status, owner, editor, parent, created_at, updated_at, is_deleted) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, 0);"
        );
        bind_quest_fields_from_json(query, q, 1); // ab Index 1 binden
        query.bind(7, ts);
        query.bind(8, ts);
        query.next_row();
        Query idq(_database, "SELECT last_insert_rowid() AS id;");
        idq.next_row();
        new_id = idq.int_value("id");
    } else {
        Query query(
            _database,
            "INSERT INTO quest "
            "(id, title, description, status, owner, editor, parent, created_at, updated_at, is_deleted) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 0);"
        );
        query.bind(1, entry.quest_id);
        bind_quest_fields_from_json(query, q, 2); // ab Index 2 binden
        query.bind(8, ts);
        query.bind(9, ts);
        query.next_row();
    }
}



void ServerJournal::apply_update(const ServerJournalEntry& entry){

    json q = json::parse(entry.quest_data_json);
    Query check(_database, "SELECT updated_at FROM quest WHERE id = ? AND (owner = ? OR editor = ?);");
    check.bind(1, entry.quest_id);
    check.bind(2, _user_id);
    check.bind(3, _user_id);
    check.next_row();
    if (!check.has_rows()) {
        // Quest existiert nicht, Update ignorieren
        return;
    }
    int last_update = check.int_value("updated_at");
    // Last-Write-Wins: Nur updaten, wenn Zeitstempel neuer ist
    if (entry.timestamp > last_update) {
        std::cout << "[ServerJournal] Attempting quest update: id=" << entry.quest_id << ", user=" << _user_id << ", new_title='" << q["title"].get<std::string>() << "', status='" << q["status"].get<std::string>() << "', description='" << q["description"].get<std::string>() << "', timestamp=" << entry.timestamp << std::endl;
        Query query(
            _database,
            "UPDATE quest SET "
            "status = ?, title = ?, description = ?, editor = ?, updated_at = ? "
            "WHERE id = ? AND owner = ?;"
        );
        query.bind(1, q["status"].get<std::string>());
        query.bind(2, q["title"].get<std::string>());
        query.bind(3, q["description"].get<std::string>());
        query.bind(4, _user_id);
        query.bind(5, entry.timestamp);
        query.bind(6, entry.quest_id);
        query.bind(7, _user_id);
        query.next_row();
    }
}

void ServerJournal::apply_delete(const ServerJournalEntry& entry)
{
    Query query(
        _database,
        "UPDATE quest SET is_deleted = 1, updated_at = ? "
        "WHERE id = ? AND owner = ?;"
    );

    query.bind(1, entry.timestamp);
    query.bind(2, entry.quest_id);
    query.bind(3, _user_id);

    query.next_row();
}

void ServerJournal::bind_quest_fields_from_json(
    Query& query,
    json& q,
    int start_index)
{
    query.bind(start_index + 0, q.at("title").get<std::string>());
    query.bind(start_index + 1, q.at("description").get<std::string>());
    query.bind(start_index + 2, q.at("status").get<std::string>());

    // Handle owner - can be just ID or full JSON object
    if (q.contains("owner") && !q["owner"].is_null()) {
        if (q["owner"].is_number()) {
            query.bind(start_index + 3, q["owner"].get<int>());
        } else if (q["owner"].is_object() && q["owner"].contains("id")) {
            query.bind(start_index + 3, q["owner"]["id"].get<int>());
        } else {
            query.bind_null(start_index + 3);
        }
    } else {
        query.bind_null(start_index + 3);
    }

    // Handle editor - can be just ID or full JSON object
    if (q.contains("editor") && !q["editor"].is_null()) {
        if (q["editor"].is_number()) {
            query.bind(start_index + 4, q["editor"].get<int>());
        } else if (q["editor"].is_object() && q["editor"].contains("id")) {
            query.bind(start_index + 4, q["editor"]["id"].get<int>());
        } else {
            query.bind_null(start_index + 4);
        }
    } else {
        query.bind_null(start_index + 4);
    }

    // Handle parent - can be just ID or full JSON object
    if (q.contains("parent") && !q["parent"].is_null()) {
        if (q["parent"].is_number()) {
            query.bind(start_index + 5, q["parent"].get<int>());
        } else if (q["parent"].is_object() && q["parent"].contains("id")) {
            query.bind(start_index + 5, q["parent"]["id"].get<int>());
        } else {
            query.bind_null(start_index + 5);
        }
    } else {
        query.bind_null(start_index + 5);
    }
}

} // namespace Server
} // namespace Sidequest


int Sidequest::Server::ServerJournal::apply_create_return_id(const ServerJournalEntry& entry)
{
    json q = json::parse(entry.quest_data_json);
    const int ts = entry.timestamp;
    int new_id = entry.quest_id;
    if (entry.quest_id < 0) {
        // Negative ID: Server soll eigene ID vergeben
        Query query(
            _database,
            "INSERT INTO quest "
            "(title, description, status, owner, editor, parent, created_at, updated_at, is_deleted) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, 0);"
        );
        bind_quest_fields_from_json(query, q, 1); // ab Index 1 binden
        query.bind(7, ts);
        query.bind(8, ts);
        query.next_row();
        Query idq(_database, "SELECT last_insert_rowid() AS id;");
        idq.next_row();
        new_id = idq.int_value("id");
    } else {
        // Positive ID: wie bisher
        Query query(
            _database,
            "INSERT INTO quest "
            "(id, title, description, status, owner, editor, parent, created_at, updated_at, is_deleted) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 0);"
        );
        query.bind(1, entry.quest_id);
        bind_quest_fields_from_json(query, q, 2); // ab Index 2 binden
        query.bind(8, ts);
        query.bind(9, ts);
        query.next_row();
    }
    return new_id;
}