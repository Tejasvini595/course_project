#include "client.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>

// TUI Color codes
#define COLOR_RESET   "\033[0m"
#define COLOR_BOLD    "\033[1m"
#define COLOR_CYAN    "\033[36m"
#define COLOR_GREEN   "\033[32m"
#define COLOR_YELLOW  "\033[33m"
#define COLOR_BLUE    "\033[34m"
#define COLOR_MAGENTA "\033[35m"
#define COLOR_RED     "\033[31m"

int main(int argc, char *argv[]) {
    char nm_ip[MAX_IP] = "127.0.0.1";
    int nm_port = 9090;
    
    if (argc >= 3) {
        strncpy(nm_ip, argv[1], sizeof(nm_ip) - 1);
        nm_port = atoi(argv[2]);
    }
    
    printf("\n");
    printf(COLOR_BOLD COLOR_CYAN "╔══════════════════════════════════════════════════════════════════════╗\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║                                                                      ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║" COLOR_RESET COLOR_BOLD COLOR_MAGENTA "              ██████╗  ██████╗  ██████╗███████╗   ██╗    ██╗        " COLOR_BOLD COLOR_CYAN "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║" COLOR_RESET COLOR_BOLD COLOR_MAGENTA "              ██╔══██╗██╔═══██╗██╔════╝██╔════╝ ██╗██║  ██╔╝        " COLOR_BOLD COLOR_CYAN "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║" COLOR_RESET COLOR_BOLD COLOR_MAGENTA "              ██║  ██║██║   ██║██║     ███████╗██╔╝███████╔╝         " COLOR_BOLD COLOR_CYAN "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║" COLOR_RESET COLOR_BOLD COLOR_MAGENTA "              ██║  ██║██║   ██║██║     ╚════██║╚═╝ ██╔══██╗          " COLOR_BOLD COLOR_CYAN "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║" COLOR_RESET COLOR_BOLD COLOR_MAGENTA "              ██████╔╝╚██████╔╝╚██████╗███████║   ██║  ██║          " COLOR_BOLD COLOR_CYAN "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║" COLOR_RESET COLOR_BOLD COLOR_MAGENTA "              ╚═════╝  ╚═════╝  ╚═════╝╚══════╝   ╚═╝  ╚═╝          " COLOR_BOLD COLOR_CYAN "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║                                                                      ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║" COLOR_RESET "              " COLOR_YELLOW "Distributed Collaborative File System" COLOR_RESET "                   " COLOR_BOLD COLOR_CYAN "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║                                                                      ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "╚══════════════════════════════════════════════════════════════════════╝\n" COLOR_RESET);
    printf("\n");
    
    Client client;
    init_client(&client);
    
    // Connect to Name Server
    printf(COLOR_BOLD "🔌 Connecting to Name Server at " COLOR_CYAN "%s:%d" COLOR_RESET "...\n", nm_ip, nm_port);
    if (connect_to_nm(&client, nm_ip, nm_port) != 0) {
        fprintf(stderr, COLOR_RED "❌ Failed to connect to Name Server\n" COLOR_RESET);
        return 1;
    }
    
    printf(COLOR_GREEN "✅ Connected successfully!\n\n" COLOR_RESET);
    
    // Get username
    char username[MAX_USERNAME];
    printf(COLOR_BOLD COLOR_YELLOW "👤 Enter your username: " COLOR_RESET);
    if (fgets(username, sizeof(username), stdin) == NULL) {
        return 1;
    }
    username[strcspn(username, "\n")] = 0;
    
    // Remove spaces and validate
    int len = 0;
    for (int i = 0; username[i]; i++) {
        if (!isspace(username[i])) {
            username[len++] = username[i];
        }
    }
    username[len] = '\0';
    
    if (strlen(username) == 0) {
        fprintf(stderr, COLOR_RED "❌ Invalid username\n" COLOR_RESET);
        return 1;
    }
    
    // Register with Name Server
    if (register_with_nm(&client, username) != 0) {
        fprintf(stderr, COLOR_RED "❌ Failed to register with Name Server\n" COLOR_RESET);
        return 1;
    }
    
    // Enter interactive mode
    run_interactive_mode(&client);
    
    // Cleanup
    if (client.nm_socket >= 0) {
        close(client.nm_socket);
    }
    
    return 0;
}
