#include "../include/storageserver.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>

// Helper: Get file path
static void get_file_path(const char* filename, char* path, size_t size) {
    snprintf(path, size, "%s/%s", DATA_DIR, filename);
}

// Helper: Free undo node
static void free_undo_node(void* ptr) {
    UndoNode* node = (UndoNode*)ptr;
    while (node) {
        UndoNode* next = node->next;
        free(node->content);
        free(node);
        node = next;
    }
}

// Helper: Free sentence lock
static void free_sentence_lock(void* ptr) {
    SentenceLock* lock = (SentenceLock*)ptr;
    if (lock) {
        if (lock->username) free(lock->username);
        free(lock);
    }
}

// Helper: Free pending edit
static void free_pending_edit(void* ptr) {
    PendingEdit* edit = (PendingEdit*)ptr;
    if (edit) {
        free_string_array(edit->words);
        free(edit);
    }
}

// Create storage server
StorageServer* create_storageserver(const char* host, int port, const char* ns_host, int ns_port) {
    StorageServer* ss = (StorageServer*)malloc(sizeof(StorageServer));
    ss->host = strdup(host);
    ss->port = port;
    ss->storage_id = NULL;  // Will be set during registration
    ss->logger = create_logger("StorageServer", SS_LOG_FILE);
    ss->nameserver_host = strdup(ns_host);
    ss->nameserver_port = ns_port;
    ss->locks = create_hashmap(128);
    ss->undo_stack = create_hashmap(128);
    ss->pending_edits = create_hashmap(128);
    pthread_mutex_init(&ss->lock, NULL);
    
    // Create directories
    mkdir(DATA_DIR, 0755);
    mkdir(HISTORY_DIR, 0755);
    
    char msg[256];
    sprintf(msg, "Listening on %s:%d", host, port);
    log_event(ss->logger, msg);
    log_event(ss->logger, "====================================");
    
    return ss;
}

// Register with nameserver
int register_with_nameserver(StorageServer* ss) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return -1;
    }
    
    struct sockaddr_in ns_addr;
    ns_addr.sin_family = AF_INET;
    ns_addr.sin_port = htons(ss->nameserver_port);
    inet_pton(AF_INET, ss->nameserver_host, &ns_addr.sin_addr);
    
    if (connect(sock, (struct sockaddr*)&ns_addr, sizeof(ns_addr)) < 0) {
        perror("connect to nameserver");
        close(sock);
        return -1;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "REGISTER_STORAGE");
    cJSON_AddStringToObject(request, "storage_id", ss->storage_id);  // Send the storage ID
    cJSON_AddStringToObject(request, "host", ss->host);
    cJSON_AddNumberToObject(request, "port", ss->port);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    
    cJSON_Delete(request);
    
    if (response) {
        cJSON* storage_id = cJSON_GetObjectItem(response, "storage_id");
        if (storage_id) {
            printf("Registered storage: %s\n", storage_id->valuestring);
            ss->storage_id = strdup(storage_id->valuestring);  // Store the storage ID
        }
        cJSON_Delete(response);
        close(sock);
        return 0;
    }
    
    close(sock);
    return -1;
}

// Handle CREATE_FILE
void handle_create_file(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    
    if (!filename_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing filename");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    char filepath[512];
    get_file_path(filename, filepath, sizeof(filepath));
    
    FILE* fp = fopen(filepath, "w");
    if (!fp) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "cannot create file");
        cJSON_AddNumberToObject(response, "error_code", FILE_CREATION_FAILED);
        return;
    }
    fclose(fp);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "✓ File created: %s", filename);
    log_event(ss->logger, msg);
}

// Handle DELETE_FILE
void handle_delete_file(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    
    if (!filename_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing filename");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    char filepath[512];
    get_file_path(filename, filepath, sizeof(filepath));
    
    if (unlink(filepath) != 0) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "cannot delete file");
        cJSON_AddNumberToObject(response, "error_code", FILE_DELETION_FAILED);
        return;
    }
    
    // Clean up locks and undo stack
    pthread_mutex_lock(&ss->lock);
    hashmap_remove(ss->locks, filename);
    hashmap_remove(ss->undo_stack, filename);
    hashmap_remove(ss->pending_edits, filename);
    pthread_mutex_unlock(&ss->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "✓ File deleted: %s", filename);
    log_event(ss->logger, msg);
}

// Handle READ
void handle_read(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    
    if (!filename_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing filename");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    char filepath[512];
    get_file_path(filename, filepath, sizeof(filepath));
    
    char* content = read_file_content(filepath);
    if (!content) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "cannot read file");
        cJSON_AddNumberToObject(response, "error_code", FILE_READ_ERROR);
        return;
    }
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddStringToObject(response, "content", content);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "File read: %s (%zu chars)", filename, strlen(content));
    log_event(ss->logger, msg);
    
    free(content);
}

// Handle LOCK_SENTENCE
void handle_lock_sentence(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* sentence_json = cJSON_GetObjectItem(request, "sentence");
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    
    if (!filename_json || !sentence_json || !username_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    int sentence = sentence_json->valueint;
    const char* username = username_json->valuestring;
    
    char filepath[512];
    get_file_path(filename, filepath, sizeof(filepath));
    
    pthread_mutex_lock(&ss->lock);
    
    // Validate sentence index
    char* file_content = read_file_content(filepath);
    if (file_content) {
        StringArray* sentences = split_sentences(file_content);
        int sentence_count = sentences->count;
        free_string_array(sentences);
        free(file_content);
        
        // Allow writing to sentence_count (appending), but not beyond
        if (sentence > sentence_count) {
            pthread_mutex_unlock(&ss->lock);
            cJSON_AddStringToObject(response, "status", "error");
            cJSON_AddStringToObject(response, "reason", "sentence index out of range");
            cJSON_AddNumberToObject(response, "error_code", INVALID_REQUEST);
            
            char msg[256];
            sprintf(msg, "✗ Lock denied: %s sent=%d out of range (max: %d)", filename, sentence, sentence_count);
            log_event(ss->logger, msg);
            return;
        }
    }
    
    // Get or create file locks
    HashMap* file_locks = (HashMap*)hashmap_get(ss->locks, filename);
    if (!file_locks) {
        file_locks = create_hashmap(32);
        hashmap_put(ss->locks, filename, file_locks);
    }
    
    // Check if sentence is locked
    char sent_key[32];
    sprintf(sent_key, "%d", sentence);
    
    SentenceLock* lock = (SentenceLock*)hashmap_get(file_locks, sent_key);
    if (lock && lock->locked) {
        // Check if locked by same user
        if (lock->username && strcmp(lock->username, username) == 0) {
            // Same user can re-lock (this shouldn't happen but allow it)
            // Just reset the lock
            lock->locked = 1;
            pthread_mutex_unlock(&ss->lock);
            cJSON_AddStringToObject(response, "status", "ok");
            cJSON_AddNumberToObject(response, "error_code", SUCCESS);
            
            char msg[256];
            sprintf(msg, "✓ Lock re-acquired: %s sent=%d by %s (same user)", filename, sentence, username);
            log_event(ss->logger, msg);
            return;
        }
        
        pthread_mutex_unlock(&ss->lock);
        cJSON_AddStringToObject(response, "status", "locked");
        cJSON_AddNumberToObject(response, "error_code", SENTENCE_LOCKED);
        
        char msg[256];
        sprintf(msg, "✗ Lock denied: %s sent=%d (already locked by %s)", filename, sentence, lock->username);
        log_event(ss->logger, msg);
        return;
    }
    
    // Create lock
    if (!lock) {
        lock = (SentenceLock*)malloc(sizeof(SentenceLock));
        lock->username = NULL;
        hashmap_put(file_locks, sent_key, lock);
    }
    
    lock->locked = 1;
    if (lock->username) free(lock->username);
    lock->username = strdup(username);
    
    // Save current content for undo
    char* content = read_file_content(filepath);
    if (content) {
        UndoNode* node = (UndoNode*)malloc(sizeof(UndoNode));
        node->content = content;
        node->next = (UndoNode*)hashmap_get(ss->undo_stack, filename);
        hashmap_put(ss->undo_stack, filename, node);
    }
    
    // Initialize pending edits
    HashMap* file_pending = (HashMap*)hashmap_get(ss->pending_edits, filename);
    if (!file_pending) {
        file_pending = create_hashmap(32);
        hashmap_put(ss->pending_edits, filename, file_pending);
    }
    
    PendingEdit* edit = (PendingEdit*)hashmap_get(file_pending, sent_key);
    if (!edit) {
        edit = (PendingEdit*)malloc(sizeof(PendingEdit));
        edit->words = create_string_array(10);
        edit->leading = 1;
        
        // Load existing sentence content into words array
        char* existing_content = read_file_content(filepath);
        if (existing_content) {
            StringArray* sentences = split_sentences(existing_content);
            
            if (sentence < sentences->count) {
                // Split the sentence into words
                char* sent_text = sentences->items[sentence];
                
                char* word_copy = strdup(sent_text);
                char* token = strtok(word_copy, " ");
                while (token) {
                    add_string(edit->words, token);
                    token = strtok(NULL, " ");
                }
                free(word_copy);
            }
            free_string_array(sentences);
            free(existing_content);
        }
        
        hashmap_put(file_pending, sent_key, edit);
    }
    
    pthread_mutex_unlock(&ss->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "✓ Lock acquired: %s sent=%d by %s", filename, sentence, username);
    log_event(ss->logger, msg);
}

// Handle UPDATE_WORD
void handle_update_word(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* sentence_json = cJSON_GetObjectItem(request, "sentence");
    cJSON* word_index_json = cJSON_GetObjectItem(request, "word_index");
    cJSON* content_json = cJSON_GetObjectItem(request, "content");
    
    if (!filename_json || !sentence_json || !word_index_json || !content_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    int sentence = sentence_json->valueint;
    int word_index = word_index_json->valueint;
    const char* content = content_json->valuestring;
    
    // Validate word index (1-based, must be >= 1)
    // word_index 1 means first word, 2 means second word, etc.
    if (word_index < 1) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "word index must be >= 1 (1-based indexing)");
        cJSON_AddNumberToObject(response, "error_code", INVALID_REQUEST);
        return;
    }
    
    // Convert from 1-based to 0-based indexing for internal array
    int array_index = word_index - 1;
    
    pthread_mutex_lock(&ss->lock);
    
    HashMap* file_pending = (HashMap*)hashmap_get(ss->pending_edits, filename);
    if (!file_pending) {
        pthread_mutex_unlock(&ss->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "no pending edits");
        cJSON_AddNumberToObject(response, "error_code", INVALID_REQUEST);
        return;
    }
    
    char sent_key[32];
    sprintf(sent_key, "%d", sentence);
    
    PendingEdit* edit = (PendingEdit*)hashmap_get(file_pending, sent_key);
    if (!edit) {
        pthread_mutex_unlock(&ss->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "sentence not locked");
        cJSON_AddNumberToObject(response, "error_code", SENTENCE_LOCKED);
        return;
    }
    
    // Split the content into individual words
    StringArray* new_words = split_words(content);
    
    // Calculate how many words need to be shifted
    int old_count = edit->words->count;
    int num_to_insert = new_words->count;
    
    // Determine the final size needed
    // If inserting beyond current end, just expand to fit
    // If inserting in middle, need room for existing + new
    int min_required = array_index + num_to_insert;
    int new_count;
    
    if (array_index <= old_count) {
        // Inserting within or at end of existing words - need to shift
        new_count = old_count + num_to_insert;
    } else {
        // Inserting beyond current end - just need to reach target + new words
        new_count = min_required;
    }
    
    // Expand array to accommodate new words
    while (edit->words->count < new_count) {
        add_string(edit->words, "");
    }
    
    // Shift existing words to the right to make space
    // Only shift if we're inserting within the existing range
    if (array_index < old_count) {
        // Start from the end and move backwards to avoid overwriting
        for (int i = old_count - 1; i >= array_index; i--) {
            int new_pos = i + num_to_insert;
            if (edit->words->items[new_pos]) {
                free(edit->words->items[new_pos]);
            }
            edit->words->items[new_pos] = edit->words->items[i];
            edit->words->items[i] = NULL;
        }
    }
    
    // Insert new words at the target positions
    for (int i = 0; i < new_words->count; i++) {
        int target_index = array_index + i;
        if (target_index < edit->words->count) {
            if (edit->words->items[target_index]) {
                free(edit->words->items[target_index]);
            }
            edit->words->items[target_index] = strdup(new_words->items[i]);
        }
    }
    
    free_string_array(new_words);
    
    pthread_mutex_unlock(&ss->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Handle UNLOCK_SENTENCE
void handle_unlock_sentence(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* sentence_json = cJSON_GetObjectItem(request, "sentence");
    cJSON* username_json = cJSON_GetObjectItem(request, "username");
    
    if (!filename_json || !sentence_json || !username_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    int sentence = sentence_json->valueint;
    const char* username = username_json->valuestring;
    
    pthread_mutex_lock(&ss->lock);
    
    // Read current file
    char filepath[512];
    get_file_path(filename, filepath, sizeof(filepath));
    char* content = read_file_content(filepath);
    if (!content) content = strdup("");
    
    StringArray* sentences = split_sentences(content);
    free(content);
    
    // Get pending edits
    HashMap* file_pending = (HashMap*)hashmap_get(ss->pending_edits, filename);
    if (file_pending) {
        char sent_key[32];
        sprintf(sent_key, "%d", sentence);
        
        PendingEdit* edit = (PendingEdit*)hashmap_get(file_pending, sent_key);
        if (edit && edit->words->count > 0) {
            // Apply pending edits - join words (skip empty strings)
            char new_sentence[4096] = {0};
            int added_any = 0;
            for (int i = 0; i < edit->words->count; i++) {
                // Skip empty strings to avoid extra spaces
                if (edit->words->items[i] && strlen(edit->words->items[i]) > 0) {
                    if (added_any) strcat(new_sentence, " ");
                    strcat(new_sentence, edit->words->items[i]);
                    added_any = 1;
                }
            }
            
            // Replace or append sentence
            if (sentence < sentences->count) {
                free(sentences->items[sentence]);
                sentences->items[sentence] = strdup(new_sentence);
            } else {
                // Append new sentence
                add_string(sentences, new_sentence);
            }
        }
        
        hashmap_remove(file_pending, sent_key);
    }
    
    // Reconstruct content and re-split to handle new sentence delimiters
    // This ensures that if a user writes "Hello. World!" it creates separate sentences
    char* temp_content = join_sentences(sentences);
    free_string_array(sentences);
    
    // Re-split to properly handle sentence delimiters in the updated content
    sentences = split_sentences(temp_content);
    free(temp_content);
    
    // Write back
    char* new_content = join_sentences(sentences);
    write_file_content(filepath, new_content);
    free(new_content);
    free_string_array(sentences);
    
    // Trigger asynchronous replication (non-blocking)
    trigger_async_replication(ss, filename);
    
    // Update file stats in nameserver
    int word_count = 0;
    int char_count = 0;
    char* final_content = read_file_content(filepath);
    if (final_content) {
        char_count = strlen(final_content);
        // Count words
        int in_word = 0;
        for (int i = 0; final_content[i]; i++) {
            if (final_content[i] != ' ' && final_content[i] != '\n' && final_content[i] != '\t') {
                if (!in_word) {
                    word_count++;
                    in_word = 1;
                }
            } else {
                in_word = 0;
            }
        }
        free(final_content);
    }
    
    // Notify nameserver
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock >= 0) {
        struct sockaddr_in ns_addr;
        ns_addr.sin_family = AF_INET;
        ns_addr.sin_port = htons(ss->nameserver_port);
        inet_pton(AF_INET, ss->nameserver_host, &ns_addr.sin_addr);
        
        if (connect(sock, (struct sockaddr*)&ns_addr, sizeof(ns_addr)) == 0) {
            cJSON* update_req = cJSON_CreateObject();
            cJSON_AddStringToObject(update_req, "action", "UPDATE_FILE_STATS");
            cJSON_AddStringToObject(update_req, "filename", filename);
            cJSON_AddNumberToObject(update_req, "word_count", word_count);
            cJSON_AddNumberToObject(update_req, "char_count", char_count);
            
            send_json(sock, update_req);
            cJSON* update_resp = recv_json(sock);
            
            cJSON_Delete(update_req);
            if (update_resp) cJSON_Delete(update_resp);
        }
        close(sock);
    }
    
    // Release lock
    HashMap* file_locks = (HashMap*)hashmap_get(ss->locks, filename);
    if (file_locks) {
        char sent_key[32];
        sprintf(sent_key, "%d", sentence);
        
        SentenceLock* lock = (SentenceLock*)hashmap_get(file_locks, sent_key);
        if (lock) {
            lock->locked = 0;
        }
    }
    
    pthread_mutex_unlock(&ss->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "✓ Lock released: %s sent=%d by %s", filename, sentence, username);
    log_event(ss->logger, msg);
}

// Handle UNDO
void handle_undo(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    
    if (!filename_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing filename");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    
    pthread_mutex_lock(&ss->lock);
    
    UndoNode* node = (UndoNode*)hashmap_get(ss->undo_stack, filename);
    if (!node) {
        pthread_mutex_unlock(&ss->lock);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "no undo history");
        cJSON_AddNumberToObject(response, "error_code", INVALID_REQUEST);
        return;
    }
    
    // Restore content
    char filepath[512];
    get_file_path(filename, filepath, sizeof(filepath));
    write_file_content(filepath, node->content);
    
    // Pop from stack
    hashmap_put(ss->undo_stack, filename, node->next);
    free(node->content);
    free(node);
    
    pthread_mutex_unlock(&ss->lock);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "✓ Undo performed: %s", filename);
    log_event(ss->logger, msg);
}

// Handle STREAM
void handle_stream(StorageServer* ss, cJSON* request, int client_sock) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    
    if (!filename_json) {
        cJSON* error_resp = cJSON_CreateObject();
        cJSON_AddStringToObject(error_resp, "status", "error");
        cJSON_AddStringToObject(error_resp, "reason", "missing filename");
        send_json(client_sock, error_resp);
        cJSON_Delete(error_resp);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    char filepath[512];
    get_file_path(filename, filepath, sizeof(filepath));
    
    char* content = read_file_content(filepath);
    if (!content) {
        cJSON* error_resp = cJSON_CreateObject();
        cJSON_AddStringToObject(error_resp, "status", "error");
        cJSON_AddStringToObject(error_resp, "reason", "cannot read file");
        send_json(client_sock, error_resp);
        cJSON_Delete(error_resp);
        return;
    }
    
    char msg[256];
    sprintf(msg, "Streaming: %s", filename);
    log_event(ss->logger, msg);
    
    // Stream words
    char* token = strtok(content, " \t\n");
    while (token) {
        cJSON* word_resp = cJSON_CreateObject();
        cJSON_AddStringToObject(word_resp, "word", token);
        send_json(client_sock, word_resp);
        cJSON_Delete(word_resp);
        
        usleep(100000);  // 0.1 second delay
        token = strtok(NULL, " \t\n");
    }
    
    // Send done marker
    cJSON* done_resp = cJSON_CreateObject();
    cJSON_AddBoolToObject(done_resp, "done", 1);
    send_json(client_sock, done_resp);
    cJSON_Delete(done_resp);
    
    free(content);
    
    sprintf(msg, "✓ Stream completed: %s", filename);
    log_event(ss->logger, msg);
}

// Handle CHECKPOINT
void handle_checkpoint(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* tag_json = cJSON_GetObjectItem(request, "checkpoint_tag");
    
    if (!filename_json || !tag_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    const char* tag = tag_json->valuestring;
    
    char filepath[512];
    get_file_path(filename, filepath, sizeof(filepath));
    
    // Read current content
    char* content = read_file_content(filepath);
    if (!content) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "cannot read file");
        cJSON_AddNumberToObject(response, "error_code", FILE_READ_ERROR);
        return;
    }
    
    // Create checkpoint directory if it doesn't exist
    char checkpoint_dir[512];
    snprintf(checkpoint_dir, sizeof(checkpoint_dir), "checkpoints/%s", filename);
    mkdir("checkpoints", 0755);
    mkdir(checkpoint_dir, 0755);
    
    // Save checkpoint
    char checkpoint_path[512];
    snprintf(checkpoint_path, sizeof(checkpoint_path), "checkpoints/%s/%s", filename, tag);
    
    if (write_file_content(checkpoint_path, content) < 0) {
        free(content);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "cannot write checkpoint");
        cJSON_AddNumberToObject(response, "error_code", FILE_WRITE_ERROR);
        return;
    }
    
    free(content);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "✓ Checkpoint created: %s [%s]", filename, tag);
    log_event(ss->logger, msg);
}

// Handle VIEWCHECKPOINT
void handle_viewcheckpoint(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* tag_json = cJSON_GetObjectItem(request, "checkpoint_tag");
    
    if (!filename_json || !tag_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    const char* tag = tag_json->valuestring;
    
    // Read checkpoint
    char checkpoint_path[512];
    snprintf(checkpoint_path, sizeof(checkpoint_path), "checkpoints/%s/%s", filename, tag);
    
    char* content = read_file_content(checkpoint_path);
    if (!content) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "checkpoint not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddStringToObject(response, "content", content);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    free(content);
    
    char msg[256];
    sprintf(msg, "✓ Viewed checkpoint: %s [%s]", filename, tag);
    log_event(ss->logger, msg);
}

// Handle REVERT
void handle_revert(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* tag_json = cJSON_GetObjectItem(request, "checkpoint_tag");
    
    if (!filename_json || !tag_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    const char* tag = tag_json->valuestring;
    
    // Read checkpoint
    char checkpoint_path[512];
    snprintf(checkpoint_path, sizeof(checkpoint_path), "checkpoints/%s/%s", filename, tag);
    
    char* content = read_file_content(checkpoint_path);
    if (!content) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "checkpoint not found");
        cJSON_AddNumberToObject(response, "error_code", FILE_NOT_FOUND);
        return;
    }
    
    // Save current content to undo stack
    char filepath[512];
    get_file_path(filename, filepath, sizeof(filepath));
    char* current_content = read_file_content(filepath);
    
    if (current_content) {
        pthread_mutex_lock(&ss->lock);
        UndoNode* node = (UndoNode*)malloc(sizeof(UndoNode));
        node->content = current_content;
        node->next = (UndoNode*)hashmap_get(ss->undo_stack, filename);
        hashmap_put(ss->undo_stack, filename, node);
        pthread_mutex_unlock(&ss->lock);
    }
    
    // Restore checkpoint content
    if (write_file_content(filepath, content) < 0) {
        free(content);
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "cannot restore checkpoint");
        cJSON_AddNumberToObject(response, "error_code", FILE_WRITE_ERROR);
        return;
    }
    
    free(content);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "✓ Reverted to checkpoint: %s [%s]", filename, tag);
    log_event(ss->logger, msg);
}

// Handle LISTCHECKPOINTS
void handle_listcheckpoints(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    
    if (!filename_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing filename");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    
    // List checkpoints directory
    char checkpoint_dir[512];
    snprintf(checkpoint_dir, sizeof(checkpoint_dir), "checkpoints/%s", filename);
    
    cJSON* checkpoints_array = cJSON_CreateArray();
    
    DIR* dir = opendir(checkpoint_dir);
    if (dir) {
        struct dirent* entry;
        while ((entry = readdir(dir)) != NULL) {
            if (entry->d_name[0] != '.') {
                cJSON_AddItemToArray(checkpoints_array, cJSON_CreateString(entry->d_name));
            }
        }
        closedir(dir);
    }
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddItemToObject(response, "checkpoints", checkpoints_array);
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
    
    char msg[256];
    sprintf(msg, "✓ Listed checkpoints: %s", filename);
    log_event(ss->logger, msg);
}

// Structure for storage server thread arguments
typedef struct {
    int client_sock;
    StorageServer* ss;
    struct sockaddr_in client_addr;
} SSThreadArgs;

// Thread handler for client
void* storage_client_thread(void* arg) {
    SSThreadArgs* thread_args = (SSThreadArgs*)arg;
    int client_sock = thread_args->client_sock;
    StorageServer* ss = thread_args->ss;
    struct sockaddr_in client_addr = thread_args->client_addr;
    free(thread_args);
    
    handle_client(ss, client_sock, client_addr);
    close(client_sock);
    
    return NULL;
}

// Handle client connection
void handle_client(StorageServer* ss, int client_sock, struct sockaddr_in client_addr) {
    char client_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
    int client_port = ntohs(client_addr.sin_port);
    
    // Handle multiple requests on same connection
    while (1) {
        cJSON* request = recv_json(client_sock);
        if (!request) break;
        
        cJSON* action_json = cJSON_GetObjectItem(request, "action");
        if (!action_json) {
            cJSON_Delete(request);
            break;
        }
        
        const char* action = action_json->valuestring;
        cJSON* username_json = cJSON_GetObjectItem(request, "username");
        const char* username = username_json ? username_json->valuestring : "N/A";
        
        // Log request
        char* request_str = cJSON_PrintUnformatted(request);
        log_request(ss->logger, action, client_ip, client_port, username, request_str);
        free(request_str);
        
        cJSON* response = cJSON_CreateObject();
        
        // Route to appropriate handler
        if (strcmp(action, "CREATE_FILE") == 0) {
            handle_create_file(ss, request, response);
            send_json(client_sock, response);
        } else if (strcmp(action, "DELETE_FILE") == 0) {
            handle_delete_file(ss, request, response);
            send_json(client_sock, response);
        } else if (strcmp(action, "GET_CONTENT") == 0 || strcmp(action, "READ") == 0) {
            handle_read(ss, request, response);
            send_json(client_sock, response);
        } else if (strcmp(action, "LOCK_SENTENCE") == 0) {
            handle_lock_sentence(ss, request, response);
            send_json(client_sock, response);
        } else if (strcmp(action, "UNLOCK_SENTENCE") == 0) {
            handle_unlock_sentence(ss, request, response);
            send_json(client_sock, response);
        } else if (strcmp(action, "UPDATE_WORD") == 0) {
            handle_update_word(ss, request, response);
            send_json(client_sock, response);
        } else if (strcmp(action, "UNDO") == 0) {
            handle_undo(ss, request, response);
            send_json(client_sock, response);
        } else if (strcmp(action, "STREAM") == 0) {
            handle_stream(ss, request, client_sock);
            cJSON_Delete(response);
            cJSON_Delete(request);
            continue;  // Don't delete response again
        } else if (strcmp(action, "CHECKPOINT") == 0) {
            handle_checkpoint(ss, request, response);
            send_json(client_sock, response);
        } else if (strcmp(action, "VIEWCHECKPOINT") == 0) {
            handle_viewcheckpoint(ss, request, response);
            send_json(client_sock, response);
        } else if (strcmp(action, "REVERT") == 0) {
            handle_revert(ss, request, response);
            send_json(client_sock, response);
        } else if (strcmp(action, "LISTCHECKPOINTS") == 0) {
            handle_listcheckpoints(ss, request, response);
            send_json(client_sock, response);
        } else if (strcmp(action, "REPLICATE_FILE") == 0) {
            handle_replicate_file(ss, request, response);
            send_json(client_sock, response);
        } else {
            cJSON_AddStringToObject(response, "status", "error");
            cJSON_AddStringToObject(response, "reason", "unknown action");
            cJSON_AddNumberToObject(response, "error_code", INVALID_ACTION);
            send_json(client_sock, response);
        }
        
        cJSON_Delete(response);
        cJSON_Delete(request);
    }
}

// Heartbeat thread function
void* heartbeat_thread(void* arg) {
    StorageServer* ss = (StorageServer*)arg;
    
    while (1) {
        sleep(30); // Send heartbeat every 30 seconds
        
        int sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) {
            continue; // Skip this heartbeat if socket creation fails
        }
        
        struct sockaddr_in ns_addr;
        ns_addr.sin_family = AF_INET;
        ns_addr.sin_port = htons(ss->nameserver_port);
        inet_pton(AF_INET, ss->nameserver_host, &ns_addr.sin_addr);
        
        if (connect(sock, (struct sockaddr*)&ns_addr, sizeof(ns_addr)) == 0) {
            cJSON* request = cJSON_CreateObject();
            cJSON_AddStringToObject(request, "action", "HEARTBEAT");
            cJSON_AddStringToObject(request, "storage_id", ss->storage_id);
            
            send_json(sock, request);
            
            // Don't wait for response, just close
            cJSON_Delete(request);
        }
        
        close(sock);
    }
    
    return NULL;
}

// Handle REPLICATE_FILE - Receive replicated file content
void handle_replicate_file(StorageServer* ss, cJSON* request, cJSON* response) {
    cJSON* filename_json = cJSON_GetObjectItem(request, "filename");
    cJSON* content_json = cJSON_GetObjectItem(request, "content");
    
    if (!filename_json || !content_json) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "missing parameters");
        cJSON_AddNumberToObject(response, "error_code", MISSING_PARAMETER);
        return;
    }
    
    const char* filename = filename_json->valuestring;
    const char* content = content_json->valuestring;
    
    char filepath[512];
    get_file_path(filename, filepath, sizeof(filepath));
    
    // Write replicated content
    if (write_file_content(filepath, content) < 0) {
        cJSON_AddStringToObject(response, "status", "error");
        cJSON_AddStringToObject(response, "reason", "write failed");
        cJSON_AddNumberToObject(response, "error_code", INVALID_REQUEST);
        return;
    }
    
    char msg[256];
    sprintf(msg, "✓ File replicated: %s (%zu bytes)", filename, strlen(content));
    log_event(ss->logger, msg);
    
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "error_code", SUCCESS);
}

// Async replication thread argument
typedef struct {
    char* filename;
    char* host;
    int port;
    StorageServer* ss;
} ReplicationArgs;

// Async replication thread
void* async_replicate_thread(void* arg) {
    ReplicationArgs* args = (ReplicationArgs*)arg;
    
    // Connect to replica storage
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        free(args->filename);
        free(args->host);
        free(args);
        return NULL;
    }
    
    struct sockaddr_in replica_addr;
    replica_addr.sin_family = AF_INET;
    replica_addr.sin_port = htons(args->port);
    inet_pton(AF_INET, args->host, &replica_addr.sin_addr);
    
    if (connect(sock, (struct sockaddr*)&replica_addr, sizeof(replica_addr)) == 0) {
        // Read the file content
        char filepath[512];
        snprintf(filepath, sizeof(filepath), "%s/%s", DATA_DIR, args->filename);
        char* content = read_file_content(filepath);
        
        if (content) {
            // Send REPLICATE_FILE command
            cJSON* request = cJSON_CreateObject();
            cJSON_AddStringToObject(request, "action", "REPLICATE_FILE");
            cJSON_AddStringToObject(request, "filename", args->filename);
            cJSON_AddStringToObject(request, "content", content);
            
            send_json(sock, request);
            cJSON* response = recv_json(sock);
            
            if (response) {
                cJSON_Delete(response);
            }
            cJSON_Delete(request);
            free(content);
        }
    }
    
    close(sock);
    free(args->filename);
    free(args->host);
    free(args);
    return NULL;
}

// Trigger asynchronous replication
void trigger_async_replication(StorageServer* ss, const char* filename) {
    // Ask nameserver for replicas
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) return;
    
    struct sockaddr_in ns_addr;
    ns_addr.sin_family = AF_INET;
    ns_addr.sin_port = htons(ss->nameserver_port);
    inet_pton(AF_INET, ss->nameserver_host, &ns_addr.sin_addr);
    
    if (connect(sock, (struct sockaddr*)&ns_addr, sizeof(ns_addr)) < 0) {
        close(sock);
        return;
    }
    
    cJSON* request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "action", "GET_REPLICAS");
    cJSON_AddStringToObject(request, "filename", filename);
    
    send_json(sock, request);
    cJSON* response = recv_json(sock);
    cJSON_Delete(request);
    close(sock);
    
    if (!response) return;
    
    cJSON* replicas = cJSON_GetObjectItem(response, "replicas");
    if (replicas && cJSON_IsArray(replicas)) {
        int count = cJSON_GetArraySize(replicas);
        for (int i = 0; i < count; i++) {
            cJSON* replica = cJSON_GetArrayItem(replicas, i);
            cJSON* host_json = cJSON_GetObjectItem(replica, "host");
            cJSON* port_json = cJSON_GetObjectItem(replica, "port");
            cJSON* id_json = cJSON_GetObjectItem(replica, "id");
            
            // Skip if it's this server
            if (id_json && ss->storage_id && strcmp(id_json->valuestring, ss->storage_id) == 0) {
                continue;
            }
            
            if (host_json && port_json) {
                // Create replication thread
                ReplicationArgs* args = (ReplicationArgs*)malloc(sizeof(ReplicationArgs));
                args->filename = strdup(filename);
                args->host = strdup(host_json->valuestring);
                args->port = port_json->valueint;
                args->ss = ss;
                
                pthread_t thread;
                pthread_create(&thread, NULL, async_replicate_thread, args);
                pthread_detach(thread);
            }
        }
    }
    
    cJSON_Delete(response);
}

// Start storage server
void start_storageserver(StorageServer* ss) {
    ss->sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (ss->sockfd < 0) {
        perror("socket");
        exit(1);
    }
    
    int opt = 1;
    setsockopt(ss->sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(ss->port);
    
    if (bind(ss->sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        exit(1);
    }
    
    if (listen(ss->sockfd, 10) < 0) {
        perror("listen");
        exit(1);
    }
    
    printf("StorageServer listening on port %d\n", ss->port);
    
    // Start heartbeat thread
    pthread_t hb_thread;
    pthread_create(&hb_thread, NULL, heartbeat_thread, ss);
    pthread_detach(hb_thread);
    
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_sock = accept(ss->sockfd, (struct sockaddr*)&client_addr, &client_len);
        
        if (client_sock < 0) {
            perror("accept");
            continue;
        }
        
        // Create thread to handle client
        pthread_t thread;
        SSThreadArgs* thread_args = (SSThreadArgs*)malloc(sizeof(SSThreadArgs));
        thread_args->client_sock = client_sock;
        thread_args->ss = ss;
        thread_args->client_addr = client_addr;
        
        pthread_create(&thread, NULL, storage_client_thread, thread_args);
        pthread_detach(thread);
    }
}

// Destroy storage server
void destroy_storageserver(StorageServer* ss) {
    if (!ss) return;
    
    close(ss->sockfd);
    destroy_hashmap(ss->locks, (void(*)(void*))destroy_hashmap);
    destroy_hashmap(ss->undo_stack, free_undo_node);
    destroy_hashmap(ss->pending_edits, (void(*)(void*))destroy_hashmap);
    destroy_logger(ss->logger);
    free(ss->nameserver_host);
    pthread_mutex_destroy(&ss->lock);
    free(ss);
}

// Main function
int main(int argc, char* argv[]) {
    if (argc < 6) {
        fprintf(stderr, "Usage: %s <storage_id> <host> <port> <nameserver_host> <nameserver_port>\n", argv[0]);
        return 1;
    }
    
    char* storage_id = argv[1];
    char* host = argv[2];
    int port = atoi(argv[3]);
    char* ns_host = argv[4];
    int ns_port = atoi(argv[5]);
    
    StorageServer* ss = create_storageserver(host, port, ns_host, ns_port);
    
    // Set the storage ID before registration
    if (ss->storage_id) free(ss->storage_id);
    ss->storage_id = strdup(storage_id);
    
    if (register_with_nameserver(ss) < 0) {
        fprintf(stderr, "Failed to register with nameserver\n");
        destroy_storageserver(ss);
        return 1;
    }
    
    start_storageserver(ss);
    destroy_storageserver(ss);
    
    return 0;
}
