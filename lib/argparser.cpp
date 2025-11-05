#include "argparser.h"
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cstdio>

namespace nargparse {

char* StrDup(const char* src) {
    if (!src) return nullptr;
    size_t len = std::strlen(src);
    char* s = new char[len + 1];
    std::memcpy(s, src, len + 1);
    return s;
}

bool Equals(const char* a, const char* b) {
    if(!a || !b) return false;
    return std::strcmp(a, b) == 0;
}

Argument* FindFlag(ArgumentParser& parser, const char* name) {
    Argument* curr = parser.head;
    while(curr != nullptr) {
        if ((curr->is_flag &&
            ((curr->short_name && Equals(curr->short_name, name)) ||
            (curr->long_name && Equals(curr->long_name, name))))) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

Argument* FindArgument(ArgumentParser& parser, const char* name) {
    Argument* curr = parser.head;
    while(curr != nullptr) {
        if((curr->positional_name && Equals(curr->positional_name, name)) ||
        (curr->short_name && Equals(curr->short_name, name)) ||
        (curr->long_name && Equals(curr->long_name, name))) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

Argument* FindPositionalArgument(ArgumentParser& parser) {
    Argument* curr = parser.head;
    while(curr != nullptr) {
        if(!curr->long_name && !curr->short_name && 
            (!curr->was_set || 
            curr->nargs == kNargsZeroOrMore || 
            curr->nargs == kNargsOneOrMore)
        ) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

void DeleteArg(Argument* arg) {
    delete[] arg->short_name;
    delete[] arg->long_name;
    delete[] arg->positional_name;
    delete[] arg->help_message;
    if (arg->values) {
        if (arg->type == kString) {
        char** strings = static_cast<char**>(arg->values);
        for (size_t i = 0; i < arg->values_count; ++i) {
            delete[] strings[i];
        }
    }
        delete[] static_cast<unsigned char*>(arg->values);
    }
    
    delete arg;
}

ArgumentParser CreateParser(const char* program_name, size_t max_len) {
    ArgumentParser parser;
    parser.program_name = StrDup(program_name);
    parser.head = nullptr;
    parser.tail = nullptr;
    parser.arg_count = 0;
    parser.max_len = max_len;
    return parser;
}

void FreeParser(ArgumentParser& parser) {
    delete [] parser.program_name;
    Argument* curr = parser.head;
    while(curr != nullptr) {
        Argument* next = curr->next;
        DeleteArg(curr);
        curr = next;
    }
}

Argument* CreateArgument() {
    Argument* arg = new Argument;
    arg->next = nullptr;

    arg->short_name = nullptr;
    arg->long_name = nullptr;
    arg->positional_name = nullptr;
    arg->help_message = nullptr;

    arg->value_ptr = nullptr;
    arg->type = kString;
    arg->nargs = kNargsRequired;
    arg->is_flag = false;
    arg->was_set = false;
    arg->default_value = false;
    arg->was_first_set = false;

    arg->validate_int = nullptr;
    arg->validate_float = nullptr;
    arg->validate_str = nullptr;

    arg->values = nullptr;
    arg->values_count = 0;
    arg->element_size = 0;
    arg->values_capacity = 0;

    return arg;
}

void AppendArgument(ArgumentParser& parser, Argument* arg) {
    arg->next = nullptr;
    
    if(parser.arg_count == 0) {
        parser.head = arg;
        parser.tail = arg;
    } else {
        parser.tail->next = arg;
        parser.tail = arg;
    }
    parser.arg_count++;
}

void AddFlag(ArgumentParser& parser, const char* short_name, const char* long_name,
             bool* dest, const char* help_message, bool default_value) {
    Argument* a = CreateArgument();
    a->short_name = StrDup(short_name);
    a->long_name = StrDup(long_name);
    a->help_message = StrDup(help_message);
    a->value_ptr = dest;
    a->type = kFlag;
    a->is_flag = true;
    a->nargs = kNargsOptional;
    a->default_value = default_value;

    *dest = default_value;

    AppendArgument(parser, a);
}

void AddHelp(ArgumentParser& parser) {
    static bool dummy;
    AddFlag(parser, "-h", "--help", &dummy, "Show help");
}

void EnsureValueCapacity(Argument* arg) {
    if (!arg->values) {
        arg->values_capacity = kInitialCapacity;
        arg->values = new unsigned char[arg->element_size * arg->values_capacity];
        return;
    }
    
    if (arg->values_count >= arg->values_capacity) {
        size_t new_capacity = arg->values_capacity * 2;
        unsigned char* new_values = new unsigned char[arg->element_size * new_capacity];
        
        std::memcpy(new_values, arg->values, arg->element_size * arg->values_count);
        delete[] static_cast<unsigned char*>(arg->values);
        
        arg->values = new_values;
        arg->values_capacity = new_capacity;
    }
}
void AppendValue(Argument* arg, const void* v) {
    if (!arg->values && arg->values_capacity == 0) {
        arg->values_capacity = kInitialCapacity;
        arg->values = new unsigned char[arg->element_size * arg->values_capacity];
    }
    EnsureValueCapacity(arg);
    unsigned char* base = static_cast<unsigned char*>(arg->values);
    std::memcpy(base + arg->values_count * arg->element_size, v, arg->element_size);
    arg->values_count++;
}

bool IsValidInteger(const char* str) {
    if(!str || strlen(str) == 0) {
        return false;
    }
    int i = 0;
    if(str[0] == '-' || str[0] == '+') {
        ++i;
    }
    while(str[i] != '\0') {
        if(!std::isdigit(str[i])) {
            return false;
        }
        ++i;
    }
    return true;
}
bool Parse(ArgumentParser& parser, int argc, const char** argv) {
    for (int i = 1; i < argc; ++i) {
        const char* token = argv[i];
        Argument* current_arg = nullptr;

        // --- Flag ---
        current_arg = FindFlag(parser, token);
        if(current_arg != nullptr) {
            *static_cast<bool*>(current_arg->value_ptr) = true;
            current_arg->was_set = true;
            continue;
        }

        // --- Long arg ---
        if (std::strncmp(token, "--", 2) == 0) {
            const char* eq = std::strchr(token, '=');
            char* buffer = new char[parser.max_len];
            const char* token_value = nullptr;

            if(eq != nullptr) {
                std::memcpy(buffer, token, eq - token);
                buffer[eq - token] = '\0';
                token_value = eq + 1;
            } else {
                std::strcpy(buffer, token);
            }

            current_arg = FindArgument(parser, buffer);
            delete [] buffer;
            if(current_arg->nargs == kNargsRequired && current_arg->was_set == true) {
                return false;
            }
            if(current_arg->is_flag) {
                *static_cast<bool*>(current_arg->value_ptr) = true;
                current_arg->was_set = true;
                continue;
            }
            
            const char* value = nullptr;
            if(token_value != nullptr) {
                value = token_value;
            } else if(i + 1 < argc) {
                value = argv[++i];
            }

            if(value == nullptr) {
                if(current_arg->nargs == kNargsRequired || current_arg->nargs == kNargsOneOrMore) {
                    return false;
                }
                continue;
            }

            if(current_arg->type == kInt) {
                if(!IsValidInteger(value)) {
                    return false;
                }
                int temp = atoi(value);
                if(current_arg->validate_int && !current_arg->validate_int(temp)) {
                    return false;
                }
                AppendValue(current_arg, &temp);
                if(!current_arg->was_first_set) {
                    *static_cast<int*>(current_arg->value_ptr) = temp;
                    current_arg->was_first_set = true;
                }
            } else if(current_arg->type == kFloat) {
                float temp = atof(value);
                if(current_arg->validate_float && !current_arg->validate_float(temp)) {
                    return false;
                }
                AppendValue(current_arg, &temp);
                if(!current_arg->was_first_set) {
                    *static_cast<float*>(current_arg->value_ptr) = temp;
                    current_arg->was_first_set = true;
                }

            } else if(current_arg->type == kString) {
                if(std::strlen(value) + 1 > parser.max_len) {
                    return false;
                }
                if(current_arg->validate_str && !current_arg->validate_str(value)) {
                    return false;
                }
                char* copy = StrDup(value);
                AppendValue(current_arg, &copy);
                if(!current_arg->was_first_set) {
                    std::strcpy(static_cast<char*>(current_arg->value_ptr), value);
                    current_arg->was_first_set = true;
                }
            }
            current_arg->was_set = true;
            continue;
        }

        // --- Short arg ---
        if(std::strncmp(token, "-", 1) == 0) {
            current_arg = FindArgument(parser, token);
            if(!current_arg) {
                return false;
            }
            if(current_arg->nargs == kNargsRequired && current_arg->was_set == true) {
                return false;
            }

            if(current_arg->is_flag) {
                *static_cast<bool*>(current_arg->value_ptr) = true;
                current_arg->was_set = true;
                continue;
            }
            if(i + 1 >= argc) {
                return false;
            }
            const char* value = argv[++i];
            if(current_arg->type == kInt) {
                if(!IsValidInteger(value)) {
                    return false;
                }
                int temp = atoi(value);
                if(current_arg->validate_int && !current_arg->validate_int(temp)) {
                    return false;
                }
                AppendValue(current_arg, &temp);
                if(!current_arg->was_first_set) {
                    *static_cast<int*>(current_arg->value_ptr) = temp;
                    current_arg->was_first_set = true;
                }
            } else if(current_arg->type == kFloat) {
                float temp = atof(value);
                if(current_arg->validate_float && !current_arg->validate_float(temp)) {
                    return false;
                }
                AppendValue(current_arg, &temp);
                if(!current_arg->was_first_set) {
                    *static_cast<float*>(current_arg->value_ptr) = temp;
                    current_arg->was_first_set = true;
                }

            } else if(current_arg->type == kString) {
                if(std::strlen(value) + 1 > parser.max_len) {
                    return false;
                }
                if(current_arg->validate_str && !current_arg->validate_str(value)) {
                    return false;
                }
                char* copy = StrDup(value);
                AppendValue(current_arg, &copy);
                if(!current_arg->was_first_set) {
                    std::strcpy(static_cast<char*>(current_arg->value_ptr), value);
                    current_arg->was_first_set = true;
                }
            }
            current_arg->was_set = true;
            continue;
        } 

        // --- Positional arg ---
        current_arg = FindPositionalArgument(parser);
        if(!current_arg) {
            return false;
        }
        if(current_arg->type == kInt) {
            if(!IsValidInteger(token)) {
                return false;
            }
            int temp = atoi(token);
            if(current_arg->validate_int && !current_arg->validate_int(temp)) {
                return false;
            }
            if(!current_arg->was_first_set) {
                *static_cast<int*>(current_arg->value_ptr) = temp;
                current_arg->was_first_set = true;
            }
            AppendValue(current_arg, &temp);
        } else if(current_arg->type == kFloat) {
            float temp = atof(token);
            if(current_arg->validate_float && !current_arg->validate_float(temp)) {
                return false;
            }
            if(!current_arg->was_first_set) {
                *static_cast<float*>(current_arg->value_ptr) = temp;
                current_arg->was_first_set = true;
            }
            AppendValue(current_arg, &temp);
        } else if(current_arg->type == kString) {
            if(std::strlen(token) + 1> parser.max_len) {
                return false;
            }
            if(current_arg->validate_str && !current_arg->validate_str(token)) {
                return false;
            }
            if(!current_arg->was_first_set) {
                std::strcpy(static_cast<char*>(current_arg->value_ptr), token);
                current_arg->was_first_set = true;
            }
            char* copy = StrDup(token);
            AppendValue(current_arg, &copy);
        }
        if (current_arg->nargs != kNargsZeroOrMore && current_arg->nargs != kNargsOneOrMore) {
            current_arg->was_set = true;
        }
    }

    Argument* a = parser.head;
    while(a != nullptr) {
        if (a->nargs == kNargsRequired && !a->was_set) {
            return false;
        }
        if (a->nargs == kNargsOneOrMore && a->values_count == 0) {
            return false;
        }
        a = a->next;
    }
    return true;
}

bool Parse(ArgumentParser& parser, int argc, char** argv) {
    return Parse(parser, argc, const_cast<const char**>(argv));
}

void PrintHelp(ArgumentParser& parser) {
    printf("Usage: %s [options]\n", parser.program_name);
    Argument* curr = parser.head;
    while(curr != nullptr) {
        printf("  %s %s\t%s\n", curr->short_name ? curr->short_name : "",
                                curr->long_name ? curr->long_name : "",
                                curr->help_message ? curr->help_message : "");
        curr = curr->next;
    }
}

int GetRepeatedCount(ArgumentParser& parser, const char* name) {
    Argument* a = FindArgument(parser, name);
    if (!a) return 0;
    return a->values_count;
}

bool GetRepeated(ArgumentParser& parser, const char* name, int index, void* output) {
    Argument* a = FindArgument(parser, name);
    if (!a || index < 0 || index >= a->values_count) return false;

    unsigned char* base = (unsigned char*)a->values;
    unsigned char* source = base + index * a->element_size;
    std::memcpy(output, source, a->element_size);
    return true;
}

void AddArgument(ArgumentParser& parser, const char* short_name, const char* long_name,
                 void* dest, const char* positional_name, int nargs,
                 void* validator, const char* help_message, ArgType type) {
    Argument* a = CreateArgument();
    a->short_name = StrDup(short_name);
    a->long_name = StrDup(long_name);
    a->positional_name = StrDup(positional_name);
    a->help_message = StrDup(help_message);
    a->nargs = nargs;
    a->value_ptr = dest;
    a->validate_int = nullptr;
    a->validate_float = nullptr;
    a->validate_str = nullptr;
    a->was_first_set = false;
    a->was_set = false;

    if (validator) {
        a->validate_int = (bool (*)(const int&))validator;
        a->validate_float = (bool (*)(const float&))validator;
        a->validate_str = (bool (*)(const char* const&))validator;
    }

    a->type = type;
    switch(type) {
        case kInt: {
            a->element_size = sizeof(int);
            a->validate_int = (bool (*)(const int&))validator;
            break;
        }
        case kFloat: {
            a->element_size = sizeof(float);
            a->validate_float = (bool (*)(const float&))validator;
            break;
        }
        case kString: {
            a->element_size = sizeof(char*);
            a->validate_str = (bool (*)(const char* const&))validator;
            break;
        }
        case kFlag: {
            break;
        }
    }
    AppendArgument(parser, a);
}

void AddArgument(ArgumentParser& parser, 
        int* dest,
        const char* name, 
        int nargs, 
        bool (*validator)(const int&),
        const char* help_message) {
            AddArgument(parser, nullptr, nullptr,
                 dest, name, nargs,
                 (void*)validator, help_message, kInt);
                 
}
void AddArgument(ArgumentParser& parser, 
        const char* short_flag,
        const char* long_flag,
        int* dest,
        const char* name,
        int nargs,
        bool (*validator)(const int&), 
        const char* help_message) {
            AddArgument(parser, short_flag, long_flag,
                 dest, name, nargs,
                 (void*)validator, help_message, kInt);
}

void AddArgument(ArgumentParser& parser, 
        float* dest,
        const char* name, 
        int nargs, 
        bool (*validator)(const float&), 
        const char* help_message) {
            AddArgument(parser, nullptr, nullptr,
                 dest, name, nargs,
                 (void*)validator, help_message, kFloat);
}
void AddArgument(ArgumentParser& parser, 
        const char* short_flag,
        const char* long_flag,
        float* dest,
        const char* name,
        int nargs,
        bool (*validator)(const float&), 
        const char* help_message) {
            AddArgument(parser, short_flag, long_flag,
                 dest, name, nargs,
                 (void*)validator, help_message, kFloat);
}

void AddArgument(ArgumentParser& parser, 
        char* dest,
        const char* name, 
        int nargs, 
        bool (*validator)(const char* const&),
        const char* help_message) {
            char* dest_ptr = dest;
            AddArgument(parser, nullptr, nullptr,
                 dest_ptr, name, nargs,
                 (void*)validator, help_message, kString);
}
void AddArgument(ArgumentParser& parser, 
        const char* short_flag,
        const char* long_flag,
        char* dest,
        const char* name,
        int nargs,
        bool (*validator)(const char* const&), 
        const char* help_message) {
            AddArgument(parser, short_flag, long_flag,
                 dest, name, nargs,
                 (void*)validator, help_message, kString);
}

void AddArgument(ArgumentParser& parser, 
        void* dest,
        const char* name, 
        int nargs, 
        bool (*validator)(const char* const&), 
        const char* help_message) {
            AddArgument(parser, nullptr, nullptr,
                 static_cast<char*>(dest), name, nargs,
                 (void*)validator, help_message, kString);
}
void AddArgument(ArgumentParser& parser, 
        const char* short_flag,
        const char* long_flag,
        void* dest,
        const char* name,
        int nargs,
        bool (*validator)(const char* const&), 
        const char* help_message) {
            AddArgument(parser, short_flag, long_flag,
                 static_cast<char*>(dest), name, nargs,
                 (void*)validator, help_message, kString);
}
} // namespace nargparse