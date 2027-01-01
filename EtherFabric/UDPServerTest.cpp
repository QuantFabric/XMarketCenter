#include<stdio.h>
#include<stdlib.h>
#include<sys/types.h>
#include<sys/socket.h>
#include<string.h>
#include<arpa/inet.h>
#include<netinet/in.h>
#include<unistd.h>

 int main(int argc,char* argv[])
 { 
    if(argc != 3)
    { 
        printf("usage: %s [local_ip] [local_port]\n", argv[0]);
        return 1;
    }
    //创建套接字
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if(sock < 0)
    {
        perror("socket");
        exit(1);
    }
    //将套接字与ip地址和端口号进行绑定
    struct sockaddr_in local;
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = inet_addr(argv[1]);
    local.sin_port = htons(atoi(argv[2]));
    if(bind(sock, (struct sockaddr*)&local, sizeof(local)) < 0)
    {
        perror("bind");
        exit(2);
    }

    char buffer[256];
    struct sockaddr_in client;
    socklen_t len = sizeof(client);  
    while(true)
    { 
        //读取数据
        int r = recvfrom(sock, buffer, sizeof(buffer) - 1, 0, (struct sockaddr*)&client, &len);
        if(r < 0)
        { 
            perror("recvfrom");
            exit(3);
        }
        else
        { 
            buffer[r] = 0;                       
            printf("[receive a new message from %s:%d]:%s\n", inet_ntoa(client.sin_addr), ntohs(client.sin_port), buffer);  
        }
    }
    return 0;
 }

// g++ -O3 -g -std=c++14 UDPServerTest.cpp -o UDPServer