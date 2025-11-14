#ifndef CLIENT_H
#define CLIENT_H

#include "common.h"
#include "../include/cJSON.h"

#define NS_DEFAULT_HOST "127.0.0.1"
#define NS_DEFAULT_PORT 8000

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
void destroy_client(Client* client);

#endif // CLIENT_H
