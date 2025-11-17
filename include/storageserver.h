#ifndef STORAGESERVER_H
#define STORAGESERVER_H

#include "common.h"
#include "logging.h"
#include "hashmap.h"
#include "../include/cJSON.h"

#define DATA_DIR "data"
#define HISTORY_DIR "history"
#define SS_LOG_FILE "storageserver.log"

// Sentence lock structure
typedef struct {
    char* username;
    int locked;
} SentenceLock;

// Undo stack node
typedef struct UndoNode {
    char* content;
    struct UndoNode* next;
} UndoNode;

// Pending edit structure
typedef struct {
    StringArray* words;
    int leading;
} PendingEdit;

// Storage server structure
typedef struct {
    int sockfd;
    int port;
    char* host;
    char* storage_id;        // Storage ID assigned by nameserver
    DocsLogger* logger;
    char* nameserver_host;
    int nameserver_port;
    HashMap* locks;          // filename -> HashMap<sentence_id, SentenceLock>
    HashMap* undo_stack;     // filename -> UndoNode* (linked list)
    HashMap* pending_edits;  // filename -> HashMap<sentence_id, PendingEdit>
    pthread_mutex_t lock;
} StorageServer;

// Function prototypes
StorageServer* create_storageserver(const char* host, int port, const char* ns_host, int ns_port);
void start_storageserver(StorageServer* ss);
void handle_client(StorageServer* ss, int client_sock, struct sockaddr_in client_addr);
int register_with_nameserver(StorageServer* ss);
void handle_create_file(StorageServer* ss, cJSON* request, cJSON* response);
void handle_delete_file(StorageServer* ss, cJSON* request, cJSON* response);
void handle_read(StorageServer* ss, cJSON* request, cJSON* response);
void handle_lock_sentence(StorageServer* ss, cJSON* request, cJSON* response);
void handle_unlock_sentence(StorageServer* ss, cJSON* request, cJSON* response);
void handle_update_word(StorageServer* ss, cJSON* request, cJSON* response);
void handle_undo(StorageServer* ss, cJSON* request, cJSON* response);
void handle_stream(StorageServer* ss, cJSON* request, int client_sock);
void handle_checkpoint(StorageServer* ss, cJSON* request, cJSON* response);
void handle_viewcheckpoint(StorageServer* ss, cJSON* request, cJSON* response);
void handle_revert(StorageServer* ss, cJSON* request, cJSON* response);
void handle_listcheckpoints(StorageServer* ss, cJSON* request, cJSON* response);
void destroy_storageserver(StorageServer* ss);

#endif // STORAGESERVER_H
