#pragma once
#include <algorithm>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <cctype>
#include <unordered_map>
#include <unordered_set>
#include <set>

const uint32_t PAGE_SIZE = 512;
const uint32_t NUM_PAGES = 64;

struct Page {
    bool dirty_bit = 0;
    bool file_backed = 0; // file_backed pages will get evicted to disk, whereas non-file_backed will not?, or just evicted to a non-meaningful place to disk?
    uint32_t disk_block_number;
    uint32_t lru_value = 0;
    uint64_t virtual_addy;
    char page_contents[PAGE_SIZE];
};

extern uint64_t next_available_address;
extern std::unordered_map<uint64_t, Page> page_table;

uint64_t get_new_address();
void flush_buffer(uint64_t address);
uint64_t map_new_page(uint32_t disk_block);
void update_lru_bits(uint64_t used_address);
std::unordered_map<std::string, std::vector<uint32_t>> get_data_blocks(std::string tbl_name);
void read_disk_block_into_page(uint32_t disk_block, uint64_t page_address);

std::vector<char> convert_page_to_char(char page_contents[]);
std::vector<int> convert_page_to_int(char page_contents[]);
std::vector<double> convert_page_to_double(char page_contents[]);
std::vector<bool> convert_page_to_bool(char page_contents[]);
std::vector<std::string> convert_page_to_string(char page_contents[]);

void convert_char_to_page(const std::vector<char> &vectorized_page_contents, Page* page_ptr);
void convert_int_to_page(const std::vector<int> &vectorized_page_contents, Page* page_ptr);
void convert_double_to_page(const std::vector<double> &vectorized_page_contents, Page* page_ptr);
void convert_bool_to_page(const std::vector<bool> &vectorized_page_contents, Page* page_ptr);
void convert_string_to_page(const std::vector<std::string> &vectorized_page_contents, Page* page_ptr);
