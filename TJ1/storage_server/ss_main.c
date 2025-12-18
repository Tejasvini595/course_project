#include "storage_server.h"
#include "../common/utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <ifaddrs.h>

static StorageServer ss;

// Function to get the actual network IP address (not 127.0.0.1)
int get_network_ip(char *ip_buffer, size_t buffer_size) {
    struct ifaddrs *ifaddr, *ifa;
    int found = 0;
    
    if (getifaddrs(&ifaddr) == -1) {
        perror("getifaddrs");
        return -1;
    }
    
    // Look for a non-loopback IPv4 address
    for (ifa = ifaddr; ifa != NULL; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == NULL)
            continue;
        
        // Check for IPv4
        if (ifa->ifa_addr->sa_family == AF_INET) {
            struct sockaddr_in *addr = (struct sockaddr_in *)ifa->ifa_addr;
            char *ip = inet_ntoa(addr->sin_addr);
            
            // Skip loopback
            if (strcmp(ip, "127.0.0.1") != 0) {
                strncpy(ip_buffer, ip, buffer_size - 1);
                ip_buffer[buffer_size - 1] = '\0';
                found = 1;
                break;
            }
        }
    }
    
    freeifaddrs(ifaddr);
    return found ? 0 : -1;
}

void signal_handler(int sig) {
    if (sig == SIGINT || sig == SIGTERM) {
        printf("\nShutting down Storage Server...\n");
        cleanup_storage_server(&ss);
        exit(0);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 7) {
        printf("Usage: %s <ss_id> <ip|auto> <nm_port> <client_port> <nm_ip> <nm_connect_port> [storage_path]\n", argv[0]);
        printf("Example: %s SS1 auto 8081 9091 192.168.1.50 8080 ./storage_ss1\n", argv[0]);
        printf("         %s SS1 192.168.1.100 8081 9091 192.168.1.50 8080 ./storage_ss1\n", argv[0]);
        return 1;
    }
    
    char *ss_id = argv[1];
    char ip_buffer[64];
    char *ip = argv[2];
    
    // Auto-detect IP if "auto" is specified
    if (strcmp(ip, "auto") == 0 || strcmp(ip, "AUTO") == 0) {
        if (get_network_ip(ip_buffer, sizeof(ip_buffer)) == 0) {
            ip = ip_buffer;
            printf("Auto-detected IP address: %s\n", ip);
        } else {
            fprintf(stderr, "Failed to auto-detect IP. Please specify manually.\n");
            return 1;
        }
    }
    // If IP is 127.0.0.1, warn and try to auto-detect
    else if (strcmp(ip, "127.0.0.1") == 0 || strcmp(ip, "localhost") == 0) {
        printf("WARNING: You specified loopback address (%s)\n", ip);
        printf("Attempting to auto-detect network IP...\n");
        if (get_network_ip(ip_buffer, sizeof(ip_buffer)) == 0) {
            ip = ip_buffer;
            printf("Using network IP instead: %s\n", ip);
        } else {
            printf("Failed to auto-detect. Using %s (may not work across laptops)\n", argv[2]);
        }
    }
    
    int nm_port = atoi(argv[3]);
    int client_port = atoi(argv[4]);
    char *nm_ip = argv[5];
    int nm_connect_port = atoi(argv[6]);
    char *storage_path = (argc >= 8) ? argv[7] : "./storage";
    
    printf("=================================================\n");
    printf("      Docs++ Storage Server Starting             \n");
    printf("=================================================\n");
    printf("SS ID:            %s\n", ss_id);
    printf("IP Address:       %s\n", ip);
    printf("NM Port:          %d\n", nm_port);
    printf("Client Port:      %d\n", client_port);
    printf("Storage Path:     %s\n", storage_path);
    printf("=================================================\n");
    printf("Connecting to NM: %s:%d\n", nm_ip, nm_connect_port);
    printf("=================================================\n\n");
    
    // Setup signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    // Initialize Storage Server
    init_storage_server(&ss, ss_id, ip, nm_port, client_port, storage_path);
    
    // Connect to Name Server
    if (connect_to_nm(&ss, nm_ip, nm_connect_port) != 0) {
        fprintf(stderr, "Failed to connect to Name Server\n");
        return 1;
    }
    
    printf("Successfully connected to Name Server!\n\n");
    
    // Send file list if any
    send_file_list_to_nm(&ss);
    
    // Create threads for handling connections
    pthread_t nm_thread, client_thread;
    
    if (pthread_create(&nm_thread, NULL, handle_nm_commands, &ss) != 0) {
        fprintf(stderr, "Failed to create NM command handler thread\n");
        return 1;
    }
    
    if (pthread_create(&client_thread, NULL, handle_client_connections, &ss) != 0) {
        fprintf(stderr, "Failed to create client connection thread\n");
        return 1;
    }
    
    printf("Storage Server is running. Press Ctrl+C to stop.\n\n");
    
    // Keep main thread alive
    pthread_join(nm_thread, NULL);
    pthread_join(client_thread, NULL);
    
    cleanup_storage_server(&ss);
    return 0;
}
