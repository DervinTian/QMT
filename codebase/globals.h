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

// All the different keyword types
enum cmd_type{
    SELECT,
    INSERT,
    CREATE,
    ADD_COL,
    UPDATE,
    ALTER,
    DELETE,
    WHERE,
    FROM,
    MATH,
    JOIN,
    ORDER,
    COPY,
    MOVE,
    APPEND,
    NONE
};

enum error_codes{
    NULL_QMT,
    NULL_INPUT_FILE,
    LINE_ERROR,
    FS_DATABASE,
    UNKNOWN_CMD,
    INVALID_DATABASE_NAME,
    INVALID_TABLENAME,
    NULL_TABLE,
    NULL_COLUMN,
    SCHEMA_EXISTS,
    TABLE_EXISTS,
    EMPTY_TABLE,
    NULL_SCHEMA,
    UNKNOWN_TYPE,
    TYPE_MISMATCH,
    UNKNWON_SORT,
    INVALID_CMP,
    UNKNOWN_CMP,
    DIFF_SCHEMAS,
    DISK_UNBOUND,
    VIRTUAL_ADDR_UNKNOWN,
    UNKNOWN_VALUE,
    NULL_CONFIG
};

enum math_modes{
    SUBTRACT,
    ADD,
    DIVIDE,
    MULTIPLY,
};

// The compare object types, used in comparisons
enum cmp_object_type{
    STRING,
    INT,
    DOUBLE,
    BOOL,
    CHAR
};

// cmp_return_type, used as a return value for the cmp_object_type
enum cmp_return_type{
    TRUE,
    FALSE, 
    UNKNOWN
};

enum join_types{
    LEFT,
    RIGHT,
    INNER,
    OUTER,
    CROSS
};

enum order_by_directions{
    ASC, 
    DESC
};

// object to be used in the comparisons
struct cmp_object{
    std::string param_string;
    int param_int;
    double param_double;
    bool param_bool;
    char param_char;

    cmp_object_type type;
};

struct column_entry{
    std::string column_name;
    cmp_object_type column_type;
    cmp_object column_value;
};

struct math_args{
    std::vector<std::string> expression_pieces;
    std::vector<std::string> variables;
    std::unordered_map<std::string, std::vector<std::string>> variable_pairs;
};

// Data structure to hold arguments for the WHERE command
struct where_args{
    std::string tbl_name;
    std::string lhs_expression;
    std::string rhs_expression;
    std::string comparator;

    math_args left_math;
    math_args right_math;

    bool run_where;

    cmd_type type;
};

struct from_args{
    std::string data_source;
    int header = 0;
};

struct join_args{
    std::string left_tbl;
    std::string right_tbl;
    std::string dest_tbl;

    where_args on;
    join_types join_type;
};

struct order_args{
    std::string col;
    order_by_directions sort_direction;
};

// Data structure to hold additional arguments as constraints
struct select_additional_args{
    where_args where;
    from_args from;
    join_args join;
    order_args order;

    cmd_type curr_type;
};

// Data structure to hold arguments for the SELECT command
struct select_args{
    std::vector<std::string> sel_columns;
    std::unordered_map<std::string, std::unordered_set<std::string>> table_columns;
    std::vector<std::string> additionals;

    select_additional_args additional_args;
};

// Data structure to hold arguments for the INSERT command
struct insert_args{
    std::string tbl_name;
    std::vector<std::string> values;
};

// Data structure to hold arguments for the CREATE command
struct create_args{
    std::string tbl_name;
    std::vector<std::string> additionals;

    select_additional_args additional_args;
};

// Data structure to hold arguments for the ADDCOL command
struct add_col_args{
    std::string tbl_name;
    std::string column_name;
    std::string type;
};

// Data structure to hold arguments for the UPDATE command
struct update_args{
    std::string tbl_name;

    std::vector<std::pair<std::string, std::string>> set_values;
    
    std::vector<std::string> additionals;
    select_additional_args additional_args;
};

struct alter_args{
    std::string tbl_name;
    std::string column_name;

    // there are a bunch more keywords to follow alter, start with just modifying the schema things, so like modify and rename
    int modify = 0;
    std::string new_column_type;

    int rename = 0;
    std::string new_column_name;
};

// Data structure to hold arguments for the DELETE command
struct delete_args{
    std::string tbl_name;
};

// Data structure to hold argumnents for the COPY command
struct copy_args{
    std::string orig_table;
    std::string copy_table;
};

// Data structure to hold argumnents for the MOVE command
struct move_args{
    std::string source_table;
    std::string dest_table;
};

// Data structure to hold argumnents for the APPEND command
struct append_args{
    std::string dest_table;
    select_args select;
};

// Data structure to hold all the arguments to be passed into the implementations
struct cmd_args{
    cmd_type cmd;

    select_args select;
    insert_args insert;
    create_args create;
    add_col_args add_cols;
    delete_args deleted;
    update_args update;
    alter_args alter;
    copy_args copy;
    move_args move;
    append_args append;
};

// Data structure to hold all the arguments to be passed into the implementations
struct intermediate_results_buffer{
    std::vector<std::vector<std::string>> buffer_table;
    std::vector<std::vector<std::string>> buffer_table_schema;
};

// Data structure to hold the different config details so that they can be modified for their respective modules
struct config_details{
    uint64_t disk_size;
    uint32_t num_pages;
    uint32_t swap_blocks;
    uint32_t num_shards;
    std::string disk_prefix;
    std::string session_user;
};

// Global variables to be used
extern std::unordered_map<std::string, std::function<void(const std::vector<std::string>&, cmd_args&)>> fill_in_cmd;
extern std::unordered_map<std::string, std::function<void(const std::vector<std::string>&, select_additional_args&)>> fill_in_additional_cmds;
extern std::unordered_map<std::string, std::function<void(const cmd_args&)>> cmd_impls;
extern std::unordered_map<std::string, std::function<void(const select_additional_args&)>> additional_cmd_impls;
extern std::unordered_map<std::string, std::function<bool(const std::string&)>> check_value_against_type;
extern std::unordered_map<std::string, std::function<bool(const cmp_object&, const cmp_object&)>> comparators;
extern std::unordered_map<std::string, std::string> alias_to_attr_mapping;
extern intermediate_results_buffer intermediate_results;
extern std::string db_path;
extern std::vector<std::string> in_memory_script;
extern int executing_line_num;
extern int int_default_value;
extern double double_default_value;
extern std::string str_default_value;
extern char char_default_value;
extern bool bool_default_value;
extern std::string SESSION_USER;


// Additional keywords that can be used in multiple other operations, WHERE, VALUES, ...
cmp_return_type where_qmt(const select_additional_args &constraint);
std::vector<std::vector<std::string>> from_qmt(const std::string &tbl_name, const std::vector<select_additional_args> &constraints, const select_args &column_constrants);
double math_qmt(const std::vector<std::string> &expression_pieces);
std::vector<std::vector<std::string>> join_qmt(const select_args &select_constraint, const select_additional_args &join_constraints, std::unordered_map<std::string, std::vector<select_additional_args>> &where_args, std::string &join_result_schema);
std::vector<std::vector<std::string>> order_qmt(const std::vector<select_additional_args> &constraints, const std::vector<std::vector<std::string>> &tbl, const std::vector<std::vector<std::string>> &tbl_schema);

// Additional functions to be used
// Functions used to check the type of the value passed as a string
bool check_string(const std::string &value);
bool check_int(const std::string &value);
bool check_double(const std::string &value);
bool check_bool(const std::string &value);
bool check_char(const std::string &value);

int execv_qmt(const char* path, char *const *args);

void exit_with_error(int error_code, std::string message);
void set_user(std::string username);
void apply_config(const config_details &session_config);
std::string convert_to_lower_case(std::string &str, bool copy = false);
bool valid_table(std::string table);
bool valid_pathname(std::string pathname);
void check_compatible_schemas(const std::vector<std::string> &source_tbl_schema_types, const std::vector<std::string> &dest_tbl_schema_types);
std::string trim_string(std::string value);
std::pair<std::string, std::string> split_table_column(std::string value);
std::vector<uint64_t> read_schema(const std::string &tbl_name, int &num_cols);
std::vector<std::vector<std::string>> vectorize_schema_from_page(const std::vector<uint64_t> &addresses, int num_cols);
std::vector<std::vector<std::string>> vectorize_schema(const std::string &schema_string);
std::vector<std::vector<std::string>> vectorize_csv(const std::vector<std::string> &csv_format_table);
void display_in_memory_table(const std::vector<std::vector<std::string>> &table, const std::vector<std::vector<std::string>> &schema);
void write_table_to_disk(const std::vector<std::vector<std::string>> &table, std::string tbl_name);