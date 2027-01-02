#include <iostream>
#include <unistd.h>
#include <thread>

#include "ram.h"
#include "globals.h"
#include "globals_disk.h"
#include "disk.h"

// Usage command: g++ -g -std=c++20 globals.cpp globals_disk.cpp disk.cpp ram.cpp session_shell.cpp -o start_session
// example run with: ./start_session /Users/dervint/Desktop/For_Fun/QMT/codebase/configs/trial user
int main(int argc, char* argv[]){
    if(argc < 3){
        std::cout << "Please provide the correct arguments: ./start_session [config_path] [session_username]\n";
        exit(1);
    }

    std::string config_path = argv[1];
    std::string session_username = argv[2];

    config_details session_config;
    session_config.session_user = session_username;

    initialize_session_config(config_path, session_config);
    apply_config(session_config);

    std::string command_string;
    // If we fork now, the parent and child will have the pinned page
    while(true){
        std::cout << "[" << session_username << "] $ ";
        std::getline(std::cin, command_string); // important to use getline instead of << since getline gets everything at once

        if(command_string == "exit"){
            break;
        }

        if(command_string.size() == 0){
            continue;
        }

        pid_t child_process = fork(); // create a child process
        if(child_process != 0){ // returns the child PID if it was the parent process, and 0 if it was the child
            // parent process
            int status = 0;
            waitpid(child_process, &status, 0); // C function to wait for the process to finish, in this case the child process
        }
        else{
            // child process

            // char* args[] = {
            //     (char*)"./run",
            //     (char*)"testcases/test_select_where.qmt",
            //     nullptr
            // };

            // std::cout << "Running execv\n";
            // execv("./run", args);

            std::cout << DISK_SIZE << std::endl;
            std::cout << NUM_PAGES << std::endl;
            std::cout << SWAP_BLOCKS << std::endl;
            std::cout << NUM_SHARDS << std::endl;
            std::cout << SESSION_USER << std::endl;

            std::string token;
            std::stringstream ss(command_string);
            std::vector<std::string> command_args_vector;
            while(ss >> token){
                command_args_vector.push_back(token);
            }

            std::vector<char*> args;
            std::cout << command_args_vector.size() << std::endl;
            for(int i = 0; i < command_args_vector.size(); ++i){
                // char buffer[command_args_vector[i].size() + 1];
                // for(int j = 0; j < command_args_vector[i].size(); ++j){
                //     buffer[j] = command_args_vector[i][j];
                // }
                // buffer[command_args_vector[i].size()] = '\0';
                // std::cout << "The buffer is " << buffer <<  std::endl;
                // args.push_back((char*)buffer);
                args.push_back(const_cast<char*>(command_args_vector[i].c_str())); // convert to char* since that is what the execv usually takes
            }

            execv_qmt(args[0], args.data()); // create a custom execv that can take in some extra commands, .data() converts a vector into an array
        }
    }
}