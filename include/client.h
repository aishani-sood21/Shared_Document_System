#ifndef CLIENT_H
#define CLIENT_H

#include "common.h"
#include "../include/cJSON.h"

#define NS_DEFAULT_HOST "127.0.0.1"
#define NS_DEFAULT_PORT 8000

// ANSI Color Codes for terminal output
#define COLOR_RESET   "\x1b[0m"
#define COLOR_RED     "\x1b[31m"
#define COLOR_GREEN   "\x1b[32m"
#define COLOR_YELLOW  "\x1b[33m"
#define COLOR_BLUE    "\x1b[34m"
#define COLOR_MAGENTA "\x1b[35m"
#define COLOR_CYAN    "\x1b[36m"
#define COLOR_WHITE   "\x1b[37m"
#define COLOR_BOLD    "\x1b[1m"
#define COLOR_DIM     "\x1b[2m"

// Helper macros for colored output
#define PRINT_SUCCESS(msg, ...) printf(COLOR_CYAN "✓ " msg COLOR_RESET "\n", ##__VA_ARGS__)
#define PRINT_ERROR(msg, ...) printf(COLOR_RED "✗ Error: " msg COLOR_RESET "\n", ##__VA_ARGS__)
#define PRINT_WARNING(msg, ...) printf(COLOR_YELLOW "⚠ Warning: " msg COLOR_RESET "\n", ##__VA_ARGS__)
#define PRINT_INFO(msg, ...) printf(COLOR_MAGENTA "ℹ " msg COLOR_RESET "\n", ##__VA_ARGS__)
#define PRINT_HEADER(msg, ...) printf(COLOR_BOLD COLOR_MAGENTA msg COLOR_RESET "\n", ##__VA_ARGS__)

// Client structure
typedef struct {
    char* username;
    char* ns_host;
    int ns_port;
} Client;

// Function prototypes
Client* create_client(const char* username, const char* ns_host, int ns_port);
void run_client(Client* client);
void handle_view(Client* client, char* args);
void handle_read(Client* client, char* filename);
void handle_create(Client* client, char* filename);
void handle_write(Client* client, char* args);
void handle_undo(Client* client, char* filename);
void handle_info(Client* client, char* filename);
void handle_delete(Client* client, char* filename);
void handle_stream(Client* client, char* filename);
void handle_list(Client* client);
void handle_addaccess(Client* client, char* args);
void handle_remaccess(Client* client, char* args);
void handle_exec(Client* client, char* filename);
void handle_createfolder(Client* client, char* foldername);
void handle_move(Client* client, char* args);
void handle_viewfolder(Client* client, char* foldername);
void handle_checkpoint(Client* client, char* args);
void handle_viewcheckpoint(Client* client, char* args);
void handle_revert(Client* client, char* args);
void handle_listcheckpoints(Client* client, char* filename);
void handle_requestaccess(Client* client, char* args);
void handle_viewrequests(Client* client);
void handle_approverequest(Client* client, char* request_id);
void handle_denyrequest(Client* client, char* request_id);
void destroy_client(Client* client);
int register_client(Client* client);
int disconnect_client(Client* client);

#endif // CLIENT_H
