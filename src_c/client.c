#include "../include/client.h"

// Helper: Connect to nameserver
static int connect_to_nameserver(Client* client) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return -1;
    }
    
    struct sockaddr_in ns_addr;
    ns_addr.sin_family = AF_INET;
    ns_addr.sin_port = htons(client->ns_port);
    inet_pton(AF_INET, client->ns_host, &ns_addr.sin_addr);
    
    if (connect(sock, (struct sockaddr*)&ns_addr, sizeof(ns_addr)) < 0) {
        perror("connect to nameserver");
        close(sock);
        return -1;
    }
    
    return sock;
}

// Helper: Connect to storage server
static int connect_to_storage(const char* host, int port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return -1;
    }
    
    struct sockaddr_in storage_addr;
    storage_addr.sin_family = AF_INET;
    storage_addr.sin_port = htons(port);
    inet_pton(AF_INET, host, &storage_addr.sin_addr);
    
    if (connect(sock, (struct sockaddr*)&storage_addr, sizeof(storage_addr)) < 0) {
        perror("connect to storage");
        close(sock);
        return -1;
    }
    
    return sock;
}

// Create client
Client* create_client(const char* username, const char* ns_host, int ns_port) {
    Client* client = (Client*)malloc(sizeof(Client));
    client->username = strdup(username);
    client->ns_host = strdup(ns_host);
    client->ns_port = ns_port;
    return client;
}

// Handle VIEW
void handle_view(Client* client, char* args) {
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        printf("Error: could not connect to nameserver. Is it running?\n");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "VIEW");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "flags", args ? args : "");
    
    if (send_json(sock, request) < 0) {
        printf("Error: failed to send request to nameserver\n");
        cJSON_Delete(request);
        close(sock);
        return;
    }
    
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server (timeout or disconnected)\n");
        printf("Make sure nameserver is running on %s:%d\n", client->ns_host, client->ns_port);
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* files = cJSON_GetObjectItem(response, "files");
        if (files && cJSON_IsArray(files)) {
            int size = cJSON_GetArraySize(files);
            if (size == 0) {
                printf("No files found\n");
            }
            for (int i = 0; i < size; i++) {
                cJSON* file = cJSON_GetArrayItem(files, i);
                cJSON* filename = cJSON_GetObjectItem(file, "filename");
                
                // Show details if present
                cJSON* owner = cJSON_GetObjectItem(file, "owner");
                if (owner) {
                    // Detailed view with -l flag
                    cJSON* wc = cJSON_GetObjectItem(file, "word_count");
                    cJSON* cc = cJSON_GetObjectItem(file, "char_count");
                    cJSON* la = cJSON_GetObjectItem(file, "last_access");
                    cJSON* lm = cJSON_GetObjectItem(file, "last_modified");
                    
                    // Format: -rw- owner filename size words date
                    printf("-rw-  %-12s %-20s %4d bytes  %4d words  %s\n", 
                           owner->valuestring,
                           filename->valuestring,
                           cc ? cc->valueint : 0,
                           wc ? wc->valueint : 0,
                           la ? la->valuestring : "unknown");
                } else {
                    // Simple view without -l flag
                    printf("%s\n", filename->valuestring);
                }
            }
        }
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle READ
void handle_read(Client* client, char* filename) {
    if (!filename) {
        printf("Usage: READ <filename>\n");
        return;
    }
    
    // Get location from nameserver
    int ns_sock = connect_to_nameserver(client);
    if (ns_sock < 0) return;
    
    cJSON* loc_req = cJSON_CreateObject();
    cJSON_AddStringToObject(loc_req, "action", "GET_LOCATION");
    cJSON_AddStringToObject(loc_req, "filename", filename);
    cJSON_AddStringToObject(loc_req, "username", client->username);
    
    send_json(ns_sock, loc_req);
    cJSON* loc_resp = recv_json(ns_sock);
    
    cJSON_Delete(loc_req);
    close(ns_sock);
    
    if (!loc_resp) {
        printf("Error: no response from nameserver\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(loc_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(loc_resp, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
        cJSON_Delete(loc_resp);
        return;
    }
    
    cJSON* storage = cJSON_GetObjectItem(loc_resp, "storage");
    cJSON* host = cJSON_GetObjectItem(storage, "host");
    cJSON* port = cJSON_GetObjectItem(storage, "port");
    
    // Connect to storage
    int ss_sock = connect_to_storage(host->valuestring, port->valueint);
    cJSON_Delete(loc_resp);
    
    if (ss_sock < 0) return;
    
    cJSON* read_req = cJSON_CreateObject();
    cJSON_AddStringToObject(read_req, "action", "READ");
    cJSON_AddStringToObject(read_req, "filename", filename);
    
    send_json(ss_sock, read_req);
    cJSON* read_resp = recv_json(ss_sock);
    
    cJSON_Delete(read_req);
    close(ss_sock);
    
    if (!read_resp) {
        printf("Error: no response from storage\n");
        return;
    }
    
    status = cJSON_GetObjectItem(read_resp, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* content = cJSON_GetObjectItem(read_resp, "content");
        printf("%s\n", content->valuestring);
    } else {
        cJSON* reason = cJSON_GetObjectItem(read_resp, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(read_resp);
}

// Handle CREATE
void handle_create(Client* client, char* filename) {
    if (!filename) {
        printf("Usage: CREATE <filename>\n");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) return;
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "CREATE");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "filename", filename);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("File '%s' created successfully\n", filename);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle WRITE
void handle_write(Client* client, char* args) {
    if (!args) {
        printf("Usage: WRITE <filename> <sentence_number>\n");
        return;
    }
    
    char filename[256];
    int sentence;
    if (sscanf(args, "%s %d", filename, &sentence) != 2) {
        printf("Usage: WRITE <filename> <sentence_number>\n");
        return;
    }
    
    // Check write access from nameserver
    int ns_sock = connect_to_nameserver(client);
    if (ns_sock < 0) return;
    
    cJSON* check_req = cJSON_CreateObject();
    cJSON_AddStringToObject(check_req, "action", "CHECK_WRITE_ACCESS");
    cJSON_AddStringToObject(check_req, "filename", filename);
    cJSON_AddStringToObject(check_req, "username", client->username);
    
    send_json(ns_sock, check_req);
    cJSON* check_resp = recv_json(ns_sock);
    
    cJSON_Delete(check_req);
    close(ns_sock);
    
    if (!check_resp) {
        printf("Error: no response from nameserver\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(check_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(check_resp, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
        cJSON_Delete(check_resp);
        return;
    }
    
    cJSON* storage = cJSON_GetObjectItem(check_resp, "storage");
    cJSON* host = cJSON_GetObjectItem(storage, "host");
    cJSON* port = cJSON_GetObjectItem(storage, "port");
    
    // Connect to storage
    int ss_sock = connect_to_storage(host->valuestring, port->valueint);
    cJSON_Delete(check_resp);
    
    if (ss_sock < 0) return;
    
    // Lock sentence
    cJSON* lock_req = cJSON_CreateObject();
    cJSON_AddStringToObject(lock_req, "action", "LOCK_SENTENCE");
    cJSON_AddStringToObject(lock_req, "filename", filename);
    cJSON_AddNumberToObject(lock_req, "sentence", sentence);
    cJSON_AddStringToObject(lock_req, "username", client->username);
    
    send_json(ss_sock, lock_req);
    cJSON* lock_resp = recv_json(ss_sock);
    
    cJSON_Delete(lock_req);
    
    if (!lock_resp) {
        printf("Error: no response from storage\n");
        close(ss_sock);
        return;
    }
    
    status = cJSON_GetObjectItem(lock_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(lock_resp, "reason");
        const char* status_str = status ? status->valuestring : "error";
        if (strcmp(status_str, "locked") == 0) {
            printf("Error: sentence is already locked by another user\n");
        } else {
            printf("Error: %s\n", reason ? reason->valuestring : "unknown error");
        }
        cJSON_Delete(lock_resp);
        close(ss_sock);
        return;
    }
    cJSON_Delete(lock_resp);
    
    printf("Locked sentence. Enter updates, one per line: \"<word_index> <content>\". End with ETIRW\n");
    
    // Read updates
    char line[1024];
    while (1) {
        if (!fgets(line, sizeof(line), stdin)) {
            printf("Error: failed to read input\n");
            break;
        }
        
        // Remove newline
        line[strcspn(line, "\n")] = 0;
        
        if (strcmp(line, "ETIRW") == 0) break;
        
        int word_index;
        char content[512];
        if (sscanf(line, "%d %[^\n]", &word_index, content) == 2) {
            cJSON* update_req = cJSON_CreateObject();
            cJSON_AddStringToObject(update_req, "action", "UPDATE_WORD");
            cJSON_AddStringToObject(update_req, "filename", filename);
            cJSON_AddNumberToObject(update_req, "sentence", sentence);
            cJSON_AddNumberToObject(update_req, "word_index", word_index);
            cJSON_AddStringToObject(update_req, "content", content);
            
            send_json(ss_sock, update_req);
            cJSON* update_resp = recv_json(ss_sock);
            
            cJSON_Delete(update_req);
            if (update_resp) cJSON_Delete(update_resp);
        }
    }
    
    // Unlock sentence
    cJSON* unlock_req = cJSON_CreateObject();
    cJSON_AddStringToObject(unlock_req, "action", "UNLOCK_SENTENCE");
    cJSON_AddStringToObject(unlock_req, "filename", filename);
    cJSON_AddNumberToObject(unlock_req, "sentence", sentence);
    cJSON_AddStringToObject(unlock_req, "username", client->username);
    
    send_json(ss_sock, unlock_req);
    cJSON* unlock_resp = recv_json(ss_sock);
    
    cJSON_Delete(unlock_req);
    if (unlock_resp) cJSON_Delete(unlock_resp);
    
    close(ss_sock);
    printf("Unlocked and update complete\n");
    fflush(stdout);
}

// Handle UNDO
void handle_undo(Client* client, char* filename) {
    if (!filename) {
        printf("Usage: UNDO <filename>\n");
        return;
    }
    
    // Get location from nameserver
    int ns_sock = connect_to_nameserver(client);
    if (ns_sock < 0) return;
    
    cJSON* loc_req = cJSON_CreateObject();
    cJSON_AddStringToObject(loc_req, "action", "CHECK_WRITE_ACCESS");
    cJSON_AddStringToObject(loc_req, "filename", filename);
    cJSON_AddStringToObject(loc_req, "username", client->username);
    
    send_json(ns_sock, loc_req);
    cJSON* loc_resp = recv_json(ns_sock);
    
    cJSON_Delete(loc_req);
    close(ns_sock);
    
    if (!loc_resp) {
        printf("Error: no response from nameserver\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(loc_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(loc_resp, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
        cJSON_Delete(loc_resp);
        return;
    }
    
    cJSON* storage = cJSON_GetObjectItem(loc_resp, "storage");
    cJSON* host = cJSON_GetObjectItem(storage, "host");
    cJSON* port = cJSON_GetObjectItem(storage, "port");
    
    // Connect to storage
    int ss_sock = connect_to_storage(host->valuestring, port->valueint);
    cJSON_Delete(loc_resp);
    
    if (ss_sock < 0) return;
    
    cJSON* undo_req = cJSON_CreateObject();
    cJSON_AddStringToObject(undo_req, "action", "UNDO");
    cJSON_AddStringToObject(undo_req, "filename", filename);
    
    send_json(ss_sock, undo_req);
    cJSON* undo_resp = recv_json(ss_sock);
    
    cJSON_Delete(undo_req);
    close(ss_sock);
    
    if (!undo_resp) {
        printf("Error: no response from storage\n");
        return;
    }
    
    status = cJSON_GetObjectItem(undo_resp, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("Undo successful for '%s'\n", filename);
    } else {
        cJSON* reason = cJSON_GetObjectItem(undo_resp, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(undo_resp);
}

// Handle INFO
void handle_info(Client* client, char* filename) {
    if (!filename) {
        printf("Usage: INFO <filename>\n");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) return;
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "INFO");
    cJSON_AddStringToObject(request, "filename", filename);
    cJSON_AddStringToObject(request, "username", client->username);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* info = cJSON_GetObjectItem(response, "info");
        
        cJSON* fn = cJSON_GetObjectItem(info, "filename");
        cJSON* owner = cJSON_GetObjectItem(info, "owner");
        cJSON* wc = cJSON_GetObjectItem(info, "word_count");
        cJSON* cc = cJSON_GetObjectItem(info, "char_count");
        cJSON* la = cJSON_GetObjectItem(info, "last_access");
        cJSON* lm = cJSON_GetObjectItem(info, "last_modified");
        cJSON* access_list = cJSON_GetObjectItem(info, "access_list");
        cJSON* storage_id = cJSON_GetObjectItem(info, "storage_id");
        
        printf("File: %s\n", fn->valuestring);
        printf("Owner: %s\n", owner->valuestring);
        printf("Word Count: %d\n", wc->valueint);
        printf("Character Count: %d\n", cc->valueint);
        printf("Last Access: %s\n", la->valuestring);
        printf("Last Modified: %s\n", lm->valuestring);
        
        printf("Access List: ");
        if (cJSON_IsArray(access_list)) {
            int size = cJSON_GetArraySize(access_list);
            for (int i = 0; i < size; i++) {
                cJSON* item = cJSON_GetArrayItem(access_list, i);
                printf("%s", item->valuestring);
                if (i < size - 1) printf(", ");
            }
        }
        printf("\n");
        
        printf("Storage ID: %s\n", storage_id->valuestring);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle DELETE
void handle_delete(Client* client, char* filename) {
    if (!filename) {
        printf("Usage: DELETE <filename>\n");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) return;
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "DELETE");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "filename", filename);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("File '%s' deleted successfully\n", filename);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle STREAM
void handle_stream(Client* client, char* filename) {
    if (!filename) {
        printf("Usage: STREAM <filename>\n");
        return;
    }
    
    // Get location from nameserver
    int ns_sock = connect_to_nameserver(client);
    if (ns_sock < 0) return;
    
    cJSON* loc_req = cJSON_CreateObject();
    cJSON_AddStringToObject(loc_req, "action", "GET_LOCATION");
    cJSON_AddStringToObject(loc_req, "filename", filename);
    cJSON_AddStringToObject(loc_req, "username", client->username);
    
    send_json(ns_sock, loc_req);
    cJSON* loc_resp = recv_json(ns_sock);
    
    cJSON_Delete(loc_req);
    close(ns_sock);
    
    if (!loc_resp) {
        printf("Error: no response from nameserver\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(loc_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(loc_resp, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
        cJSON_Delete(loc_resp);
        return;
    }
    
    cJSON* storage = cJSON_GetObjectItem(loc_resp, "storage");
    cJSON* host = cJSON_GetObjectItem(storage, "host");
    cJSON* port = cJSON_GetObjectItem(storage, "port");
    
    // Connect to storage
    int ss_sock = connect_to_storage(host->valuestring, port->valueint);
    cJSON_Delete(loc_resp);
    
    if (ss_sock < 0) return;
    
    cJSON* stream_req = cJSON_CreateObject();
    cJSON_AddStringToObject(stream_req, "action", "STREAM");
    cJSON_AddStringToObject(stream_req, "filename", filename);
    
    send_json(ss_sock, stream_req);
    cJSON_Delete(stream_req);
    
    // Receive words
    while (1) {
        cJSON* word_resp = recv_json(ss_sock);
        if (!word_resp) {
            printf("\nError: connection lost\n");
            break;
        }
        
        cJSON* done = cJSON_GetObjectItem(word_resp, "done");
        if (done && cJSON_IsTrue(done)) {
            cJSON_Delete(word_resp);
            printf("\nstream ended\n");
            break;
        }
        
        cJSON* word = cJSON_GetObjectItem(word_resp, "word");
        if (word) {
            printf("%s ", word->valuestring);
            fflush(stdout);
        }
        
        cJSON_Delete(word_resp);
    }
    
    close(ss_sock);
}

// Handle LIST
void handle_list(Client* client) {
    int sock = connect_to_nameserver(client);
    if (sock < 0) return;
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "LIST_USERS");
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* users = cJSON_GetObjectItem(response, "users");
        if (users && cJSON_IsArray(users)) {
            int size = cJSON_GetArraySize(users);
            for (int i = 0; i < size; i++) {
                cJSON* user = cJSON_GetArrayItem(users, i);
                printf("%s\n", user->valuestring);
            }
        }
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle ADDACCESS
void handle_addaccess(Client* client, char* args) {
    if (!args) {
        printf("Usage: ADDACCESS -R/-W <filename> <username>\n");
        return;
    }
    
    char mode[3], filename[256], target[64];
    if (sscanf(args, "%s %s %s", mode, filename, target) != 3) {
        printf("Usage: ADDACCESS -R/-W <filename> <username>\n");
        return;
    }
    
    char access_mode = (strcmp(mode, "-W") == 0) ? 'W' : 'R';
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) return;
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "ADDACCESS");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "filename", filename);
    cJSON_AddStringToObject(request, "target", target);
    
    char mode_str[2] = {access_mode, '\0'};
    cJSON_AddStringToObject(request, "mode", mode_str);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("Granted %s access to '%s' for file '%s'\n",
               access_mode == 'W' ? "read/write" : "read", target, filename);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle REMACCESS
void handle_remaccess(Client* client, char* args) {
    if (!args) {
        printf("Usage: REMACCESS <filename> <username>\n");
        return;
    }
    
    char filename[256], target[64];
    if (sscanf(args, "%s %s", filename, target) != 2) {
        printf("Usage: REMACCESS <filename> <username>\n");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) return;
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "REMACCESS");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "filename", filename);
    cJSON_AddStringToObject(request, "target", target);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("Removed access for '%s' from file '%s'\n", target, filename);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle EXEC
void handle_exec(Client* client, char* filename) {
    if (!filename) {
        printf("Usage: EXEC <filename>\n");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) return;
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "GET_FILE_FOR_EXEC");
    cJSON_AddStringToObject(request, "filename", filename);
    cJSON_AddStringToObject(request, "username", client->username);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* stdout_json = cJSON_GetObjectItem(response, "stdout");
        cJSON* stderr_json = cJSON_GetObjectItem(response, "stderr");
        cJSON* returncode = cJSON_GetObjectItem(response, "returncode");
        
        printf("=== STDOUT ===\n");
        printf("%s", stdout_json->valuestring);
        
        if (stderr_json && strlen(stderr_json->valuestring) > 0) {
            printf("\n=== STDERR ===\n");
            printf("%s", stderr_json->valuestring);
        }
        
        printf("\n=== Exit Code: %d ===\n", returncode->valueint);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle CREATEFOLDER
void handle_createfolder(Client* client, char* foldername) {
    if (!foldername) {
        printf("Usage: CREATEFOLDER <foldername>\n");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        printf("Error: could not connect to nameserver\n");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "CREATEFOLDER");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "foldername", foldername);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("Folder created successfully: %s\n", foldername);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle MOVE
void handle_move(Client* client, char* args) {
    if (!args) {
        printf("Usage: MOVE <filename> <foldername>\n");
        return;
    }
    
    char filename[MAX_FILENAME];
    char foldername[MAX_FILENAME];
    
    if (sscanf(args, "%s %s", filename, foldername) != 2) {
        printf("Usage: MOVE <filename> <foldername>\n");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        printf("Error: could not connect to nameserver\n");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "MOVE");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "filename", filename);
    cJSON_AddStringToObject(request, "foldername", foldername);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("File moved successfully: %s -> %s\n", filename, foldername);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle VIEWFOLDER
void handle_viewfolder(Client* client, char* foldername) {
    if (!foldername) {
        printf("Usage: VIEWFOLDER <foldername>\n");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        printf("Error: could not connect to nameserver\n");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "VIEWFOLDER");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "foldername", foldername);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("Contents of folder: %s\n", foldername);
        printf("======================================\n");
        
        // Display subfolders
        cJSON* subfolders = cJSON_GetObjectItem(response, "subfolders");
        if (subfolders && cJSON_IsArray(subfolders)) {
            int subfolder_count = cJSON_GetArraySize(subfolders);
            if (subfolder_count > 0) {
                printf("Subfolders:\n");
                for (int i = 0; i < subfolder_count; i++) {
                    cJSON* subfolder = cJSON_GetArrayItem(subfolders, i);
                    cJSON* name = cJSON_GetObjectItem(subfolder, "foldername");
                    cJSON* owner = cJSON_GetObjectItem(subfolder, "owner");
                    printf("  [DIR]  %-30s  (owner: %s)\n", 
                           name->valuestring, owner->valuestring);
                }
                printf("\n");
            }
        }
        
        // Display files
        cJSON* files = cJSON_GetObjectItem(response, "files");
        if (files && cJSON_IsArray(files)) {
            int file_count = cJSON_GetArraySize(files);
            if (file_count > 0) {
                printf("Files:\n");
                for (int i = 0; i < file_count; i++) {
                    cJSON* file = cJSON_GetArrayItem(files, i);
                    cJSON* name = cJSON_GetObjectItem(file, "filename");
                    cJSON* owner = cJSON_GetObjectItem(file, "owner");
                    cJSON* wc = cJSON_GetObjectItem(file, "word_count");
                    cJSON* cc = cJSON_GetObjectItem(file, "char_count");
                    printf("  [FILE] %-30s  %4d bytes  %4d words  (owner: %s)\n", 
                           name->valuestring, 
                           cc ? cc->valueint : 0,
                           wc ? wc->valueint : 0,
                           owner->valuestring);
                }
            } else {
                printf("No files in this folder\n");
            }
        }
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle CHECKPOINT
void handle_checkpoint(Client* client, char* args) {
    if (!args) {
        printf("Usage: CHECKPOINT <filename> <checkpoint_tag>\n");
        return;
    }
    
    char filename[MAX_FILENAME];
    char tag[MAX_FILENAME];
    
    if (sscanf(args, "%s %s", filename, tag) != 2) {
        printf("Usage: CHECKPOINT <filename> <checkpoint_tag>\n");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        printf("Error: could not connect to nameserver\n");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "CHECKPOINT");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "filename", filename);
    cJSON_AddStringToObject(request, "checkpoint_tag", tag);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("Checkpoint created successfully: %s [%s]\n", filename, tag);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle VIEWCHECKPOINT
void handle_viewcheckpoint(Client* client, char* args) {
    if (!args) {
        printf("Usage: VIEWCHECKPOINT <filename> <checkpoint_tag>\n");
        return;
    }
    
    char filename[MAX_FILENAME];
    char tag[MAX_FILENAME];
    
    if (sscanf(args, "%s %s", filename, tag) != 2) {
        printf("Usage: VIEWCHECKPOINT <filename> <checkpoint_tag>\n");
        return;
    }
    
    // Get location from nameserver
    int ns_sock = connect_to_nameserver(client);
    if (ns_sock < 0) return;
    
    cJSON* loc_req = cJSON_CreateObject();
    cJSON_AddStringToObject(loc_req, "action", "GET_LOCATION");
    cJSON_AddStringToObject(loc_req, "filename", filename);
    cJSON_AddStringToObject(loc_req, "username", client->username);
    
    send_json(ns_sock, loc_req);
    cJSON* loc_resp = recv_json(ns_sock);
    
    cJSON_Delete(loc_req);
    close(ns_sock);
    
    if (!loc_resp) {
        printf("Error: no response from nameserver\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(loc_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(loc_resp, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
        cJSON_Delete(loc_resp);
        return;
    }
    
    cJSON* storage = cJSON_GetObjectItem(loc_resp, "storage");
    cJSON* host = cJSON_GetObjectItem(storage, "host");
    cJSON* port = cJSON_GetObjectItem(storage, "port");
    
    // Connect to storage
    int ss_sock = connect_to_storage(host->valuestring, port->valueint);
    cJSON_Delete(loc_resp);
    
    if (ss_sock < 0) return;
    
    cJSON* view_req = cJSON_CreateObject();
    cJSON_AddStringToObject(view_req, "action", "VIEWCHECKPOINT");
    cJSON_AddStringToObject(view_req, "filename", filename);
    cJSON_AddStringToObject(view_req, "checkpoint_tag", tag);
    
    send_json(ss_sock, view_req);
    cJSON* view_resp = recv_json(ss_sock);
    
    cJSON_Delete(view_req);
    close(ss_sock);
    
    if (!view_resp) {
        printf("Error: no response from storage\n");
        return;
    }
    
    status = cJSON_GetObjectItem(view_resp, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* content = cJSON_GetObjectItem(view_resp, "content");
        printf("=== Checkpoint [%s] ===\n", tag);
        printf("%s\n", content->valuestring);
    } else {
        cJSON* reason = cJSON_GetObjectItem(view_resp, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(view_resp);
}

// Handle REVERT
void handle_revert(Client* client, char* args) {
    if (!args) {
        printf("Usage: REVERT <filename> <checkpoint_tag>\n");
        return;
    }
    
    char filename[MAX_FILENAME];
    char tag[MAX_FILENAME];
    
    if (sscanf(args, "%s %s", filename, tag) != 2) {
        printf("Usage: REVERT <filename> <checkpoint_tag>\n");
        return;
    }
    
    // Get location from nameserver
    int ns_sock = connect_to_nameserver(client);
    if (ns_sock < 0) return;
    
    cJSON* loc_req = cJSON_CreateObject();
    cJSON_AddStringToObject(loc_req, "action", "GET_LOCATION");
    cJSON_AddStringToObject(loc_req, "filename", filename);
    cJSON_AddStringToObject(loc_req, "username", client->username);
    
    send_json(ns_sock, loc_req);
    cJSON* loc_resp = recv_json(ns_sock);
    
    cJSON_Delete(loc_req);
    close(ns_sock);
    
    if (!loc_resp) {
        printf("Error: no response from nameserver\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(loc_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(loc_resp, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
        cJSON_Delete(loc_resp);
        return;
    }
    
    cJSON* storage = cJSON_GetObjectItem(loc_resp, "storage");
    cJSON* host = cJSON_GetObjectItem(storage, "host");
    cJSON* port = cJSON_GetObjectItem(storage, "port");
    
    // Connect to storage
    int ss_sock = connect_to_storage(host->valuestring, port->valueint);
    cJSON_Delete(loc_resp);
    
    if (ss_sock < 0) return;
    
    cJSON* revert_req = cJSON_CreateObject();
    cJSON_AddStringToObject(revert_req, "action", "REVERT");
    cJSON_AddStringToObject(revert_req, "filename", filename);
    cJSON_AddStringToObject(revert_req, "checkpoint_tag", tag);
    
    send_json(ss_sock, revert_req);
    cJSON* revert_resp = recv_json(ss_sock);
    
    cJSON_Delete(revert_req);
    close(ss_sock);
    
    if (!revert_resp) {
        printf("Error: no response from storage\n");
        return;
    }
    
    status = cJSON_GetObjectItem(revert_resp, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("File reverted to checkpoint [%s] successfully\n", tag);
    } else {
        cJSON* reason = cJSON_GetObjectItem(revert_resp, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(revert_resp);
}

// Handle LISTCHECKPOINTS
void handle_listcheckpoints(Client* client, char* filename) {
    if (!filename) {
        printf("Usage: LISTCHECKPOINTS <filename>\n");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        printf("Error: could not connect to nameserver\n");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "LISTCHECKPOINTS");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "filename", filename);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        printf("Error: no response from server\n");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* checkpoints = cJSON_GetObjectItem(response, "checkpoints");
        if (checkpoints && cJSON_IsArray(checkpoints)) {
            int count = cJSON_GetArraySize(checkpoints);
            if (count == 0) {
                printf("No checkpoints found for %s\n", filename);
            } else {
                printf("Checkpoints for %s:\n", filename);
                printf("======================================\n");
                for (int i = 0; i < count; i++) {
                    cJSON* checkpoint = cJSON_GetArrayItem(checkpoints, i);
                    cJSON* tag = cJSON_GetObjectItem(checkpoint, "tag");
                    cJSON* timestamp = cJSON_GetObjectItem(checkpoint, "timestamp");
                    
                    time_t t = (time_t)timestamp->valuedouble;
                    char time_str[64];
                    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&t));
                    
                    printf("  [%s]  %s\n", tag->valuestring, time_str);
                }
            }
        }
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        printf("Error: %s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Run client
void run_client(Client* client) {
    printf("Docs++ Client - User: %s\n", client->username);
    printf("Type 'help' for available commands, 'exit' to quit\n\n");
    
    char line[1024];
    
    while (1) {
        printf("> ");
        fflush(stdout);
        
        if (!fgets(line, sizeof(line), stdin)) {
            printf("\nEnd of input or error reading from stdin. Exiting.\n");
            break;
        }
        
        // Remove newline
        line[strcspn(line, "\n")] = 0;
        
        // Parse command
        char cmd[64] = {0};
        char* args = NULL;
        
        sscanf(line, "%s", cmd);
        args = strchr(line, ' ');
        if (args) {
            args++;  // Skip space
            while (*args == ' ') args++;  // Skip multiple spaces
        }
        
        if (strlen(cmd) == 0) {
            continue;
        }
        
        // Route command
        if (strcasecmp(cmd, "exit") == 0 || strcasecmp(cmd, "quit") == 0) {
            break;
        } else if (strcasecmp(cmd, "help") == 0) {
            printf("Available commands:\n");
            printf("  VIEW [-a] [-l] [-al]\n");
            printf("  READ <filename>\n");
            printf("  CREATE <filename>\n");
            printf("  WRITE <filename> <sentence_number>\n");
            printf("  UNDO <filename>\n");
            printf("  INFO <filename>\n");
            printf("  DELETE <filename>\n");
            printf("  STREAM <filename>\n");
            printf("  LIST\n");
            printf("  ADDACCESS -R/-W <filename> <username>\n");
            printf("  REMACCESS <filename> <username>\n");
            printf("  EXEC <filename>\n");
            printf("  CREATEFOLDER <foldername>\n");
            printf("  MOVE <filename> <foldername>\n");
            printf("  VIEWFOLDER <foldername>\n");
            printf("  CHECKPOINT <filename> <checkpoint_tag>\n");
            printf("  VIEWCHECKPOINT <filename> <checkpoint_tag>\n");
            printf("  REVERT <filename> <checkpoint_tag>\n");
            printf("  LISTCHECKPOINTS <filename>\n");
            printf("  EXIT/QUIT\n");
        } else if (strcasecmp(cmd, "VIEW") == 0) {
            handle_view(client, args);
        } else if (strcasecmp(cmd, "READ") == 0) {
            handle_read(client, args);
        } else if (strcasecmp(cmd, "CREATE") == 0) {
            handle_create(client, args);
        } else if (strcasecmp(cmd, "WRITE") == 0) {
            handle_write(client, args);
        } else if (strcasecmp(cmd, "UNDO") == 0) {
            handle_undo(client, args);
        } else if (strcasecmp(cmd, "INFO") == 0) {
            handle_info(client, args);
        } else if (strcasecmp(cmd, "DELETE") == 0) {
            handle_delete(client, args);
        } else if (strcasecmp(cmd, "STREAM") == 0) {
            handle_stream(client, args);
        } else if (strcasecmp(cmd, "LIST") == 0) {
            handle_list(client);
        } else if (strcasecmp(cmd, "ADDACCESS") == 0) {
            handle_addaccess(client, args);
        } else if (strcasecmp(cmd, "REMACCESS") == 0) {
            handle_remaccess(client, args);
        } else if (strcasecmp(cmd, "EXEC") == 0) {
            handle_exec(client, args);
        } else if (strcasecmp(cmd, "CREATEFOLDER") == 0) {
            handle_createfolder(client, args);
        } else if (strcasecmp(cmd, "MOVE") == 0) {
            handle_move(client, args);
        } else if (strcasecmp(cmd, "VIEWFOLDER") == 0) {
            handle_viewfolder(client, args);
        } else if (strcasecmp(cmd, "CHECKPOINT") == 0) {
            handle_checkpoint(client, args);
        } else if (strcasecmp(cmd, "VIEWCHECKPOINT") == 0) {
            handle_viewcheckpoint(client, args);
        } else if (strcasecmp(cmd, "REVERT") == 0) {
            handle_revert(client, args);
        } else if (strcasecmp(cmd, "LISTCHECKPOINTS") == 0) {
            handle_listcheckpoints(client, args);
        } else {
            printf("Unknown command: %s\n", cmd);
        }
    }
}

// Destroy client
void destroy_client(Client* client) {
    if (!client) return;
    free(client->username);
    free(client->ns_host);
    free(client);
}

// Main function
int main(int argc, char* argv[]) {
    char username[64];
    
    if (argc > 1) {
        strncpy(username, argv[1], sizeof(username) - 1);
    } else {
        printf("Enter username: ");
        if (!fgets(username, sizeof(username), stdin)) {
            fprintf(stderr, "Error reading username\n");
            return 1;
        }
        username[strcspn(username, "\n")] = 0;
    }
    
    Client* client = create_client(username, NS_DEFAULT_HOST, NS_DEFAULT_PORT);
    run_client(client);
    destroy_client(client);
    
    return 0;
}
