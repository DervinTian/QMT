#include <iostream>
#include <fstream>
#include <cassert>

#include "globals.h"
#include "globals_disk.h"
#include "disk.h"
#include "ram.h"

uint64_t lru_address = 0;
uint64_t next_available_address = 0;
std::unordered_map<uint64_t, Page> page_table;
std::unordered_map<uint64_t, uint32_t> address_to_disk_block;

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
        if(pair.second.lru_value == 0){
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
        new_page.lru_value = page_table.size();
    } else {
        new_page.lru_value = NUM_PAGES - 1;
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
    }
    read_disk_block_into_page(new_page_ptr->disk_block_number, new_page_ptr->virtual_addy);
    std::cout << "This page has a virtual_addy of " << new_page_ptr->virtual_addy << " and a disk block number of " << new_page_ptr->disk_block_number << std::endl;
    return new_page_address;
}

void update_lru_bits(uint64_t used_address) {
    uint32_t threshold_lru_val = page_table[used_address].lru_value;
    for(auto &pair : page_table) {
        if(pair.first == used_address){
            continue;
        }
        if(pair.second.lru_value < threshold_lru_val){
            continue;
        }
        pair.second.lru_value--;
        if(pair.second.lru_value == 0){
            lru_address = pair.first;
        }
    }
    page_table[used_address].lru_value = page_table.size() - 1;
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

        new_page.lru_value = NUM_PAGES - 1;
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

std::vector<char> convert_page_to_char(char page_contents[]){

    std::vector<char> char_vector;

    // First 2 bytes represent the size of the number of bytes of actual content, so can concate using bitwise OR |
    size_t size = (static_cast<unsigned char>(page_contents[0]) << 8)
          | static_cast<unsigned char>(page_contents[1]);
    
    for(int i = 0; i < size; ++i){
        char value = page_contents[i + 2];
        if(value == 0){
            continue;
        }
        char_vector.push_back(value);
    }

    return char_vector;
}

std::vector<std::string> convert_page_to_string(char page_contents[]){
    std::vector<std::string> str_vector;

    // First 2 bytes represent the size of the number of bytes of actual content, so can concate using bitwise OR |
    size_t size = (static_cast<unsigned char>(page_contents[0]) << 8)
          | static_cast<unsigned char>(page_contents[1]);
        
    if(size > PAGE_SIZE){
        exit_with_error(DISK_UNBOUND, std::to_string(size));
    }

    if(size < 2) {
        // This means that the block is uninitialized, so just reutrn a blank vector
        return str_vector;
    }
    
    std::string temp_string;
    for(int i = 0; i < size - 2; ++i){
        char value = page_contents[i + 2];
        if(value == 0){
            if(temp_string.size() > 0){
                str_vector.push_back(temp_string);
            }
            temp_string.clear();
            continue;
        }
        temp_string.push_back(value);
    }

    return str_vector;
}

// This function is called after a write, to reflect the write into the page
void convert_string_to_page(const std::vector<std::string> &vectorized_page_contents, Page* page_ptr){
    size_t num_bytes_used = 2;
    int running_page_idx = 2;
    for(int i = 0; i < vectorized_page_contents.size(); ++i){
        num_bytes_used += vectorized_page_contents[i].size() + 1;
        for(int j = 0; j < vectorized_page_contents[i].size(); ++j){
            page_ptr->page_contents[running_page_idx] = vectorized_page_contents[i][j];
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

std::vector<int> convert_page_to_int(char page_contents[]){
    std::vector<int> int_vector;

    // First 2 bytes represent the size of the number of bytes of actual content, so can concate using bitwise OR |
    size_t size = (static_cast<unsigned char>(page_contents[0]) << 8)
          | static_cast<unsigned char>(page_contents[1]);
        
    if(size > PAGE_SIZE){
        exit_with_error(DISK_UNBOUND, std::to_string(size));
    }

    if(size < 2) {
        // This means that the block is uninitialized, so just reutrn a blank vector
        return int_vector;
    }
    
    std::string temp_string;
    for(int i = 0; i < size - 2; ++i){
        char value = page_contents[i + 2];
        if(value == 0){
            if(temp_string.size() > 0){
                int_vector.push_back(std::stoi(temp_string));
            }
            temp_string.clear();
            continue;
        }
        temp_string.push_back(value);
    }

    return int_vector;
}