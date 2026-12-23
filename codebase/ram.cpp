#include <iostream>
#include <fstream>
#include <cassert>

#include "globals.h"
#include "globals_disk.h"
#include "disk.h"
#include "ram.h"

uint64_t next_available_address = 0;
std::unordered_map<uint64_t, Page> page_table;

uint64_t get_new_address(){
    uint64_t return_address = next_available_address;
    next_available_address++;
    return return_address;
}

// helper function to handle the eviction logic and getting the page table setup for a new page to be entered in
uint64_t get_new_page(){
    if(page_table.size() < NUM_PAGES){
        Page new_page;
        uint64_t new_virtual_addy = get_new_address();
        new_page.virtual_addy = new_virtual_addy;
        page_table[new_virtual_addy] = new_page;
        return new_virtual_addy;
    } else {
        std::cout << "I'mn working on it rn\n";
        return 0;
    }
}

void flush_buffer(uint64_t address) {
    std::fstream disk(VM_DISK, std::ios::binary | std::ios::in | std::ios::out);
    Page flush_page = page_table[address];

    int block_byte_offset = flush_page.disk_block_number * BLOCK_SIZE;

    disk.seekp(block_byte_offset);

    disk.write(flush_page.page_contents, PAGE_SIZE);
    return;
}

uint64_t map_new_page(uint32_t disk_block) {
    uint64_t new_page_address = get_new_page();
    Page* new_page_ptr = &page_table[new_page_address];
    new_page_ptr->disk_block_number = disk_block;
    if(disk_block != 0){
        new_page_ptr->file_backed = 1;
    }
    return new_page_address;
}

void update_lru_bits(uint64_t used_address) {
    return;
}

std::unordered_map<std::string, std::vector<uint32_t>> get_data_blocks(std::string tbl_name){
    inode root_inode;
    read_block_to_inode(root_inode, 0);
    std::unordered_map<std::string, std::vector<uint32_t>> column_data_blocks;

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

void read_disk_block_into_page(uint32_t disk_block, uint64_t page_address) {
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