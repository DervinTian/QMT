#include <iostream>

#include "ram.h"
#include "globals.h"
#include "globals_disk.h"
#include "disk.h"

// Usage command:  g++ -g -std=c++20 globals.cpp globals_disk.cpp disk.cpp ram.cpp session_shell.cpp -o start_session

int main(int argc, char* argv[]){
    if(argc < 3){
        std::cout << "Please provide the correct arguments: ./start_session [config_path] [session_username]\n";
        exit(1);
    }

    std::string config_path = argv[1];
    std::string session_username = argv[2];

    config_details session_config;
    session_config.session_user = session_username;

    uint64_t config_address = initialize_config_page(config_path, session_config);
    set_config_page_address(config_address);

    
}