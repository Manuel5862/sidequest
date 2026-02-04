#pragma once

#include <string>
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
    ~ClientApplication();

    // Auth
    bool login(const std::string& email, const std::string& password);
    void logout();

    // Quest use-cases
	SerialisableQuest* create_quest(const std::string& title, const std::string& description, SerialisableUser* owner = nullptr, SerialisableQuest* parent = nullptr);
	void delete_quest(Id id);
	void update_quest_title(SerialisableQuest& quest, const std::string& title);
    void update_quest_status(SerialisableQuest& quest, Quest::Status status);

	SerialisableQuest* get_quest(Id id);


    // Sync (kommt später)
    void sync();

    // Access
    SerialisableUser* current_user() const;

    // Test / internal accessors
    Stubs* stubs();
    httplib::Client& http_connection();

    // Test hooks
    journal* journal_for_test();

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
