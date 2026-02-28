#pragma once

#include <string>
#include "network/command_handler.h"

namespace Sidequest
{
    namespace Server
    {
        class Database;

        class JournalSyncCommand : public CommandHandler
        {
        public:
            JournalSyncCommand(Database* database);
            virtual void execute(const httplib::Request& request, httplib::Response& response) override;
        protected:
            Database* _database;
        };
    }
}