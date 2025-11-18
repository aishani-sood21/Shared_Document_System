#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>

#define BUFFER_SIZE 4096
#define MAX_SENTENCES 1000
#define MAX_WORDS 1000
#define MAX_FILENAME 256
#define MAX_USERNAME 64
#define MAX_LINE 4096

// Forward declaration for cJSON
typedef struct cJSON cJSON;

// String array structure
typedef struct {
    char** items;
    int count;
    int capacity;
} StringArray;

// Function prototypes
int send_json(int sockfd, cJSON* json);
cJSON* recv_json(int sockfd);
StringArray* split_sentences(const char* text);
StringArray* split_words(const char* text);
char* join_sentences(StringArray* sentences);
void free_string_array(StringArray* arr);
StringArray* create_string_array(int capacity);
void add_string(StringArray* arr, const char* str);
char* read_file_content(const char* path);
int write_file_content(const char* path, const char* content);

#endif // COMMON_H
