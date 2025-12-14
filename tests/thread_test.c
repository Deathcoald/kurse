#include <pthread.h>
#include <stdio.h>

void* worker(void* x) { return NULL; }

int main() {
    pthread_t t;
    pthread_create(&t, NULL, worker, NULL);
    pthread_join(t, NULL);
    printf("threads OK\n");
}
