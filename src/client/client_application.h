#pragma once

#include <string>
#include <vector>
#include <map>
#include "network/client_stubs.h"
#include "network/serialisable_user.h"
#include "network/serialisable_quest.h"
#include "storage/database.h"
#include "journal.h"

namespace Sidequest {
namespace Client {

class ClientApplication {
public:
    ClientApplication(std::string hostname, int port);
    ClientApplication(std::string hostname, int port , const std::string& db_path);
    ~ClientApplication();

    // Auth
    bool login(const std::string& email, const std::string& password);
    void logout();

    // Quest use-cases
	SerialisableQuest* create_quest(const std::string& title, const std::string& description, SerialisableUser* owner = nullptr, SerialisableUser* editor = nullptr, SerialisableQuest* parent = nullptr);
	void delete_quest(Id id);
    void delete_quest(SerialisableQuest& quest);
	void update_quest_title(SerialisableQuest& quest, const std::string& title);
    void update_quest_status(SerialisableQuest& quest, Quest::Status status);

	SerialisableQuest* get_quest(Id id);
	std::map<Id, SerialisableQuest*> reload_quests_from_db();

    // Sync
    void sync_journal();
    void upload_unsynced_journal_entries();
    void apply_id_mapping(const nlohmann::json& id_map);
    void pull_and_apply_server_journal_entries();

    // Access
    SerialisableUser* current_user() const;

    // Test / internal accessors
    Stubs* stubs();
    httplib::Client& http_connection();

    // Test hooks
    journal* journal_for_test();
    Sidequest::Server::Database* database_for_test();

private:
    httplib::Client _http_client;
    Stubs* _stubs = nullptr;

    Sidequest::Server::Database* _database = nullptr;
    void init_database();
    journal* _journal = nullptr;
    int _next_local_id = -1;

    SerialisableUser* _current_user = nullptr;
};

} // namespace Client
} // namespace Sidequest
