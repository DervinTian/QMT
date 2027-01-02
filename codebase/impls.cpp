#include <algorithm>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <cctype>
#include <bitset>
#include <unordered_set>
#include <unordered_map>
#include <cassert>

// Comment these out when coding, un comment to test run
#include <fstream>
#include <filesystem>
namespace fs = std::filesystem;

#include "interpreter.h"
#include "fill_args.h"
#include "globals.h"
#include "globals_disk.h"
#include "disk.h"
#include "ram.h"

/*
Implementation for the SELECT function
Arguments:
    - arguments: contains tbl_name, selection columns, and additional data structures for additional constraints
*/
void select_qmt(const cmd_args &arguments){
    std::cout << "Running select implementation, can fill out semantics later\n";

    bool join = false;
    bool order = false;

    // vector to hold all the different additional constraints, like WHERE clauses and stuff
    std::unordered_map<std::string, std::vector<select_additional_args>> where_additional_args;
    std::vector<select_additional_args> join_additional_args;
    std::vector<select_additional_args> order_additional_args;

    std::vector<std::string> additional_cmd;
    select_additional_args add_args; // an auxillary variable to be used to populate the additional_args vector

    cmd_type curr_mode = NONE;
    cmd_type prev_mode = NONE;

    std::string prev_cmd_type;
    std::string cmd_type;

    // For any additional lines after the select statement, such as WHERE
    for(int i = 0; i < arguments.select.additionals.size(); ++i){
        prev_cmd_type = cmd_type;
        prev_mode = curr_mode;
        std::stringstream ss(arguments.select.additionals[i]);
        ss >> cmd_type;
        
        // lower-case the command to not worry about any weird camel-casing cases
        convert_to_lower_case(cmd_type);

        // Fill in the arguments for the specified keyword
        if(cmd_type == "where"){
            curr_mode = WHERE;
        }
        else if(cmd_type == "join"){
            curr_mode = JOIN;
            join = true;
        }
        else if(cmd_type == "order"){
            curr_mode = ORDER;
            order = true;
        }

        if(prev_mode == curr_mode){
            additional_cmd.push_back(arguments.select.additionals[i]);
        }
        else if(prev_mode == NONE){
            additional_cmd.push_back(arguments.select.additionals[i]);
        }
        else if(prev_mode != curr_mode){
            // for the command, in the future there will be more than just where, fill in those arguments
            try{
                fill_in_additional_cmds[prev_cmd_type](additional_cmd, add_args);
                additional_cmd.clear();

                if(prev_mode == WHERE){
                    std::string left_tbl_name = split_table_column(add_args.where.lhs_expression).first;
                    where_additional_args[left_tbl_name].push_back(add_args);
                }
                else if(prev_mode == JOIN){
                    join_additional_args.push_back(add_args);
                }
                else if(prev_mode == ORDER){
                    order_additional_args.push_back(add_args);
                }
            }
            catch(...){
                exit_with_error(UNKNOWN_CMD, cmd_type);
            }
            additional_cmd.push_back(arguments.select.additionals[i]);
        }
        else{
            exit_with_error(UNKNOWN_CMD, cmd_type);
        }

        executing_line_num++; // essentially we just processed a where statement, so add an extra new line
    }

    try{

        if(curr_mode == WHERE){
            fill_in_additional_cmds["where"](additional_cmd, add_args);
            where_additional_args[add_args.where.tbl_name].push_back(add_args);
            for(auto &pair : arguments.select.table_columns){
                where_additional_args[pair.first].push_back(add_args);
            }
        }
        else if(curr_mode == JOIN){
            fill_in_additional_cmds["join"](additional_cmd, add_args);
            join_additional_args.push_back(add_args);
        }
        else if(curr_mode == ORDER){
            fill_in_additional_cmds["order"](additional_cmd, add_args);
            order_additional_args.push_back(add_args);
        }
        additional_cmd.clear();
    }
    catch(const std::bad_function_call& e){}
    catch(...){
        std::cerr << "Caught exception" << std::endl;
    }

    std::string smaller_table_size_name;
    int smallest_table_so_far = INT_MAX;
    for(auto &pair : arguments.select.table_columns){
        std::string tbl_name = pair.first;
        std::string binary_row_count;
        if(!table_exists(tbl_name)){
            exit_with_error(NULL_TABLE, pair.first);
        }
        
        int num_blocks_used = 0;
        std::vector<int> table_column_inodes = get_blocknums_for_all_cols_in_tbl(tbl_name, SESSION_USER);
        num_blocks_used += table_column_inodes.size();

        for(int q = 0; q < table_column_inodes.size(); ++q){
            int curr_col_inode_blocknum = table_column_inodes[q];

            inode col_inode;
            read_block_to_inode(col_inode, curr_col_inode_blocknum);

            std::vector<int> column_blocks = get_blocknums_for_col(tbl_name, col_inode.tbl_col_name, SESSION_USER);
            num_blocks_used += column_blocks.size();
        }

        if(num_blocks_used < smallest_table_so_far){
            smallest_table_so_far = num_blocks_used;
            smaller_table_size_name = tbl_name;
        }

    }

    if(!table_exists(smaller_table_size_name)){
        exit_with_error(NULL_TABLE, smaller_table_size_name);
    }

    int num_cols = 0;
    std::vector<uint64_t> schema_page_addresses = read_schema(smaller_table_size_name, num_cols);
    std::vector<std::vector<std::string>> schema = vectorize_schema_from_page(schema_page_addresses, num_cols);

    // Create a mapping to find which attribute goes to which column index
    std::unordered_map<std::string, int> attr_to_idx_mapping;
    for(size_t i = 0; i < schema[0].size(); ++i){
        attr_to_idx_mapping[schema[0][i]] = i;
    }

    // Read in the table into memory with the given constraints, to try and reduce on the memory load
    std::vector<std::vector<std::string>> table = from_qmt(smaller_table_size_name, where_additional_args[smaller_table_size_name], arguments.select);

    // std::cout << table.size() << " " << table[0].size() << std::endl;
    // for(int i = 0; i < table.size(); ++i){
    //     for(int j = 0; j < table[i].size(); ++j){
    //         std::cout << table[i][j] << " ";
    //     }
    //     std::cout << std::endl;
    // }


    executing_line_num++; // Update because we actually are executing the FROM keyword

    std::vector<std::vector<std::string>> result_table;
    std::vector<std::vector<std::string>> result_schema;

    if(!join){ 
        result_schema.push_back(std::vector<std::string>{});
        result_schema.push_back(std::vector<std::string>{});

        // If they select all columns, then just display everything
        if(arguments.select.sel_columns.size() == 1 && arguments.select.sel_columns[0] == "*"){
            if(order){
                table = order_qmt(order_additional_args, table, schema);
            }

            // Write these results to an intermediate buffer, so that we can chain results together from one to another
            intermediate_results.buffer_table = table;
            intermediate_results.buffer_table_schema = schema;

            display_in_memory_table(table, schema);
            return;
        }

        // Otherwise, just show the columns that were specified
        for(size_t i = 0; i < arguments.select.sel_columns.size(); ++i){
            result_table.push_back(table[attr_to_idx_mapping[arguments.select.sel_columns[i]]]);
            result_schema[0].push_back(schema[0][attr_to_idx_mapping[arguments.select.sel_columns[i]]]);
            result_schema[1].push_back(schema[1][attr_to_idx_mapping[arguments.select.sel_columns[i]]]);
        }

    }
    else{

        std::string join_result_schema;

        std::vector<std::vector<std::string>> filtered_schema;
        filtered_schema.push_back(std::vector<std::string>{});
        filtered_schema.push_back(std::vector<std::string>{});

        std::unordered_set<std::string> smaller_table_column_names = arguments.select.table_columns.at(smaller_table_size_name);
        // Otherwise, just show the columns that were specified
        for(auto &column_name : smaller_table_column_names){
            filtered_schema[0].push_back(schema[0][attr_to_idx_mapping[column_name]]);
            filtered_schema[1].push_back(schema[1][attr_to_idx_mapping[column_name]]);
        }

        table.clear();

        for(int i = 0; i < join_additional_args.size(); ++i){
            result_table = join_qmt(arguments.select, join_additional_args[i], where_additional_args, join_result_schema);
        }

        result_schema = vectorize_schema(join_result_schema);

    }

    if(order){
        result_table = order_qmt(order_additional_args, result_table, result_schema);
    }

    // Write these results to an intermediate buffer, so that we can chain results together from one to another
    intermediate_results.buffer_table = result_table;
    intermediate_results.buffer_table_schema = result_schema;

    // Print it out
    display_in_memory_table(result_table, result_schema);

    std::cout << "Finished running select implementation\n";
    return;

}

/*
Implementation for the INSERT function
Arguments:
    - arguments: contains tbl_name, and values to be inserted
*/
void insert_qmt(const cmd_args &arguments){
    std::cout << "Running insert implementation, can fill out semantics later\n";
    executing_line_num++; // update the execution line number

    // Check to make sure that all the names and paths are valid

    if(!valid_table(arguments.insert.tbl_name)){
        exit_with_error(INVALID_TABLENAME, arguments.insert.tbl_name);
    }

    if(!table_exists(arguments.insert.tbl_name)){
        exit_with_error(NULL_TABLE, arguments.insert.tbl_name);
    }

    std::vector<int> all_columns_in_tbl = get_blocknums_for_all_cols_in_tbl(arguments.insert.tbl_name, SESSION_USER);

    assert(all_columns_in_tbl.size() == arguments.insert.values.size());

    for(int i = 0; i < all_columns_in_tbl.size(); ++i){
        inode col_inode;
        read_block_to_inode(col_inode, all_columns_in_tbl[i]);

        std::vector<int> column_blocknums = get_blocknums_for_col(arguments.insert.tbl_name, col_inode.tbl_col_name, SESSION_USER);

        // Go to the last block and add the name there right?
        int final_block = column_blocknums[column_blocknums.size() - 1];

        cmp_object insert_obj;
        if(!strcmp(col_inode.col_type, "string")){
            insert_obj.type = STRING;
            insert_obj.param_string = arguments.insert.values[i];
        }
        else if(!strcmp(col_inode.col_type, "char")){
            insert_obj.type = CHAR;
            insert_obj.param_char = arguments.insert.values[i][0];
        }
        else if(!strcmp(col_inode.col_type, "int")){
            insert_obj.type = INT;
            insert_obj.param_int = std::stoi(arguments.insert.values[i]);
        }
        else if(!strcmp(col_inode.col_type, "double")){
            insert_obj.type = DOUBLE;
            insert_obj.param_double = std::stod(arguments.insert.values[i]);
        }
        else if(!strcmp(col_inode.col_type, "bool")){
            insert_obj.type = BOOL;
            if(arguments.insert.values[i] == "true"){
                insert_obj.param_bool = true;
            }
            else{
                insert_obj.param_bool = false;
            }
        }
        write_qmt_disk(final_block, SESSION_USER, insert_obj, 'a');
    }

    return;
}

/*
Implementation for the CREATE function
Arguments:
    - arguments: contains tbl_name to be created
*/
void create_qmt(const cmd_args &arguments){
    std::cout << "Running create implementation, can fill out semantics later\n";
    executing_line_num++; // update the execution line number

    /*
    TODO: Add error checking functions for our custom disk
    */

    // Check to make sure that all the names and paths are valid

    std::string tbl_name = arguments.create.tbl_name;

    if(!valid_table(tbl_name)){
        exit_with_error(INVALID_TABLENAME, tbl_name);
    }

    if(table_exists(tbl_name)){
        exit_with_error(NULL_TABLE, tbl_name);
    }

    // // If there is an additional parameter, which would be the FROM to specify a certain .csv file to read in from
    // if(arguments.create.additionals.size() > 0){
    //     std::vector<select_additional_args> constraints;
    //     for(size_t x = 0; x < arguments.create.additionals.size(); ++x){
    //         std::stringstream ss(arguments.create.additionals[x]);
    //         std::string cmd_type;
    //         ss >> cmd_type;
            
    //         convert_to_lower_case(cmd_type);
    //         select_additional_args add_args;

    //         fill_in_additional_cmds[cmd_type](arguments.create.additionals, add_args);
            
    //         // If we are executing a FROm command go here
    //         if(add_args.curr_type == FROM){
    //             std::vector<std::vector<std::string>> in_memory_table;
    //             std::string csv_tbl_name;
    //             size_t pos = add_args.from.data_source.rfind('/'); // find the last /, after that will be the table name
    //             for(size_t q = pos + 1; q < add_args.from.data_source.size() - 4; ++q){ // omit the last .csv part of it
    //                 csv_tbl_name += add_args.from.data_source[q];
    //             }

    //             // There shouldn't be a schema since we are creating it from scratch
    //             if(!fs::exists(schema_path)){
    //                 std::vector<std::string> column_names;
    //                 std::ifstream csv_file(add_args.from.data_source);
    //                 std::string header;

    //                 std::getline(csv_file, header); // get the top line
    //                 std::stringstream header_ss(header);
    //                 std::string attr;
    //                 if(add_args.from.header){ // if there is a header, that top line is the header
    //                     while(std::getline(header_ss, attr, ',')){
    //                         column_names.push_back(attr); // add that to our column names, representing our table schema
    //                     }
    //                 }
    //                 else{ // if there was no header, we can use the top line to count how many columns we need to create
    //                     std::string tmp_col_name = "column";
    //                     int counter = 1;
    //                     while(std::getline(header_ss, attr, ',')){
    //                         column_names.push_back(tmp_col_name + std::to_string(counter)); // make temporary column names, like column1 if no header given
    //                         counter++;
    //                     }
    //                 }

    //                 // Since csv files do not really come with the type, just assume everything is a string type as a default
    //                 std::string schema_line;
    //                 for(size_t col = 0; col < column_names.size(); ++col){
    //                     schema_line += column_names[col] + "_string,";
    //                 }

    //                 // write out the newly created schema to the schema path
    //                 std::ofstream schema_file(schema_path);
    //                 schema_file << schema_line << '\n';
    //                 schema_file.close();
    //             }
    //             else{
    //                 exit_with_error(SCHEMA_EXISTS, csv_tbl_name);
    //             }

    //             // Now that we have a schema, read in the table from the data source
    //             in_memory_table = from_qmt(add_args.from.data_source, constraints, arguments.select);

    //             // Write the table according to what we read
    //             write_table_to_disk(in_memory_table, arguments.create.tbl_name);
    //         }

    //         // updating our PC essentially to move to the next line to interpret
    //         executing_line_num++;
    //     }

    // }
    // else{
    //     // Create a blank table in the virtual disk with the given table name
    //     create_qmt_disk(tbl_name, SESSION_USER);
    // }

    create_qmt_disk(tbl_name, SESSION_USER);

    return;

}

/*
Implementation for the UPDATE function. Allows the user to modify the table.
Arguments:
    - arguments: contains tbl_name, the set values that we want to set, and any constraints for the table
*/
void update_qmt(const cmd_args &arguments){
    std::cout << "Running update implementation, can fill out semantics later\n";
    executing_line_num++;

    // Check to make sure that all the names and paths are valid

    if(!valid_table(arguments.update.tbl_name)){
        exit_with_error(INVALID_TABLENAME, arguments.update.tbl_name);
    }

    if(!table_exists(arguments.update.tbl_name)){
        exit_with_error(NULL_TABLE, arguments.update.tbl_name);
    }

    // Similar to the SELECt keyword, need to keep track of what constraints there are on the UPDATE clause
    std::unordered_map<std::string, std::vector<select_additional_args>> where_additional_args;
    std::vector<std::string> aux_additional_args;
    select_additional_args add_args;

    cmd_type prev_mode = NONE;
    cmd_type curr_mode = NONE;

    std::string prev_cmd_type;
    std::string cmd_type;

    // For any additional lines after the select statement, such as WHERE
    for(int i = 0; i < arguments.update.additionals.size(); ++i){
        prev_mode = curr_mode;
        std::stringstream ss(arguments.update.additionals[i]);
        ss >> cmd_type;
        
        convert_to_lower_case(cmd_type);

        // Fill in the arguments for the specified keyword, just where for now
        if(cmd_type == "where"){
            add_args.where.tbl_name = arguments.update.tbl_name;
            curr_mode = WHERE;
        }

        if(prev_mode == curr_mode){
            aux_additional_args.push_back(arguments.update.additionals[i]);
        }
        else if(prev_mode == NONE){
            aux_additional_args.push_back(arguments.update.additionals[i]);
        }
        else{
            // fill in the appropriate commands for that keyword
            fill_in_additional_cmds[prev_cmd_type](aux_additional_args, add_args);
            aux_additional_args.clear();

            if(curr_mode == WHERE){
                where_additional_args[add_args.where.tbl_name].push_back(add_args);
            }
            aux_additional_args.push_back(arguments.select.additionals[i]);
        }

        executing_line_num++;
    }

    fill_in_additional_cmds[cmd_type](aux_additional_args, add_args);
    if(curr_mode == WHERE){
        where_additional_args[add_args.where.tbl_name].push_back(add_args);
    }

    // Read in the schema
    int num_cols_tbl = 0;
    std::vector<uint64_t> schema_page_addresses = read_schema(arguments.update.tbl_name, num_cols_tbl);
    std::vector<std::vector<std::string>> schema = vectorize_schema_from_page(schema_page_addresses, num_cols_tbl);

    // Create a mapping to find which attribute goes to which column index, used later to find column_names and column_types
    std::unordered_map<std::string, int> attr_to_idx_mapping;
    for(size_t i = 0; i < schema[0].size(); ++i){
        attr_to_idx_mapping[schema[0][i]] = i;
    }

    // Read in the table the filtered results, so we know what to update
    std::vector<std::vector<std::string>> filetered_table = from_qmt(arguments.update.tbl_name, where_additional_args[arguments.update.tbl_name], arguments.select);
    std::unordered_set<std::string> filtered_results;
    std::unordered_set<size_t> columns_in_there;

    // Read in the entire table into memory, so that we can change the exact value from the original table to the new value
    std::vector<std::vector<std::string>> whole_table = from_qmt(arguments.update.tbl_name, std::vector<select_additional_args>{}, arguments.select);
    size_t num_cols = whole_table.size();

    if(filetered_table.size() > 0){
        // create a hash for the column, so that we can trace which entry in the filtered table goes with the original table
        std::string search_key;
        for (size_t col = 0; col < filetered_table[0].size(); col++) {
            for (size_t row = 0; row < filetered_table.size(); row++) {
                search_key += filetered_table[row][col] + '/';
            }
            filtered_results.insert(search_key);
        }
    }

    if(whole_table.size() == 0){
        exit_with_error(EMPTY_TABLE, "");
    }

    // For the original table, find which of those columns correspond to the filtered columns and keep track of them in the columns_in_there set
    for (size_t col = 0; col < whole_table[0].size(); col++) {
        std::string table_search_key;
        for (size_t row = 0; row < whole_table.size(); row++) {
            table_search_key += whole_table[row][col] + '/';
        }

        if(filtered_results.find(table_search_key) != filtered_results.end()){
            columns_in_there.insert(col);
        }
    }

    // For the values that we want to set, go through and set them in the original whole table
    for(int i = 0; i < arguments.update.set_values.size(); ++i){
        std::string col_name = arguments.update.set_values[i].first;
        std::string new_val = arguments.update.set_values[i].second;

        int attr_idx = attr_to_idx_mapping[col_name]; // find the index used to find the type and name

        std::string actual_type = schema[1][attr_idx];

        bool types_match = check_value_against_type[actual_type](new_val); // make sure to check that the types actually match up so that we can actually update it properly

        if(types_match){
            if(check_string(new_val) || check_char(new_val)){ // if it is a string or a char, then just trim off the "", or the ''
                new_val = new_val.substr(1, new_val.size() - 2);
            }
        }
        else{
            std::cout << "Value " << new_val << " does not match the type for column " << col_name << std::endl;
        }

        // go through the entire table, and for the rows that corresponded with the ones returned by the filter, change those values
        for(size_t x = 0; x < whole_table[attr_idx].size(); ++x){
            auto it = columns_in_there.find(x);
            if(it != columns_in_there.end()){
                whole_table[attr_idx][x] = new_val;
            }
        }

        executing_line_num++; // update to run the next line after the FROM
    }

    // write the result back to disk
    write_table_to_disk(whole_table, arguments.update.tbl_name);

    return;
}

/*
Implementation for the ALTER function. Allows the user to modify the table.
Arguments:
    - arguments: contains tbl_name, column name, and the column type to be inserted
        Supported keywords following alter include:
            - RENAME: rename the column
            - MODIFY: change the type of the column
*/
void alter_qmt(const cmd_args &arguments){
    std::cout << "Running alter implementation, can fill out semantics later\n";
    executing_line_num++; // update the execution line number

    if(!valid_table(arguments.alter.tbl_name)){
        exit_with_error(NULL_TABLE, arguments.alter.tbl_name);
    }

    if(!table_exists(arguments.alter.tbl_name)){
        exit_with_error(NULL_TABLE, arguments.alter.tbl_name);
    }

    // If we are renaming go here
    if(arguments.alter.rename == 1){
        std::cout << "Column to be modified is: " << arguments.alter.column_name << " and modify it to: " << arguments.alter.new_column_name << std::endl;
    }
    else if(arguments.alter.modify == 1){ // if we are modifying the column go here
        std::cout << "Column to be modified is: " << arguments.alter.column_name << " and modify it to: " << arguments.alter.new_column_type << std::endl;
    }

    // Create a schema if there doesn't exist one already

    inode root_inode;
    read_block_to_inode(root_inode, 0);
    std::string tbl_name = arguments.alter.tbl_name;
    inode tbl_inode;
    read_block_to_inode(tbl_inode, find_table_inode_block(root_inode, tbl_name));

    if(!column_exists(arguments.alter.tbl_name, arguments.alter.column_name)){
        exit_with_error(NULL_COLUMN, arguments.alter.tbl_name);
    }

    int old_column_name_blocknum = 0;
    bool found = false;
    std::vector<column_entries> new_block_col_entires;
    int new_block_col_entires_blocknum = 0;

    for(int i = 0; i < tbl_inode.size; ++i){
        std::vector<column_entries> block_col_entires;
        read_block_to_col_entries(block_col_entires, tbl_inode.blocks[i]);

        for(int j = 0; j < block_col_entires.size(); ++j){
            if(block_col_entires[j].inode_blocknum == 0){
                break;
            }

            if(block_col_entires[j].tbl_col_name == arguments.alter.column_name){
                old_column_name_blocknum = block_col_entires[j].inode_blocknum;

                if(arguments.alter.rename == 1){
                    for(int k = 0; k < arguments.alter.new_column_name.size(); ++k){
                        block_col_entires[j].tbl_col_name[k] = arguments.alter.new_column_name[k];
                    }
                    block_col_entires[j].tbl_col_name[arguments.alter.new_column_name.size()] = '\0';
                }
                else if(arguments.alter.modify == 1){ // if we are modifying the column go here
                    for(int k = 0; k < arguments.alter.new_column_type.size(); ++k){
                        block_col_entires[j].col_type[k] = arguments.alter.new_column_type[k];
                    }
                    block_col_entires[j].col_type[arguments.alter.new_column_type.size()] = '\0';
                }

                found = true;
                break;
            }
        }

        if(found){
            new_block_col_entires_blocknum = tbl_inode.blocks[i];
            new_block_col_entires = block_col_entires;
            break;
        }
    }

    if(!found){
        std::cout << "Never found the column somehow\n";
    }

    inode old_col_inode;
    read_block_to_inode(old_col_inode, old_column_name_blocknum);
    
    if(arguments.alter.rename == 1){
        for(int k = 0; k < arguments.alter.new_column_name.size(); ++k){
            old_col_inode.tbl_col_name[k] = arguments.alter.new_column_name[k];
        }
        old_col_inode.tbl_col_name[arguments.alter.new_column_name.size()] = '\0';
    }
    else if(arguments.alter.modify == 1){ // if we are modifying the column go here
        for(int k = 0; k < arguments.alter.new_column_type.size(); ++k){
            old_col_inode.col_type[k] = arguments.alter.new_column_type[k];
        }
        old_col_inode.col_type[arguments.alter.new_column_type.size()] = '\0';
    }

    write_col_entries_to_block(new_block_col_entires, new_block_col_entires_blocknum);
    write_inode_to_block(old_col_inode, old_column_name_blocknum);

    executing_line_num++; // update the execution line number

    return;
}

/*
Implementation for the ADDCOL function
Arguments:
    - arguments: contains tbl_name, column name, and the column type to be inserted
*/
void add_col_qmt(const cmd_args &arguments){
    std::cout << "Running addcol implementation, can fill out semantics later\n";
    executing_line_num++; // update the execution line number, once for the insert statement itself

    std::string tbl_name = arguments.add_cols.tbl_name;

    // Check to make sure that all the names and paths are valid

    if(!valid_table(arguments.add_cols.tbl_name)){
        exit_with_error(INVALID_TABLENAME, arguments.add_cols.tbl_name);
    }

    if(!table_exists(arguments.add_cols.tbl_name)){
        exit_with_error(NULL_TABLE, arguments.add_cols.tbl_name);
    }

    addcol_qmt_disk(arguments.add_cols.tbl_name, SESSION_USER, arguments.add_cols.column_name, arguments.add_cols.type);

    // In the case that we already have a populated table and then we want to add a new_col, just add in the default values for the new type for the existing rows
    // Above I defined the default values for each of the types

    cmp_object default_value_obj;

    if(arguments.add_cols.type == "string"){
        default_value_obj.param_string = str_default_value;
        default_value_obj.type = STRING;
    }
    else if(arguments.add_cols.type == "char"){
        default_value_obj.param_char = char_default_value;
        default_value_obj.type = CHAR;
    }
    else if(arguments.add_cols.type == "int"){
        default_value_obj.param_int = int_default_value;
        default_value_obj.type = INT;
    }
    else if(arguments.add_cols.type == "double"){
        default_value_obj.param_double = double_default_value;
        default_value_obj.type = DOUBLE;
    }
    else if(arguments.add_cols.type == "bool"){
        default_value_obj.param_bool = bool_default_value;
        default_value_obj.type = BOOL;
    }
    else{
        exit_with_error(UNKNOWN_TYPE, "");
    }

    // Need to find the total number of records in the table, and then insert into the new_column's data block(s) the number
    // of default values needed
    int num_records_in_table = 0;
    int new_col_inode_blocknum = 0;

    std::vector<int> all_cols_in_tbl = get_blocknums_for_all_cols_in_tbl(arguments.add_cols.tbl_name, SESSION_USER);
    for(int i = 0; i < all_cols_in_tbl.size(); ++i){
        int col_blocknum = all_cols_in_tbl[i];

        inode column_inode;
        read_block_to_inode(column_inode, col_blocknum);

        if(!strcmp(column_inode.tbl_col_name, tbl_name.c_str())){
            new_col_inode_blocknum = col_blocknum;
        }

        std::vector<int> column_blocknums = get_blocknums_for_col(arguments.add_cols.tbl_name, column_inode.tbl_col_name, SESSION_USER);
        
        std::vector<cmp_object> disk_return_values;
        for(int j = 0; j < column_blocknums.size(); ++j){
            read_qmt_disk(column_blocknums[j], column_inode.col_type, SESSION_USER, disk_return_values);
            num_records_in_table += disk_return_values.size();
        }
    }

    int num_records_inserted = 0;
    while(num_records_inserted < num_records_in_table){
        inode new_col_inode;
        read_block_to_inode(new_col_inode, new_col_inode_blocknum);

        int block_to_write_to = new_col_inode.blocks[new_col_inode.size - 1];

        write_qmt_disk(block_to_write_to, SESSION_USER, default_value_obj, 'a');
        num_records_inserted++;
    }

    return;

}

/*
Implementation for the DELETE function
Arguments:
    - arguments: contains tbl_name to be deleted
*/
void delete_qmt(const cmd_args &arguments){
    std::cout << "Running delete implementation, can fill out semantics later\n";
    executing_line_num++; // update the execution line number

    // Do error checking to ensure that the database and the tables are valid paths

    if(!valid_table(arguments.deleted.tbl_name)){
        exit_with_error(INVALID_TABLENAME, arguments.deleted.tbl_name);
    }

    if(!table_exists(arguments.deleted.tbl_name)){
        exit_with_error(NULL_TABLE, arguments.deleted.tbl_name);
    }

    delete_qmt_disk(arguments.deleted.tbl_name, SESSION_USER);

    return;
}

/*
Implementation for the COPY function
Arguments:
    - arguments: contains the table that we want to copy, and the table where want it to be copied to
*/
void copy_qmt(const cmd_args &arguments){
    std::cout << "Running copy implementation, can fill out semantics later\n";
    executing_line_num++; // update the execution line number

    if(!valid_table(arguments.copy.orig_table)){
        exit_with_error(INVALID_TABLENAME, arguments.copy.orig_table);
    }

    if(!valid_table(arguments.copy.copy_table)){
        exit_with_error(INVALID_TABLENAME, arguments.copy.copy_table);
    }

    if(!table_exists(arguments.copy.orig_table)){
        exit_with_error(NULL_TABLE, arguments.copy.orig_table);
    }

    // read in schema, so that we can compare and make sure that we can actually copy the tables over
    int num_cols_orig = 0;
    std::vector<uint64_t> original_tbl_schema_page_addresses = read_schema(arguments.copy.orig_table, num_cols_orig);
    std::vector<std::vector<std::string>> original_tbl_schema = vectorize_schema_from_page(original_tbl_schema_page_addresses, num_cols_orig);

    if(!table_exists(arguments.copy.copy_table)){
        create_qmt_disk(arguments.copy.copy_table, SESSION_USER);
        for(int i = 0; i < original_tbl_schema[0].size(); ++i){
            addcol_qmt_disk(arguments.copy.copy_table, SESSION_USER, original_tbl_schema[0][i], original_tbl_schema[1][i]);
        }
    }

    int num_cols_copy = 0;
    std::vector<uint64_t> copy_tbl_schema_page_addresses = read_schema(arguments.copy.copy_table, num_cols_copy);
    std::vector<std::vector<std::string>> copy_tbl_schema = vectorize_schema_from_page(copy_tbl_schema_page_addresses, num_cols_copy);

    if(original_tbl_schema[0].size() != copy_tbl_schema[0].size()){
        std::cout << original_tbl_schema[0].size() << " vs " << copy_tbl_schema[0].size() << std::endl;
        exit_with_error(DIFF_SCHEMAS, "");
    }

    check_compatible_schemas(original_tbl_schema[1], copy_tbl_schema[1]);

    cmd_args selection_args;
    selection_args.select.table_columns[arguments.copy.orig_table].insert("*");

    // empty constraints for now, but actually could be a good idea to have some constraints, like only copy select columns over
    std::vector<std::vector<std::string>> original_table = from_qmt(arguments.copy.orig_table, std::vector<select_additional_args>{}, selection_args.select);

    write_table_to_disk(original_table, arguments.copy.copy_table);
    return;
}

/*
Implementation for the move function
Arguments:
    - arguments: contains the table that we want to move, and the table where want it to be moved to
*/
void move_qmt(const cmd_args &arguments){
    std::cout << "Running move implementation, can fill out semantics later\n";
    executing_line_num++; // update the execution line number

    if(!valid_table(arguments.move.source_table)){
        exit_with_error(INVALID_TABLENAME, arguments.move.source_table);
    }

    if(!valid_table(arguments.move.source_table)){
        exit_with_error(INVALID_TABLENAME, arguments.move.dest_table);
    }

    if(!table_exists(arguments.move.source_table)){
        exit_with_error(NULL_TABLE, arguments.copy.orig_table);
    }

    int num_cols_orig = 0;
    // read in schema, so that we can compare and make sure that we can actually copy the tables over
    std::vector<uint64_t> original_tbl_schema_page_addresses = read_schema(arguments.move.source_table, num_cols_orig);
    std::vector<std::vector<std::string>> original_tbl_schema = vectorize_schema_from_page(original_tbl_schema_page_addresses, num_cols_orig);

    if(!table_exists(arguments.move.dest_table)){
        create_qmt_disk(arguments.move.dest_table, SESSION_USER);
        for(int i = 0; i < original_tbl_schema[0].size(); ++i){
            std::cout << original_tbl_schema[0][i] << " " << original_tbl_schema[1][i] << std::endl;
            addcol_qmt_disk(arguments.move.dest_table, SESSION_USER, original_tbl_schema[0][i], original_tbl_schema[1][i]);
        }
    }

    int num_cols_copy = 0;
    std::vector<uint64_t> copy_tbl_schema_page_addresses = read_schema(arguments.move.dest_table, num_cols_copy);
    std::vector<std::vector<std::string>> copy_tbl_schema = vectorize_schema_from_page(copy_tbl_schema_page_addresses, num_cols_copy);

    if(original_tbl_schema[0].size() != copy_tbl_schema[0].size()){
        std::cout << original_tbl_schema[0].size() << " vs " << copy_tbl_schema[0].size() << std::endl;
        exit_with_error(DIFF_SCHEMAS, "");
    }

    check_compatible_schemas(original_tbl_schema[1], copy_tbl_schema[1]);

    select_args selection_args;
    selection_args.table_columns[arguments.move.source_table].insert("*");

    // empty constraints for now, but actually could be a good idea to have some constraints, like only copy select columns over
    std::vector<std::vector<std::string>> original_table = from_qmt(arguments.move.source_table, std::vector<select_additional_args>{}, selection_args);
    std::vector<std::vector<std::string>> empty_table;

    // Going to need to make these atomic somehow
    write_table_to_disk(original_table, arguments.move.dest_table);
    write_table_to_disk(empty_table, arguments.move.source_table);

    return;
}

/*
Implementation for the APPEND function
Arguments:
    - arguments: contains the table that we want to move, and the table where want it to be moved to
*/
void append_qmt(const cmd_args &arguments){
    std::cout << "Running append implementation, can fill out semantics later\n";
    executing_line_num++; // update the execution line number

    // Do error checking to ensure that the database and the tables are valid paths

    if(!valid_table(arguments.append.dest_table)){
        exit_with_error(INVALID_TABLENAME, arguments.append.dest_table);
    }

    std::cout << "The dest table is " << arguments.append.dest_table << std::endl;

    if(!table_exists(arguments.append.dest_table)){
        exit_with_error(NULL_TABLE, arguments.append.dest_table);
    }

    int num_cols = 0;
    std::vector<uint64_t> dest_tbl_schema_page_addresses = read_schema(arguments.append.dest_table, num_cols);
    std::vector<std::string> dest_schema_types = vectorize_schema_from_page(dest_tbl_schema_page_addresses, num_cols)[1];

    cmd_args inner_select_args;
    inner_select_args.select = arguments.append.select;
    select_qmt(inner_select_args);
    check_compatible_schemas(dest_schema_types, intermediate_results.buffer_table_schema[1]);

    std::vector<std::vector<std::string>> &table = intermediate_results.buffer_table;
    for (size_t col = 0; col < table[0].size(); col++) {
        cmd_args insert_args;
        insert_args.insert.tbl_name = arguments.append.dest_table;
        for (size_t row = 0; row < table.size(); row++) {
            insert_args.insert.values.push_back(table[row][col]);
        }

        insert_qmt(insert_args);

    }
}