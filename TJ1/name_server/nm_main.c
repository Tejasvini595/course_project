#include "name_server.h"
#include "../common/utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>

static NameServer ns;

void signal_handler(int sig) 
{
    if (sig == SIGINT || sig == SIGTERM) 
    {
        printf("\n Shutting down Name Server...\n");
        cleanup_name_server(&ns);
        exit(0);
    }
}

int main(int argc, char *argv[]) 
{
    int ss_port = 8080;      // Default port for Storage Servers
    int client_port = 9090;  // Default port for Clients
    
    if (argc >= 3) 
    {
        ss_port = atoi(argv[1]);
        client_port = atoi(argv[2]);
    }
    
    printf("=================================================\n");
    printf("         Docs++ Name Server Starting            \n");
    printf("=================================================\n");
    printf("Storage Server Port: %d\n", ss_port);
    printf("Client Port:         %d\n", client_port);
    printf("=================================================\n\n");
    
    // Setup signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    // Initialize Name Server
    init_name_server(&ns, ss_port, client_port);
    
    // Create threads for handling connections
    pthread_t ss_thread, client_thread, cache_thread;
    
    if (pthread_create(&ss_thread, NULL, handle_ss_connections, &ns) != 0) 
    {
        fprintf(stderr, "Failed to create SS connection thread\n");
        return 1;
    }
    
    if (pthread_create(&client_thread, NULL, handle_client_connections, &ns) != 0) 
    {
        fprintf(stderr, "Failed to create client connection thread\n");
        return 1;
    }
    
    // Create cache maintenance thread for efficient search optimization
    if (pthread_create(&cache_thread, NULL, cache_maintenance_thread, &ns) != 0) 
    {
        fprintf(stderr, "Failed to create cache maintenance thread\n");
        return 1;
    }
    
    printf("Name Server is running. Press Ctrl+C to stop.\n\n");
    
    // Keep main thread alive
    pthread_join(ss_thread, NULL);
    pthread_join(client_thread, NULL);
    pthread_join(cache_thread, NULL);
    
    cleanup_name_server(&ns);
    return 0;
}
