#include <iostream>

#include <server_application.h>

#include <httplib.h>

int main() {

    /*
    httplib::Server svr;

    // Middleware: wird vor jeder Route aufgerufen
    svr.set_logger([](const httplib::Request& req, const httplib::Response& res) {
        std::cout << "Neuer Client: "
                  << req.remote_addr << " hat eine Anfrage an "
                  << req.path << " gesendet." << std::endl;
    });

    // Einfache Route
    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        res.set_content("Hallo vom Server!", "text/plain");
    });

    std::cout << "Server läuft auf http://localhost:8080\n";
    svr.listen("0.0.0.0", 8080);

    return 0;
    */




    std::cout << "Sidequest Server " << std::endl;

    Sidequest::Server::ServerApplication application("127.0.0.1", 8080);
    application.run();

    return 0;

}
