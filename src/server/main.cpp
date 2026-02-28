#include <iostream>
#include <cstdlib>
#include <string>

#include <server_application.h>
#include "storage/database.h"
#include <httplib.h>

int main() {

    std::cout << "Sidequest Server " << std::endl;

    const char* host_env = std::getenv("SS_HOST");
    std::string host = host_env ? host_env : "127.0.0.1";

    const char* port_env = std::getenv("SS_PORT");
    int port = 8080;
    if (port_env) {
        try {
            port = std::stoi(port_env);
        } catch (...) {
            std::cerr << "Invalid SS_PORT, using default 8080\n";
        }
    }

    const char* db_env = std::getenv("SS_DB");
    std::string db_path = db_env ? db_env : "sidequest.db";

    std::cout << "Listening on " << host << ":" << port << " using DB '" << db_path << "'\n";

    Sidequest::Server::Database* db = new Sidequest::Server::Database(db_path);
    Sidequest::Server::ServerApplication application(host, port, db);
    application.run();

    delete db;
    return 0;

}
