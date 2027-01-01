#include <stdio.h>
#include <stdlib.h>
#include "EtherFabric.hpp"

using namespace std;

int main(int argc, char** argv)
{
	EtherFabric::UDPSender Sender;
    if(argc < 6)
    {
		printf("%s interface\n", argv[0]);
        printf("%s interface local_ip local_port dest_ip dest_port\n", argv[0]);
		return -1;
	}
    bool ret = Sender.Init(argv[1], argv[2], atoi(argv[3]), argv[4], atoi(argv[5]));
    if(ret)
    {
        printf("interface:%s local_ip:%s local_port:%u dest_ip:%s dest_port:%u\n",
                argv[1], argv[2], atoi(argv[3]), argv[4], atoi(argv[5]));
        char data[64] = "Hello UDPSender";
        Sender.Write(data, sizeof(data));
    }
	return 0;
}
//  cat /proc/net/arp
// g++ -std=c++14 UDPSenderTest.cpp -o UDPSender -lciul1 -I.
// sudo ./UDPSender enp101s0f0 172.229.10.45 16666 172.229.10.108 52000
// sudo onload_tcpdump -i enp101s0f0 -vvnn host 172.229.10.108 and udp > 20230506.txt

