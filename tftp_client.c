#include "tftp.h"
#include "tftp_client.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>



int main() {
    char command[256];
    tftp_client_t client;
    memset(&client, 0, sizeof(client));  // Initialize client structure

    // Main loop for command-line interface
    while (1) {
        printf("tftp> ");
        fgets(command, sizeof(command), stdin);

        // Remove newline character
        command[strcspn(command, "\n")] = 0;

        // Process the command
        process_command(&client, command);
    }

    return 0;
}

void process_command(tftp_client_t *client, char *command)
{
    char *cmd = strtok(command, " \n");   // first token
    char *arg1 = strtok(NULL, " \n");     // second token
    char *arg2 = strtok(NULL, " \n");     // third token

    if (cmd == NULL) return;
    if (strcmp(cmd, "connect") == 0) {
        if (arg1 == NULL || arg2 == NULL) {
            printf("Usage: connect <ip> <port>\n");
            return;
        }

        char *ip = arg1;
        int port = atoi(arg2);

        connect_to_server(client, ip, port);
        printf("Connected to %s:%d\n", ip, port);
    }
else if (strcmp(cmd, "get") == 0) {
        if (arg1 == NULL) {
            printf("Usage: get <filename>\n");
            return;
        }
        get_file(client, arg1);
    }
    else if (strcmp(cmd, "put") == 0) {
        if (arg1 == NULL) {
            printf("Usage: put <filename>\n");
            return;
        }
        put_file(client, arg1);
    }
    else if (strcmp(cmd, "quit") == 0) {
        disconnect(client);

        exit(0);
    }

    else {
        printf("Unknown command: %s\n", cmd);
    }
}


// This function is to initialize socket with given server IP, no packets sent to server in this function
void connect_to_server(tftp_client_t *client, char *ip, int port) {
        client->sockfd=socket(AF_INET,SOCK_DGRAM,0); // Create UDP socket
        if(client->sockfd < 0)
        {
            perror("Socket creation failed\n");
            exit(1);
        }

        struct timeval tv;
        tv.tv_sec=5;
        tv.tv_usec=0;
        setsockopt(client->sockfd,SOL_SOCKET,SO_RCVTIMEO, &tv, sizeof(tv));                         // Set socket timeout option
       client->server_addr.sin_family = AF_INET;
       client->server_addr.sin_port = htons(port);
      inet_pton(AF_INET, ip, &client->server_addr.sin_addr);// Set up server address

}

void put_file(tftp_client_t *client, char *filename) {
     FILE *fp=fopen(filename,"r");  // Send WRQ request and send file
     if(!fp)
     {
        perror("File open failed\n");
        return;
     }
     send_request(client->sockfd,client->server_addr,filename,WRQ);
     socklen_t len=sizeof(client->server_addr);
     char buffer[512];
     int block=0;
     int n=recvfrom(client->sockfd,buffer,sizeof(buffer),0,(struct sockaddr *)&client->server_addr, &len);
     if(n < 0)
     {
      printf("Time waiting for ACK 0\n");
      fclose(fp);
      return;
     }
    int opcode = ntohs(*(short *)buffer);
   block = ntohs(*(short *)(buffer + 2));
    if (opcode != ACK || block != 0) {
        printf("Did not receive ACK 0\n");
        fclose(fp);
        return;
    }
    int block_no=1;
    while(1)
    {
        char data[512];
        int bytesread=fread(data,1,512,fp);
        char sendbuf[512];
        *(short *)sendbuf = htons(DATA);
        *(short *)(sendbuf + 2) = htons(block_no);
        memcpy(sendbuf + 4, data, bytesread);
        sendto(client->sockfd, sendbuf, bytesread + 4, 0,
              (struct sockaddr *)&client->server_addr, sizeof(client->server_addr));
              n = recvfrom(client->sockfd, buffer, sizeof(buffer), 0,
                    (struct sockaddr *)&client->server_addr, &len);


    }
                                  
}
void get_file(tftp_client_t *client, char *filename)
{
    if (!client->sockfd) {
        printf("Not connected to server.\n");
        return;
    }

    // ---- Step 1: Send RRQ request ----
    send_request(client->sockfd, client->server_addr, filename, RRQ);

    FILE *fp = fopen(filename, "w");
    if (!fp) {
        printf("Cannot create file %s\n", filename);
        return;
    }

    char buffer[516];
    socklen_t len = sizeof(client->server_addr);
    int expected_block = 1;

    while (1)
    {
        // ---- Step 2: Receive DATA packet from server ----
        int n = recvfrom(client->sockfd, buffer, sizeof(buffer), 0,
                         (struct sockaddr *)&client->server_addr, &len);

        if (n < 0) {
            printf("Timeout while receiving DATA\n");
            fclose(fp);
            return;
        }

        short opcode = ntohs(*(short *)buffer);

        if (opcode == ERROR) {
            printf("Server sent ERROR. Stopping download.\n");
            fclose(fp);
            return;
        }

        if (opcode != DATA) {
            printf("Invalid packet from server.\n");
            fclose(fp);
            return;
        }

        short block_no = ntohs(*(short *)(buffer + 2));

        if (block_no == expected_block)
        {
            // ---- Step 3: Write data into file ----
            int data_size = n - 4;   // DATA packet = opcode(2) + block(2) + data
            fwrite(buffer + 4, 1, data_size, fp);

            // ---- Step 4: Send ACK for this block ----
            char ack_buf[4];
            *(short *)ack_buf = htons(ACK);
            *(short *)(ack_buf + 2) = htons(block_no);

            sendto(client->sockfd, ack_buf, 4, 0,
                   (struct sockaddr *)&client->server_addr, len);

            expected_block++;

            // ---- Step 5: Check if last block ----
            if (data_size < 512) {
                printf("File download completed successfully.\n");
                break;
            }
        }
        else
        {
            // resend ACK for last block
            char ack_buf[4];
            *(short *)ack_buf = htons(ACK);
            *(short *)(ack_buf + 2) = htons(block_no - 1);

            sendto(client->sockfd, ack_buf, 4, 0,
                   (struct sockaddr *)&client->server_addr, len);
        }
    }

    fclose(fp);
}

void disconnect(tftp_client_t *client) {
       if(client->sockfd > 0)
       {
        close(client->sockfd);
        client->sockfd=-1;
       }     
       client->connected=0;
       printf("Disconnected\n");                             // close fd
   
}
void send_request(int sockfd, struct sockaddr_in server_addr, char *filename, int opcode)
{
  char buffer[516];
    int index = 0;

    *(short *)(buffer + index) = htons(opcode);  
    index += 2;

    strcpy(buffer + index, filename);
    index += strlen(filename) + 1;

    strcpy(buffer + index, "octet");
    index += strlen("octet") + 1;

    sendto(sockfd, buffer, index, 0,
          (struct sockaddr *)&server_addr, sizeof(server_addr));

}

void receive_request(int sockfd, struct sockaddr_in client_addr, char *filename, int opcode)
{
    if (opcode != WRQ) {
        printf("Invalid opcode for WRQ\n");
        return;
    }

    printf("Receiving file: %s\n", filename);

    FILE *fp = fopen(filename, "wb");
    if (!fp) {
        perror("File open failed");
        return;
    }

    char buffer[516];
    socklen_t len = sizeof(client_addr);

    /* --------------------------------------------------------
       STEP 1: Send ACK block 0 (server must do this first)
       -------------------------------------------------------- */
    short ack_opcode = htons(ACK);
    short block0 = htons(0);

    memcpy(buffer, &ack_opcode, 2);
    memcpy(buffer + 2, &block0, 2);

    sendto(sockfd, buffer, 4, 0, (struct sockaddr *)&client_addr, len);
    printf("Sent ACK 0\n");

    int expected_block = 1;

    while (1)
    {
        /* --------------------------------------------------------
           STEP 2: Receive DATA block from client
           -------------------------------------------------------- */
        int n = recvfrom(sockfd, buffer, sizeof(buffer), 0,
                         (struct sockaddr *)&client_addr, &len);

        if (n < 0) {
            printf("Timeout while waiting for DATA %d\n", expected_block);
            continue;  // retry waiting
        }

        short opcode_recv = ntohs(*(short *)buffer);
        short block_recv = ntohs(*(short *)(buffer + 2));

        if (opcode_recv != DATA || block_recv != expected_block) {
            printf("Unexpected block or opcode. Expected %d but got %d\n",
                   expected_block, block_recv);
            continue;
        }

        int data_size = n - 4;
        fwrite(buffer + 4, 1, data_size, fp);

        printf("Received DATA block %d (%d bytes)\n", block_recv, data_size);

        /* --------------------------------------------------------
           STEP 3: Send ACK for received block
           -------------------------------------------------------- */
        memcpy(buffer, &ack_opcode, 2);
        short ack_block = htons(block_recv);
        memcpy(buffer + 2, &ack_block, 2);

        sendto(sockfd, buffer, 4, 0, (struct sockaddr *)&client_addr, len);
        printf("Sent ACK %d\n", block_recv);

        /* --------------------------------------------------------
           STEP 4: Check for last block (<512 bytes)
           -------------------------------------------------------- */
        if (data_size < 512) {
            printf("File transfer complete.\n");
            break;  // last block
        }

        expected_block++;
    }

    fclose(fp);
}