#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <unistd.h>

// ======================= PARITY =======================
int parity_even(char *data) {
    int ones = 0;
    for (int i = 0; i < strlen(data); i++) {
        unsigned char c = data[i];
        while (c) { ones += c & 1; c >>= 1; }
    }
    return ones % 2;
}

// ====================== 2D PARITY =======================
void calc_2d_parity(char *data, char *out) {
    int len = strlen(data);
    char padded[64]={0};
    memcpy(padded, data, len);

    int rowParity[8]={0}, colParity[8]={0};

    for (int r=0; r<8; r++) {
        unsigned char c = padded[r];
        for (int b=0; b<8; b++) {
            int bit = (c >> (7-b)) & 1;
            rowParity[r] ^= bit;
            colParity[b] ^= bit;
        }
    }
    char rows[16]={0}, cols[16]={0};
    for (int i=0;i<8;i++) rows[i]=rowParity[i]+'0';
    for (int i=0;i<8;i++) cols[i]=colParity[i]+'0';
    sprintf(out, "%s-%s", rows, cols);
}

// ======================= CRC16 =======================
unsigned short crc16(char *data) {
    unsigned short crc = 0xFFFF;
    while (*data) {
        crc ^= (unsigned char)*data++;
        for (int i=0;i<8;i++)
            crc = (crc & 1) ? (crc>>1)^0xA001 : crc>>1;
    }
    return crc;
}

// ============ INTERNET CHECKSUM =================
unsigned short internet_checksum(char *data) {
    unsigned long sum = 0;
    int len=strlen(data);

    for (int i=0;i<len;i+=2) {
        unsigned short w = data[i]<<8;
        if (i+1<len) w |= data[i+1];
        sum += w;
        if (sum>>16) sum = (sum&0xFFFF)+1;
    }
    return ~sum & 0xFFFF;
}

// ======================= HAMMING CORRECTION =======================
int hamming_correct(char codeword[8]) {
    int b[8];
    for (int i=1;i<=7;i++)
        b[i] = codeword[i-1] - '0';

    int c1 = b[1] ^ b[3] ^ b[5] ^ b[7];
    int c2 = b[2] ^ b[3] ^ b[6] ^ b[7];
    int c3 = b[4] ^ b[5] ^ b[6] ^ b[7];

    int syndrome = c1 + (c2<<1) + (c3<<2);
    if (syndrome != 0)
        b[syndrome] ^= 1;

    int d1 = b[3], d2 = b[5], d3 = b[6], d4 = b[7];
    return (d1<<3)|(d2<<2)|(d3<<1)|d4;
}

// Decode bitstream to ASCII
void decode_hamming(char *encoded, char *decoded) {
    int len = strlen(encoded);
    int out = 0;

    for (int i = 0; i<len; i += 14) {
        char b1[8], b2[8];
        strncpy(b1, encoded+i, 7); b1[7]='\0';
        strncpy(b2, encoded+i+7, 7); b2[7]='\0';

        int hi = hamming_correct(b1);
        int lo = hamming_correct(b2);

        decoded[out++] = (hi<<4)|lo;
    }
    decoded[out] = '\0';
}

// Re-encode ASCII to Hamming bits (for comparison)
void hamming_reencode(char *data, char *out) {
    out[0] = '\0';
    char temp[8];

    for (int i=0; i<strlen(data); i++) {
        unsigned char c = data[i];
        int hi = (c>>4)&0xF;
        int lo = c & 0xF;

        // encode high nibble
        int h1 = (hi>>3)&1, h2=(hi>>2)&1, h3=(hi>>1)&1, h4=hi&1;
        int p1 = h1^h2^h4;
        int p2 = h1^h3^h4;
        int p3 = h2^h3^h4;
        sprintf(temp,"%d%d%d%d%d%d%d",p1,p2,h1,p3,h2,h3,h4);
        strcat(out, temp);

        // encode low nibble
        int l1=(lo>>3)&1, l2=(lo>>2)&1, l3=(lo>>1)&1, l4=lo&1;
        p1 = l1^l2^l4;
        p2 = l1^l3^l4;
        p3 = l2^l3^l4;
        sprintf(temp,"%d%d%d%d%d%d%d",p1,p2,l1,p3,l2,l3,l4);
        strcat(out, temp);
    }
}

// ======================= MAIN =======================
int main() {

    int sock = socket(AF_INET, SOCK_STREAM, 0);

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(9090);
    addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    bind(sock, (struct sockaddr*)&addr, sizeof(addr));
    listen(sock, 1);

    printf("CLIENT 2 RUNNING... waiting for server...\n");

    int server = accept(sock, NULL, NULL);

    char buffer[4096];
    recv(server, buffer, sizeof(buffer), 0);

    char data[2048], method[64], incoming[4096];
    sscanf(buffer, "%[^|]|%[^|]|%s", data, method, incoming);

    printf("\nReceived Data     : %s", data);
    printf("\nMethod            : %s", method);
    printf("\nSent Check Bits   : %s", incoming);

    char calc[4096] = {0};

    if (strcmp(method,"HAMMING")==0) {
        hamming_reencode(data, calc);
    }
    else if (strcmp(method,"PARITY")==0) {
        sprintf(calc,"%d", parity_even(data));
    }
    else if (strcmp(method,"2DPARITY")==0) {
        calc_2d_parity(data, calc);
    }
    else if (strcmp(method,"CRC16")==0) {
        sprintf(calc,"%04X", crc16(data));
    }
    else if (strcmp(method,"CHECKSUM")==0) {
        sprintf(calc,"%04X", internet_checksum(data));
    }

    printf("\nComputed Check Bits : %s", calc);

    if (strcmp(calc, incoming)==0)
        printf("\nStatus           : DATA CORRECT\n");
    else
        printf("\nStatus           : DATA CORRUPTED\n");

    close(server);
    close(sock);
    return 0;
}
