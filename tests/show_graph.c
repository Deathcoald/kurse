#include <stdio.h>
#include <math.h>    
#include <pthread.h>  
#include <stdlib.h>   
#include <string.h>   

int main() {
    double x = sqrt(2.0); 
    pthread_t t;          
    char *s = getenv("PATH"); 
    printf("Hello, world! x=%f, PATH=%s\n", x, s);
    return 0;
}
