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

#include "globals.h"

const uint32_t PAGE_SIZE = 512;
extern uint32_t NUM_PAGES; // Need to pin one page, the config page that holds the metadata for the disk_size and all that

struct Page {
    bool dirty_bit = 0;
    bool pinned_bit = 0;
    bool file_backed = 0; // file_backed pages will get evicted to disk, whereas non-file_backed will not?, or just evicted to a non-meaningful place to disk?
    uint64_t disk_block_number;
    uint32_t lru_value = 0;
    uint64_t virtual_addy;
    char page_contents[PAGE_SIZE];
};

extern std::unordered_set<uint64_t> swap_disk_blocks;
extern std::unordered_map<uint64_t, uint64_t> disk_block_to_address;

void set_num_pages(uint32_t num_pages);
void get_swap_blocks();
uint64_t get_new_address();
void flush_buffer(uint64_t address);
uint64_t map_new_page(uint64_t disk_block);
void update_lru_bits(uint64_t used_address);
std::unordered_map<std::string, std::vector<uint64_t>> get_data_blocks(std::string tbl_name);
void read_disk_block_into_page(uint64_t disk_block, uint64_t page_address);
Page* get_page(uint64_t page_address);

void modify_byte_in_page(Page *page_ptr, uint32_t byte_offset, char value);
void pin_page(uint64_t address);
uint64_t initialize_config_page(std::string config_path, config_details &session_config);

void print_out_state_bits();

std::vector<cmp_object> vectorize_page(char page_contents[], std::string type);
void convert_vector_to_raw(const std::vector<cmp_object> &vectorized_page_contents, Page* page_ptr);
