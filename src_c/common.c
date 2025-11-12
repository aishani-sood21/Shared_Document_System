#include "../include/common.h"
#include "../include/cJSON.h"
#include <errno.h>

// Create string array
StringArray* create_string_array(int capacity) {
    StringArray* arr = (StringArray*)malloc(sizeof(StringArray));
    arr->items = (char**)malloc(sizeof(char*) * capacity);
    arr->count = 0;
    arr->capacity = capacity;
    return arr;
}

// Add string to array
void add_string(StringArray* arr, const char* str) {
    if (arr->count >= arr->capacity) {
        arr->capacity *= 2;
        arr->items = (char**)realloc(arr->items, sizeof(char*) * arr->capacity);
    }
    arr->items[arr->count] = strdup(str);
    arr->count++;
}

// Free string array
void free_string_array(StringArray* arr) {
    if (!arr) return;
    for (int i = 0; i < arr->count; i++) {
        free(arr->items[i]);
    }
    free(arr->items);
    free(arr);
}

// Send JSON over socket
int send_json(int sockfd, cJSON* json) {
    char* json_str = cJSON_PrintUnformatted(json);
    if (!json_str) return -1;
    
    int len = strlen(json_str);
    char* buffer = (char*)malloc(len + 2);
    sprintf(buffer, "%s\n", json_str);
    
    int sent = send(sockfd, buffer, strlen(buffer), 0);
    
    free(json_str);
    free(buffer);
    
    return (sent > 0) ? 0 : -1;
}

// Receive JSON from socket
cJSON* recv_json(int sockfd) {
    char buffer[BUFFER_SIZE];
    int total = 0;
    
    while (total < BUFFER_SIZE - 1) {
        int received = recv(sockfd, buffer + total, 1, 0);
        if (received <= 0) {
            if (total == 0) return NULL;
            break;
        }
        if (buffer[total] == '\n') {
            break;
        }
        total++;
    }
    
    buffer[total] = '\0';
    
    if (total == 0) return NULL;
    
    cJSON* json = cJSON_Parse(buffer);
    return json;
}

// Split text into sentences
StringArray* split_sentences(const char* text) {
    if (!text) return create_string_array(10);
    
    StringArray* sentences = create_string_array(10);
    char current[MAX_LINE] = {0};
    int idx = 0;
    
    for (int i = 0; text[i] != '\0'; i++) {
        current[idx++] = text[i];
        
        if (text[i] == '.' || text[i] == '!' || text[i] == '?') {
            current[idx] = '\0';
            add_string(sentences, current);
            idx = 0;
            memset(current, 0, sizeof(current));
        }
    }
    
    // Handle remaining text without delimiter
    if (idx > 0) {
        current[idx] = '\0';
        // Only add if not just whitespace
        int has_content = 0;
        for (int i = 0; i < idx; i++) {
            if (current[i] != ' ' && current[i] != '\t' && current[i] != '\n') {
                has_content = 1;
                break;
            }
        }
        if (has_content) {
            add_string(sentences, current);
        }
    }
    
    return sentences;
}

// Join sentences back into text
char* join_sentences(StringArray* sentences) {
    if (!sentences || sentences->count == 0) {
        return strdup("");
    }
    
    int total_len = 0;
    for (int i = 0; i < sentences->count; i++) {
        total_len += strlen(sentences->items[i]);
    }
    
    char* result = (char*)malloc(total_len + 1);
    result[0] = '\0';
    
    for (int i = 0; i < sentences->count; i++) {
        strcat(result, sentences->items[i]);
    }
    
    return result;
}

// Read file content
char* read_file_content(const char* path) {
    FILE* fp = fopen(path, "r");
    if (!fp) return NULL;
    
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    
    char* content = (char*)malloc(size + 1);
    if (!content) {
        fclose(fp);
        return NULL;
    }
    
    size_t read_size = fread(content, 1, size, fp);
    content[read_size] = '\0';
    
    fclose(fp);
    return content;
}

// Write file content
int write_file_content(const char* path, const char* content) {
    FILE* fp = fopen(path, "w");
    if (!fp) return -1;
    
    size_t len = strlen(content);
    size_t written = fwrite(content, 1, len, fp);
    
    fclose(fp);
    return (written == len) ? 0 : -1;
}
