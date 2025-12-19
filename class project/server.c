#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <time.h>

// ===========================================================
// NORMAL ERROR FUNCTIONS (for Parity, CRC, Checksum, 2D)
// ===========================================================

// 1. BIT FLIP
void bit_flip(char *data) {
    int len = strlen(data);
    if (len == 0) return;

    int pos = rand() % len;
    int bit = 1 << (rand() % 8);
    data[pos] ^= bit;
}

// 2. CHARACTER SUBSTITUTION
void char_substitution(char *data) {
    int len = strlen(data);
    if (len == 0) return;

    int pos = rand() % len;
    data[pos] = 'A' + rand() % 26;
}

// 3. CHARACTER DELETION
void char_deletion(char *data) {
    int len = strlen(data);
    if (len <= 1) return;

    int pos = rand() % len;
    for (int i = pos; i < len; i++)
        data[i] = data[i + 1];
}

// 4. RANDOM INSERTION
void char_insertion(char *data) {
    int len = strlen(data);
    if (len >= 1020) return;

    int pos = rand() % len;
    char r = 'a' + rand() % 26;

    for (int i = len; i >= pos; i--)
        data[i + 1] = data[i];

    data[pos] = r;
}

// 5. SWAP CHARACTERS
void char_swap(char *data) {
    int len = strlen(data);
    if (len < 2) return;

    int pos = rand() % (len - 1);

    char t = data[pos];
    data[pos] = data[pos + 1];
    data[pos + 1] = t;
}

// 6. MULTIPLE BIT FLIPS
void multi_bit_flip(char *data) {
    int flips = 1 + rand() % 5;
    for (int i = 0; i < flips; i++)
        bit_flip(data);
}

// 7. BURST ERROR
void burst_error(char *data) {
    int len = strlen(data);
    if (len < 4) return;

    int burst = 3 + rand() % 5;
    int start = rand() % (len - burst);

    for (int i = start; i < start + burst; i++)
        data[i] = 'X';
}

// Apply a random non-Hamming-safe error
void apply_random_error(char *data) {
    int m = 1 + rand() % 7;
    printf("Applying Error Method %d\n", m);

    switch (m) {
        case 1: bit_flip(data); break;
        case 2: char_substitution(data); break;
        case 3: char_deletion(data); break;
        case 4: char_insertion(data); break;
        case 5: char_swap(data); break;
        case 6: multi_bit_flip(data); break;
        case 7: burst_error(data); break;
    }
}

// ===========================================================
// HAMMING-SAFE ERROR (ONLY ONE BIT FLIP IN CONTROL FIELD)
// ===========================================================

void apply_hamming_error(char *bits) {
    int len = strlen(bits);
    if (len == 0) return;

    int pos = rand() % len;
    bits[pos] = (bits[pos] == '0') ? '1' : '0';

    printf("Hamming-safe error applied at control bit index %d\n", pos);
}

// ===========================================================
// MAIN SERVER
// ===========================================================

int main() {
    srand(time(NULL));

    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    struct sockaddr_in serverAddr, clientAddr;

    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(8080);
    serverAddr.sin_addr.s_addr = inet_addr("127.0.0.1");

    bind(serverSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr));
    listen(serverSocket, 2);

    printf("SERVER RUNNING... Waiting for Client 1...\n");

    socklen_t clientSize = sizeof(clientAddr);
    int client1 = accept(serverSocket, (struct sockaddr*)&clientAddr, &clientSize);

    char buffer[4096];
    memset(buffer, 0, sizeof(buffer));
    recv(client1, buffer, sizeof(buffer), 0);

    printf("\nReceived Packet From Client 1:\n%s\n", buffer);

    char data[15000], method[32], control[20000];
    sscanf(buffer, "%[^|]|%[^|]|%s", data, method, control);

    printf("\nOriginal Data : %s\nMethod        : %s\nControl Bits  : %s\n",
           data, method, control);

    // ===========================================================
    // Hamming ONLY → safe bit-flip on CONTROL bits
    // Other methods → corrupt ASCII data normally
    // ===========================================================
    if (strcmp(method, "HAMMING") == 0) {
        printf("\n[Hamming Mode] Applying single-bit error ONLY to control bits.\n");
        apply_hamming_error(control);
    }
    else {
        apply_random_error(data);
    }

    printf("\nCorrupted Data      : %s\n", data);
    printf("Corrupted Control   : %s\n", control);

    // ===========================================================
    // Rebuild packet
    // ===========================================================
    char finalPacket[30000];
   int n = snprintf(finalPacket, sizeof(finalPacket),
                 "%s/%s/%s", data, method, control);

if (n >= sizeof(finalPacket)) {
    fprintf(stderr, "Warning: finalPacket truncated\n");
}


    // Send to Client 2
    int client2 = socket(AF_INET, SOCK_STREAM, 0);

    struct sockaddr_in client2Addr;
    client2Addr.sin_family = AF_INET;
    client2Addr.sin_port = htons(9090);
    client2Addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    printf("Connecting to Client 2...\n");

    while (connect(client2, (struct sockaddr*)&client2Addr, sizeof(client2Addr)) < 0) {
        sleep(1);
    }

    send(client2, finalPacket, strlen(finalPacket), 0);

    printf("\nPacket Sent to Client 2:\n%s\n", finalPacket);

    close(client1);
    close(client2);
    close(serverSocket);

    return 0;
}
