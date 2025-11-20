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

// Register client with nameserver
int register_client(Client* client) {
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        return -1;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "REGISTER_CLIENT");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "ip_address", "127.0.0.1");
    cJSON_AddNumberToObject(request, "nm_port", 0);  // Not used in current implementation
    cJSON_AddNumberToObject(request, "ss_port", 0);  // Not used in current implementation
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        return -1;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    cJSON* is_new_user = cJSON_GetObjectItem(response, "is_new_user");
    
    int success = 0;
    if (status && strcmp(status->valuestring, "ok") == 0) {
        success = 1;
        
        if (is_new_user && cJSON_IsTrue(is_new_user)) {
            printf(COLOR_GREEN "✓ Welcome! Your account has been created.\n" COLOR_RESET);
        } else {
            printf(COLOR_GREEN "✓ Welcome back! Your session has been restored.\n" COLOR_RESET);
        }
    }
    
    cJSON_Delete(response);
    return success ? 0 : -1;
}

// Disconnect client from nameserver
int disconnect_client(Client* client) {
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        return -1;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "DISCONNECT_CLIENT");
    cJSON_AddStringToObject(request, "username", client->username);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (response) {
        cJSON_Delete(response);
    }
    
    return 0;
}

// Handle VIEW
void handle_view(Client* client, char* args) {
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("Could not connect to nameserver. Is it running on %s:%d?", client->ns_host, client->ns_port);
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "VIEW");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "flags", args ? args : "");
    
    if (send_json(sock, request) < 0) {
        PRINT_ERROR("Failed to send request to nameserver");
        cJSON_Delete(request);
        close(sock);
        return;
    }
    
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        PRINT_ERROR("No response from server (timeout or disconnected)");
        printf(COLOR_DIM "Make sure nameserver is running on %s:%d\n" COLOR_RESET, client->ns_host, client->ns_port);
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* files = cJSON_GetObjectItem(response, "files");
        if (files && cJSON_IsArray(files)) {
            int size = cJSON_GetArraySize(files);
            if (size == 0) {
                PRINT_INFO("No files found");
            } else {
                printf("\n" COLOR_BOLD COLOR_MAGENTA "📁 Files (%d):\n" COLOR_RESET, size);
            }
            for (int i = 0; i < size; i++) {
                cJSON* file = cJSON_GetArrayItem(files, i);
                cJSON* filename = cJSON_GetObjectItem(file, "filename");
                
                // Check if details are present (owner, word_count, etc.)
                cJSON* owner = cJSON_GetObjectItem(file, "owner");
                cJSON* wc = cJSON_GetObjectItem(file, "word_count");
                cJSON* cc = cJSON_GetObjectItem(file, "char_count");
                cJSON* la = cJSON_GetObjectItem(file, "last_access");
                
                // Show details if any detail field is present
                if (owner || wc || cc || la) {
                    // Detailed view with -l flag
                    // Format: -rw- owner filename size words date
                    printf(COLOR_MAGENTA "-rw-" COLOR_RESET "  " COLOR_CYAN "%-12s" COLOR_RESET " " COLOR_BOLD "%-20s" COLOR_RESET " %4d bytes  %4d words  " COLOR_DIM "%s\n" COLOR_RESET, 
                           owner ? owner->valuestring : "unknown",
                           filename ? filename->valuestring : "unknown",
                           cc ? cc->valueint : 0,
                           wc ? wc->valueint : 0,
                           la ? la->valuestring : "unknown");
                } else {
                    // Simple view without -l flag
                    printf(COLOR_BOLD COLOR_CYAN "  • %s\n" COLOR_RESET, filename ? filename->valuestring : "unknown");
                }
            }
            printf("");
        }
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle READ
void handle_read(Client* client, char* filename) {
    if (!filename) {
        PRINT_ERROR("Missing filename. Usage: READ <filename>");
        return;
    }
    
    // Get location from nameserver
    int ns_sock = connect_to_nameserver(client);
    if (ns_sock < 0) {
        PRINT_ERROR("Could not connect to nameserver");
        return;
    }
    
    cJSON* loc_req = cJSON_CreateObject();
    cJSON_AddStringToObject(loc_req, "action", "GET_LOCATION");
    cJSON_AddStringToObject(loc_req, "filename", filename);
    cJSON_AddStringToObject(loc_req, "username", client->username);
    
    send_json(ns_sock, loc_req);
    cJSON* loc_resp = recv_json(ns_sock);
    
    cJSON_Delete(loc_req);
    close(ns_sock);
    
    if (!loc_resp) {
        PRINT_ERROR("No response from nameserver");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(loc_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(loc_resp, "reason");
        PRINT_ERROR("%s", reason ? reason->valuestring : "unknown");
        cJSON_Delete(loc_resp);
        return;
    }
    
    cJSON* storage = cJSON_GetObjectItem(loc_resp, "storage");
    cJSON* host = cJSON_GetObjectItem(storage, "host");
    cJSON* port = cJSON_GetObjectItem(storage, "port");
    cJSON* replicas = cJSON_GetObjectItem(storage, "replicas");
    
    // Try to connect to primary storage
    int ss_sock = connect_to_storage(host->valuestring, port->valueint);
    
    // If primary connection fails, try replicas
    if (ss_sock < 0 && replicas && cJSON_IsArray(replicas)) {
        int replica_count = cJSON_GetArraySize(replicas);
        for (int i = 0; i < replica_count && ss_sock < 0; i++) {
            cJSON* replica = cJSON_GetArrayItem(replicas, i);
            cJSON* replica_host = cJSON_GetObjectItem(replica, "host");
            cJSON* replica_port = cJSON_GetObjectItem(replica, "port");
            
            if (replica_host && replica_port) {
                printf(COLOR_YELLOW "⚠ Primary storage unavailable, trying replica %d...\n" COLOR_RESET, i + 1);
                ss_sock = connect_to_storage(replica_host->valuestring, replica_port->valueint);
                if (ss_sock >= 0) {
                    printf(COLOR_GREEN "✓ Connected to replica storage\n" COLOR_RESET);
                }
            }
        }
    }
    
    cJSON_Delete(loc_resp);
    
    if (ss_sock < 0) {
        PRINT_ERROR("Could not connect to storage server or any replicas");
        return;
    }
    
    cJSON* read_req = cJSON_CreateObject();
    cJSON_AddStringToObject(read_req, "action", "READ");
    cJSON_AddStringToObject(read_req, "filename", filename);
    
    send_json(ss_sock, read_req);
    cJSON* read_resp = recv_json(ss_sock);
    
    cJSON_Delete(read_req);
    close(ss_sock);
    
    if (!read_resp) {
        PRINT_ERROR("No response from storage server");
        return;
    }
    
    status = cJSON_GetObjectItem(read_resp, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* content = cJSON_GetObjectItem(read_resp, "content");
        printf("\n" COLOR_BOLD COLOR_MAGENTA "📄 Contents of '%s':\n" COLOR_RESET, filename);
        printf(COLOR_DIM "────────────────────────────────────────────────────────────\n" COLOR_RESET);
        printf("%s\n", content->valuestring);
        printf(COLOR_DIM "────────────────────────────────────────────────────────────\n" COLOR_RESET);
    } else {
        cJSON* reason = cJSON_GetObjectItem(read_resp, "reason");
        PRINT_ERROR("%s", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(read_resp);
}

// Handle CREATE
void handle_create(Client* client, char* filename) {
    if (!filename) {
        PRINT_ERROR("Missing filename. Usage: CREATE <filename>");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("Could not connect to nameserver");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "CREATE");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "filename", filename);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        PRINT_ERROR("No response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        PRINT_SUCCESS("File '%s' created successfully", filename);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle WRITE
void handle_write(Client* client, char* args) {
    if (!args) {
        PRINT_ERROR("Usage: WRITE <filename> <sentence_number>");
        return;
    }
    
    char filename[256];
    int sentence;
    if (sscanf(args, "%s %d", filename, &sentence) != 2) {
        PRINT_ERROR("Usage: WRITE <filename> <sentence_number>");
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
        PRINT_ERROR("no response from nameserver");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(check_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(check_resp, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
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
        PRINT_ERROR("no response from storage");
        close(ss_sock);
        return;
    }
    
    status = cJSON_GetObjectItem(lock_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(lock_resp, "reason");
        const char* status_str = status ? status->valuestring : "error";
        if (strcmp(status_str, "locked") == 0) {
            PRINT_ERROR("sentence is already locked by another user");
        } else {
            PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown error");
        }
        cJSON_Delete(lock_resp);
        close(ss_sock);
        return;
    }
    cJSON_Delete(lock_resp);
    
    printf("Locked sentence. Enter updates, one per line: \"<word_index> <content>\". End with ETIRW\n");
    
    // Read updates
    char line[1024];
    int input_failed = 0;
    while (1) {
        if (!fgets(line, sizeof(line), stdin)) {
            // Check if it's EOF (not an error, just end of input)
            if (feof(stdin)) {
                printf("\n");
                PRINT_INFO("Input ended. Auto-completing WRITE with ETIRW...");
                input_failed = 0;  // Not a failure, just EOF
            } else {
                PRINT_ERROR("failed to read input");
                input_failed = 1;
            }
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
        PRINT_ERROR("Usage: UNDO <filename>");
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
        PRINT_ERROR("no response from nameserver");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(loc_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(loc_resp, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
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
        PRINT_ERROR("no response from storage");
        return;
    }
    
    status = cJSON_GetObjectItem(undo_resp, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("Undo successful for '%s'\n", filename);
    } else {
        cJSON* reason = cJSON_GetObjectItem(undo_resp, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(undo_resp);
}

// Handle INFO
void handle_info(Client* client, char* filename) {
    if (!filename) {
        PRINT_ERROR("Usage: INFO <filename>");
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
        PRINT_ERROR("no response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* info = cJSON_GetObjectItem(response, "info");
        
        cJSON* fn = cJSON_GetObjectItem(info, "filename");
        cJSON* owner = cJSON_GetObjectItem(info, "owner");
        cJSON* size = cJSON_GetObjectItem(info, "size");
        cJSON* wc = cJSON_GetObjectItem(info, "word_count");
        cJSON* cc = cJSON_GetObjectItem(info, "char_count");
        cJSON* la = cJSON_GetObjectItem(info, "last_access");
        cJSON* lm = cJSON_GetObjectItem(info, "last_modified");
        cJSON* access_list = cJSON_GetObjectItem(info, "access_list");
        cJSON* storage_id = cJSON_GetObjectItem(info, "storage_id");
        
        printf("\n" COLOR_BOLD COLOR_CYAN "📄 File Information\n" COLOR_RESET);
        printf(COLOR_DIM "────────────────────────────────────────────────────────────\n" COLOR_RESET);
        printf(COLOR_BOLD "File:            " COLOR_RESET "%s\n", fn->valuestring);
        printf(COLOR_BOLD "Owner:           " COLOR_RESET "%s\n", owner->valuestring);
        printf(COLOR_BOLD "Size:            " COLOR_RESET "%d bytes\n", size ? size->valueint : (cc ? cc->valueint : 0));
        printf(COLOR_BOLD "Word Count:      " COLOR_RESET "%d words\n", wc->valueint);
        printf(COLOR_BOLD "Character Count: " COLOR_RESET "%d characters\n", cc->valueint);
        printf(COLOR_BOLD "Last Access:     " COLOR_RESET "%s\n", la->valuestring);
        printf(COLOR_BOLD "Last Modified:   " COLOR_RESET "%s\n", lm->valuestring);
        printf(COLOR_BOLD "Storage ID:      " COLOR_RESET "%s\n", storage_id->valuestring);
        
        printf(COLOR_BOLD "Access List:     " COLOR_RESET);
        if (cJSON_IsArray(access_list)) {
            int size = cJSON_GetArraySize(access_list);
            if (size == 0) {
                printf("(none)\n");
            } else {
                printf("\n");
                for (int i = 0; i < size; i++) {
                    cJSON* item = cJSON_GetArrayItem(access_list, i);
                    printf("                 • %s\n", item->valuestring);
                }
            }
        } else {
            printf("(none)\n");
        }
        printf(COLOR_DIM "────────────────────────────────────────────────────────────\n" COLOR_RESET);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle DELETE
void handle_delete(Client* client, char* filename) {
    if (!filename) {
        PRINT_ERROR("Missing filename. Usage: DELETE <filename>");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("Could not connect to nameserver");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "DELETE");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "filename", filename);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        PRINT_ERROR("No response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        PRINT_SUCCESS("File '%s' deleted successfully", filename);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle STREAM
void handle_stream(Client* client, char* filename) {
    if (!filename) {
        PRINT_ERROR("Usage: STREAM <filename>");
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
        PRINT_ERROR("no response from nameserver");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(loc_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(loc_resp, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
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
            printf("\nError: connection lost");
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
        PRINT_ERROR("no response from server");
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
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle ADDACCESS
void handle_addaccess(Client* client, char* args) {
    if (!args) {
        PRINT_ERROR("Usage: ADDACCESS -R/-W <filename> <username>");
        return;
    }
    
    char mode[3], filename[256], target[64];
    if (sscanf(args, "%s %s %s", mode, filename, target) != 3) {
        PRINT_ERROR("Usage: ADDACCESS -R/-W <filename> <username>");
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
        PRINT_ERROR("no response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("Granted %s access to '%s' for file '%s'\n",
               access_mode == 'W' ? "read/write" : "read", target, filename);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle REMACCESS
void handle_remaccess(Client* client, char* args) {
    if (!args) {
        PRINT_ERROR("Usage: REMACCESS <filename> <username>");
        return;
    }
    
    char filename[256], target[64];
    if (sscanf(args, "%s %s", filename, target) != 2) {
        PRINT_ERROR("Usage: REMACCESS <filename> <username>");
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
        PRINT_ERROR("no response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        printf("Removed access for '%s' from file '%s'\n", target, filename);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle EXEC
void handle_exec(Client* client, char* filename) {
    if (!filename) {
        PRINT_ERROR("Usage: EXEC <filename>");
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
        PRINT_ERROR("no response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* stdout_json = cJSON_GetObjectItem(response, "stdout");
        cJSON* stderr_json = cJSON_GetObjectItem(response, "stderr");
        cJSON* returncode = cJSON_GetObjectItem(response, "returncode");
        
        // Print output with better formatting
        printf("\n" COLOR_BOLD COLOR_CYAN "╔════════════════════════════════════════════════════════════╗\n");
        printf("║                  📋 EXEC Output                        ║\n");
        printf("╚════════════════════════════════════════════════════════════╝" COLOR_RESET "\n\n");
        
        if (stdout_json && strlen(stdout_json->valuestring) > 0) {
            printf("%s", stdout_json->valuestring);
            if (stdout_json->valuestring[strlen(stdout_json->valuestring) - 1] != '\n') {
                printf("\n");
            }
        }
        
        if (stderr_json && strlen(stderr_json->valuestring) > 0) {
            printf("\n" COLOR_RED "╔═══ STDERR ═══╗" COLOR_RESET "\n");
            printf("%s", stderr_json->valuestring);
            if (stderr_json->valuestring[strlen(stderr_json->valuestring) - 1] != '\n') {
                printf("\n");
            }
        }
        
        printf("\n" COLOR_DIM "Exit Code: %d" COLOR_RESET "\n", returncode->valueint);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle CREATEFOLDER
void handle_createfolder(Client* client, char* foldername) {
    if (!foldername) {
        PRINT_ERROR("Usage: CREATEFOLDER <foldername>");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("could not connect to nameserver");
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
        PRINT_ERROR("no response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        PRINT_SUCCESS("Folder created: %s\n", foldername);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle MOVE
void handle_move(Client* client, char* args) {
    if (!args) {
        PRINT_ERROR("Usage: MOVE <filename> <foldername>");
        return;
    }
    
    char filename[MAX_FILENAME];
    char foldername[MAX_FILENAME];
    
    if (sscanf(args, "%s %s", filename, foldername) != 2) {
        PRINT_ERROR("Usage: MOVE <filename> <foldername>");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("could not connect to nameserver");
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
        PRINT_ERROR("no response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        PRINT_SUCCESS("File moved: %s -> %s\n", filename, foldername);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle VIEWFOLDER
void handle_viewfolder(Client* client, char* foldername) {
    if (!foldername) {
        PRINT_ERROR("Usage: VIEWFOLDER <foldername>");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("could not connect to nameserver\n");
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
        PRINT_ERROR("no response from server");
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
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle CHECKPOINT
void handle_checkpoint(Client* client, char* args) {
    if (!args) {
        PRINT_ERROR("Usage: CHECKPOINT <filename> <checkpoint_tag>");
        return;
    }
    
    char filename[MAX_FILENAME];
    char tag[MAX_FILENAME];
    
    if (sscanf(args, "%s %s", filename, tag) != 2) {
        PRINT_ERROR("Usage: CHECKPOINT <filename> <checkpoint_tag>");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("could not connect to nameserver");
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
        PRINT_ERROR("no response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        PRINT_SUCCESS("Checkpoint created: %s [%s]\n", filename, tag);
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle VIEWCHECKPOINT
void handle_viewcheckpoint(Client* client, char* args) {
    if (!args) {
        PRINT_ERROR("Usage: VIEWCHECKPOINT <filename> <checkpoint_tag>");
        return;
    }
    
    char filename[MAX_FILENAME];
    char tag[MAX_FILENAME];
    
    if (sscanf(args, "%s %s", filename, tag) != 2) {
        PRINT_ERROR("Usage: VIEWCHECKPOINT <filename> <checkpoint_tag>");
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
        PRINT_ERROR("no response from nameserver");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(loc_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(loc_resp, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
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
        PRINT_ERROR("no response from storage");
        return;
    }
    
    status = cJSON_GetObjectItem(view_resp, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* content = cJSON_GetObjectItem(view_resp, "content");
        printf("=== Checkpoint [%s] ===\n", tag);
        printf("%s\n", content->valuestring);
    } else {
        cJSON* reason = cJSON_GetObjectItem(view_resp, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(view_resp);
}

// Handle REVERT
void handle_revert(Client* client, char* args) {
    if (!args) {
        PRINT_ERROR("Usage: REVERT <filename> <checkpoint_tag>");
        return;
    }
    
    char filename[MAX_FILENAME];
    char tag[MAX_FILENAME];
    
    if (sscanf(args, "%s %s", filename, tag) != 2) {
        PRINT_ERROR("Usage: REVERT <filename> <checkpoint_tag>");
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
        PRINT_ERROR("no response from nameserver");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(loc_resp, "status");
    if (!status || strcmp(status->valuestring, "ok") != 0) {
        cJSON* reason = cJSON_GetObjectItem(loc_resp, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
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
        PRINT_ERROR("no response from storage");
        return;
    }
    
    status = cJSON_GetObjectItem(revert_resp, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        PRINT_SUCCESS("File reverted to checkpoint [%s] successfully\n", tag);
    } else {
        cJSON* reason = cJSON_GetObjectItem(revert_resp, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(revert_resp);
}

// Handle LISTCHECKPOINTS
void handle_listcheckpoints(Client* client, char* filename) {
    if (!filename) {
        PRINT_ERROR("Usage: LISTCHECKPOINTS <filename>");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("could not connect to nameserver");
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
        PRINT_ERROR("no response from server");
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
                printf("======================================");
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
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle REQUESTACCESS
void handle_requestaccess(Client* client, char* args) {
    if (!args) {
        PRINT_ERROR("Usage: REQUESTACCESS <filename> <access_type>");
        printf("Access types: read, write, both");
        return;
    }
    
    char* filename = strtok(args, " \t");
    char* access_type = strtok(NULL, " \t");
    
    if (!filename || !access_type) {
        PRINT_ERROR("Usage: REQUESTACCESS <filename> <access_type>");
        printf("Access types: read, write, both");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("could not connect to nameserver");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "REQUESTACCESS");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "filename", filename);
    cJSON_AddStringToObject(request, "access_type", access_type);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        PRINT_ERROR("no response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* message = cJSON_GetObjectItem(response, "message");
        cJSON* request_id = cJSON_GetObjectItem(response, "request_id");
        printf("✓ %s\n", message ? message->valuestring : "Access request submitted");
        printf("Request ID: %s\n", request_id ? request_id->valuestring : "unknown");
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle VIEWREQUESTS
void handle_viewrequests(Client* client) {
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("could not connect to nameserver");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "VIEWREQUESTS");
    cJSON_AddStringToObject(request, "username", client->username);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        PRINT_ERROR("no response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* requests = cJSON_GetObjectItem(response, "requests");
        if (requests && cJSON_IsArray(requests)) {
            int count = cJSON_GetArraySize(requests);
            if (count == 0) {
                printf("No pending access requests for your files\n");
            } else {
                printf("Pending Access Requests:");
                printf("===================================================================");
                for (int i = 0; i < count; i++) {
                    cJSON* request_obj = cJSON_GetArrayItem(requests, i);
                    cJSON* request_id = cJSON_GetObjectItem(request_obj, "request_id");
                    cJSON* requestor = cJSON_GetObjectItem(request_obj, "requestor");
                    cJSON* filename = cJSON_GetObjectItem(request_obj, "filename");
                    cJSON* timestamp = cJSON_GetObjectItem(request_obj, "timestamp");
                    cJSON* requested_access = cJSON_GetObjectItem(request_obj, "requested_access");
                    
                    time_t t = (time_t)timestamp->valuedouble;
                    char time_str[64];
                    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&t));
                    
                    printf("Request ID: %s\n", request_id ? request_id->valuestring : "unknown");
                    printf("  User: %s\n", requestor ? requestor->valuestring : "unknown");
                    printf("  File: %s\n", filename ? filename->valuestring : "unknown");
                    printf("  Requested access: ");
                    
                    if (requested_access && cJSON_IsArray(requested_access)) {
                        int access_count = cJSON_GetArraySize(requested_access);
                        for (int j = 0; j < access_count; j++) {
                            cJSON* access = cJSON_GetArrayItem(requested_access, j);
                            printf("%s", access->valuestring);
                            if (j < access_count - 1) printf("+");
                        }
                    }
                    printf("\n  Time: %s\n\n", time_str);
                }
                printf("Use APPROVEREQUEST <request_id> or DENYREQUEST <request_id>\n");
            }
        }
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle APPROVEREQUEST
void handle_approverequest(Client* client, char* request_id) {
    if (!request_id) {
        PRINT_ERROR("Usage: APPROVEREQUEST <request_id>");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("could not connect to nameserver");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "APPROVEREQUEST");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "request_id", request_id);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        PRINT_ERROR("no response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* message = cJSON_GetObjectItem(response, "message");
        printf("✓ %s\n", message ? message->valuestring : "Access request approved");
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Handle DENYREQUEST
void handle_denyrequest(Client* client, char* request_id) {
    if (!request_id) {
        PRINT_ERROR("Usage: DENYREQUEST <request_id>");
        return;
    }
    
    int sock = connect_to_nameserver(client);
    if (sock < 0) {
        PRINT_ERROR("could not connect to nameserver");
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "DENYREQUEST");
    cJSON_AddStringToObject(request, "username", client->username);
    cJSON_AddStringToObject(request, "request_id", request_id);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    close(sock);
    
    if (!response) {
        PRINT_ERROR("no response from server");
        return;
    }
    
    cJSON* status = cJSON_GetObjectItem(response, "status");
    if (status && strcmp(status->valuestring, "ok") == 0) {
        cJSON* message = cJSON_GetObjectItem(response, "message");
        printf("✓ %s\n", message ? message->valuestring : "Access request denied");
    } else {
        cJSON* reason = cJSON_GetObjectItem(response, "reason");
        PRINT_ERROR("%s\n", reason ? reason->valuestring : "unknown");
    }
    
    cJSON_Delete(response);
}

// Run client
void run_client(Client* client) {
    // Colorful welcome message
    printf("\n");
    printf(COLOR_BOLD COLOR_MAGENTA "╔════════════════════════════════════════════════════════════╗\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "║" COLOR_RESET COLOR_BOLD COLOR_CYAN "              📁 Welcome to Docs++ v2.0 📁               " COLOR_BOLD COLOR_MAGENTA "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "║" COLOR_RESET COLOR_CYAN "     Distributed Collaborative Document System              " COLOR_BOLD COLOR_MAGENTA "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "╚════════════════════════════════════════════════════════════╝\n" COLOR_RESET);
    printf("\n");
    printf(COLOR_BOLD COLOR_CYAN "👤 User: " COLOR_RESET COLOR_BOLD "%s\n" COLOR_RESET, client->username);
    printf(COLOR_BOLD COLOR_MAGENTA "🌐 Connected to: " COLOR_RESET "%s:%d\n", client->ns_host, client->ns_port);
    printf(COLOR_DIM "Type '" COLOR_RESET COLOR_CYAN "help" COLOR_RESET COLOR_DIM "' for commands, '" COLOR_RESET COLOR_CYAN "exit" COLOR_RESET COLOR_DIM "' to quit\n" COLOR_RESET);
    printf("\n");
    
    char line[1024];
    
    while (1) {
        printf(COLOR_BOLD COLOR_CYAN "%s" COLOR_RESET COLOR_MAGENTA " → " COLOR_RESET, client->username);
        fflush(stdout);
        
        if (!fgets(line, sizeof(line), stdin)) {
            printf("\n");
            PRINT_INFO("End of input detected. Closing connection...");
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
            printf("\n");
            printf(COLOR_BOLD COLOR_MAGENTA "╔═══════════════════════════════════════════════════════════════╗\n" COLOR_RESET);
            printf(COLOR_BOLD COLOR_MAGENTA "║" COLOR_RESET COLOR_BOLD COLOR_CYAN "                   📚 Available Commands                      " COLOR_BOLD COLOR_MAGENTA "║\n" COLOR_RESET);
            printf(COLOR_BOLD COLOR_MAGENTA "╚═══════════════════════════════════════════════════════════════╝\n" COLOR_RESET);
            
            printf("\n" COLOR_BOLD COLOR_MAGENTA "📄 File Operations:\n" COLOR_RESET);
            printf("  " COLOR_CYAN "CREATE" COLOR_RESET " <filename>          - Create a new file\n");
            printf("  " COLOR_CYAN "READ" COLOR_RESET " <filename>            - Read file contents\n");
            printf("  " COLOR_CYAN "WRITE" COLOR_RESET " <filename> <sent#>   - Write to a sentence\n");
            printf("  " COLOR_CYAN "DELETE" COLOR_RESET " <filename>          - Delete a file\n");
            printf("  " COLOR_CYAN "INFO" COLOR_RESET " <filename>            - Show file details\n");
            printf("  " COLOR_CYAN "UNDO" COLOR_RESET " <filename>            - Undo last write\n");
            printf("  " COLOR_CYAN "STREAM" COLOR_RESET " <filename>          - Stream file word-by-word\n");
            printf("  " COLOR_CYAN "EXEC" COLOR_RESET " <filename>            - Execute file on server\n");
            
            printf("\n" COLOR_BOLD COLOR_MAGENTA "📋 View & List:\n" COLOR_RESET);
            printf("  " COLOR_CYAN "VIEW" COLOR_RESET " [-a] [-l] [-al]       - View files\n");
            printf("  " COLOR_CYAN "LIST" COLOR_RESET "                       - List all the users\n");
            
            printf("\n" COLOR_BOLD COLOR_MAGENTA "🔐 Access Control:\n" COLOR_RESET);
            printf("  " COLOR_CYAN "ADDACCESS" COLOR_RESET " -R/-W <file> <user>     - Grant access\n");
            printf("  " COLOR_CYAN "REMACCESS" COLOR_RESET " <file> <user>           - Revoke access\n");
            printf("  " COLOR_CYAN "REQUESTACCESS" COLOR_RESET " <file> <R/W>        - Request file access\n");
            printf("  " COLOR_CYAN "VIEWREQUESTS" COLOR_RESET "                      - View pending requests\n");
            printf("  " COLOR_CYAN "APPROVEREQUEST" COLOR_RESET " <request_id>       - Approve a request\n");
            printf("  " COLOR_CYAN "DENYREQUEST" COLOR_RESET " <request_id>          - Deny a request\n");
            
            printf("\n" COLOR_BOLD COLOR_MAGENTA "📁 Folders:\n" COLOR_RESET);
            printf("  " COLOR_CYAN "CREATEFOLDER" COLOR_RESET " <foldername>        - Create a folder\n");
            printf("  " COLOR_CYAN "MOVE" COLOR_RESET " <file> <folder>              - Move file to folder\n");
            printf("  " COLOR_CYAN "VIEWFOLDER" COLOR_RESET " <foldername>          - View folder contents\n");
            
            printf("\n" COLOR_BOLD COLOR_MAGENTA "💾 Checkpoints:\n" COLOR_RESET);
            printf("  " COLOR_CYAN "CHECKPOINT" COLOR_RESET " <file> <tag>          - Create checkpoint\n");
            printf("  " COLOR_CYAN "LISTCHECKPOINTS" COLOR_RESET " <file>           - List all checkpoints\n");
            printf("  " COLOR_CYAN "VIEWCHECKPOINT" COLOR_RESET " <file> <tag>      - View checkpoint\n");
            printf("  " COLOR_CYAN "REVERT" COLOR_RESET " <file> <tag>              - Revert to checkpoint\n");
            
            printf("\n" COLOR_BOLD COLOR_MAGENTA "🚪 Exit:\n" COLOR_RESET);
            printf("  " COLOR_CYAN "EXIT" COLOR_RESET " / " COLOR_CYAN "QUIT" COLOR_RESET "                      - Exit the client\n");
            printf("\n");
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
        } else if (strcasecmp(cmd, "REQUESTACCESS") == 0) {
            handle_requestaccess(client, args);
        } else if (strcasecmp(cmd, "VIEWREQUESTS") == 0) {
            handle_viewrequests(client);
        } else if (strcasecmp(cmd, "APPROVEREQUEST") == 0) {
            handle_approverequest(client, args);
        } else if (strcasecmp(cmd, "DENYREQUEST") == 0) {
            handle_denyrequest(client, args);
        } else {
            PRINT_ERROR("Unknown command: '%s'. Type 'help' for available commands.", cmd);
        }
    }
    
    // Colorful exit message
    printf("\n");
    printf(COLOR_BOLD COLOR_MAGENTA "╔════════════════════════════════════════════════════════════╗\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "║" COLOR_RESET COLOR_BOLD COLOR_CYAN "                  👋 Goodbye, %s!" COLOR_BOLD COLOR_MAGENTA "%-17s║\n" COLOR_RESET, client->username, "");
    printf(COLOR_BOLD COLOR_MAGENTA "║" COLOR_RESET COLOR_CYAN "     Thanks for using Docs++ Distributed File System        " COLOR_BOLD COLOR_MAGENTA "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "╚════════════════════════════════════════════════════════════╝\n" COLOR_RESET);
    printf(COLOR_CYAN "✨ Session closed successfully. See you next time! ✨\n" COLOR_RESET);
    printf("\n");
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
    char* ns_host = NS_DEFAULT_HOST;
    int ns_port = NS_DEFAULT_PORT;
    
    // Optional: Accept nameserver host and port as command-line arguments
    // Usage: ./bin/client [nameserver_host] [nameserver_port]
    // If not provided, defaults to 127.0.0.1:8000 (backwards compatible)
    if (argc > 1) {
        ns_host = argv[1];
    }
    if (argc > 2) {
        ns_port = atoi(argv[2]);
    }
    
    // Always ask for username interactively (as per specification)
    printf("\n");
    printf(COLOR_BOLD COLOR_MAGENTA "╔════════════════════════════════════════════════════════════╗\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "║" COLOR_RESET COLOR_BOLD COLOR_CYAN "              📁 Welcome to Docs++ v2.0 📁               " COLOR_BOLD COLOR_MAGENTA "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "║" COLOR_RESET COLOR_CYAN "     Distributed Collaborative Document System              " COLOR_BOLD COLOR_MAGENTA "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "╚════════════════════════════════════════════════════════════╝\n" COLOR_RESET);
    printf("\n");
    
    // Show connection info if non-default nameserver
    if (argc > 1) {
        printf(COLOR_DIM "Connecting to NameServer at %s:%d\n" COLOR_RESET, ns_host, ns_port);
        printf("\n");
    }
    
    printf(COLOR_CYAN "Enter your username: " COLOR_RESET);
    if (!fgets(username, sizeof(username), stdin)) {
        fprintf(stderr, COLOR_RED "Error reading username\n" COLOR_RESET);
        return 1;
    }
    username[strcspn(username, "\n")] = 0;
    
    if (strlen(username) == 0) {
        fprintf(stderr, COLOR_RED "Username cannot be empty\n" COLOR_RESET);
        return 1;
    }
    
    Client* client = create_client(username, ns_host, ns_port);
    
    // Register with nameserver
    if (register_client(client) < 0) {
        fprintf(stderr, COLOR_RED "✗ Failed to register with nameserver\n" COLOR_RESET);
        fprintf(stderr, COLOR_DIM "Make sure nameserver is running on %s:%d\n" COLOR_RESET, 
                client->ns_host, client->ns_port);
        destroy_client(client);
        return 1;
    }
    
    run_client(client);
    
    // Disconnect from nameserver
    disconnect_client(client);
    
    destroy_client(client);
    
    return 0;
}
