#include <stdio.h>
#include <zlib.h>
#include <openssl/sha.h>
#include <curl/curl.h>

int main() {
    const char *msg = "hello";

    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256((const unsigned char*)msg, 5, hash);

    printf("hash[0]=%02x\n", hash[0]);
    return 0;
}
