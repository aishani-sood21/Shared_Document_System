#include "../include/nameserver.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>

// Helper: Create FileMetadata
static FileMetadata* create_file_metadata(const char* filename, const char* owner, StorageInfo* primary_storage) {
    FileMetadata* meta = (FileMetadata*)malloc(sizeof(FileMetadata));
    meta->filename = strdup(filename);
    meta->owner = strdup(owner);
    meta->primary_storage = primary_storage;
    meta->replica_storages = NULL;
    meta->replica_count = 0;
    meta->access = create_hashmap(16);
    meta->last_access = time(NULL);
    meta->last_modified = time(NULL);
    meta->word_count = 0;
    meta->char_count = 0;
    meta->folder = strdup("/");  // Default to root folder
    meta->checkpoints = create_hashmap(16);
    
    // Owner has full access
    int* perms = (int*)malloc(sizeof(int) * 2);  // [read, write]
    perms[0] = 1;  // read
    perms[1] = 1;  // write
    hashmap_put(meta->access, owner, perms);
    
    return meta;
}

// Helper: Create FolderMetadata
static FolderMetadata* create_folder_metadata(const char* foldername, const char* owner, const char* parent) {
    FolderMetadata* meta = (FolderMetadata*)malloc(sizeof(FolderMetadata));
    meta->foldername = strdup(foldername);
    meta->owner = strdup(owner);
    meta->parent = parent ? strdup(parent) : NULL;
    meta->created = time(NULL);
    return meta;
}

// Helper: Free AccessRequest
static void free_access_request(void* ptr) {
    AccessRequest* req = (AccessRequest*)ptr;
    if (!req) return;
    free(req->requestor);
    free(req->filename);
    free(req->owner);
    free(req);
}

// Helper: Free FolderMetadata
static void free_folder_metadata(void* ptr) {
    FolderMetadata* meta = (FolderMetadata*)ptr;
    if (!meta) return;
    free(meta->foldername);
    free(meta->owner);
    if (meta->parent) free(meta->parent);
    free(meta);
}

// Helper: Free FileMetadata
static void free_file_metadata(void* ptr) {
    FileMetadata* meta = (FileMetadata*)ptr;
    if (!meta) return;
    free(meta->filename);
    free(meta->owner);
    if (meta->folder) free(meta->folder);
    // Don't free primary_storage - it's shared
    // Free replica_storages array (but not the StorageInfo objects themselves)
    if (meta->replica_storages) free(meta->replica_storages);
    destroy_hashmap(meta->access, free);
    destroy_hashmap(meta->checkpoints, NULL);
    free(meta);
}

// Helper: Free StorageInfo
static void free_storage_info(void* ptr) {
    StorageInfo* info = (StorageInfo*)ptr;
    if (!info) return;
    free(info->id);
    free(info->host);
    free(info);
}

// Helper: Free ClientInfo
static void free_client_info(void* ptr) {
    ClientInfo* info = (ClientInfo*)ptr;
    if (!info) return;
    free(info->username);
    free(info->ip_address);
    free(info);
}

// Create name server
NameServer* create_nameserver(int port) {
    NameServer* ns = (NameServer*)malloc(sizeof(NameServer));
    ns->port = port;
    ns->logger = create_logger("NameServer", NS_LOG_FILE);
    ns->metadata = create_hashmap(128);
    ns->storages = create_hashmap(16);
    ns->file_index = create_hashmap(128);
    ns->users = create_hashmap(64);
    ns->folders = create_hashmap(64);
    ns->access_requests = create_hashmap(128);
    ns->clients = create_hashmap(64);
    pthread_mutex_init(&ns->lock, NULL);
    ns->next_storage_id = 1;
    ns->replication_factor = 2;  // Default: primary + 1 replica
    
    char msg[256];
    sprintf(msg, "Listening on 0.0.0.0:%d", port);
    log_event(ns->logger, msg);
    log_event(ns->logger, "====================================");
    
    // Load existing data
    load_metadata(ns);
    
    return ns;
}

// Load metadata from JSON file
void load_metadata(NameServer* ns) {
    // Load users
    char* users_content = read_file_content(USERS_FILE);
    if (users_content) {
        cJSON* users_json = cJSON_Parse(users_content);
        if (users_json && cJSON_IsArray(users_json)) {
            int size = cJSON_GetArraySize(users_json);
            for (int i = 0; i < size; i++) {
                cJSON* user = cJSON_GetArrayItem(users_json, i);
                if (cJSON_IsString(user)) {
                    hashmap_put(ns->users, user->valuestring, (void*)1);
                }
            }
        }
        cJSON_Delete(users_json);
        free(users_content);
    } else {
        // Default users
        hashmap_put(ns->users, "alice", (void*)1);
        hashmap_put(ns->users, "bob", (void*)1);
        hashmap_put(ns->users, "carol", (void*)1);
        hashmap_put(ns->users, "charlie", (void*)1);
    }
    
    // Load metadata
    char* meta_content = read_file_content(METADATA_FILE);
    if (meta_content) {
        cJSON* meta_json = cJSON_Parse(meta_content);
        if (meta_json && cJSON_IsObject(meta_json)) {
            cJSON* file = NULL;
            cJSON_ArrayForEach(file, meta_json) {
                const char* filename = file->string;
                cJSON* owner_json = cJSON_GetObjectItem(file, "owner");
                cJSON* storage_json = cJSON_GetObjectItem(file, "storage");
                cJSON* access_json = cJSON_GetObjectItem(file, "access");
                
                if (owner_json && storage_json) {
                    // Create storage info
                    StorageInfo* storage = (StorageInfo*)malloc(sizeof(StorageInfo));
                    storage->id = strdup(cJSON_GetObjectItem(storage_json, "id")->valuestring);
                    storage->host = strdup(cJSON_GetObjectItem(storage_json, "host")->valuestring);
                    storage->port = cJSON_GetObjectItem(storage_json, "port")->valueint;
                    storage->is_active = 0;  // Initially inactive until storage server registers
                    storage->last_heartbeat = 0;
                    storage->failure_count = 0;
                    
                    // Create metadata
                    FileMetadata* meta = create_file_metadata(filename, owner_json->valuestring, storage);
                    
                    // Load replicas if present
                    cJSON* replicas_json = cJSON_GetObjectItem(file, "replicas");
                    if (replicas_json && cJSON_IsArray(replicas_json)) {
                        int replica_array_size = cJSON_GetArraySize(replicas_json);
                        if (replica_array_size > 0) {
                            meta->replica_storages = (StorageInfo**)malloc(replica_array_size * sizeof(StorageInfo*));
                            meta->replica_count = 0;
                            
                            for (int r = 0; r < replica_array_size; r++) {
                                cJSON* replica_obj = cJSON_GetArrayItem(replicas_json, r);
                                if (replica_obj) {
                                    StorageInfo* replica = (StorageInfo*)malloc(sizeof(StorageInfo));
                                    replica->id = strdup(cJSON_GetObjectItem(replica_obj, "id")->valuestring);
                                    replica->host = strdup(cJSON_GetObjectItem(replica_obj, "host")->valuestring);
                                    replica->port = cJSON_GetObjectItem(replica_obj, "port")->valueint;
                                    replica->is_active = 0;  // Initially inactive until storage server registers
                                    replica->last_heartbeat = 0;
                                    replica->failure_count = 0;
                                    meta->replica_storages[meta->replica_count] = replica;
                                    meta->replica_count++;
                                }
                            }
                        }
                    }
                    
                    // Load access control
                    if (access_json) {
                        cJSON* user_access = NULL;
                        cJSON_ArrayForEach(user_access, access_json) {
                            const char* user = user_access->string;
                            cJSON* r = cJSON_GetObjectItem(user_access, "r");
                            cJSON* w = cJSON_GetObjectItem(user_access, "w");
                            
                            int* perms = (int*)malloc(sizeof(int) * 2);
                            perms[0] = (r && cJSON_IsTrue(r)) ? 1 : 0;
                            perms[1] = (w && cJSON_IsTrue(w)) ? 1 : 0;
                            hashmap_put(meta->access, user, perms);
                        }
                    }
                    
                    // Load stats
                    cJSON* wc = cJSON_GetObjectItem(file, "word_count");
                    cJSON* cc = cJSON_GetObjectItem(file, "char_count");
                    cJSON* la = cJSON_GetObjectItem(file, "last_access");
                    cJSON* lm = cJSON_GetObjectItem(file, "last_modified");
                    cJSON* folder_json = cJSON_GetObjectItem(file, "folder");
                    
                    if (wc) meta->word_count = wc->valueint;
                    if (cc) meta->char_count = cc->valueint;
                    if (la) meta->last_access = (time_t)la->valuedouble;
                    if (lm) meta->last_modified = (time_t)lm->valuedouble;
                    if (folder_json) {
                        if (meta->folder) free(meta->folder);
                        meta->folder = strdup(folder_json->valuestring);
                    }
                    
                    hashmap_put(ns->metadata, filename, meta);
                    hashmap_put(ns->file_index, filename, strdup(storage->id));
                }
            }
            
            char msg[128];
            sprintf(msg, "Loaded %d files into index", hashmap_size(ns->metadata));
            log_event(ns->logger, msg);
        }
        cJSON_Delete(meta_json);
        free(meta_content);
    }
    
    // Load folders
    char* folders_content = read_file_content("folders.json");
    if (folders_content) {
        cJSON* folders_json = cJSON_Parse(folders_content);
        if (folders_json && cJSON_IsObject(folders_json)) {
            cJSON* folder = NULL;
            cJSON_ArrayForEach(folder, folders_json) {
                const char* foldername = folder->string;
                cJSON* owner_json = cJSON_GetObjectItem(folder, "owner");
                cJSON* parent_json = cJSON_GetObjectItem(folder, "parent");
                cJSON* created_json = cJSON_GetObjectItem(folder, "created");
                
                if (owner_json) {
                    const char* parent = parent_json ? parent_json->valuestring : NULL;
                    FolderMetadata* folder_meta = create_folder_metadata(foldername, owner_json->valuestring, parent);
                    if (created_json) {
                        folder_meta->created = (time_t)created_json->valuedouble;
                    }
                    hashmap_put(ns->folders, foldername, folder_meta);
                }
            }
            
            char msg[128];
            sprintf(msg, "Loaded %d folders into index", hashmap_size(ns->folders));
            log_event(ns->logger, msg);
        }
        cJSON_Delete(folders_json);
        free(folders_content);
    }
}

// Save metadata to JSON file
void save_metadata(NameServer* ns) {
    pthread_mutex_lock(&ns->lock);
    
    // Save users
    cJSON* users_json = cJSON_CreateArray();
    int user_count = 0;
    char** user_keys = hashmap_keys(ns->users, &user_count);
    for (int i = 0; i < user_count; i++) {
        cJSON_AddItemToArray(users_json, cJSON_CreateString(user_keys[i]));
        free(user_keys[i]);
    }
    free(user_keys);
    
    char* users_str = cJSON_Print(users_json);
    write_file_content(USERS_FILE, users_str);
    free(users_str);
    cJSON_Delete(users_json);
    
    // Save metadata
    cJSON* meta_json = cJSON_CreateObject();
    int file_count = 0;
    char** file_keys = hashmap_keys(ns->metadata, &file_count);
    
    for (int i = 0; i < file_count; i++) {
        FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, file_keys[i]);
        if (!meta) continue;
        
        cJSON* file_obj = cJSON_CreateObject();
        cJSON_AddStringToObject(file_obj, "owner", meta->owner);
        
        // Storage info
        cJSON* storage_obj = cJSON_CreateObject();
        cJSON_AddStringToObject(storage_obj, "id", meta->primary_storage->id);
        cJSON_AddStringToObject(storage_obj, "host", meta->primary_storage->host);
        cJSON_AddNumberToObject(storage_obj, "port", meta->primary_storage->port);
        cJSON_AddItemToObject(file_obj, "storage", storage_obj);
        
        // Replica info
        if (meta->replica_count > 0 && meta->replica_storages) {
            cJSON* replicas_array = cJSON_CreateArray();
            for (int j = 0; j < meta->replica_count; j++) {
                if (meta->replica_storages[j]) {
                    cJSON* replica_obj = cJSON_CreateObject();
                    cJSON_AddStringToObject(replica_obj, "id", meta->replica_storages[j]->id);
                    cJSON_AddStringToObject(replica_obj, "host", meta->replica_storages[j]->host);
                    cJSON_AddNumberToObject(replica_obj, "port", meta->replica_storages[j]->port);
                    cJSON_AddItemToArray(replicas_array, replica_obj);
                }
            }
            cJSON_AddItemToObject(file_obj, "replicas", replicas_array);
        }
        
        // Access control
        cJSON* access_obj = cJSON_CreateObject();
        int access_count = 0;
        char** access_keys = hashmap_keys(meta->access, &access_count);
        for (int j = 0; j < access_count; j++) {
            int* perms = (int*)hashmap_get(meta->access, access_keys[j]);
            if (perms) {
                cJSON* perm_obj = cJSON_CreateObject();
                cJSON_AddBoolToObject(perm_obj, "r", perms[0]);
                cJSON_AddBoolToObject(perm_obj, "w", perms[1]);
                cJSON_AddItemToObject(access_obj, access_keys[j], perm_obj);
            }
            free(access_keys[j]);
        }
        free(access_keys);
        cJSON_AddItemToObject(file_obj, "access", access_obj);
        
        // Stats
        cJSON_AddNumberToObject(file_obj, "word_count", meta->word_count);
        cJSON_AddNumberToObject(file_obj, "char_count", meta->char_count);
        cJSON_AddNumberToObject(file_obj, "last_access", (double)meta->last_access);
        cJSON_AddNumberToObject(file_obj, "last_modified", (double)meta->last_modified);
        cJSON_AddStringToObject(file_obj, "folder", meta->folder ? meta->folder : "/");
        
        cJSON_AddItemToObject(meta_json, file_keys[i], file_obj);
        free(file_keys[i]);
    }
    free(file_keys);
    
    char* meta_str = cJSON_Print(meta_json);
    write_file_content(METADATA_FILE, meta_str);
    free(meta_str);
    cJSON_Delete(meta_json);
    
    // Save folders
    cJSON* folders_json = cJSON_CreateObject();
    int folder_count = 0;
    char** folder_keys = hashmap_keys(ns->folders, &folder_count);
    
    for (int i = 0; i < folder_count; i++) {
        FolderMetadata* folder_meta = (FolderMetadata*)hashmap_get(ns->folders, folder_keys[i]);
        if (!folder_meta) continue;
        
        cJSON* folder_obj = cJSON_CreateObject();
        cJSON_AddStringToObject(folder_obj, "owner", folder_meta->owner);
        if (folder_meta->parent) {
            cJSON_AddStringToObject(folder_obj, "parent", folder_meta->parent);
        }
        cJSON_AddNumberToObject(folder_obj, "created", (double)folder_meta->created);
        
        cJSON_AddItemToObject(folders_json, folder_keys[i], folder_obj);
        free(folder_keys[i]);
    }
    free(folder_keys);
    
    char* folders_str = cJSON_Print(folders_json);
    write_file_content("folders.json", folders_str);
    free(folders_str);
    cJSON_Delete(folders_json);
    
    pthread_mutex_unlock(&ns->lock);
}

// Register storage server
void register_storage(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* host_json = cJSON_GetObjectItem(request, "host");
    cJSON* port_json = cJSON_GetObjectItem(request, "port");
    cJSON* storage_id_json = cJSON_GetObjectItem(request, "storage_id");
    
    if (!host_json || !port_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    pthread_mutex_lock(&ns->lock);
    
    // Use provided storage_id or generate a new one
    char storage_id[32];
    if (storage_id_json && storage_id_json->valuestring) {
        strncpy(storage_id, storage_id_json->valuestring, sizeof(storage_id) - 1);
        storage_id[sizeof(storage_id) - 1] = '\0';
    } else {
        sprintf(storage_id, "store%d", ns->next_storage_id++);
    }
    
    // Check if this storage server is re-registering
    StorageInfo* existing = (StorageInfo*)hashmap_get(ns->storages, storage_id);
    if (existing) {
        // Storage server is reconnecting - mark it as active
        existing->is_active = 1;
        existing->last_heartbeat = time(NULL);
        existing->failure_count = 0;
        
        // Update all file metadata that references this storage to ensure pointers are correct
        int file_count_reconnect;
        char** file_keys_reconnect = hashmap_keys(ns->metadata, &file_count_reconnect);
        for (int i = 0; i < file_count_reconnect; i++) {
            FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, file_keys_reconnect[i]);
            if (meta) {
                // Update primary storage pointer if it matches
                if (meta->primary_storage && strcmp(meta->primary_storage->id, storage_id) == 0) {
                    if (meta->primary_storage != existing) {
                        // Free the old pointer and use the active one
                        if (meta->primary_storage != existing) {
                            // Only free if it's truly a different object
                            free(meta->primary_storage->id);
                            free(meta->primary_storage->host);
                            free(meta->primary_storage);
                        }
                        meta->primary_storage = existing;
                    }
                }
                // Update replica storage pointers if they match
                for (int j = 0; j < meta->replica_count; j++) {
                    if (meta->replica_storages[j] && strcmp(meta->replica_storages[j]->id, storage_id) == 0) {
                        if (meta->replica_storages[j] != existing) {
                            free(meta->replica_storages[j]->id);
                            free(meta->replica_storages[j]->host);
                            free(meta->replica_storages[j]);
                            meta->replica_storages[j] = existing;
                        }
                    }
                }
            }
            free(file_keys_reconnect[i]);
        }
        free(file_keys_reconnect);
        
        char msg[256];
        sprintf(msg, "Storage server reconnected: %s at %s:%d", storage_id, existing->host, existing->port);
        log_event(ns->logger, msg);
        
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "ok");
        cJSON_AddStringToObject(response, "storage_id", storage_id);
        cJSON_AddNumberToObject(response, "error_code", SUCCESS);
        return;
    }
    
    StorageInfo* info = (StorageInfo*)malloc(sizeof(StorageInfo));
    info->id = strdup(storage_id);
    info->host = strdup(host_json->valuestring);
    info->port = port_json->valueint;
    info->is_active = 1;
    info->last_heartbeat = time(NULL);
    info->failure_count = 0;
    
    hashmap_put(ns->storages, storage_id, info);
    
    // Update any file metadata that references this storage ID to use the new active StorageInfo
    int file_count;
    char** file_keys = hashmap_keys(ns->metadata, &file_count);
    for (int i = 0; i < file_count; i++) {
        FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, file_keys[i]);
        if (meta && meta->primary_storage && strcmp(meta->primary_storage->id, storage_id) == 0) {
            // Free the old inactive storage info and point to the new active one
            free(meta->primary_storage->id);
            free(meta->primary_storage->host);
            free(meta->primary_storage);
            meta->primary_storage = info;
        }
        // Also update replicas
        for (int j = 0; j < meta->replica_count; j++) {
            if (meta->replica_storages[j] && strcmp(meta->replica_storages[j]->id, storage_id) == 0) {
                free(meta->replica_storages[j]->id);
                free(meta->replica_storages[j]->host);
                free(meta->replica_storages[j]);
                meta->replica_storages[j] = info;
            }
        }
        free(file_keys[i]);
    }
    free(file_keys);
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddStringToObject(response, "storage_id", storage_id);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "Storage server registered: %s at %s:%d", storage_id, info->host, info->port);
    log_event(ns->logger, msg);
}

// Handle CREATE
void handle_create(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    
    if (!username_json || !filename_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* filename = filename_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    // Check if user exists
    if (!hashmap_contains(ns->users, username)) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "unknown user");
        cJSON_AddNumberToObject(response, "error_code", INVALID_USERNAME);
        return;
    }
    
    // Check if file exists
    if (hashmap_contains(ns->metadata, filename)) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "file exists");
        cJSON_AddNumberToObject(response, "error_code", FILE_EXISTS);
        return;
    }
    
    // Check if storage available
    int storage_count = 0;
    char** storage_keys = hashmap_keys(ns->storages, &storage_count);
    if (storage_count == 0) {
        free(storage_keys);
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "no storage registered");
        cJSON_AddNumberToObject(response, "error_code", STORAGE_SERVER_UNAVAILABLE);
        return;
    }
    
    // Get first active storage as primary
    StorageInfo* primary_storage = NULL;
    for (int i = 0; i < storage_count; i++) {
        StorageInfo* storage = (StorageInfo*)hashmap_get(ns->storages, storage_keys[i]);
        if (storage && storage->is_active) {
            primary_storage = storage;
            break;
        }
    }
    
    if (!primary_storage) {
        for (int i = 0; i < storage_count; i++) free(storage_keys[i]);
        free(storage_keys);
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "no active storage available");
        cJSON_AddNumberToObject(response, "error_code", STORAGE_SERVER_UNAVAILABLE);
        return;
    }
    
    // Create metadata
    FileMetadata* meta = create_file_metadata(filename, username, primary_storage);
    
    // Set up replicas if we have multiple storage servers
    if (storage_count > 1 && ns->replication_factor > 1) {
        meta->replica_storages = (StorageInfo**)malloc((ns->replication_factor - 1) * sizeof(StorageInfo*));
        meta->replica_count = 0;
        
        for (int i = 0; i < storage_count && meta->replica_count < ns->replication_factor - 1; i++) {
            StorageInfo* storage = (StorageInfo*)hashmap_get(ns->storages, storage_keys[i]);
            if (storage && storage->is_active && storage != primary_storage) {
                meta->replica_storages[meta->replica_count] = storage;
                meta->replica_count++;
            }
        }
    }
    
    hashmap_put(ns->metadata, filename, meta);
    hashmap_put(ns->file_index, filename, strdup(primary_storage->id));
    
    for (int i = 0; i < storage_count; i++) free(storage_keys[i]);
    free(storage_keys);
    
    pthread_mutex_unlock(&ns->lock);
    
    // Tell primary storage server to create file
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "socket creation failed");
        cJSON_AddNumberToObject(response, "error_code", NETWORK_ERROR);
        return;
    }
    
    struct sockaddr_in storage_addr;
    storage_addr.sin_family = AF_INET;
    storage_addr.sin_port = htons(primary_storage->port);
    inet_pton(AF_INET, primary_storage->host, &storage_addr.sin_addr);
    
    if (connect(sock, (struct sockaddr*)&storage_addr, sizeof(storage_addr)) < 0) {
        close(sock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "cannot connect to primary storage");
        cJSON_AddNumberToObject(response, "error_code", STORAGE_SERVER_UNAVAILABLE);
        return;
    }
    
    cJSON* create_req = cJSON_CreateObject();
    cJSON_AddStringToObject(create_req, "action", "CREATE_FILE");
    cJSON_AddStringToObject(create_req, "filename", filename);
    
    send_json(sock, create_req);
    cJSON* create_resp = recv_json(sock);
    
    close(sock);
    cJSON_Delete(create_req);
    
    if (!create_resp) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "no response from primary storage");
        cJSON_AddNumberToObject(response, "error_code", STORAGE_SERVER_UNAVAILABLE);
        return;
    }
    
    cJSON_Delete(create_resp);
    
    // Replicate to replica servers synchronously
    pthread_mutex_lock(&ns->lock);
    FileMetadata* existing_meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    int replica_count_local = 0;
    StorageInfo* replicas_to_sync[10];  // Max 10 replicas
    
    if (existing_meta && existing_meta->replica_count > 0) {
        for (int i = 0; i < existing_meta->replica_count && i < 10; i++) {
            replicas_to_sync[replica_count_local++] = existing_meta->replica_storages[i];
        }
    }
    pthread_mutex_unlock(&ns->lock);
    
    // Now replicate outside of the lock to avoid blocking
    for (int i = 0; i < replica_count_local; i++) {
        StorageInfo* replica = replicas_to_sync[i];
        if (!replica || !replica->is_active) continue;
        
        int replica_sock = socket(AF_INET, SOCK_STREAM, 0);
        if (replica_sock < 0) continue;
        
        struct sockaddr_in replica_addr;
        replica_addr.sin_family = AF_INET;
        replica_addr.sin_port = htons(replica->port);
        inet_pton(AF_INET, replica->host, &replica_addr.sin_addr);
        
        if (connect(replica_sock, (struct sockaddr*)&replica_addr, sizeof(replica_addr)) == 0) {
            cJSON* replica_req = cJSON_CreateObject();
            cJSON_AddStringToObject(replica_req, "action", "CREATE_FILE");
            cJSON_AddStringToObject(replica_req, "filename", filename);
            
            send_json(replica_sock, replica_req);
            cJSON* replica_resp = recv_json(replica_sock);
            
            if (replica_resp) {
                char msg[256];
                sprintf(msg, "Replicated %s to %s", filename, replica->id);
                log_event(ns->logger, msg);
                cJSON_Delete(replica_resp);
            }
            cJSON_Delete(replica_req);
        }
        close(replica_sock);
    }
    
    save_metadata(ns);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "✓ File created: %s by %s", filename, username);
    log_event(ns->logger, msg);
}

// Handle GET_LOCATION
void handle_get_location(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    
    if (!filename_json || !username_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    const char* username = username_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        
        char msg[256];
        sprintf(msg, "File not found: %s", filename);
        log_error(ns->logger, "GET_LOCATION", FILE_NOT_FOUND, msg);
        return;
    }
    
    // Check access
    int* perms = (int*)hashmap_get(meta->access, username);
    if (!perms || !perms[0]) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "permission denied");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        
        char msg[256];
        sprintf(msg, "Access denied: %s -> %s", username, filename);
        log_error(ns->logger, "GET_LOCATION", PERMISSION_DENIED, msg);
        return;
    }
    
    // Return primary storage and all replicas for client-side failover
    cJSON* storage_obj = cJSON_CreateObject();
    
    // Add primary storage
    if (meta->primary_storage) {
        cJSON_AddStringToObject(storage_obj, "id", meta->primary_storage->id);
        cJSON_AddStringToObject(storage_obj, "host", meta->primary_storage->host);
        cJSON_AddNumberToObject(storage_obj, "port", meta->primary_storage->port);
        cJSON_AddBoolToObject(storage_obj, "is_active", meta->primary_storage->is_active);
    }
    
    // Add replicas array for client-side fallback
    if (meta->replica_count > 0) {
        cJSON* replicas_array = cJSON_CreateArray();
        for (int i = 0; i < meta->replica_count; i++) {
            if (meta->replica_storages[i]) {
                cJSON* replica_obj = cJSON_CreateObject();
                cJSON_AddStringToObject(replica_obj, "id", meta->replica_storages[i]->id);
                cJSON_AddStringToObject(replica_obj, "host", meta->replica_storages[i]->host);
                cJSON_AddNumberToObject(replica_obj, "port", meta->replica_storages[i]->port);
                cJSON_AddBoolToObject(replica_obj, "is_active", meta->replica_storages[i]->is_active);
                cJSON_AddItemToArray(replicas_array, replica_obj);
            }
        }
        cJSON_AddItemToObject(storage_obj, "replicas", replicas_array);
    }
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddItemToObject(response, "storage", storage_obj);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    save_metadata(ns);
    
    char msg[256];
    sprintf(msg, "✓ Location provided: %s -> %s", filename, meta->primary_storage ? meta->primary_storage->id : "unknown");
    log_event(ns->logger, msg);
}

// Handle VIEW
void handle_view(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* flags_json = cJSON_GetObjectItem(request, "flags");
    
    if (!username_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing username");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* flags = flags_json ? flags_json->valuestring : "";
    
    int show_all = strstr(flags, "-a") != NULL || strstr(flags, "a") != NULL;
    int show_details = strstr(flags, "-l") != NULL || strstr(flags, "l") != NULL;
    
    // Debug log
    char log_msg[256];
    snprintf(log_msg, sizeof(log_msg), "VIEW flags='%s' show_all=%d show_details=%d", 
             flags, show_all, show_details);
    log_event(ns->logger, log_msg);
    
    cJSON* files_array = cJSON_CreateArray();
    
    pthread_mutex_lock(&ns->lock);
    
    int file_count = 0;
    char** file_keys = hashmap_keys(ns->metadata, &file_count);
    
    for (int i = 0; i < file_count; i++) {
        FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, file_keys[i]);
        if (!meta) continue;
        
        // Check if user has access or show_all flag
        int* perms = (int*)hashmap_get(meta->access, username);
        
        // If not showing all files, skip files without read permission
        if (!show_all && (!perms || !perms[0])) {
            free(file_keys[i]);
            continue;
        }
        
        cJSON* file_obj = cJSON_CreateObject();
        cJSON_AddStringToObject(file_obj, "filename", meta->filename);
        
        // Show details if -l flag is present (works with or without -a)
        if (show_details) {
            cJSON_AddStringToObject(file_obj, "owner", meta->owner);
            cJSON_AddNumberToObject(file_obj, "word_count", meta->word_count);
            cJSON_AddNumberToObject(file_obj, "char_count", meta->char_count);
            
            char time_buf[64];
            struct tm* tm_info = localtime(&meta->last_access);
            strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
            cJSON_AddStringToObject(file_obj, "last_access", time_buf);
            
            tm_info = localtime(&meta->last_modified);
            strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
            cJSON_AddStringToObject(file_obj, "last_modified", time_buf);
        }
        
        cJSON_AddItemToArray(files_array, file_obj);
        free(file_keys[i]);
    }
    free(file_keys);
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddItemToObject(response, "files", files_array);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle LIST_USERS
void handle_list_users(NameServer* ns, cJSON* request, cJSON* response) {
    (void)request;  // Unused
    
    cJSON* users_array = cJSON_CreateArray();
    
    pthread_mutex_lock(&ns->lock);
    
    int user_count = 0;
    char** user_keys = hashmap_keys(ns->users, &user_count);
    
    for (int i = 0; i < user_count; i++) {
        cJSON_AddItemToArray(users_array, cJSON_CreateString(user_keys[i]));
        free(user_keys[i]);
    }
    free(user_keys);
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddItemToObject(response, "users", users_array);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle ADDACCESS
void handle_addaccess(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* target_json = cJSON_GetObjectItem(request, "target");
    cJSON* mode_json = cJSON_GetObjectItem(request, "mode");
    
    if (!username_json || !filename_json || !target_json || !mode_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* filename = filename_json->valuestring;
    const char* target = target_json->valuestring;
    const char* mode = mode_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "file not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    if (strcmp(meta->owner, username) != 0) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "only owner can add access");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        return;
    }
    
    if (!hashmap_contains(ns->users, target)) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "target user unknown");
        cJSON_AddNumberToObject(response, "error_code", INVALID_USERNAME);
        return;
    }
    
    int* perms = (int*)hashmap_get(meta->access, target);
    if (!perms) {
        perms = (int*)malloc(sizeof(int) * 2);
        perms[0] = 0;
        perms[1] = 0;
        hashmap_put(meta->access, target, perms);
    }
    
    if (strcmp(mode, "R") == 0) {
        perms[0] = 1;  // read
        perms[1] = 0;  // no write
    } else if (strcmp(mode, "W") == 0) {
        perms[0] = 1;  // read (write implies read)
        perms[1] = 1;  // write
    } else {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "invalid mode");
        cJSON_AddNumberToObject(response, "error_code", INVALID_PARAMETER);
        return;
    }
    
    // Verify permissions were set
    int* verify = (int*)hashmap_get(meta->access, target);
    if (verify) {
        char log_msg[512];
        snprintf(log_msg, sizeof(log_msg), "Access granted: %s -> %s (mode=%s, read=%d, write=%d)", 
                 filename, target, mode, verify[0], verify[1]);
        log_event(ns->logger, log_msg);
    }
    
    pthread_mutex_unlock(&ns->lock);
    
    save_metadata(ns);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "✓ Access granted: %s -> %s (%s)", filename, target, mode);
    log_event(ns->logger, msg);
}

// Handle REMACCESS
void handle_remaccess(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* target_json = cJSON_GetObjectItem(request, "target");
    
    if (!username_json || !filename_json || !target_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* filename = filename_json->valuestring;
    const char* target = target_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "file not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    if (strcmp(meta->owner, username) != 0) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "only owner can remove access");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        return;
    }
    
    hashmap_remove(meta->access, target);
    
    pthread_mutex_unlock(&ns->lock);
    
    save_metadata(ns);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "✓ Access removed: %s <- %s", filename, target);
    log_event(ns->logger, msg);
}

// Handle CHECK_WRITE_ACCESS
void handle_check_write_access(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    
    if (!filename_json || !username_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    const char* username = username_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    int* perms = (int*)hashmap_get(meta->access, username);
    
    // Log the permission check for debugging
    char log_msg[512];
    if (perms) {
        snprintf(log_msg, sizeof(log_msg), "CHECK_WRITE_ACCESS: %s for %s - perms found: read=%d, write=%d", 
                 filename, username, perms[0], perms[1]);
    } else {
        snprintf(log_msg, sizeof(log_msg), "CHECK_WRITE_ACCESS: %s for %s - NO permissions found", 
                 filename, username);
    }
    log_event(ns->logger, log_msg);
    
    if (!perms || !perms[0]) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "permission denied");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        return;
    }
    
    if (!perms[1]) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "write access denied");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        return;
    }
    
    cJSON* storage_obj = cJSON_CreateObject();
    cJSON_AddStringToObject(storage_obj, "id", meta->primary_storage->id);
    cJSON_AddStringToObject(storage_obj, "host", meta->primary_storage->host);
    cJSON_AddNumberToObject(storage_obj, "port", meta->primary_storage->port);
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddItemToObject(response, "storage", storage_obj);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle UPDATE_FILE_STATS
void handle_update_stats(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* word_count_json = cJSON_GetObjectItem(request, "word_count");
    cJSON* char_count_json = cJSON_GetObjectItem(request, "char_count");
    
    if (!filename_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing filename");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    if (word_count_json) meta->word_count = word_count_json->valueint;
    if (char_count_json) meta->char_count = char_count_json->valueint;
    meta->last_modified = time(NULL);
    
    pthread_mutex_unlock(&ns->lock);
    
    save_metadata(ns);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle INFO
void handle_info(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    
    if (!filename_json || !username_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    cJSON* info_obj = cJSON_CreateObject();
    cJSON_AddStringToObject(info_obj, "filename", meta->filename);
    cJSON_AddStringToObject(info_obj, "owner", meta->owner);
    cJSON_AddNumberToObject(info_obj, "word_count", meta->word_count);
    cJSON_AddNumberToObject(info_obj, "char_count", meta->char_count);
    cJSON_AddNumberToObject(info_obj, "size", meta->char_count); // Size in bytes (same as char_count)
    
    char time_buf[64];
    struct tm* tm_info = localtime(&meta->last_access);
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
    cJSON_AddStringToObject(info_obj, "last_access", time_buf);
    
    tm_info = localtime(&meta->last_modified);
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
    cJSON_AddStringToObject(info_obj, "last_modified", time_buf);
    
    // Access list
    cJSON* access_array = cJSON_CreateArray();
    int access_count = 0;
    char** access_keys = hashmap_keys(meta->access, &access_count);
    for (int i = 0; i < access_count; i++) {
        int* perms = (int*)hashmap_get(meta->access, access_keys[i]);
        if (perms) {
            char perm_str[16];
            sprintf(perm_str, "%s:%s", access_keys[i], perms[1] ? "RW" : "R");
            cJSON_AddItemToArray(access_array, cJSON_CreateString(perm_str));
        }
        free(access_keys[i]);
    }
    free(access_keys);
    cJSON_AddItemToObject(info_obj, "access_list", access_array);
    
    cJSON_AddStringToObject(info_obj, "storage_id", meta->primary_storage->id);
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddItemToObject(response, "info", info_obj);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle DELETE
void handle_delete(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    
    if (!username_json || !filename_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* filename = filename_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "file not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    if (strcmp(meta->owner, username) != 0) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "only owner can delete");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        return;
    }
    
    StorageInfo* storage = meta->primary_storage;
    
    pthread_mutex_unlock(&ns->lock);
    
    // Tell storage to delete file
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock >= 0) {
        struct sockaddr_in storage_addr;
        storage_addr.sin_family = AF_INET;
        storage_addr.sin_port = htons(storage->port);
        inet_pton(AF_INET, storage->host, &storage_addr.sin_addr);
        
        if (connect(sock, (struct sockaddr*)&storage_addr, sizeof(storage_addr)) == 0) {
            cJSON* delete_req = cJSON_CreateObject();
            cJSON_AddStringToObject(delete_req, "action", "DELETE_FILE");
            cJSON_AddStringToObject(delete_req, "filename", filename);
            
            send_json(sock, delete_req);
            cJSON* delete_resp = recv_json(sock);
            
            cJSON_Delete(delete_req);
            if (delete_resp) cJSON_Delete(delete_resp);
        }
        close(sock);
    }
    
    pthread_mutex_lock(&ns->lock);
    hashmap_remove(ns->metadata, filename);
    hashmap_remove(ns->file_index, filename);
    pthread_mutex_unlock(&ns->lock);
    
    save_metadata(ns);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle EXEC
void handle_exec(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    
    if (!filename_json || !username_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    const char* username = username_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    // Check access
    int* perms = (int*)hashmap_get(meta->access, username);
    if (!perms || !perms[0]) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "permission denied");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        return;
    }
    
    StorageInfo* storage = meta->primary_storage;
    
    pthread_mutex_unlock(&ns->lock);
    
    // Get content from storage
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "socket creation failed");
        cJSON_AddNumberToObject(response, "error_code", NETWORK_ERROR);
        return;
    }
    
    struct sockaddr_in storage_addr;
    storage_addr.sin_family = AF_INET;
    storage_addr.sin_port = htons(storage->port);
    inet_pton(AF_INET, storage->host, &storage_addr.sin_addr);
    
    if (connect(sock, (struct sockaddr*)&storage_addr, sizeof(storage_addr)) < 0) {
        close(sock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "cannot connect to storage");
        cJSON_AddNumberToObject(response, "error_code", STORAGE_SERVER_UNAVAILABLE);
        return;
    }
    
    cJSON* get_req = cJSON_CreateObject();
    cJSON_AddStringToObject(get_req, "action", "GET_CONTENT");
    cJSON_AddStringToObject(get_req, "filename", filename);
    
    send_json(sock, get_req);
    cJSON* get_resp = recv_json(sock);
    
    close(sock);
    cJSON_Delete(get_req);
    
    if (!get_resp) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "no response from storage");
        cJSON_AddNumberToObject(response, "error_code", STORAGE_SERVER_UNAVAILABLE);
        return;
    }
    
    cJSON* content_json = cJSON_GetObjectItem(get_resp, "content");
    if (!content_json) {
        cJSON_Delete(get_resp);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "no content");
        cJSON_AddNumberToObject(response, "error_code", FILE_READ_ERROR);
        return;
    }
    
    const char* content = content_json->valuestring;
    
    // Execute command
    FILE* fp = popen(content, "r");
    if (!fp) {
        cJSON_Delete(get_resp);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "execution failed");
        cJSON_AddNumberToObject(response, "error_code", SERVER_ERROR);
        return;
    }
    
    char buffer[4096] = {0};
    char* stdout_content = (char*)malloc(1);
    stdout_content[0] = '\0';
    int total_len = 0;
    
    while (fgets(buffer, sizeof(buffer), fp)) {
        int buf_len = strlen(buffer);
        stdout_content = (char*)realloc(stdout_content, total_len + buf_len + 1);
        strcpy(stdout_content + total_len, buffer);
        total_len += buf_len;
    }
    
    int returncode = pclose(fp);
    
    cJSON_Delete(get_resp);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddStringToObject(response, "stdout", stdout_content);
    cJSON_AddStringToObject(response, "stderr", "");
    cJSON_AddNumberToObject(response, "returncode", WEXITSTATUS(returncode));
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    free(stdout_content);
}

// Handle CREATEFOLDER
void handle_createfolder(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* foldername_json = cJSON_GetObjectItem(request, "foldername");
    
    if (!username_json || !foldername_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* foldername = foldername_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    // Check if user exists
    if (!hashmap_contains(ns->users, username)) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "unknown user");
        cJSON_AddNumberToObject(response, "error_code", INVALID_USERNAME);
        return;
    }
    
    // Check if folder already exists
    if (hashmap_contains(ns->folders, foldername)) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "folder exists");
        cJSON_AddNumberToObject(response, "error_code", FILE_EXISTS);
        return;
    }
    
    // Extract parent folder path
    char* parent_path = NULL;
    char* last_slash = strrchr(foldername, '/');
    if (last_slash && last_slash != foldername) {
        int parent_len = last_slash - foldername;
        parent_path = strndup(foldername, parent_len);
        
        // Verify parent exists if it's not root
        if (strcmp(parent_path, "") != 0 && !hashmap_contains(ns->folders, parent_path)) {
            free(parent_path);
            pthread_mutex_unlock(&ns->lock);
            cJSON_AddStringToObject(response, "status", "error");
            cJSON_AddStringToObject(response, "reason", "parent folder does not exist");
            cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
            return;
        }
    }
    
    // Create folder metadata
    FolderMetadata* folder_meta = create_folder_metadata(foldername, username, parent_path);
    hashmap_put(ns->folders, foldername, folder_meta);
    
    if (parent_path) free(parent_path);
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "Folder created: %s by %s", foldername, username);
    log_event(ns->logger, msg);
    
    save_metadata(ns);
}

// Handle MOVE
void handle_move(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* foldername_json = cJSON_GetObjectItem(request, "foldername");
    
    if (!username_json || !filename_json || !foldername_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* filename = filename_json->valuestring;
    const char* foldername = foldername_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    // Check if file exists
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "file not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    // Check ownership or write permission
    int* perms = (int*)hashmap_get(meta->access, username);
    if (strcmp(meta->owner, username) != 0 && (!perms || !perms[1])) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "permission denied");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        return;
    }
    
    // Check if target folder exists (allow "/" for root)
    if (strcmp(foldername, "/") != 0 && !hashmap_contains(ns->folders, foldername)) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "target folder does not exist");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    // Update file's folder
    if (meta->folder) free(meta->folder);
    meta->folder = strdup(foldername);
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "File moved: %s to %s by %s", filename, foldername, username);
    log_event(ns->logger, msg);
    
    save_metadata(ns);
}

// Handle VIEWFOLDER
void handle_viewfolder(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* foldername_json = cJSON_GetObjectItem(request, "foldername");
    
    if (!username_json || !foldername_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* foldername = foldername_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    // Check if folder exists (allow "/" for root)
    if (strcmp(foldername, "/") != 0 && !hashmap_contains(ns->folders, foldername)) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "folder not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    // Collect all files in this folder
    cJSON* files_array = cJSON_CreateArray();
    cJSON* subfolders_array = cJSON_CreateArray();
    
    int file_count = 0;
    char** file_keys = hashmap_keys(ns->metadata, &file_count);
    
    for (int i = 0; i < file_count; i++) {
        FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, file_keys[i]);
        if (!meta) continue;
        
        // Check if file is in this folder
        if (strcmp(meta->folder, foldername) == 0) {
            // Check if user has access
            int* perms = (int*)hashmap_get(meta->access, username);
            if (perms && perms[0]) {
                cJSON* file_obj = cJSON_CreateObject();
                cJSON_AddStringToObject(file_obj, "filename", meta->filename);
                cJSON_AddStringToObject(file_obj, "owner", meta->owner);
                cJSON_AddNumberToObject(file_obj, "word_count", meta->word_count);
                cJSON_AddNumberToObject(file_obj, "char_count", meta->char_count);
                cJSON_AddItemToArray(files_array, file_obj);
            }
        }
        
        free(file_keys[i]);
    }
    free(file_keys);
    
    // Collect subfolders
    int folder_count = 0;
    char** folder_keys = hashmap_keys(ns->folders, &folder_count);
    
    for (int i = 0; i < folder_count; i++) {
        FolderMetadata* folder_meta = (FolderMetadata*)hashmap_get(ns->folders, folder_keys[i]);
        if (!folder_meta) continue;
        
        // Check if this is a direct subfolder
        if (folder_meta->parent && strcmp(folder_meta->parent, foldername) == 0) {
            cJSON* folder_obj = cJSON_CreateObject();
            cJSON_AddStringToObject(folder_obj, "foldername", folder_meta->foldername);
            cJSON_AddStringToObject(folder_obj, "owner", folder_meta->owner);
            cJSON_AddItemToArray(subfolders_array, folder_obj);
        }
        
        free(folder_keys[i]);
    }
    free(folder_keys);
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddItemToObject(response, "files", files_array);
    cJSON_AddItemToObject(response, "subfolders", subfolders_array);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle CHECKPOINT
void handle_checkpoint(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* tag_json = cJSON_GetObjectItem(request, "checkpoint_tag");
    
    if (!username_json || !filename_json || !tag_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* filename = filename_json->valuestring;
    const char* tag = tag_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    // Check if file exists
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "file not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    // Check write permission
    int* perms = (int*)hashmap_get(meta->access, username);
    if (!perms || !perms[1]) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "permission denied");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        return;
    }
    
    // Record checkpoint in nameserver (store timestamp)
    time_t* checkpoint_time = (time_t*)malloc(sizeof(time_t));
    *checkpoint_time = time(NULL);
    hashmap_put(meta->checkpoints, tag, checkpoint_time);
    
    // Get storage info
    StorageInfo* storage = meta->primary_storage;
    
    pthread_mutex_unlock(&ns->lock);
    
    // Forward to storage server
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "socket creation failed");
        cJSON_AddNumberToObject(response, "error_code", NETWORK_ERROR);
        return;
    }
    
    struct sockaddr_in storage_addr;
    storage_addr.sin_family = AF_INET;
    storage_addr.sin_port = htons(storage->port);
    inet_pton(AF_INET, storage->host, &storage_addr.sin_addr);
    
    if (connect(sock, (struct sockaddr*)&storage_addr, sizeof(storage_addr)) < 0) {
        close(sock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "cannot connect to storage");
        cJSON_AddNumberToObject(response, "error_code", STORAGE_SERVER_UNAVAILABLE);
        return;
    }
    
    cJSON* forward_req = cJSON_CreateObject();
    cJSON_AddStringToObject(forward_req, "action", "CHECKPOINT");
    cJSON_AddStringToObject(forward_req, "filename", filename);
    cJSON_AddStringToObject(forward_req, "checkpoint_tag", tag);
    
    send_json(sock, forward_req);
    cJSON* forward_resp = recv_json(sock);
    
    close(sock);
    cJSON_Delete(forward_req);
    
    if (!forward_resp) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "no response from storage");
        cJSON_AddNumberToObject(response, "error_code", STORAGE_SERVER_UNAVAILABLE);
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(forward_resp, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON_AddStringToObject(response, "status", "ok");
        cJSON_AddNumberToObject(response, "error_code", SUCCESS);
        save_metadata(ns);
    } else {
        cJSON* reason = cJSON_GetObjectItem(forward_resp, "reason");
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", reason ? reason->valuestring : "checkpoint failed");
        cJSON_AddNumberToObject(response, "error_code", SERVER_ERROR);
    }
    
    cJSON_Delete(forward_resp);
}

// Handle LISTCHECKPOINTS
void handle_listcheckpoints(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    
    if (!username_json || !filename_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* filename = filename_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    // Check if file exists
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "file not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    // Check read permission
    int* perms = (int*)hashmap_get(meta->access, username);
    if (!perms || !perms[0]) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "permission denied");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        return;
    }
    
    // List checkpoints
    cJSON* checkpoints_array = cJSON_CreateArray();
    int checkpoint_count = 0;
    char** checkpoint_keys = hashmap_keys(meta->checkpoints, &checkpoint_count);
    
    for (int i = 0; i < checkpoint_count; i++) {
        time_t* checkpoint_time = (time_t*)hashmap_get(meta->checkpoints, checkpoint_keys[i]);
        if (checkpoint_time) {
            cJSON* checkpoint_obj = cJSON_CreateObject();
            cJSON_AddStringToObject(checkpoint_obj, "tag", checkpoint_keys[i]);
            cJSON_AddNumberToObject(checkpoint_obj, "timestamp", (double)*checkpoint_time);
            cJSON_AddItemToArray(checkpoints_array, checkpoint_obj);
        }
        free(checkpoint_keys[i]);
    }
    free(checkpoint_keys);
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddItemToObject(response, "checkpoints", checkpoints_array);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle REQUESTACCESS
void handle_requestaccess(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* access_type_json = cJSON_GetObjectItem(request, "access_type");
    
    if (!username_json || !filename_json || !access_type_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* filename = filename_json->valuestring;
    const char* access_type = access_type_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    // Check if file exists
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "file not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    // Check if user is already the owner
    if (strcmp(username, meta->owner) == 0) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "owner already has full access");
        cJSON_AddNumberToObject(response, "error_code", INVALID_OPERATION);
        return;
    }
    
    // Check if user already has access
    int* perms = (int*)hashmap_get(meta->access, username);
    if (perms) {
        int has_read = perms[0];
        int has_write = perms[1];
        
        if ((strcmp(access_type, "read") == 0 && has_read) || 
            (strcmp(access_type, "write") == 0 && has_write) ||
            (strcmp(access_type, "both") == 0 && has_read && has_write)) {
            pthread_mutex_unlock(&ns->lock);
            cJSON_AddStringToObject(response, "status", "error");
            cJSON_AddStringToObject(response, "reason", "user already has requested access");
            cJSON_AddNumberToObject(response, "error_code", INVALID_OPERATION);
            return;
        }
    }
    
    // Create unique request ID
    static int request_id_counter = 1;
    char request_id[64];
    snprintf(request_id, sizeof(request_id), "req_%d_%ld", request_id_counter++, time(NULL));
    
    // Create access request
    AccessRequest* access_req = (AccessRequest*)malloc(sizeof(AccessRequest));
    access_req->requestor = strdup(username);
    access_req->filename = strdup(filename);
    access_req->owner = strdup(meta->owner);
    access_req->timestamp = time(NULL);
    
    if (strcmp(access_type, "read") == 0) {
        access_req->read_request = 1;
        access_req->write_request = 0;
    } else if (strcmp(access_type, "write") == 0) {
        access_req->read_request = 0;
        access_req->write_request = 1;
    } else if (strcmp(access_type, "both") == 0) {
        access_req->read_request = 1;
        access_req->write_request = 1;
    } else {
        free(access_req->requestor);
        free(access_req->filename);
        free(access_req->owner);
        free(access_req);
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "invalid access type (use 'read', 'write', or 'both')");
        cJSON_AddNumberToObject(response, "error_code", INVALID_PARAMETER);
        return;
    }
    
    // Store the request
    hashmap_put(ns->access_requests, request_id, access_req);
    
    pthread_mutex_unlock(&ns->lock);
    
    char msg[512];
    sprintf(msg, "Access request created: %s requests %s access to %s (owner: %s)", 
            username, access_type, filename, meta->owner);
    log_event(ns->logger, msg);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddStringToObject(response, "message", "Access request submitted successfully");
    cJSON_AddStringToObject(response, "request_id", request_id);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle VIEWREQUESTS
void handle_viewrequests(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    
    if (!username_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing username parameter");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    // Find all requests for files owned by this user
    cJSON* requests_array = cJSON_CreateArray();
    int request_count = 0;
    char** request_keys = hashmap_keys(ns->access_requests, &request_count);
    
    for (int i = 0; i < request_count; i++) {
        AccessRequest* access_req = (AccessRequest*)hashmap_get(ns->access_requests, request_keys[i]);
        if (access_req && strcmp(access_req->owner, username) == 0) {
            cJSON* request_obj = cJSON_CreateObject();
            cJSON_AddStringToObject(request_obj, "request_id", request_keys[i]);
            cJSON_AddStringToObject(request_obj, "requestor", access_req->requestor);
            cJSON_AddStringToObject(request_obj, "filename", access_req->filename);
            cJSON_AddNumberToObject(request_obj, "timestamp", (double)access_req->timestamp);
            
            cJSON* access_array = cJSON_CreateArray();
            if (access_req->read_request) cJSON_AddItemToArray(access_array, cJSON_CreateString("read"));
            if (access_req->write_request) cJSON_AddItemToArray(access_array, cJSON_CreateString("write"));
            cJSON_AddItemToObject(request_obj, "requested_access", access_array);
            
            cJSON_AddItemToArray(requests_array, request_obj);
        }
        free(request_keys[i]);
    }
    free(request_keys);
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddItemToObject(response, "requests", requests_array);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle APPROVEREQUEST
void handle_approverequest(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* request_id_json = cJSON_GetObjectItem(request, "request_id");
    
    if (!username_json || !request_id_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* request_id = request_id_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    // Find the request
    AccessRequest* access_req = (AccessRequest*)hashmap_get(ns->access_requests, request_id);
    if (!access_req) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "request not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    // Check if user is the owner of the file
    if (strcmp(username, access_req->owner) != 0) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "only file owner can approve requests");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        return;
    }
    
    // Get file metadata
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, access_req->filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "file not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    // Grant access
    int* perms = (int*)hashmap_get(meta->access, access_req->requestor);
    if (!perms) {
        perms = (int*)malloc(sizeof(int) * 2);
        perms[0] = 0; // read
        perms[1] = 0; // write
        hashmap_put(meta->access, access_req->requestor, perms);
    }
    
    if (access_req->read_request) perms[0] = 1;
    if (access_req->write_request) perms[1] = 1;
    
    char msg[512];
    sprintf(msg, "Access approved: %s granted %s%s%s access to %s", 
            access_req->requestor, 
            access_req->read_request ? "read" : "",
            (access_req->read_request && access_req->write_request) ? "+" : "",
            access_req->write_request ? "write" : "",
            access_req->filename);
    log_event(ns->logger, msg);
    
    // Remove the request
    hashmap_remove(ns->access_requests, request_id);
    
    pthread_mutex_unlock(&ns->lock);
    
    // Save metadata to persist changes
    save_metadata(ns);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddStringToObject(response, "message", "Access request approved successfully");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle DENYREQUEST
void handle_denyrequest(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* request_id_json = cJSON_GetObjectItem(request, "request_id");
    
    if (!username_json || !request_id_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    const char* request_id = request_id_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    // Find the request
    AccessRequest* access_req = (AccessRequest*)hashmap_get(ns->access_requests, request_id);
    if (!access_req) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "request not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    // Check if user is the owner of the file
    if (strcmp(username, access_req->owner) != 0) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "only file owner can deny requests");
        cJSON_AddNumberToObject(response, "error_code", PERMISSION_DENIED);
        return;
    }
    
    char msg[512];
    sprintf(msg, "Access denied: %s's request for %s access to %s denied by %s", 
            access_req->requestor,
            access_req->read_request && access_req->write_request ? "read+write" :
            access_req->read_request ? "read" : "write",
            access_req->filename, username);
    log_event(ns->logger, msg);
    
    // Remove the request
    hashmap_remove(ns->access_requests, request_id);
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddStringToObject(response, "message", "Access request denied successfully");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle REGISTER_CLIENT
void handle_register_client(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    cJSON* ip_json = cJSON_GetObjectItem(request, "ip_address");
    cJSON* nm_port_json = cJSON_GetObjectItem(request, "nm_port");
    cJSON* ss_port_json = cJSON_GetObjectItem(request, "ss_port");
    
    if (!username_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing username");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    // Check if client already registered
    ClientInfo* existing = (ClientInfo*)hashmap_get(ns->clients, username);
    int is_new_user = 0;
    
    if (existing) {
        // Session restore - update activity status
        existing->is_active = 1;
        existing->connected_at = time(NULL);
        
        char msg[256];
        sprintf(msg, "👤 Client session restored: %s from %s", username, existing->ip_address);
        log_event(ns->logger, msg);
        
        cJSON_AddStringToObject(response, "status", "ok");
        cJSON_AddStringToObject(response, "message", "Session restored");
        cJSON_AddBoolToObject(response, "is_new_user", 0);
    } else {
        // New user - create ClientInfo
        ClientInfo* info = (ClientInfo*)malloc(sizeof(ClientInfo));
        info->username = strdup(username);
        info->ip_address = ip_json ? strdup(ip_json->valuestring) : strdup("unknown");
        info->nm_port = nm_port_json ? nm_port_json->valueint : 0;
        info->ss_port = ss_port_json ? ss_port_json->valueint : 0;
        info->connected_at = time(NULL);
        info->is_active = 1;
        
        hashmap_put(ns->clients, username, info);
        
        // Also add to users set if not already there
        if (!hashmap_get(ns->users, username)) {
            hashmap_put(ns->users, username, (void*)1);
            is_new_user = 1;
        }
        
        char msg[256];
        sprintf(msg, "👤 New client registered: %s from %s", username, info->ip_address);
        log_event(ns->logger, msg);
        
        cJSON_AddStringToObject(response, "status", "ok");
        cJSON_AddStringToObject(response, "message", "Client registered successfully");
        cJSON_AddBoolToObject(response, "is_new_user", is_new_user);
    }
    
    pthread_mutex_unlock(&ns->lock);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle DISCONNECT_CLIENT
void handle_disconnect_client(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    
    if (!username_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing username");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* username = username_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    ClientInfo* info = (ClientInfo*)hashmap_get(ns->clients, username);
    if (info) {
        info->is_active = 0;
        
        char msg[256];
        sprintf(msg, "👤 Client disconnected: %s", username);
        log_event(ns->logger, msg);
    }
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddStringToObject(response, "message", "Client disconnected");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle GET_REPLICAS - Returns list of replica servers for a file
void handle_get_replicas(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    
    if (!filename_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing filename");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, filename);
    if (!meta) {
        pthread_mutex_unlock(&ns->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "file not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    cJSON* replicas_array = cJSON_CreateArray();
    
    // Add replica servers
    for (int i = 0; i < meta->replica_count; i++) {
        if (meta->replica_storages[i] && meta->replica_storages[i]->is_active) {
            cJSON* replica = cJSON_CreateObject();
            cJSON_AddStringToObject(replica, "id", meta->replica_storages[i]->id);
            cJSON_AddStringToObject(replica, "host", meta->replica_storages[i]->host);
            cJSON_AddNumberToObject(replica, "port", meta->replica_storages[i]->port);
            cJSON_AddItemToArray(replicas_array, replica);
        }
    }
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddItemToObject(response, "replicas", replicas_array);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle HEARTBEAT
void handle_heartbeat(NameServer* ns, cJSON* request, cJSON* response) {
    cJSON* storage_id_json = cJSON_GetObjectItem(request, "storage_id");
    
    if (!storage_id_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing storage_id parameter");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* storage_id = storage_id_json->valuestring;
    
    pthread_mutex_lock(&ns->lock);
    
    StorageInfo* storage = (StorageInfo*)hashmap_get(ns->storages, storage_id);
    if (storage) {
        storage->last_heartbeat = time(NULL);
        storage->failure_count = 0;
        
        // If storage was marked as failed, handle recovery
        if (!storage->is_active) {
            handle_storage_recovery(ns, storage);
        }
    }
    
    pthread_mutex_unlock(&ns->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Heartbeat monitoring thread
void* heartbeat_monitor(void* arg) {
    NameServer* ns = (NameServer*)arg;
    
    while (1) {
        sleep(30); // Check every 30 seconds
        detect_storage_failures(ns);
    }
    
    return NULL;
}

// Detect storage server failures
void detect_storage_failures(NameServer* ns) {
    pthread_mutex_lock(&ns->lock);
    
    time_t current_time = time(NULL);
    int storage_count = 0;
    char** storage_keys = hashmap_keys(ns->storages, &storage_count);
    
    for (int i = 0; i < storage_count; i++) {
        StorageInfo* storage = (StorageInfo*)hashmap_get(ns->storages, storage_keys[i]);
        if (storage && storage->is_active) {
            // If no heartbeat for more than 60 seconds, mark as potentially failed
            if (current_time - storage->last_heartbeat > 60) {
                storage->failure_count++;
                
                // After 3 consecutive failures (3 minutes), mark as failed
                if (storage->failure_count >= 3) {
                    storage->is_active = 0;
                    handle_storage_failure(ns, storage);
                    
                    char msg[256];
                    sprintf(msg, "Storage server %s marked as failed", storage->id);
                    log_event(ns->logger, msg);
                }
            } else {
                // Reset failure count if we've had recent contact
                storage->failure_count = 0;
            }
        }
        free(storage_keys[i]);
    }
    free(storage_keys);
    
    pthread_mutex_unlock(&ns->lock);
}

// Handle storage server failure
void handle_storage_failure(NameServer* ns, StorageInfo* failed_storage) {
    // Find all files stored on the failed server
    int file_count = 0;
    char** file_keys = hashmap_keys(ns->metadata, &file_count);
    
    for (int i = 0; i < file_count; i++) {
        FileMetadata* meta = (FileMetadata*)hashmap_get(ns->metadata, file_keys[i]);
        if (meta && meta->primary_storage == failed_storage) {
            // Promote a replica to primary if available
            if (meta->replica_count > 0) {
                // Find an active replica
                for (int j = 0; j < meta->replica_count; j++) {
                    if (meta->replica_storages[j]->is_active) {
                        meta->primary_storage = meta->replica_storages[j];
                        
                        // Remove the promoted replica from the replica array
                        for (int k = j; k < meta->replica_count - 1; k++) {
                            meta->replica_storages[k] = meta->replica_storages[k + 1];
                        }
                        meta->replica_count--;
                        
                        char msg[512];
                        sprintf(msg, "File %s: promoted replica %s to primary", 
                               meta->filename, meta->primary_storage->id);
                        log_event(ns->logger, msg);
                        break;
                    }
                }
            }
            
            // Try to create new replicas if we have available storage servers
            if (meta->replica_count < ns->replication_factor - 1) {
                StorageInfo* new_replica = select_replica_storage(ns, meta);
                if (new_replica && meta->replica_storages) {
                    // Add new replica without realloc - check capacity first
                    if (meta->replica_count < ns->replication_factor - 1) {
                        meta->replica_storages[meta->replica_count] = new_replica;
                        meta->replica_count++;
                        
                        char msg[256];
                        sprintf(msg, "Added replica %s for file %s", new_replica->id, meta->filename);
                        log_event(ns->logger, msg);
                    }
                }
            }
        }
        
        // Also check if failed server is in replica list
        for (int j = 0; j < meta->replica_count; j++) {
            if (meta->replica_storages[j] == failed_storage) {
                // Remove failed replica
                for (int k = j; k < meta->replica_count - 1; k++) {
                    meta->replica_storages[k] = meta->replica_storages[k + 1];
                }
                meta->replica_count--;
                j--; // Adjust index after removal
                
                // Try to create a new replica
                StorageInfo* new_replica = select_replica_storage(ns, meta);
                if (new_replica && meta->replica_storages) {
                    // Add new replica safely
                    if (meta->replica_count < ns->replication_factor - 1) {
                        meta->replica_storages[meta->replica_count] = new_replica;
                        meta->replica_count++;
                        
                        char msg[256];
                        sprintf(msg, "Replaced failed replica with %s for file %s", 
                               new_replica->id, meta->filename);
                        log_event(ns->logger, msg);
                    }
                }
            }
        }
        
        free(file_keys[i]);
    }
    free(file_keys);
}

// Select a storage server for replication
StorageInfo* select_replica_storage(NameServer* ns, FileMetadata* meta) {
    int storage_count = 0;
    char** storage_keys = hashmap_keys(ns->storages, &storage_count);
    
    for (int i = 0; i < storage_count; i++) {
        StorageInfo* storage = (StorageInfo*)hashmap_get(ns->storages, storage_keys[i]);
        if (storage && storage->is_active && storage != meta->primary_storage) {
            // Check if this storage is not already a replica
            int is_replica = 0;
            for (int j = 0; j < meta->replica_count; j++) {
                if (meta->replica_storages[j] == storage) {
                    is_replica = 1;
                    break;
                }
            }
            
            if (!is_replica) {
                free(storage_keys[i]);
                for (int k = i + 1; k < storage_count; k++) {
                    free(storage_keys[k]);
                }
                free(storage_keys);
                return storage;
            }
        }
        free(storage_keys[i]);
    }
    free(storage_keys);
    
    return NULL;
}

// Handle storage server recovery
void handle_storage_recovery(NameServer* ns, StorageInfo* recovered_storage) {
    recovered_storage->is_active = 1;
    recovered_storage->last_heartbeat = time(NULL);
    recovered_storage->failure_count = 0;
    
    char msg[256];
    sprintf(msg, "Storage server %s recovered", recovered_storage->id);
    log_event(ns->logger, msg);
    
    // TODO: Synchronize data from other replicas to the recovered server
}

// Thread argument structure
typedef struct {
    int client_sock;
    NameServer* ns;
    struct sockaddr_in client_addr;
} ThreadArgs;

// Thread handler for client
void* client_thread(void* arg) {
    ThreadArgs* thread_args = (ThreadArgs*)arg;
    int client_sock = thread_args->client_sock;
    NameServer* ns = thread_args->ns;
    struct sockaddr_in client_addr = thread_args->client_addr;
    free(thread_args);
    
    handle_client(ns, client_sock, client_addr);
    close(client_sock);
    
    return NULL;
}

// Handle client connection
void handle_client(NameServer* ns, int client_sock, struct sockaddr_in client_addr) {
    char client_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
    int client_port = ntohs(client_addr.sin_port);
    
    cJSON* request = recv_json(client_sock);
    if (!request) return;
    
    cJSON* action_json = cJSON_GetObjectItem(request, "action");
    if (!action_json) {
        cJSON_Delete(request);
        return;
    }
    
    const char* action = action_json->valuestring;
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    const char* username = username_json ? username_json->valuestring : "unknown";
    
    // Log request
    char* request_str = cJSON_PrintUnformatted(request);
    log_request(ns->logger, action, client_ip, client_port, username, request_str);
    free(request_str);
    
    cJSON* response = cJSON_CreateObject();
    
    // Route to appropriate handler
    if (strcmp(action, "REGISTER_STORAGE") == 0) {
        register_storage(ns, request, response);
    } else if (strcmp(action, "CREATE") == 0) {
        handle_create(ns, request, response);
    } else if (strcmp(action, "GET_LOCATION") == 0) {
        handle_get_location(ns, request, response);
    } else if (strcmp(action, "VIEW") == 0) {
        handle_view(ns, request, response);
    } else if (strcmp(action, "LIST_USERS") == 0) {
        handle_list_users(ns, request, response);
    } else if (strcmp(action, "ADDACCESS") == 0) {
        handle_addaccess(ns, request, response);
    } else if (strcmp(action, "REMACCESS") == 0) {
        handle_remaccess(ns, request, response);
    } else if (strcmp(action, "CHECK_WRITE_ACCESS") == 0) {
        handle_check_write_access(ns, request, response);
    } else if (strcmp(action, "UPDATE_FILE_STATS") == 0) {
        handle_update_stats(ns, request, response);
    } else if (strcmp(action, "INFO") == 0) {
        handle_info(ns, request, response);
    } else if (strcmp(action, "DELETE") == 0) {
        handle_delete(ns, request, response);
    } else if (strcmp(action, "GET_FILE_FOR_EXEC") == 0) {
        handle_exec(ns, request, response);
    } else if (strcmp(action, "CREATEFOLDER") == 0) {
        handle_createfolder(ns, request, response);
    } else if (strcmp(action, "MOVE") == 0) {
        handle_move(ns, request, response);
    } else if (strcmp(action, "VIEWFOLDER") == 0) {
        handle_viewfolder(ns, request, response);
    } else if (strcmp(action, "CHECKPOINT") == 0) {
        handle_checkpoint(ns, request, response);
    } else if (strcmp(action, "LISTCHECKPOINTS") == 0) {
        handle_listcheckpoints(ns, request, response);
    } else if (strcmp(action, "REQUESTACCESS") == 0) {
        handle_requestaccess(ns, request, response);
    } else if (strcmp(action, "VIEWREQUESTS") == 0) {
        handle_viewrequests(ns, request, response);
    } else if (strcmp(action, "APPROVEREQUEST") == 0) {
        handle_approverequest(ns, request, response);
    } else if (strcmp(action, "DENYREQUEST") == 0) {
        handle_denyrequest(ns, request, response);
    } else if (strcmp(action, "HEARTBEAT") == 0) {
        handle_heartbeat(ns, request, response);
    } else if (strcmp(action, "REGISTER_CLIENT") == 0) {
        handle_register_client(ns, request, response);
    } else if (strcmp(action, "DISCONNECT_CLIENT") == 0) {
        handle_disconnect_client(ns, request, response);
    } else if (strcmp(action, "GET_REPLICAS") == 0) {
        handle_get_replicas(ns, request, response);
    } else {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "unsupported action");
        cJSON_AddNumberToObject(response, "error_code", INVALID_ACTION);
    }
    
    // Log response
    cJSON* status_json = cJSON_GetObjectItem(response, "status");
    cJSON* error_code_json = cJSON_GetObjectItem(response, "error_code");
    const char* status = status_json ? status_json->valuestring : "unknown";
    int error_code = error_code_json ? error_code_json->valueint : 0;
    log_response(ns->logger, action, status, error_code, client_ip);
    
    send_json(client_sock, response);
    
    cJSON_Delete(request);
    cJSON_Delete(response);
}

// Start name server
void start_nameserver(NameServer* ns) {
    ns->sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (ns->sockfd < 0) {
        perror("socket");
        exit(1);
    }
    
    int opt = 1;
    setsockopt(ns->sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(ns->port);
    
    if (bind(ns->sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        exit(1);
    }
    
    if (listen(ns->sockfd, 10) < 0) {
        perror("listen");
        exit(1);
    }
    
    printf("NameServer listening on port %d\n", ns->port);
    
    // Start the heartbeat monitoring thread
    pthread_t heartbeat_thread;
    pthread_create(&heartbeat_thread, NULL, heartbeat_monitor, ns);
    pthread_detach(heartbeat_thread);
    
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_sock = accept(ns->sockfd, (struct sockaddr*)&client_addr, &client_len);
        
        if (client_sock < 0) {
            perror("accept");
            continue;
        }
        
        // Create thread to handle client
        pthread_t thread;
        ThreadArgs* thread_args = (ThreadArgs*)malloc(sizeof(ThreadArgs));
        thread_args->client_sock = client_sock;
        thread_args->ns = ns;
        thread_args->client_addr = client_addr;
        
        pthread_create(&thread, NULL, client_thread, thread_args);
        pthread_detach(thread);
    }
}

// Destroy name server
void destroy_nameserver(NameServer* ns) {
    if (!ns) return;
    
    close(ns->sockfd);
    destroy_hashmap(ns->metadata, free_file_metadata);
    destroy_hashmap(ns->storages, free_storage_info);
    destroy_hashmap(ns->file_index, free);
    destroy_hashmap(ns->users, NULL);
    destroy_hashmap(ns->folders, free_folder_metadata);
    destroy_hashmap(ns->access_requests, free_access_request);
    destroy_logger(ns->logger);
    pthread_mutex_destroy(&ns->lock);
    free(ns);
}

// Main function
int main(int argc, char* argv[]) {
    int port = 8000;
    
    if (argc > 1) {
        port = atoi(argv[1]);
    }
    
    NameServer* ns = create_nameserver(port);
    start_nameserver(ns);
    destroy_nameserver(ns);
    
    return 0;
}
