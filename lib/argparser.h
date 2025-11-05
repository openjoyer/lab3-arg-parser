#pragma once
#include <cstddef> 

namespace nargparse {

const int kNargsZeroOrMore = 0;
const int kNargsOneOrMore  = 1;
const int kNargsOptional   = 2;
const int kNargsRequired   = 3;

const int kInitialCapacity = 16;

enum ArgType {
    kInt,
    kFloat,
    kString,
    kFlag
};

struct Argument {
    Argument* next;

    char* short_name;
    char* long_name;
    char* positional_name;
    char* help_message;

    void* value_ptr;
    ArgType type;
    int nargs;

    bool is_flag;
    bool was_set;
    bool default_value;

    bool (*validate_int)(const int&);
    bool (*validate_float)(const float&);
    bool (*validate_str)(const char* const&);

    void* values;
    int values_count;
    int element_size;
    int values_capacity;
    bool was_first_set;
};

struct ArgumentParser {
    char* program_name;
    Argument* head;
    Argument* tail;
    int arg_count;
    size_t max_len;
};

ArgumentParser CreateParser(const char* program_name, size_t max_len = 256);
void FreeParser(ArgumentParser& parser);


void AddFlag(ArgumentParser& parser,
             const char* short_name,
             const char* long_name,
             bool* dest,
             const char* description,
             bool default_value = false);

void AddHelp(ArgumentParser& parser);

void AddArgument(ArgumentParser& parser, const char* short_name, const char* long_name,
                 void* dest, const char* positional_name, int nargs,
                 void* validator, const char* desc, ArgType type);

void AddArgument(ArgumentParser& parser, 
        int* dest,
        const char* name, 
        int nargs = kNargsRequired, 
        bool (*validator)(const int&) = nullptr, 
        const char* help_message = nullptr);
void AddArgument(ArgumentParser& parser, 
        const char* short_flag,
        const char* long_flag,
        int* dest,
        const char* name,
        int nargs = kNargsRequired,
        bool (*validator)(const int&) = nullptr, 
        const char* help_message = nullptr);

void AddArgument(ArgumentParser& parser, 
        float* dest,
        const char* name, 
        int nargs = kNargsRequired, 
        bool (*validator)(const float&) = nullptr, 
        const char* help_message = nullptr);       
void AddArgument(ArgumentParser& parser, 
        const char* short_flag,
        const char* long_flag,
        float* dest,
        const char* name,
        int nargs = kNargsRequired,
        bool (*validator)(const float&) = nullptr, 
        const char* help_message = nullptr);

void AddArgument(ArgumentParser& parser, 
        char* dest,
        const char* name, 
        int nargs = kNargsRequired, 
        bool (*validator)(const char* const&) = nullptr, 
        const char* help_message = nullptr);  
void AddArgument(ArgumentParser& parser, 
        const char* short_flag,
        const char* long_flag,
        char* dest,
        const char* name,
        int nargs = kNargsRequired,
        bool (*validator)(const char* const&) = nullptr, 
        const char* help_message = nullptr);

void AddArgument(ArgumentParser& parser, 
        void* dest,
        const char* name, 
        int nargs = kNargsRequired, 
        bool (*validator)(const char* const&) = nullptr, 
        const char* help_message = nullptr);
void AddArgument(ArgumentParser& parser, 
        const char* short_flag,
        const char* long_flag,
        void* dest,
        const char* name,
        int nargs = kNargsRequired,
        bool (*validator)(const char* const&) = nullptr, 
        const char* help_message = nullptr);

bool Parse(ArgumentParser& parser, int argc, const char** argv);
bool Parse(ArgumentParser& parser, int argc, char** argv);

void PrintHelp(ArgumentParser& parser);

int GetRepeatedCount(ArgumentParser& parser, const char* name);

bool GetRepeated(ArgumentParser& parser, const char* name, int index, void* output);
} // namespace nargparse