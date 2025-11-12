#include "../include/logging.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Error messages
static const char* ERROR_MESSAGES[] = {
    [SUCCESS] = "Success",
    [AUTH_FAILED] = "Authentication failed",
    [INVALID_USERNAME] = "Invalid username",
    [PERMISSION_DENIED] = "Permission denied",
    [ACCESS_DENIED] = "Access denied",
    [FILE_EXISTS] = "File already exists",
    [FILE_NOT_FOUND] = "File not found",
    [FILE_CREATION_FAILED] = "File creation failed",
    [FILE_DELETION_FAILED] = "File deletion failed",
    [INVALID_FILENAME] = "Invalid filename",
    [FILE_READ_ERROR] = "File read error",
    [FILE_WRITE_ERROR] = "File write error",
    [SENTENCE_LOCKED] = "Sentence is locked",
    [LOCK_ACQUISITION_FAILED] = "Lock acquisition failed",
    [LOCK_RELEASE_FAILED] = "Lock release failed",
    [INVALID_LOCK_OWNER] = "Invalid lock owner",
    [SERVER_ERROR] = "Internal server error",
    [STORAGE_SERVER_UNAVAILABLE] = "Storage server unavailable",
    [NAME_SERVER_UNAVAILABLE] = "Name server unavailable",
    [NETWORK_ERROR] = "Network error",
    [TIMEOUT] = "Operation timed out",
    [INVALID_REQUEST] = "Invalid request",
    [INVALID_ACTION] = "Invalid action",
    [MISSING_PARAMETER] = "Missing parameter",
    [INVALID_PARAMETER] = "Invalid parameter",
    [INVALID_SENTENCE_INDEX] = "Invalid sentence index",
    [INVALID_WORD_INDEX] = "Invalid word index"
};

// Get current timestamp
static void get_timestamp(char* buffer, size_t size) {
    time_t now = time(NULL);
    struct tm* tm_info = localtime(&now);
    strftime(buffer, size, "%Y-%m-%d %H:%M:%S", tm_info);
}

// Create logger
DocsLogger* create_logger(const char* component, const char* log_file) {
    DocsLogger* logger = (DocsLogger*)malloc(sizeof(DocsLogger));
    logger->component = strdup(component);
    logger->log_file = strdup(log_file);
    logger->fp = fopen(log_file, "a");
    pthread_mutex_init(&logger->lock, NULL);
    
    // Log startup banner
    char timestamp[64];
    get_timestamp(timestamp, sizeof(timestamp));
    pthread_mutex_lock(&logger->lock);
    fprintf(logger->fp, "%s | %s | INFO | ====================================\n", 
            timestamp, component);
    fprintf(logger->fp, "%s | %s | INFO | %s starting...\n", 
            timestamp, component, component);
    fflush(logger->fp);
    pthread_mutex_unlock(&logger->lock);
    
    return logger;
}

// Log request
void log_request(DocsLogger* logger, const char* operation, const char* client_ip, 
                 int client_port, const char* username, const char* details) {
    char timestamp[64];
    get_timestamp(timestamp, sizeof(timestamp));
    
    pthread_mutex_lock(&logger->lock);
    fprintf(logger->fp, "%s | %s | INFO | REQUEST | %s | from %s:%d | user=%s | %s\n",
            timestamp, logger->component, operation, client_ip, client_port, 
            username ? username : "unknown", details ? details : "");
    fflush(logger->fp);
    pthread_mutex_unlock(&logger->lock);
}

// Log response
void log_response(DocsLogger* logger, const char* operation, const char* status, 
                  int error_code, const char* client_ip) {
    char timestamp[64];
    get_timestamp(timestamp, sizeof(timestamp));
    
    pthread_mutex_lock(&logger->lock);
    fprintf(logger->fp, "%s | %s | INFO | RESPONSE | %s | status=%s | code=%d | to %s\n",
            timestamp, logger->component, operation, status, error_code, client_ip);
    fflush(logger->fp);
    pthread_mutex_unlock(&logger->lock);
}

// Log event
void log_event(DocsLogger* logger, const char* message) {
    char timestamp[64];
    get_timestamp(timestamp, sizeof(timestamp));
    
    pthread_mutex_lock(&logger->lock);
    fprintf(logger->fp, "%s | %s | INFO | %s\n",
            timestamp, logger->component, message);
    fflush(logger->fp);
    pthread_mutex_unlock(&logger->lock);
}

// Log error
void log_error(DocsLogger* logger, const char* operation, int error_code, const char* message) {
    char timestamp[64];
    get_timestamp(timestamp, sizeof(timestamp));
    
    pthread_mutex_lock(&logger->lock);
    fprintf(logger->fp, "%s | %s | ERROR | %s | code=%d | %s\n",
            timestamp, logger->component, operation, error_code, message);
    fflush(logger->fp);
    pthread_mutex_unlock(&logger->lock);
}

// Destroy logger
void destroy_logger(DocsLogger* logger) {
    if (!logger) return;
    
    pthread_mutex_lock(&logger->lock);
    if (logger->fp) fclose(logger->fp);
    pthread_mutex_unlock(&logger->lock);
    
    pthread_mutex_destroy(&logger->lock);
    free(logger->component);
    free(logger->log_file);
    free(logger);
}

// Get error message
const char* get_error_message(ErrorCode code) {
    if (code >= 0 && code < sizeof(ERROR_MESSAGES) / sizeof(ERROR_MESSAGES[0])) {
        return ERROR_MESSAGES[code];
    }
    return "Unknown error";
}
