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
    int is_active;         // 1 if server is active, 0 if failed
    time_t last_heartbeat; // timestamp of last successful communication
    int failure_count;     // number of consecutive failures
} StorageInfo;

// File metadata structure
typedef struct {
    char* filename;
    char* owner;
    StorageInfo* primary_storage;    // primary storage server
    StorageInfo** replica_storages;  // array of replica storage servers
    int replica_count;               // number of replicas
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

// Access request structure
typedef struct {
    char* requestor;    // username requesting access
    char* filename;     // file they want access to
    char* owner;        // file owner
    time_t timestamp;   // when request was made
    int read_request;   // 1 if requesting read access
    int write_request;  // 1 if requesting write access
} AccessRequest;

// Client info structure
typedef struct {
    char* username;
    char* ip_address;
    int nm_port;       // port for NM connection
    int ss_port;       // port for SS connection
    time_t connected_at;
    int is_active;
} ClientInfo;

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
    HashMap* access_requests; // request_id -> AccessRequest
    HashMap* clients;       // username -> ClientInfo
    pthread_mutex_t lock;
    int next_storage_id;
    int replication_factor;   // number of replicas per file (default 2)
    pthread_t heartbeat_thread; // thread for monitoring storage servers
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
void handle_requestaccess(NameServer* ns, cJSON* request, cJSON* response);
void handle_viewrequests(NameServer* ns, cJSON* request, cJSON* response);
void handle_approverequest(NameServer* ns, cJSON* request, cJSON* response);
void handle_denyrequest(NameServer* ns, cJSON* request, cJSON* response);
void handle_register_client(NameServer* ns, cJSON* request, cJSON* response);
void handle_disconnect_client(NameServer* ns, cJSON* request, cJSON* response);
void handle_get_replicas(NameServer* ns, cJSON* request, cJSON* response);
void handle_heartbeat(NameServer* ns, cJSON* request, cJSON* response);
void* heartbeat_monitor(void* arg);
void detect_storage_failures(NameServer* ns);
void replicate_to_storage(NameServer* ns, const char* filename, StorageInfo* target_storage);
StorageInfo* select_replica_storage(NameServer* ns, FileMetadata* meta);
void handle_storage_failure(NameServer* ns, StorageInfo* failed_storage);
void handle_storage_recovery(NameServer* ns, StorageInfo* recovered_storage);
void destroy_nameserver(NameServer* ns);

#endif // NAMESERVER_H
