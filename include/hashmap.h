#ifndef HASHMAP_H
#define HASHMAP_H

#include <pthread.h>

#define HASHMAP_INITIAL_CAPACITY 128

typedef struct HashMapNode {
    char* key;
    void* value;
    struct HashMapNode* next;
} HashMapNode;

typedef struct {
    HashMapNode** buckets;
    int capacity;
    int size;
    pthread_mutex_t lock;
} HashMap;

// Function prototypes
HashMap* create_hashmap(int capacity);
void hashmap_put(HashMap* map, const char* key, void* value);
void* hashmap_get(HashMap* map, const char* key);
void hashmap_remove(HashMap* map, const char* key);
int hashmap_contains(HashMap* map, const char* key);
int hashmap_size(HashMap* map);
void destroy_hashmap(HashMap* map, void (*free_value)(void*));
char** hashmap_keys(HashMap* map, int* count);

#endif // HASHMAP_H
