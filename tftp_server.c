#include "tftp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>


void handle_client(int sockfd, struct sockaddr_in client_addr, socklen_t client_len, tftp_packet *packet);

int main() {
    int sockfd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    tftp_packet packet;


       sockfd= socket(AF_INET,SOCK_DGRAM,0);
                                        // Create UDP socket

    struct timeval tv;
    tv.tv_sec=5;
    tv.tv_usec=0;
    setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

                         // Set socket timeout option
                          //TODO Use setsockopt() to set timeout option
 server_addr.sin_family = AF_INET;
server_addr.sin_port = htons(PORT);
server_addr.sin_addr.s_addr = INADDR_ANY;

    bind(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr));

                        

    printf("TFTP Server listening on port %d...\n", PORT);

    // Main loop to handle incoming requests
    while (1) {
        int n = recvfrom(sockfd, &packet, BUFFER_SIZE, 0, (struct sockaddr *)&client_addr, &client_len);
        if (n < 0) {
            perror("Receive failed or timeout occurred");
            continue;
        }

         handle_client(sockfd, client_addr, client_len, &packet);
    }

    close(sockfd);
    return 0;
}

void handle_client(int sockfd, struct sockaddr_in client_addr, socklen_t client_len, tftp_packet *packet) 
{
   int opcode=ntohs(packet->opcode);
   char *filename=packet->body.data_packet.data;
    if(opcode==RRQ)
    {
        send_file(sockfd, client_addr, client_len, filename);
    }
    else if(opcode==WRQ)
    {
        receive_file(sockfd, client_addr, client_len, filename);
    }
    else
    {
        printf("Unknown request\n");
    }
}




 