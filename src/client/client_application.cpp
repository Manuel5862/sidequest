#include "client_application.h"
#include "journal.h"
#include "journal_entry.h"
 
 #include "httplib.h"
 
 #include <iostream>
 #include <json.hpp>
 
 #include "storage/database.h"
 #include "model/quest.h"
 #include "network/serialisable_quest.h"
 

using json = nlohmann::json;

namespace Sidequest
{
    namespace Client
    { 
        ClientApplication::ClientApplication( std::string hostname, int port)
            : _http_client( hostname, port )
        {
            _stubs = new Stubs(_http_client);
                
            _database = new Sidequest::Server::Database("client.db");
                
            init_database();
        }

        ClientApplication::~ClientApplication()
        {
            delete _stubs;
            delete _database;
            delete _journal;
            delete _current_user;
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
                nullptr,
                parent
            );
        
            // Quest hat NOCH keine Server-ID!
            quest->id = _next_local_id--;
        
            _journal->add_entry(journalEntry(Operation::Create, *quest));
        
            return quest;
        }


        // TODO: delete_quest


        void ClientApplication::update_quest_title(SerialisableQuest& quest, const std::string& title)
        {
            quest.set_title(title);
        
            journalEntry entry(Operation::Update, quest);
            _journal->add_entry(entry);
        }

        void ClientApplication::update_quest_status(SerialisableQuest& quest, Quest::Status status)
        {
            quest.set_status(status);
        
            journalEntry entry(Operation::Update, quest);
            _journal->add_entry(entry);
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
        
    } // namespace Client
} // namespace Sidequest