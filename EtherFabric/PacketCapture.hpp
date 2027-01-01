#ifndef PACKETCAPTURE_HPP
#define PACKETCAPTURE_HPP

#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <net/if.h>
#include <linux/ip.h>
#include <linux/tcp.h>
#include <linux/udp.h>
#include <sys/mman.h>
#include <string.h>
#include <sys/ioctl.h>
#include <arpa/inet.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <time.h>
#include <sys/time.h>
#include "EtherFabric.hpp"

#define LINE_LEN 16
#define INFO_HEX_SPACE 6
#define INFO_BEGIN_POS (LINE_LEN * 3 + INFO_HEX_SPACE)


class PacketCapture
{
public:
    PacketCapture()
    {
    }

    bool JoinMultiCast(const char* multiaddr, uint16_t local_port, const char* local_ip)
    {
        bool ret = true;
        if(!m_Receiver.JoinMultiCast(multiaddr, local_port, local_ip)) 
        {
            ret = false;
        }
        return ret;
    }

    bool Init(const char* interface, bool promiscuous = true)
    {
        bool ret = true;
        if(!m_Receiver.Init(interface, promiscuous)) 
        {
            ret = false;
        }
        return ret;
    }

    // 从缓冲区提取数据报文
    virtual void Run()
    {
        while(true) 
        {
            m_Receiver.Read([&](unsigned char* data, uint32_t len) {
                ParsePacket(data, 0, len);
                ShowPacket(data, len);
            });
        }
    }
protected:
    // 解析数据包
    int ParsePacket(unsigned char* pData, unsigned int offset, unsigned int len)
    {
        return ParseEth(pData, offset, len);
    }
    // 解析以太网层数据
    int ParseEth(unsigned char* pData, unsigned int offset, unsigned int len)
    {
        int ret = -1;
        ethhdr* p = (ethhdr*)(pData + offset);
        printf("src mac: %02x:%02x:%02x:%02x:%02x:%02x\n", p->h_source[0], p->h_source[1], p->h_source[2], p->h_source[3], p->h_source[4], p->h_source[5]);
        printf("des mac: %02x:%02x:%02x:%02x:%02x:%02x\n", p->h_dest[0], p->h_dest[1], p->h_dest[2], p->h_dest[3], p->h_dest[4], p->h_dest[5]);
        switch(htons(p->h_proto))
        {
            case 0x0806: // ARP
                break;
            case 0x8035: // RARP	
                break;
            case 0x0800: // IPv4
                offset = ETH_HLEN;
                ret = ParseIP(pData, offset, len);
                break;
            case 0x86DD: // IPv6	
                break;
            case 0x8100: // VLAN
                break;
        }
        return	ret;
    }
    // 解析IP层数据
    int ParseIP(unsigned char* pData, unsigned int offset, unsigned int len)
    {
        int ret = -1;
        struct in_addr s;
        iphdr* p = (iphdr*)(pData + offset);
        printf("tos         : %02x\n",p->tos);
        printf("total length: %d(0x%02x)\n",ntohs(p->tot_len),ntohs(p->tot_len));
        printf("id          : %d(0x%02x)\n",ntohs(p->id),ntohs(p->id));
        printf("segment flag: %d(0x%02x)\n",ntohs(p->frag_off),ntohs(p->frag_off));
        printf("ttl         : %02x\n",p->ttl);
        printf("protocol    : %02x\n",p->protocol);
        printf("check       : %d(0x%02x)\n",ntohs(p->check), ntohs(p->check));
        s.s_addr = p->saddr;
        printf("src ip      : %s\n",inet_ntoa(s));
        s.s_addr = p->daddr;
        printf("des ip      : %s\n",inet_ntoa(s));
        switch(p->protocol)
        {
            case 0x06:
                printf("protocol    : TCP\n");
                offset += p->ihl * 4;
                ret = ParseTCP(pData, offset, len);	
                break;	
            case 0x11:	
                printf("protocol    : UDP\n");
                offset += p->ihl * 4;
                ret = ParseUDP(pData, offset, len);	
                break;
            case 0x01:
                printf("protocol    : ICMP\n");		
                break;
        }	
        return ret;
    }
    // 解析传输层UDP数据
    int ParseUDP(unsigned char* pData, unsigned int offset, unsigned int len)
    {
        udphdr* p = (udphdr *)(pData + offset);
        printf("src port    : %d\n", ntohs(p->source));
        printf("des port    : %d\n", ntohs(p->dest));
        offset += sizeof(udphdr);
        return ParseApp(pData, offset, len);
    }
    // 解析传输层TCP数据
    int ParseTCP(unsigned char* pData, unsigned int offset, unsigned int len)
    {
        tcphdr* p = (tcphdr*)(pData + offset);
        printf("src port    : %d\n", ntohs(p->source));
        printf("des port    : %d\n", ntohs(p->dest));
        printf("seq         : %d\n", p->seq);
        printf("ack         : %d\n", p->ack_seq);
        offset += p->doff * 4;
        return ParseApp(pData, offset, len);
    }
    // 解析应用层数据
    int ParseApp(unsigned char* pData, unsigned int offset, unsigned int len)
    {
        ShowHex(pData+offset, len - offset);
	    return 0;
    }

    // 打印空格，直至信息开始的地方　
    void ShowSpace(int line_count)
    {
        int i = 0;
        if(line_count == LINE_LEN)
        {
            while (i < INFO_HEX_SPACE)
            {
                i++;
                printf( " " );
            }
        }
        else if(line_count < LINE_LEN)
        {
            while (i < (INFO_HEX_SPACE + (LINE_LEN-line_count) * 3)) 
            {
                i++;
                printf( " " );
            }
        }
    }

    // 将数据包用16进制打印
    int ShowPacket( unsigned char *pData, unsigned int len)
    {
        printf("full packet :\n");
        for(unsigned int i = 0; i < len; ++i )
        {
            if( i % LINE_LEN == 0 )
            {
                ShowSpace(LINE_LEN);
                for(unsigned int k = i-LINE_LEN; k < i && i != 0 ;k ++)
                {
                    if( pData[k] >= 0x20 && pData[k] <= 0x7F)
                    {
                        printf( "%c", pData[k]);
                    }
                    else
                    {
                        printf( "." );
                    }
                }
                printf( "\n" );
            }
            printf( "%02X ", pData[i]);
            if(i == len - 1)
            {
                ShowSpace(len % LINE_LEN);
                for(unsigned int k = LINE_LEN * (len/LINE_LEN); k < len ;k ++)
                {
                    if( pData[k] >= 0x20 && pData[k] <= 0x7F)
                    {
                        printf( "%c",pData[k]);
                    }
                    else
                    {
                        printf( "." );
                    }
                }
                printf( "\n" );
            }
        }

        printf("\n\n");

        return 0;
    }

    void ShowHex(unsigned char *pData, unsigned int len)
    {
        printf("appinfo     :\n");
        for(unsigned int i = 0; i < len; i++ )
        {
            if(i % 35 == 0 && i != 0)
                printf("\n");
            printf( "%02X", pData[i]);
        }
        printf("\n\n");
    }
protected:
    EtherFabric::PacketReceiver m_Receiver;
};

#endif // PACKETCAPTURE_HPP
