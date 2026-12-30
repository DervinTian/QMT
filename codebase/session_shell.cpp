#include <iostream>
#include <unistd.h>

#include "ram.h"
#include "globals.h"
#include "globals_disk.h"
#include "disk.h"

// Usage command: g++ -g -std=c++20 globals.cpp globals_disk.cpp disk.cpp ram.cpp session_shell.cpp -o start_session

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

    std::string command_string;

    std::cout << session_username << ": ";
    std::cin >> command_string;

    // If we fork now, the parent and child will have the pinned page
    if(!fork()){
        // parent process
        std::cout << "Parent process\n";
        print_out_state_bits();

        char* args[] = {
            (char*)"/bin/ls",
            nullptr
        };

        execv("/bin/ls", args);
    }
    else{
        // child process
        std::cout << "Child process\n";

        uint64_t new_page = map_new_page(0);
        Page* page = get_page(new_page);
        std::vector<cmp_object> new_page_contents_vectorized = vectorize_page(page->page_contents, "string");

        cmp_object new_object;
        new_object.type = STRING;
        new_object.param_string = "extra_word";
        new_page_contents_vectorized.push_back(new_object);

        print_out_state_bits();
    }
}