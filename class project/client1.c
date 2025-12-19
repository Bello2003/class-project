#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <unistd.h>

// =====================================================
// 1. SIMPLE PARITY (EVEN)
// =====================================================
int parity_even(char *data) {
    int ones = 0;
    for (int i = 0; i < strlen(data); i++) {
        unsigned char c = data[i];
        while (c) {
            ones += (c & 1);
            c >>= 1;
        }
    }
    return ones % 2;
}

// =====================================================
// 2. 2D PARITY
// =====================================================
void generate_2d_parity(char *data, char *output) {
    int len = strlen(data);

    char padded[64] = {0};
    memcpy(padded, data, len);

    int rowParity[8] = {0};
    int colParity[8] = {0};

    for (int r = 0; r < 8; r++) {
        unsigned char c = padded[r];
        for (int b = 0; b < 8; b++) {
            int bit = (c >> (7 - b)) & 1;
            rowParity[r] ^= bit;
            colParity[b] ^= bit;
        }
    }

    char rows[16] = {0};
    char cols[16] = {0};

    for (int i = 0; i < 8; i++) rows[i] = rowParity[i] + '0';
    for (int i = 0; i < 8; i++) cols[i] = colParity[i] + '0';

    sprintf(output, "%s-%s", rows, cols);
}

// =====================================================
// 3. CRC16
// =====================================================
unsigned short crc16(const char *data) {
    unsigned short crc = 0xFFFF;

    while (*data) {
        crc ^= (unsigned char)*data++;
        for (int i = 0; i < 8; i++) {
            if (crc & 1)
                crc = (crc >> 1) ^ 0xA001;
            else
                crc >>= 1;
        }
    }
    return crc;
}

// =====================================================
// 4. HAMMING(7,4) ENCODING  (CORRECTED VERSION)
// =====================================================

// Encode 4-bit block → 7 bits
void hamming74_encode_block(int d1, int d2, int d3, int d4, char *out) {
    int p1 = d1 ^ d2 ^ d4;
    int p2 = d1 ^ d3 ^ d4;
    int p3 = d2 ^ d3 ^ d4;

    // Order: p1 p2 d1 p3 d2 d3 d4
    out[0] = p1 + '0';
    out[1] = p2 + '0';
    out[2] = d1 + '0';
    out[3] = p3 + '0';
    out[4] = d2 + '0';
    out[5] = d3 + '0';
    out[6] = d4 + '0';
    out[7] = '\0';
}

// Encode whole string → Hamming bitstream
void hamming_encode_string(char *data, char *out) {
    out[0] = '\0'; // clear output buffer

    char block[8];

    for (int i = 0; i < strlen(data); i++) {

        unsigned char c = data[i];

        // split into 2 nibbles
        int high = (c >> 4) & 0xF;
        int low  = c & 0xF;

        // encode high nibble
        hamming74_encode_block(
            (high >> 3) & 1,
            (high >> 2) & 1,
            (high >> 1) & 1,
            (high >> 0) & 1,
            block);
        strcat(out, block);

        // encode low nibble
        hamming74_encode_block(
            (low >> 3) & 1,
            (low >> 2) & 1,
            (low >> 1) & 1,
            (low >> 0) & 1,
            block);
        strcat(out, block);
    }
}

// =====================================================
// 5. INTERNET CHECKSUM
// =====================================================
unsigned short internet_checksum(char *data) {
    unsigned long sum = 0;
    int len = strlen(data);

    for (int i = 0; i < len; i += 2) {
        unsigned short word = data[i] << 8;
        if (i + 1 < len)
            word |= data[i + 1];

        sum += word;
        if (sum & 0x10000)
            sum = (sum & 0xFFFF) + 1;
    }

    return (~sum) & 0xFFFF;
}

// =====================================================
// MAIN CLIENT PROGRAM
// =====================================================
int main() {

    char data[15000];
    printf("Enter text: ");
    fgets(data, 1024, stdin);
    data[strcspn(data, "\n")] = 0;

    printf("\nSelect Method:\n");
    printf("1) Parity Bit\n");
    printf("2) 2D Parity\n");
    printf("3) CRC16\n");
    printf("4) Hamming Code\n");
    printf("5) Internet Checksum\n");
    printf("Choice: ");

    int choice;
    scanf("%d", &choice);

    char method[32], control[20000] = {0};

    switch (choice) {
        case 1:
            strcpy(method, "PARITY");
            sprintf(control, "%d", parity_even(data));
            break;

        case 2:
            strcpy(method, "2DPARITY");
            generate_2d_parity(data, control);
            break;

        case 3:
            strcpy(method, "CRC16");
            sprintf(control, "%04X", crc16(data));
            break;

        case 4:
            strcpy(method, "HAMMING");
            hamming_encode_string(data, control);
            break;

        case 5:
            strcpy(method, "CHECKSUM");
            sprintf(control, "%04X", internet_checksum(data));
            break;

        default:
            printf("Invalid choice.\n");
            return 0;
    }

    // Build final packet
    char packet[30000];
    int n = snprintf(packet, sizeof(packet),
                 "%s|%s|%s", data, method, control);

if (n >= sizeof(packet)) {
    fprintf(stderr, "Warning: packet truncated (%d bytes needed)\n", n + 1);
}



    // SEND TO SERVER
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in server;

    server.sin_family = AF_INET;
    server.sin_port = htons(8080);
    server.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(sock, (struct sockaddr *)&server, sizeof(server)) < 0) {
        perror("Connection failed");
        return 1;
    }

    send(sock, packet, strlen(packet), 0);

    printf("\nPacket Sent:\n%s\n", packet);

    close(sock);
    return 0;
}
