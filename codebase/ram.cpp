#include <iostream>
#include <fstream>
#include <cassert>

#include "globals.h"
#include "globals_disk.h"
#include "disk.h"
#include "ram.h"

namespace fs = std::filesystem;

uint32_t NUM_PAGES = 64;

static uint64_t lru_address = 0;
static int num_pinned_pages = 0;
static uint64_t next_available_address = 0;
static std::unordered_map<uint64_t, Page> page_table;
static std::unordered_map<uint64_t, uint64_t> address_to_disk_block;
std::unordered_set<uint64_t> swap_disk_blocks;

// Used for the disk to be able to see which address it should pull into
std::unordered_map<uint64_t, uint64_t> disk_block_to_address;

void set_num_pages(uint32_t num_pages){
    NUM_PAGES = num_pages;
}

void print_out_state_bits(){
    for(auto &pair : page_table){
        std::cout << "The virtual address of " << pair.first << " has an lru value of " << pair.second.lru_value << " and has dirty bit of " << pair.second.dirty_bit << std::endl;
    }
}

uint64_t get_new_address(){
    uint64_t return_address = next_available_address;
    next_available_address++;
    return return_address;
}

void get_swap_blocks(){
    std::unordered_set<uint64_t> swap_blocks;
    for(int i = 1; i < SWAP_BLOCKS; ++i){
        swap_blocks.insert(i);
    }
    swap_disk_blocks = swap_blocks;
}

void flush_buffer(uint64_t address) {
    std::fstream disk(VM_DISK, std::ios::binary | std::ios::in | std::ios::out);
    Page flush_page = page_table[address];

    if(flush_page.dirty_bit){
        int block_byte_offset = flush_page.disk_block_number * BLOCK_SIZE;

        disk.seekp(block_byte_offset);

        disk.write(flush_page.page_contents, PAGE_SIZE);
    }

    return;
}

void evict_lru_address(){
    std::cout << "The lru_address that we are evicting is " << lru_address << std::endl;
    Page* evict_page = &page_table[lru_address];
    flush_buffer(evict_page->virtual_addy);

    page_table.erase(lru_address);
    
    // Now that we have removed the least recently used page, need to shift all lru bits currently in the page table down by 1
    for(auto &pair : page_table){
        pair.second.lru_value--;
        if(pair.second.lru_value == 0 && !pair.second.pinned_bit){
            lru_address = pair.first;
        }
    }
}

// helper function to handle the eviction logic and getting the page table setup for a new page to be entered in
uint64_t get_new_page(){
    Page new_page;
    uint64_t new_virtual_addy = get_new_address();
    new_page.virtual_addy = new_virtual_addy;
    if(page_table.size() < NUM_PAGES){
        new_page.lru_value = page_table.size() - num_pinned_pages;
    } else {
        new_page.lru_value = NUM_PAGES - num_pinned_pages - 1;
        evict_lru_address();
    }
    page_table[new_virtual_addy] = new_page;
    return new_virtual_addy;
}

uint64_t map_new_page(uint64_t disk_block) {
    uint64_t new_page_address = get_new_page();
    Page* new_page_ptr = &page_table[new_page_address];
    new_page_ptr->disk_block_number = disk_block;
    address_to_disk_block[new_page_address] = disk_block;
    if(disk_block != 0){
        new_page_ptr->file_backed = 1;
        read_disk_block_into_page(new_page_ptr->disk_block_number, new_page_ptr->virtual_addy);
        disk_block_to_address[disk_block] = new_page_address;
    } else {
        uint64_t swap_block_num = *swap_disk_blocks.begin();
        new_page_ptr->disk_block_number = swap_block_num;
        new_page_ptr->file_backed = 0;
        address_to_disk_block[new_page_address] = swap_block_num;
        disk_block_to_address[swap_block_num] = new_page_address;
        for(int i = 0; i < PAGE_SIZE; ++i){
            new_page_ptr->page_contents[i] = 0;
        }
    }
    std::cout << "This page has a virtual_addy of " << new_page_ptr->virtual_addy << " and a disk block number of " << new_page_ptr->disk_block_number << std::endl;
    return new_page_address;
}

void update_lru_bits(uint64_t used_address) {

    if(page_table[used_address].pinned_bit){
        return; // No need to update lru if we just accessed a pinned page
    }

    uint32_t threshold_lru_val = page_table[used_address].lru_value;
    for(auto &pair : page_table) {
        if(pair.first == used_address){
            continue;
        }
        if(pair.second.lru_value < threshold_lru_val){
            continue;
        }
        pair.second.lru_value--;
        if(pair.second.lru_value == 0 && !pair.second.pinned_bit){
            lru_address = pair.first;
        }
    }
    page_table[used_address].lru_value = page_table.size() - num_pinned_pages - 1;
    return;
}

std::unordered_map<std::string, std::vector<uint64_t>> get_data_blocks(std::string tbl_name){
    inode root_inode;
    read_block_to_inode(root_inode, 0);
    std::unordered_map<std::string, std::vector<uint64_t>> column_data_blocks;

    for(int i = 0; i < root_inode.size; ++i){
        std::vector<column_entries> block_col_entries;
        read_block_to_col_entries(block_col_entries, root_inode.blocks[i]);

        for(int j = 0; j < NUM_COL_ENTRIES; ++j){
            inode file_inode;
            if(block_col_entries[j].inode_blocknum == 0){
                break;
            }
            read_block_to_inode(file_inode, block_col_entries[j].inode_blocknum);

            if(file_inode.tbl_col_name != tbl_name){
                continue;
            }
            
            for(int k = 0; k < file_inode.size; ++k){
                std::vector<column_entries> inner_col_entries;
                read_block_to_col_entries(inner_col_entries, file_inode.blocks[k]);

                for(int l = 0; l < NUM_COL_ENTRIES; ++l){
                    inode column_inode;
                    if(inner_col_entries[l].inode_blocknum == 0){
                        break;
                    }
                    read_block_to_inode(column_inode, inner_col_entries[l].inode_blocknum);

                    for(int m = 0; m < column_inode.size; ++m){
                        column_data_blocks[column_inode.tbl_col_name].push_back(column_inode.blocks[m]);
                    }
                }
            }
        }
    }
    return column_data_blocks;
}

void read_disk_block_into_page(uint64_t disk_block, uint64_t page_address) {
    std::fstream disk(VM_DISK, std::ios::binary | std::ios::in | std::ios::out);
    int block_byte_offset = disk_block * BLOCK_SIZE;
    disk.seekg(block_byte_offset);

    char block[PAGE_SIZE];
    disk.read(block, PAGE_SIZE);

    Page* page_ptr = &page_table[page_address];
    for(int i = 0; i < PAGE_SIZE; ++i){
        page_ptr->page_contents[i] = block[i];
    }
    return;
}

Page* get_page(uint64_t page_address){
    if(page_table.find(page_address) != page_table.end()){
        update_lru_bits(page_address);
    } else{
        std::cout << "Getting a page back from the disk with address of " << page_address << std::endl;
        if(address_to_disk_block.find(page_address) == address_to_disk_block.end()){
            exit_with_error(VIRTUAL_ADDR_UNKNOWN, std::to_string(page_address));
        }
        uint64_t associated_disk_block = address_to_disk_block[page_address];
        Page new_page;
        new_page.virtual_addy = page_address;
        new_page.disk_block_number = associated_disk_block;
        new_page.file_backed = 1;
        new_page.dirty_bit = 0;

        new_page.lru_value = NUM_PAGES - num_pinned_pages - 1;
        evict_lru_address();

        page_table[page_address] = new_page;
        read_disk_block_into_page(associated_disk_block, page_address);
    }
    return &page_table[page_address];
}

void modify_byte_in_page(Page *page_ptr, uint32_t byte_offset, char value){
    page_ptr->page_contents[byte_offset] = value;
    page_ptr->dirty_bit = 1;
    update_lru_bits(page_ptr->virtual_addy);
}

void pin_page(uint64_t address){
    num_pinned_pages++;
    update_lru_bits(address); // allows us to pin a page after we initialize it, and keeps the lru bits in order
    page_table[address].pinned_bit = 1;
    std::cout << "Pinned page " << address << std::endl;
}

uint64_t initialize_config_page(std::string config_path, config_details &session_config){
    uint64_t config_address = map_new_page(0);
    Page* page = get_page(config_address);

    if(!fs::exists(config_path)){
        exit_with_error(NULL_CONFIG, config_path);
    }

    std::ifstream config_file(config_path);
    std::string str_value;
    int line_num = 1;
    int int_value = 0;
    int running_idx = 0;
    while(std::getline(config_file, str_value)){
        if(line_num < 5){
            int_value = std::stoi(str_value);
            if(line_num == 1){
                session_config.disk_size = int_value;
            }
            else if(line_num == 2){
                session_config.num_pages = int_value;
            }
            else if(line_num == 3){
                session_config.swap_blocks = int_value;
            }
            else if(line_num == 4){
                session_config.num_shards = int_value;
            }
            else if(line_num == 5){
                session_config.disk_prefix = str_value;
            }
        }

        for(int i = 0; i < str_value.size(); ++i){
            page->page_contents[running_idx] = str_value[i];
            running_idx++;
        }
        page->page_contents[running_idx] = '\0';
        running_idx++;
        line_num++;
    }
    return config_address;
}

std::vector<cmp_object> vectorize_page(char page_contents[], std::string type){
    std::vector<cmp_object> result_vector;

    // First 2 bytes represent the size of the number of bytes of actual content, so can concate using bitwise OR |
    size_t size = (static_cast<unsigned char>(page_contents[0]) << 8)
          | static_cast<unsigned char>(page_contents[1]);
        
    if(size > PAGE_SIZE){
        exit_with_error(DISK_UNBOUND, std::to_string(size));
    }

    if(size < 2) {
        // This means that the block is uninitialized, so just reutrn a blank vector
        return result_vector;
    }
    
    std::string temp_string;
    for(int i = 0; i < size - 2; ++i){
        char value = page_contents[i + 2];
        if(value == 0){
            if(temp_string.size() > 0){
                cmp_object temp_object;
                if(type == "char"){
                    temp_object.param_char = temp_string[0];
                    temp_object.type = CHAR;
                }
                else if(type == "string"){
                    temp_object.param_string = temp_string;
                    temp_object.type = STRING;
                }
                else if(type == "int"){
                    temp_object.param_int = std::stoi(temp_string);
                    temp_object.type = INT;
                }
                else if(type == "double"){
                    temp_object.param_double = std::stod(temp_string);
                    temp_object.type = DOUBLE;
                }
                else if(type == "bool"){
                    temp_object.param_bool = (temp_string == "true") ? true : false;
                    temp_object.type = BOOL;
                }
                else{
                    exit_with_error(UNKNOWN_TYPE, type);
                }
                result_vector.push_back(temp_object);
            }
            temp_string.clear();
            continue;
        }
        temp_string.push_back(value);
    }

    return result_vector;
}

void convert_vector_to_raw(const std::vector<cmp_object> &vectorized_page_contents, Page* page_ptr){
    size_t num_bytes_used = 2;
    int running_page_idx = 2;
    for(int i = 0; i < vectorized_page_contents.size(); ++i){
        std::string write_string = "";
        cmp_object_type page_type = vectorized_page_contents[i].type;
        if(page_type == CHAR){
            write_string = std::to_string(vectorized_page_contents[i].param_char);
        }
        else if(page_type == STRING){
            write_string = vectorized_page_contents[i].param_string;
        }
        else if(page_type == INT){
            write_string = std::to_string(vectorized_page_contents[i].param_int);
        }
        else if(page_type == DOUBLE){
            write_string = std::to_string(vectorized_page_contents[i].param_double);
        }
        else if(page_type == BOOL){
            write_string = (vectorized_page_contents[i].param_bool) ? "true" : "false";
        }
        num_bytes_used += write_string.size() + 1;
        for(int j = 0; j < write_string.size(); ++j){
            page_ptr->page_contents[running_page_idx] = write_string[j];
            running_page_idx++;
        }
        page_ptr->page_contents[running_page_idx] = '\0';
        running_page_idx++;
    }

    unsigned char first_byte  = (num_bytes_used >> 8) & 0xFF;
    unsigned char second_byte = num_bytes_used & 0xFF;

    page_ptr->page_contents[0] = first_byte;
    page_ptr->page_contents[1] = second_byte;

    page_ptr->dirty_bit = 1;

    update_lru_bits(page_ptr->virtual_addy);
}