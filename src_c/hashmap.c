#include "../include/hashmap.h"
#include <stdlib.h>
#include <string.h>

// Hash function
static unsigned int hash(const char* key, int capacity) {
    unsigned int hash = 5381;
    int c;
    while ((c = *key++)) {
        hash = ((hash << 5) + hash) + c;
    }
    return hash % capacity;
}

// Create hashmap
HashMap* create_hashmap(int capacity) {
    HashMap* map = (HashMap*)malloc(sizeof(HashMap));
    map->capacity = capacity > 0 ? capacity : HASHMAP_INITIAL_CAPACITY;
    map->size = 0;
    map->buckets = (HashMapNode**)calloc(map->capacity, sizeof(HashMapNode*));
    pthread_mutex_init(&map->lock, NULL);
    return map;
}

// Put key-value pair
void hashmap_put(HashMap* map, const char* key, void* value) {
    pthread_mutex_lock(&map->lock);
    
    unsigned int idx = hash(key, map->capacity);
    HashMapNode* node = map->buckets[idx];
    
    // Check if key exists
    while (node != NULL) {
        if (strcmp(node->key, key) == 0) {
            node->value = value;
            pthread_mutex_unlock(&map->lock);
            return;
        }
        node = node->next;
    }
    
    // Create new node
    HashMapNode* new_node = (HashMapNode*)malloc(sizeof(HashMapNode));
    new_node->key = strdup(key);
    new_node->value = value;
    new_node->next = map->buckets[idx];
    map->buckets[idx] = new_node;
    map->size++;
    
    pthread_mutex_unlock(&map->lock);
}

// Get value by key
void* hashmap_get(HashMap* map, const char* key) {
    pthread_mutex_lock(&map->lock);
    
    unsigned int idx = hash(key, map->capacity);
    HashMapNode* node = map->buckets[idx];
    
    while (node != NULL) {
        if (strcmp(node->key, key) == 0) {
            void* value = node->value;
            pthread_mutex_unlock(&map->lock);
            return value;
        }
        node = node->next;
    }
    
    pthread_mutex_unlock(&map->lock);
    return NULL;
}

// Remove key
void hashmap_remove(HashMap* map, const char* key) {
    pthread_mutex_lock(&map->lock);
    
    unsigned int idx = hash(key, map->capacity);
    HashMapNode* node = map->buckets[idx];
    HashMapNode* prev = NULL;
    
    while (node != NULL) {
        if (strcmp(node->key, key) == 0) {
            if (prev == NULL) {
                map->buckets[idx] = node->next;
            } else {
                prev->next = node->next;
            }
            free(node->key);
            free(node);
            map->size--;
            pthread_mutex_unlock(&map->lock);
            return;
        }
        prev = node;
        node = node->next;
    }
    
    pthread_mutex_unlock(&map->lock);
}

// Check if key exists
int hashmap_contains(HashMap* map, const char* key) {
    return hashmap_get(map, key) != NULL;
}

// Get size
int hashmap_size(HashMap* map) {
    pthread_mutex_lock(&map->lock);
    int size = map->size;
    pthread_mutex_unlock(&map->lock);
    return size;
}

// Get all keys
char** hashmap_keys(HashMap* map, int* count) {
    pthread_mutex_lock(&map->lock);
    
    char** keys = (char**)malloc(sizeof(char*) * map->size);
    int idx = 0;
    
    for (int i = 0; i < map->capacity; i++) {
        HashMapNode* node = map->buckets[i];
        while (node != NULL) {
            keys[idx++] = strdup(node->key);
            node = node->next;
        }
    }
    
    *count = idx;
    pthread_mutex_unlock(&map->lock);
    return keys;
}

// Destroy hashmap
void destroy_hashmap(HashMap* map, void (*free_value)(void*)) {
    if (!map) return;
    
    pthread_mutex_lock(&map->lock);
    
    for (int i = 0; i < map->capacity; i++) {
        HashMapNode* node = map->buckets[i];
        while (node != NULL) {
            HashMapNode* next = node->next;
            free(node->key);
            if (free_value && node->value) {
                free_value(node->value);
            }
            free(node);
            node = next;
        }
    }
    
    free(map->buckets);
    pthread_mutex_unlock(&map->lock);
    pthread_mutex_destroy(&map->lock);
    free(map);
}
