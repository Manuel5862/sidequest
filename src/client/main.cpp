#include <iostream>

#include "client_application.h"

int main() {
    std::cout << "Sidequest Client " << std::endl;

    Sidequest::Client::ClientApplication application("localhost", 8080);

    return 0;
}
