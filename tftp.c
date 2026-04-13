/* Common file for server & client */
#include "tftp.h"
void send_file(int sockfd, struct sockaddr_in client_addr, socklen_t client_len, char *filename) 
{
   FILE *fp=fopen(filename,"r");
   if(!fp)
   {
     perror("file open error\n");
     return ;
   }   
   int block=1;
   tftp_packet packet;
   int data;
   while(1)
   {
      memset(&packet,0,sizeof(packet));
      packet.opcode=htons(DATA);
      packet.opcode=htons(block);
      int bytes_read=fread(packet.body.data_packet.data,1,512,fp);
      sendto(sockfd, &packet, 4 + bytes_read, 0,
        (struct sockaddr *)&client_addr, client_len);

        tftp_packet ack_pkt;
       int  n = recvfrom(sockfd, &ack_pkt, sizeof(ack_pkt), 0,
                     (struct sockaddr *)&client_addr, &client_len);
            if (n < 0) {
            perror("Timeout or Receive error");
            continue;  // retry send
        }

        if (ntohs(ack_pkt.body.ack_packet.block_number) != block) {
            printf("Incorrect ACK, retrying\n");
            continue;
        }

        if (bytes_read < 512) break;  // last packet

        block++;
    }

    fclose(fp);
   }        

void receive_file(int sockfd, struct sockaddr_in client_addr, socklen_t client_len, char *filename) 
{
    FILE *fp = fopen(filename, "wb");
    if (!fp) return;

    tftp_packet packet, ack;
    int expected_block = 1;
    int n;

    // ACK for WRQ
    ack.opcode = htons(ACK);
    ack.body.ack_packet.block_number  = htons(0);
    sendto(sockfd, &ack, 4, 0, (struct sockaddr *)&client_addr, client_len);

    while (1) {
        n = recvfrom(sockfd, &packet, BUFFER_SIZE, 0, NULL, NULL);
        int block = ntohs(packet.body.data_packet.block_number);

        fwrite(packet.body.data_packet.data, 1, n - 4, fp);

        // Send ACK
        ack.body.ack_packet.block_number = htons(block);
        sendto(sockfd, &ack, 4, 0, (struct sockaddr *)&client_addr, client_len);

        if (n < 516) break;  // last packet
    }

    fclose(fp);                           // Implement file receiving logic here
}