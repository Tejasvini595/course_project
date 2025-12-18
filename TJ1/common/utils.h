#ifndef UTILS_H
#define UTILS_H

#include <time.h>
#include <stdio.h>

// Logging levels
typedef enum {
    LOG_DEBUG,
    LOG_INFO,
    LOG_WARN,
    LOG_ERROR
} LogLevel;

// Initialize logging for a component
void init_logging(const char *component_name, const char *log_file);

// Log a message
void log_message(LogLevel level, const char *format, ...);

// Get current timestamp
long get_current_timestamp();

// Format timestamp for display
void format_timestamp(long timestamp, char *buffer, int buffer_size);

// Thread-safe string operations
char* safe_strncpy(char *dest, const char *src, size_t n);

// Create directory if it doesn't exist
int ensure_directory_exists(const char *path);

#endif // UTILS_H
