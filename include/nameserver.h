#ifndef NAMESERVER_H
#define NAMESERVER_H

#include "common.h"
#include "logging.h"
#include "hashmap.h"
#include "../include/cJSON.h"

#define METADATA_FILE "metadata.json"
#define USERS_FILE "users.json"
#define NS_LOG_FILE "nameserver.log"

// Storage info structure
typedef struct {
    char* id;
    char* host;
    int port;
} StorageInfo;

// File metadata structure
typedef struct {
    char* filename;
    char* owner;
    StorageInfo* storage;
    HashMap* access;  // username -> permissions (r/w)
    time_t last_access;
    time_t last_modified;
    int word_count;
    int char_count;
    char* folder;     // folder path (e.g., "/folder1/subfolder2")
    HashMap* checkpoints;  // checkpoint_tag -> checkpoint_time
} FileMetadata;

// Folder metadata structure
typedef struct {
    char* foldername;
    char* owner;
    char* parent;     // parent folder path (NULL for root folders)
    time_t created;
} FolderMetadata;

// Name server structure
typedef struct {
    int sockfd;
    int port;
    DocsLogger* logger;
    HashMap* metadata;      // filename -> FileMetadata
    HashMap* storages;      // storage_id -> StorageInfo
    HashMap* file_index;    // filename -> storage_id (O(1) lookup)
    HashMap* users;         // username -> 1 (set)
    HashMap* folders;       // foldername -> FolderMetadata
    pthread_mutex_t lock;
    int next_storage_id;
} NameServer;

// Function prototypes
NameServer* create_nameserver(int port);
void start_nameserver(NameServer* ns);
void handle_client(NameServer* ns, int client_sock, struct sockaddr_in client_addr);
void load_metadata(NameServer* ns);
void save_metadata(NameServer* ns);
void register_storage(NameServer* ns, cJSON* request, cJSON* response);
void handle_create(NameServer* ns, cJSON* request, cJSON* response);
void handle_get_location(NameServer* ns, cJSON* request, cJSON* response);
void handle_view(NameServer* ns, cJSON* request, cJSON* response);
void handle_list_users(NameServer* ns, cJSON* request, cJSON* response);
void handle_addaccess(NameServer* ns, cJSON* request, cJSON* response);
void handle_remaccess(NameServer* ns, cJSON* request, cJSON* response);
void handle_check_write_access(NameServer* ns, cJSON* request, cJSON* response);
void handle_update_stats(NameServer* ns, cJSON* request, cJSON* response);
void handle_info(NameServer* ns, cJSON* request, cJSON* response);
void handle_delete(NameServer* ns, cJSON* request, cJSON* response);
void handle_exec(NameServer* ns, cJSON* request, cJSON* response);
void handle_createfolder(NameServer* ns, cJSON* request, cJSON* response);
void handle_move(NameServer* ns, cJSON* request, cJSON* response);
void handle_viewfolder(NameServer* ns, cJSON* request, cJSON* response);
void handle_checkpoint(NameServer* ns, cJSON* request, cJSON* response);
void handle_listcheckpoints(NameServer* ns, cJSON* request, cJSON* response);
void destroy_nameserver(NameServer* ns);

#endif // NAMESERVER_H
