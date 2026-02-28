#pragma once
#include "network/command_handler.h"
#include "storage/database.h"

namespace Sidequest::Server {
class JournalPullCommand : public CommandHandler {
public:
    JournalPullCommand(Database* db);
    void execute(const httplib::Request& request, httplib::Response& response) override;
private:
    Database* _database;
};
}
