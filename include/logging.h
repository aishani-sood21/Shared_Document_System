#ifndef LOGGING_H
#define LOGGING_H

#include <stdio.h>
#include <time.h>
#include <pthread.h>

// Error codes
typedef enum {
    SUCCESS = 0,
    AUTH_FAILED = 100,
    INVALID_USERNAME = 101,
    PERMISSION_DENIED = 102,
    ACCESS_DENIED = 103,
    FILE_EXISTS = 200,
    FILE_NOT_FOUND = 201,
    FILE_CREATION_FAILED = 202,
    FILE_DELETION_FAILED = 203,
    INVALID_FILENAME = 204,
    FILE_READ_ERROR = 205,
    FILE_WRITE_ERROR = 206,
    SENTENCE_LOCKED = 301,
    LOCK_ACQUISITION_FAILED = 302,
    LOCK_RELEASE_FAILED = 303,
    INVALID_LOCK_OWNER = 304,
    SERVER_ERROR = 400,
    STORAGE_SERVER_UNAVAILABLE = 401,
    NAME_SERVER_UNAVAILABLE = 402,
    NETWORK_ERROR = 403,
    TIMEOUT = 404,
    INVALID_REQUEST = 500,
    INVALID_ACTION = 501,
    MISSING_PARAMETER = 502,
    INVALID_PARAMETER = 503,
    INVALID_OPERATION = 504,
    INVALID_SENTENCE_INDEX = 505,
    INVALID_WORD_INDEX = 506
} ErrorCode;

// Logger structure
typedef struct {
    char* component;
    char* log_file;
    FILE* fp;
    pthread_mutex_t lock;
} DocsLogger;

// Function prototypes
DocsLogger* create_logger(const char* component, const char* log_file);
void log_request(DocsLogger* logger, const char* operation, const char* client_ip, 
                 int client_port, const char* username, const char* details);
void log_response(DocsLogger* logger, const char* operation, const char* status, 
                  int error_code, const char* client_ip);
void log_event(DocsLogger* logger, const char* message);
void log_error(DocsLogger* logger, const char* operation, int error_code, const char* message);
void destroy_logger(DocsLogger* logger);
const char* get_error_message(ErrorCode code);

#endif // LOGGING_H
