#include "client_application.h"
#include "journal.h"
#include "journal_entry.h"
 
 #include "httplib.h"
 
 #include <iostream>
 #include <json.hpp>
 #include <vector>
 #include <map>
 
 #include "storage/database.h"
 #include "model/quest.h"
 #include "network/serialisable_quest.h"
 

using json = nlohmann::json;

namespace Sidequest
{
    namespace Client
    { 

        ClientApplication::ClientApplication(std::string hostname, int port)
            : _http_client(hostname, port)
        {
            _stubs = new Stubs(_http_client);
            _database = new Sidequest::Server::Database("client.db");
            init_database();
        }

        ClientApplication::ClientApplication(std::string hostname, int port, const std::string& db_path)
            : _http_client(hostname, port)
        {
            _stubs = new Stubs(_http_client);
            _database = new Sidequest::Server::Database(db_path);
            init_database();
        }

        ClientApplication::~ClientApplication()
        {
            try {
                delete _stubs;
                delete _database;
                delete _journal;
                delete _current_user;
            } catch (const std::exception& ex) {
                std::cerr << "Error in ClientApplication destructor: " << ex.what() << std::endl;
            }
        }

        void ClientApplication::init_database()
        {
            _database->execute_sql_statement(R"(
                CREATE TABLE IF NOT EXISTS journal_entry (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    user_id INTEGER NOT NULL,
                    operation TEXT NOT NULL,
                    quest_id INTEGER NOT NULL,
                    quest_data_json TEXT NOT NULL,
                    timestamp INTEGER NOT NULL,
                    synced INTEGER NOT NULL DEFAULT 0
                );
            )");
            _database->execute_sql_statement(R"(
                CREATE TABLE IF NOT EXISTS quest (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    status TEXT,
                    title TEXT,
                    description TEXT,
                    owner INTEGER,
                    editor INTEGER,
                    parent INTEGER,
                    created_at INTEGER,
                    updated_at INTEGER,
                    is_deleted INTEGER
                );
            )");
        }



        bool ClientApplication::login(const std::string& email, const std::string& password)
        {
            if (_current_user != nullptr)
                return false;
        
            _current_user = _stubs->login_user(email, password);
        
            if (!_current_user)
                return false;
        
            // Journal pro User
            _journal = new journal(_current_user->id, _database);
        
            return true;
        }

        void ClientApplication::logout()
        {
            delete _journal;
            _journal = nullptr;
        
            delete _current_user;
            _current_user = nullptr;
        }


        
        

        SerialisableQuest* ClientApplication::create_quest(
            const std::string& title,
            const std::string& description,
            SerialisableUser* owner,
            SerialisableUser* editor,
            SerialisableQuest* parent
        )
        {
            if (!_current_user || !_journal)
                return nullptr;

            auto quest = new SerialisableQuest(
                SerialisableQuest::Status::initial,
                title,
                description,
                owner ? owner : _current_user,
                editor ? editor : _current_user,
                parent
            );

            // Quest hat NOCH keine Server-ID!
            quest->id = _next_local_id--;

            // Direkt lokal speichern
            Sidequest::Server::Query insq(_database,
                "INSERT INTO quest (id, status, title, description, owner, editor, parent, created_at, updated_at, is_deleted) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 0);"
            );
            insq.bind(1, quest->id);
            insq.bind(2, Sidequest::SerialisableQuest::status_to_string(quest->status));
            insq.bind(3, quest->title);
            insq.bind(4, quest->description);
            insq.bind(5, quest->owner ? quest->owner->id : 0);
            insq.bind(6, quest->editor ? quest->editor->id : 0);
            insq.bind(7, parent ? parent->id : 0);
            insq.bind(8, std::time(nullptr));
            insq.bind(9, std::time(nullptr));
            insq.next_row();

            _journal->add_entry(journalEntry(Operation::Create, *quest));

            return quest;
        }


        void ClientApplication::delete_quest(SerialisableQuest& quest)
        {
            if (!_current_user || !_journal)
                return;

            Sidequest::Server::Query checkq(_database, "SELECT COUNT(*) as cnt FROM quest WHERE id=? AND is_deleted=0;");
            checkq.bind(1, quest.id);
            checkq.next_row();
            if (!checkq.has_rows() || checkq.int_value("cnt") == 0) {
                std::cerr << "[DEBUG] delete_quest: Quest nicht gefunden oder schon gelöscht!" << std::endl;
                return;
            }

            // Lokal als gelöscht markieren
            Sidequest::Server::Query delq(_database,
                "UPDATE quest SET is_deleted=1, updated_at=? WHERE id=?;"
            );
            delq.bind(1, std::time(nullptr));
            delq.bind(2, quest.id);
            delq.next_row();

            // Journal-Entry für Delete anlegen
            journalEntry entry(Operation::Delete, quest);
            _journal->add_entry(entry);
        }



        void ClientApplication::update_quest_title(SerialisableQuest& quest, const std::string& title)
        {
            std::cerr << "[DEBUG] update_quest_title: quest.id=" << quest.id << std::endl;
            Sidequest::Server::Query checkq(_database, "SELECT COUNT(*) as cnt FROM quest WHERE id=? AND is_deleted=0;");
            checkq.bind(1, quest.id);
            checkq.next_row();
            std::cerr << "[DEBUG] checkq cnt=" << checkq.int_value("cnt") << std::endl;
            if (!checkq.has_rows() || checkq.int_value("cnt") == 0) {
                std::cerr << "[DEBUG] Quest nicht gefunden oder gelöscht!" << std::endl;
                return;
            }

            quest.set_title(title);

            // Lokal updaten
            Sidequest::Server::Query upq(_database,
                "UPDATE quest SET title=?, updated_at=? WHERE id=?;"
            );
            upq.bind(1, title);
            upq.bind(2, std::time(nullptr));
            upq.bind(3, quest.id);
            upq.next_row();

            journalEntry entry(Operation::Update, quest);
            std::cerr << "[DEBUG] Journal-Entry für Update angelegt! operation=" << static_cast<int>(entry.operation) << ", quest_id=" << entry.quest_id << std::endl;
            _journal->add_entry(entry);
        }


        void ClientApplication::update_quest_status(SerialisableQuest& quest, Quest::Status status)
        {
            quest.set_status(status);

            // Lokal updaten
            Sidequest::Server::Query upq(_database,
                "UPDATE quest SET status=?, updated_at=? WHERE id=?;"
            );
            upq.bind(1, Sidequest::SerialisableQuest::status_to_string(status));
            upq.bind(2, std::time(nullptr));
            upq.bind(3, quest.id);
            upq.next_row();

            journalEntry entry(Operation::Update, quest);
            _journal->add_entry(entry);
        }


        void ClientApplication::sync_journal()
        {
            if (!_current_user || !_journal)
                return;

            upload_unsynced_journal_entries();
            pull_and_apply_server_journal_entries();
        }

        void ClientApplication::upload_unsynced_journal_entries()
        {
            auto entries = _journal->get_unsynced_entries();
            if (entries.empty()) return;

            json payload;
            payload["user_id"] = _current_user->id;
            payload["entries"] = json::array();
            std::cout << "[ClientApplication] Syncing journal entries:" << std::endl;
            for (const auto& e : entries) {
                json quest_json = e.quest_data_json.empty() ? json::object() : json::parse(e.quest_data_json);
                std::cout << "  operation=" << operation_to_string(e.operation) << ", quest_id=" << e.quest_id << std::endl;
                payload["entries"].push_back({
                    { "id", e.id },
                    { "operation", operation_to_string(e.operation) },
                    { "quest_id", e.quest_id },
                    { "quest_data_json", quest_json },
                    { "timestamp", e.timestamp }
                });
            }

            try {
                auto res = _http_client.Put("/api/journal/sync", payload.dump(), "application/json");
                if (!res) {
                    std::cerr << "Sync failed! No response from server." << std::endl;
                    return;
                }
                if (res->status != 200) {
                    std::cerr << "Sync failed! Status: " << res->status << std::endl;
                    return;
                }
                json resp = json::parse(res->body);
                if (resp.contains("id_map")) {
                    apply_id_mapping(resp["id_map"]);
                }
                // Nach erfolgreichem Sync: Markiere alle gesendeten als synced
                for (const auto& e : entries) {
                    Sidequest::Server::Query q(_database, "UPDATE journal_entry SET synced = 1 WHERE id = ?;");
                    q.bind(1, e.id);
                    q.next_row();
                }
            } catch (const std::exception& ex) {
                std::cerr << "Sync exception: " << ex.what() << std::endl;
                throw;
            }
        }


        void ClientApplication::apply_id_mapping(const json& id_map)
        {
            // Alle Journal-Einträge mit temporärer ID auf neue Server-ID umschreiben
            for (auto it = id_map.begin(); it != id_map.end(); ++it) {
                int old_id = std::stoi(it.key());
                int new_id = it.value();
                Sidequest::Server::Query q(_database, "UPDATE journal_entry SET quest_id = ? WHERE quest_id = ? AND user_id = ?;");
                q.bind(1, new_id);
                q.bind(2, old_id);
                q.bind(3, _current_user->id);
                q.next_row();
                Sidequest::Server::Query q2(_database, "UPDATE quest SET id = ? WHERE id = ?;");
                q2.bind(1, new_id);
                q2.bind(2, old_id);
                q2.next_row();
            }
            // Parent- und quest_id-Felder in journal_entry (quest_data_json) und quest-Tabelle anpassen
            for (auto it = id_map.begin(); it != id_map.end(); ++it) {
                int old_id = std::stoi(it.key());
                int new_id = it.value();
                Sidequest::Server::Query q3(_database, "SELECT id, quest_data_json FROM journal_entry WHERE user_id = ?;");
                q3.bind(1, _current_user->id);
                q3.next_row();
                while(q3.has_rows()) {
                    int entry_id = q3.int_value("id");
                    std::string data = q3.text_value("quest_data_json");
                    bool changed = false;
                    try {
                        json quest_json = json::parse(data);
                        // quest_id im JSON ersetzen
                        if (quest_json.contains("id") && quest_json["id"] == old_id) {
                            quest_json["id"] = new_id;
                            changed = true;
                        }
                        // parent im JSON ersetzen
                        if (quest_json.contains("parent")) {
                            if (quest_json["parent"].is_number_integer() && quest_json["parent"] == old_id) {
                                quest_json["parent"] = new_id;
                                changed = true;
                                std::cerr << "[ID-MAPPING] Parent-Field updated: " << old_id << " -> " << new_id << " in entry " << entry_id << std::endl;
                            } else if (quest_json["parent"].is_object() && quest_json["parent"].contains("id") && quest_json["parent"]["id"] == old_id) {
                                quest_json["parent"]["id"] = new_id;
                                changed = true;
                                std::cerr << "[ID-MAPPING] Parent-Object updated: " << old_id << " -> " << new_id << " in entry " << entry_id << std::endl;
                            }
                        }
                        if (changed) {
                            Sidequest::Server::Query uq(_database, "UPDATE journal_entry SET quest_data_json = ? WHERE id = ?;");
                            uq.bind(1, quest_json.dump());
                            uq.bind(2, entry_id);
                            uq.next_row();
                        }
                    } catch (...) { /* ignore parse errors */ }
                    q3.next_row();
                }
                Sidequest::Server::Query q4(_database, "UPDATE quest SET parent = ? WHERE parent = ?;");
                q4.bind(1, new_id);
                q4.bind(2, old_id);
                q4.next_row();
                std::cerr << "[ID-MAPPING] Quest parent updated: " << old_id << " -> " << new_id << std::endl;
            }
            // Nach dem Mapping: Alle Quests mit negativen IDs entfernen (Leichen beseitigen)
            Sidequest::Server::Query del_neg(_database, "DELETE FROM quest WHERE id < 0;");
            del_neg.next_row();

        }

        void ClientApplication::pull_and_apply_server_journal_entries()
        {
            std::string endpoint = "/api/journal/" + std::to_string(_current_user->id) + "/entries";
            auto res = _http_client.Get(endpoint.c_str());
            if (!res || res->status != 200) {
                std::cerr << "Pull after sync failed! Status: " << (res ? res->status : -1) << std::endl;
                return;
            }
            try {
                json response = json::parse(res->body);
                // Debug-Ausgabe: Zeige alle vom Server gesendeten Journal-Entries
                //std::cerr << "[SYNC-DEBUG] Server Journal Entries (raw): " << response.dump(2) << std::endl;
                if (!response.is_array()) {
                    std::cerr << "Pull failed! Response is not array." << std::endl;
                    return;
                }
                for (const auto& e : response) {
                    journalEntry entry;
                    entry.id = e.value("id", 0);
                    entry.operation = string_to_operation(e.value("operation", "Update"));
                    entry.quest_id = e.value("quest_id", 0);
                    entry.quest_data_json = e.value("quest_data_json", "{}");
                    entry.timestamp = e.value("timestamp", 0);
                    entry.synced = true;

                    // Konfliktlösung: Vergleiche mit lokalem Quest
                    int local_updated_at = -1;
                    {
                        Sidequest::Server::Query q(_database, "SELECT updated_at FROM quest WHERE id = ?;");
                        q.bind(1, entry.quest_id);
                        q.next_row();
                        if (q.has_rows()) {
                            local_updated_at = q.int_value("updated_at");
                        }
                    }
                    // Wenn lokal vorhanden und aktueller, überspringen
                    if (local_updated_at >= 0 && local_updated_at > entry.timestamp)
                        continue;

                    // Logging für Debug
                    json q = json::parse(entry.quest_data_json);
                    std::cerr << "[SYNC-DEBUG] Operation: " << operation_to_string(entry.operation)
                              << ", Quest-ID: " << entry.quest_id
                              << ", Title: " << q.value("title", "") << std::endl;

                    // Gepullte Einträge als synced markieren
                    entry.synced = true;
                    _journal->add_entry(entry);

                    // Wende die Änderung auf die lokale quest-Tabelle an
                    if (entry.operation == Operation::Create) {
                        std::cerr << "[SYNC-DEBUG] -> INSERT wird ausgeführt" << std::endl;
                        Sidequest::Server::Query insq(_database,
                            "INSERT OR REPLACE INTO quest (id, status, title, description, owner, editor, parent, created_at, updated_at, is_deleted) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?);"
                        );
                        insq.bind(1, entry.quest_id);
                        insq.bind(2, q.value("status", "initial"));
                        insq.bind(3, q.value("title", ""));
                        insq.bind(4, q.value("description", ""));
                        if (q.contains("owner")) {
                            if (q["owner"].is_number_integer())
                                insq.bind(5, q["owner"].get<int>());
                            else
                                insq.bind_null(5);
                        } else {
                            insq.bind_null(5);
                        }
                        if (q.contains("editor")) {
                            if (q["editor"].is_number_integer())
                                insq.bind(6, q["editor"].get<int>());
                            else
                                insq.bind_null(6);
                        } else {
                            insq.bind_null(6);
                        }
                        if (q.contains("parent")) {
                            if (q["parent"].is_number_integer())
                                insq.bind(7, q["parent"].get<int>());
                            else
                                insq.bind_null(7);
                        } else {
                            insq.bind_null(7);
                        }
                        insq.bind(8, q.value("created_at", entry.timestamp));
                        insq.bind(9, q.value("updated_at", entry.timestamp));
                        insq.bind(10, q.value("is_deleted", 0));
                        insq.next_row();
                    } else if (entry.operation == Operation::Update) {
                        std::cerr << "[SYNC-DEBUG] -> UPDATE wird ausgeführt" << std::endl;
                        Sidequest::Server::Query upq(_database,
                            "UPDATE quest SET status=?, title=?, description=?, editor=?, updated_at=?, is_deleted=? WHERE id=?;"
                        );
                        upq.bind(1, q.value("status", "initial"));
                        upq.bind(2, q.value("title", ""));
                        upq.bind(3, q.value("description", ""));
                        if (q.contains("editor") && q["editor"].is_object() && q["editor"].contains("id"))
                            upq.bind(4, q["editor"]["id"].get<int>());
                        else
                            upq.bind_null(4);
                        upq.bind(5, q.value("updated_at", entry.timestamp));
                        upq.bind(6, q.value("is_deleted", 0));
                        upq.bind(7, entry.quest_id);
                        upq.next_row();
                    } else if (entry.operation == Operation::Delete) {
                        std::cerr << "[SYNC-DEBUG] -> DELETE wird ausgeführt" << std::endl;
                        Sidequest::Server::Query delq(_database,
                            "UPDATE quest SET is_deleted=1, updated_at=? WHERE id=?;"
                        );
                        delq.bind(1, entry.timestamp);
                        delq.bind(2, entry.quest_id);
                        delq.next_row();
                    }
                }
            } catch (const std::exception& ex) {
                std::cerr << "Pull exception: " << ex.what() << std::endl;
            }
        }




        Stubs* ClientApplication::stubs()
        {
            return _stubs;
        }

        httplib::Client& ClientApplication::http_connection()
        {
            return _http_client;
        }

        // Test hooks
        journal* ClientApplication::journal_for_test()
        {
            return _journal;
        }
        
        Sidequest::Server::Database* ClientApplication::database_for_test()
        {
            return _database;
        }

        
    } // namespace Client
} // namespace Sidequest