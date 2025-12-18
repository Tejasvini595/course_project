#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/types.h>

static FILE *log_file_ptr = NULL;
static char component_name[64] = "UNKNOWN";
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

void init_logging(const char *comp_name, const char *log_file) {
    pthread_mutex_lock(&log_mutex);
    
    safe_strncpy(component_name, comp_name, sizeof(component_name));
    
    if (log_file_ptr != NULL) {
        fclose(log_file_ptr);
    }
    
    log_file_ptr = fopen(log_file, "a");
    if (log_file_ptr == NULL) {
        fprintf(stderr, "Warning: Could not open log file %s\n", log_file);
        log_file_ptr = stderr;
    }
    
    pthread_mutex_unlock(&log_mutex);
}

void log_message(LogLevel level, const char *format, ...) {
    pthread_mutex_lock(&log_mutex);
    
    FILE *out = (log_file_ptr != NULL) ? log_file_ptr : stderr;
    
    // Get current time
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_buffer[64];
    strftime(time_buffer, sizeof(time_buffer), "%Y-%m-%d %H:%M:%S", tm_info);
    
    // Log level string
    const char *level_str;
    switch(level) {
        case LOG_DEBUG: level_str = "DEBUG"; break;
        case LOG_INFO:  level_str = "INFO "; break;
        case LOG_WARN:  level_str = "WARN "; break;
        case LOG_ERROR: level_str = "ERROR"; break;
        default:        level_str = "UNKN "; break;
    }
    
    // Print timestamp, component, and level
    fprintf(out, "[%s] [%s] [%s] ", time_buffer, component_name, level_str);
    
    // Print the actual message
    va_list args;
    va_start(args, format);
    vfprintf(out, format, args);
    va_end(args);
    
    fprintf(out, "\n");
    fflush(out);
    
    pthread_mutex_unlock(&log_mutex);
}

long get_current_timestamp() {
    return (long)time(NULL);
}

void format_timestamp(long timestamp, char *buffer, int buffer_size) {
    time_t t = (time_t)timestamp;
    struct tm *tm_info = localtime(&t);
    strftime(buffer, buffer_size, "%Y-%m-%d %H:%M:%S", tm_info);
}

char* safe_strncpy(char *dest, const char *src, size_t n) {
    if (dest == NULL || src == NULL || n == 0) {
        return dest;
    }
    strncpy(dest, src, n - 1);
    dest[n - 1] = '\0';
    return dest;
}

int ensure_directory_exists(const char *path) {
    struct stat st = {0};
    if (stat(path, &st) == -1) {
        return mkdir(path, 0755);
    }
    return 0;
}
