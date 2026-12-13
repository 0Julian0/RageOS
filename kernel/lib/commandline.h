#ifndef COMMANDLINE_H_
#define COMMANDLINE_H_

#include <stdbool.h>
#include <stddef.h>

#define MAX_ARGS 10  // Max Anz of arguments

// Structure for holding the written command
typedef struct parsed_command_t { 
    int argc;               
    char* argv[MAX_ARGS];   
} parsed_command_t;

// Checks the string for containing only numeric digits
static inline bool is_numeric(const char* str) {
    if (str == NULL || *str == '\0') return false;
    while (*str) {
        if (*str < '0' || *str > '9') {
            return false;
        }
        str++;
    }
    return true;
}

// ATOI (Kusche Vorlesung Haha): Converts a numeric string into an integer (basic atoi)
static inline int atoi(const char* str) {
    int res = 0;
    while (*str) {
        res = res * 10 + (*str - '0');
        str++;
    }
    return res;
}
static double atof(const char *str) {
    double result = 0.0;
    double sign = 1.0;
    int i = 0;

    while (str[i] == ' ' || str[i] == '\t') {
        i++;
    }

    if (str[i] == '-') {
        sign = -1.0;
        i++;
    } else if (str[i] == '+') {
        i++;
    }

    while (str[i] >= '0' && str[i] <= '9') {
        result = result * 10.0 + (str[i] - '0');
        i++;
    }

    if (str[i] == '.' || str[i] == ',') {
        i++;
        double fraction = 0.1;
        while (str[i] >= '0' && str[i] <= '9') {
            result += (str[i] - '0') * fraction;
            fraction *= 0.1;
            i++;
        }
    }

    return result * sign;
}

// Splitting input string and terminating it 
static inline void parse_cmdline(char* input, parsed_command_t* out_cmd) {
    out_cmd->argc = 0;
    
    if (input == NULL || *input == '\0') {
        return;
    }

    char* ptr = input;
    bool in_word = false;

    while (*ptr != '\0') {
        if (*ptr == ' ') {
            *ptr = '\0'; 
            in_word = false;
        } 
        else if (!in_word) {
            if (out_cmd->argc < MAX_ARGS) {
                out_cmd->argv[out_cmd->argc] = ptr; 
                out_cmd->argc++;
                in_word = true;
            } else {
                break; // Argument limit 
            }
        }
        ptr++;
    }
}

#endif // COMMANDLINE_H_
