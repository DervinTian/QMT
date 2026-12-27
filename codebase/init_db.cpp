#include <unistd.h>
#include <iostream>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <sstream>


// compile command g++ -std=c++20 init_db.cpp -o init_db
// usage command ./init_db
// example path: /Users/dervint/Desktop/For_Fun/QMT/

// Script in order to initialize the database on disk. In theory, should provide DISK_SIZE (default to 1MB), NUM_PAGES (default to 64), NUM_SWAP_PAGES (I dunno), NUM_SHARDS (work on later, default to 1)

namespace fs = std::filesystem;

enum input_mode{
    SIZE_DISK,
    PAGES_NUM,
    SWAP_PAGES, // work on later
    SHARDS_NUM // work on later
};

int get_user_integer(int default_value, input_mode mode){
    int return_value = default_value;
    std::string return_value_str = "";
    if(mode == SIZE_DISK){
        std::cout << "Enter the size of the disk (bytes) and ensure that it is divisible by 512 (default is 1MB): ";
    }
    else if(mode == PAGES_NUM){
        std::cout << "Enter the number of pages to be stored in memory, each page is 512 B (default is 64): ";
    }
    else {
        std::cout << "Enter a random number: ";
    }
    std::getline(std::cin, return_value_str);
    if(return_value_str.size() > 0){
        try{
            return_value = std::stoi(return_value_str);
            if(mode == SIZE_DISK){
                while(return_value % 512 != 0){
                    std::cout << "Please enter a disk size that is divisible by 512: ";
                    std::getline(std::cin, return_value_str);
                    try{
                        return_value = std::stoi(return_value_str);
                    }
                    catch(...){
                        std::cout << "Entered value of " << return_value_str << " is not a valid number. Defaulting to default value of " << default_value << std::endl;
                        return_value = default_value;
                    }
                }
            }
        }
        catch(...){
            std::cout << "Entered value of " << return_value_str << " is not a valid number. Defaulting to default value of " << default_value << std::endl;
            return_value = default_value;
        }
    }

    std::cout << "The used value will be " << return_value << std::endl;

    return return_value;
}

int main(){

    std::string config_prefix = "configs/";
    std::string config_name = "";
    // prompt the user for each parameter, and write them all out to a specified config path
    std::cout << "Enter the name for the config file: ";
    std::getline(std::cin, config_name);
    while(config_name.size() == 0){
        std::cout << "Please enter a valid configuration name: ";
        std::getline(std::cin, config_name);
    }

    int disk_size = get_user_integer(1048576, SIZE_DISK);
    int num_pages = get_user_integer(64, PAGES_NUM);
    int num_swap_pages = 0;
    int num_shards = 1;
    

    std::string full_path = config_prefix + config_name;
    std::cout << full_path << std::endl;

    if (!fs::exists(config_prefix)) {
        fs::create_directories(config_prefix);
    }

    if(fs::exists(full_path)){
        std::cout << "Config already exists!\n";
        exit(1);
    }
    else {
        std::ofstream file(full_path);
        file << disk_size << std::endl;
        file << num_pages << std::endl;
        file << num_swap_pages << std::endl;
        file << num_shards << std::endl;
        file << config_name << std::endl;
    }
}