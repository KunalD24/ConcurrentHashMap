#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>

#define TABLE_SIZE 16

typedef struct Node {
    char *key;
    int value;
    struct Node *next;
} Node;

typedef struct {
    Node *head;
    pthread_rwlock_t lock;
} Bucket;

typedef struct {
    Bucket buckets[TABLE_SIZE];
} HashMap;

unsigned int hash(const char *key) {
    unsigned int h = 0;
    while (*key) {
        h = h * 31 + (unsigned char)(*key++);
    }
    return h % TABLE_SIZE;
}

void hashmap_init(HashMap *map) {
    for (int i = 0; i < TABLE_SIZE; i++) {
        map->buckets[i].head = NULL;
        pthread_rwlock_init(&map->buckets[i].lock, NULL);
    }
}

void hashmap_insert(HashMap *map, const char *key, int value) {
    unsigned int index = hash(key);
    Bucket *bucket = &map->buckets[index];
    pthread_rwlock_wrlock(&bucket->lock);
    Node *node = bucket->head;
    while (node) {
        if (strcmp(node->key, key) == 0) {
            node->value = value;
            pthread_rwlock_unlock(&bucket->lock);
            return;
        }
        node = node->next;
    }
    Node *new_node = malloc(sizeof(Node));
    new_node->key = strdup(key);
    new_node->value = value;
    new_node->next = bucket->head;
    bucket->head = new_node;
    pthread_rwlock_unlock(&bucket->lock);
}

int hashmap_lookup(HashMap *map, const char *key, int *out_value) {
    unsigned int index = hash(key);
    Bucket *bucket = &map->buckets[index];
    pthread_rwlock_rdlock(&bucket->lock);
    Node *node = bucket->head;
    while (node) {
        if (strcmp(node->key, key) == 0) {
            *out_value = node->value;
            pthread_rwlock_unlock(&bucket->lock);
            return 1;
        }
        node = node->next;
    }
    pthread_rwlock_unlock(&bucket->lock);
    return 0;
}

int hashmap_remove(HashMap *map, const char *key) {
    unsigned int index = hash(key);
    Bucket *bucket = &map->buckets[index];
    pthread_rwlock_wrlock(&bucket->lock);
    Node *prev = NULL, *node = bucket->head;
    while (node) {
        if (strcmp(node->key, key) == 0) {
            if (prev) prev->next = node->next;
            else bucket->head = node->next;
            free(node->key);
            free(node);
            pthread_rwlock_unlock(&bucket->lock);
            return 1;
        }
        prev = node;
        node = node->next;
    }
    pthread_rwlock_unlock(&bucket->lock);
    return 0;
}

void hashmap_destroy(HashMap *map) {
    for (int i = 0; i < TABLE_SIZE; i++) {
        Bucket *bucket = &map->buckets[i];
        pthread_rwlock_wrlock(&bucket->lock);
        Node *node = bucket->head;
        while (node) {
            Node *tmp = node;
            node = node->next;
            free(tmp->key);
            free(tmp);
        }
        pthread_rwlock_unlock(&bucket->lock);
        pthread_rwlock_destroy(&bucket->lock);
    }
}

typedef struct {
    HashMap *map;
    int id;
} ThreadArg;

void *writer(void *arg) {
    ThreadArg *t = arg;
    char key[32];
    for (int i = 0; i < 10; i++) {
        sprintf(key, "key_%d_%d", t->id, i);
        hashmap_insert(t->map, key, i);
        printf("[Writer %d] Inserted %s = %d\n", t->id, key, i);
        usleep(10000);
    }
    return NULL;
}

void *reader(void *arg) {
    ThreadArg *t = arg;
    char key[32];
    for (int i = 0; i < 15; i++) {
        sprintf(key, "key_%d_%d", rand()%2+1, rand()%10);
        int val;
        if (hashmap_lookup(t->map, key, &val)) {
            printf("[Reader %d] Found %s = %d\n", t->id, key, val);
        } else {
            printf("[Reader %d] %s not found\n", t->id, key);
        }
        usleep(15000);
    }
    return NULL;
}

int main() {
    srand(time(NULL));
    HashMap map;
    hashmap_init(&map);
    pthread_t th[4];
    ThreadArg args[4];
    args[0] = (ThreadArg){.map=&map,.id=1};
    args[1] = (ThreadArg){.map=&map,.id=2};
    pthread_create(&th[0], NULL, writer, &args[0]);
    pthread_create(&th[1], NULL, writer, &args[1]);
    args[2] = (ThreadArg){.map=&map,.id=3};
    args[3] = (ThreadArg){.map=&map,.id=4};
    pthread_create(&th[2], NULL, reader, &args[2]);
    pthread_create(&th[3], NULL, reader, &args[3]);
    for (int i = 0; i < 4; i++){
        pthread_join(th[i], NULL);
    } 
    hashmap_destroy(&map);
    return 0;
}