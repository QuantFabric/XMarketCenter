#ifndef ETHERFABRIC_HPP
#define ETHERFABRIC_HPP

#include <etherfabric/vi.h>
#include <etherfabric/pd.h>
#include <etherfabric/memreg.h>
#include <etherfabric/capabilities.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <string>
#include <net/if.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <net/if.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <vector>

// onload-8.0.2.51

namespace EtherFabric
{

class PacketReceiver
{
public:
    bool JoinMultiCast(const char* multi_cast_addr, uint16_t multi_cast__port, const char* local_ip)
    {
        int m_Socket = socket(AF_INET, SOCK_DGRAM, 0);
        if(m_Socket < 0) 
        {
            perror("PacketReceiver::JoinMultiCast socket failed");
            return false;
        }
        int reuse = 1;
        if(setsockopt(m_Socket, SOL_SOCKET, SO_REUSEADDR, (char *)&reuse, sizeof(reuse)) < 0)
        {
            perror("PacketReceiver::JoinMultiCast setsockopt SO_REUSEADDR Error");
            close(m_Socket);
            return false;
        }

        struct sockaddr_in SockAddress;
        memset((char *)&SockAddress, 0, sizeof(SockAddress));
        SockAddress.sin_family = AF_INET;
        SockAddress.sin_port = htons(multi_cast__port);
        SockAddress.sin_addr.s_addr = INADDR_ANY;
        if(bind(m_Socket, (struct sockaddr *)&SockAddress, sizeof(SockAddress)) != 0)
        {
            perror("PacketReceiver::JoinMultiCast bind socket Error");
            close(m_Socket);
            return false;
        }

        struct ip_mreq MultiCastAddress;
        MultiCastAddress.imr_multiaddr.s_addr = inet_addr(multi_cast_addr);
        MultiCastAddress.imr_interface.s_addr = inet_addr(local_ip);
        if(setsockopt(m_Socket, IPPROTO_IP, IP_ADD_MEMBERSHIP, (char*)&MultiCastAddress, sizeof(MultiCastAddress)) < 0)
        {
            perror("PacketReceiver::JoinMultiCast setsockopt IP_ADD_MEMBERSHIP");
            close(m_Socket);
            return false;
        }
        m_Sockets.push_back(m_Socket);
        m_UDPHeaderLen = 14 + 20 + 8;
        return true;
    }
    bool Init(const char* interface, bool promiscuous = true) 
    {
        m_PacketSocket = socket(PF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
        // 设置网卡混杂模式
        struct ifreq ifr;
        memset(&ifr, 0, sizeof(ifr));
        memcpy(ifr.ifr_name, interface, sizeof(ifr.ifr_name));
        if(ioctl(m_PacketSocket, SIOCGIFFLAGS, &ifr) >= 0)
        {
            ifr.ifr_flags = promiscuous ? (ifr.ifr_flags | IFF_PROMISC) : (ifr.ifr_flags & ~IFF_PROMISC);
            if(ioctl(m_PacketSocket, SIOCSIFFLAGS, &ifr) < 0)
            {
                perror("PacketReceiver::Init ioctl SIOCSIFFLAGS | IFF_PROMISC");
                close(m_PacketSocket);
                return false;
            }
        }
        else
        {
            perror("PacketReceiver::Init ioctl SIOCGIFFLAGS");
            close(m_PacketSocket);
            return false;
        }
        // 绑定网卡
        if(ioctl(m_PacketSocket, SIOCGIFINDEX, &ifr) >= 0)
        {
            struct sockaddr_ll sl;
            memset(&sl, 0, sizeof(sl));
            sl.sll_family = PF_PACKET;
            sl.sll_protocol = htons(ETH_P_IP);
            sl.sll_ifindex = ifr.ifr_ifindex;
            if(bind(m_PacketSocket, (struct sockaddr *)&sl, sizeof(sl)) != 0)
            {
                perror("PacketReceiver::Init bind");
                close(m_PacketSocket);
                return false;
            }
        }
        else
        {
            perror("PacketReceiver::Init ioctl SIOCGIFINDEX");
            close(m_PacketSocket);
            return false;  
        }
        return true;
    }

    ~PacketReceiver() 
    { 
        close(m_PacketSocket);
        for(int i = 0; i < m_Sockets.size(); i++)
        {
            close(m_Sockets.at(i));
        }
    }

    template<typename Handler>
    bool Read(Handler handler)
    {
        bool ret = false;
        int len = read(m_PacketSocket, m_FrameBuffer, sizeof(m_FrameBuffer));
        if(len > 0)
        {
            uint8_t* data = (uint8_t*)m_FrameBuffer;
            handler(data, len);
            ret = true;
        }
        return ret;
    }

    template<typename Handler>
    bool ReadUDP(Handler handler)
    {
        bool ret = false;
        int len = read(m_PacketSocket, m_FrameBuffer, sizeof(m_FrameBuffer));
        if(len > 0)
        {
            uint8_t* data = (uint8_t*)(m_FrameBuffer + m_UDPHeaderLen);
            handler(data, len - m_UDPHeaderLen);
            ret = true;
        }
        return ret;
    }
protected:
    int m_PacketSocket;
    unsigned char m_FrameBuffer[1500];
    int m_UDPHeaderLen;
    std::vector<uint16_t> m_Sockets;
};

class EFVIReceiver
{
public:
    bool JoinMultiCast(const char* multi_cast_addr, uint16_t multi_cast_port, const char* local_ip)
    {
        int m_Socket = socket(AF_INET, SOCK_DGRAM, 0);
        if(m_Socket < 0) 
        {
            perror("EFVIReceiver::JoinMultiCast socket failed");
            return false;
        }
        int reuse = 1;
        if(setsockopt(m_Socket, SOL_SOCKET, SO_REUSEADDR, (char *)&reuse, sizeof(reuse)) < 0)
        {
            perror("EFVIReceiver::JoinMultiCast setsockopt SO_REUSEADDR Error");
            close(m_Socket);
            return false;
        }

        struct sockaddr_in SockAddress;
        memset((char *)&SockAddress, 0, sizeof(SockAddress));
        SockAddress.sin_family = AF_INET;
        SockAddress.sin_port = htons(multi_cast_port);
        SockAddress.sin_addr.s_addr = INADDR_ANY;
        if(bind(m_Socket, (struct sockaddr *)&SockAddress, sizeof(SockAddress)) != 0)
        {
            perror("EFVIReceiver::JoinMultiCast bind socket Error");
            close(m_Socket);
            return false;
        }

        struct ip_mreq MultiCastAddress;
        MultiCastAddress.imr_multiaddr.s_addr = inet_addr(multi_cast_addr);
        MultiCastAddress.imr_interface.s_addr = inet_addr(local_ip);
        if(setsockopt(m_Socket, IPPROTO_IP, IP_ADD_MEMBERSHIP, (char*)&MultiCastAddress, sizeof(MultiCastAddress)) < 0)
        {
            perror("EFVIReceiver::JoinMultiCast setsockopt IP_ADD_MEMBERSHIP");
            close(m_Socket);
            return false;
        }
        m_Sockets.push_back(m_Socket);
        m_MultiCastAddr.push_back(std::pair<std::string, uint16_t>(multi_cast_addr, multi_cast_port));
        return true;
    }

    bool Init(const char* interface, bool promiscuous = true) 
    {
        int rc = ef_driver_open(&m_DH);
        if(rc < 0) 
        {
            SaveError("ef_driver_open failed", rc);
            return false;
        }     
        rc = ef_pd_alloc_by_name(&m_PD, m_DH, interface, EF_PD_DEFAULT);
        if(rc < 0) 
        {
            SaveError("ef_pd_alloc_by_name failed", rc);
            return false;
        }
        int vi_flags = EF_VI_FLAGS_DEFAULT;
        rc = ef_vi_alloc_from_pd(&m_VI, m_DH, &m_PD, m_DH, -1, BUFFER_NUMBER + 1, 0, NULL, -1, (enum ef_vi_flags)vi_flags);
        if(rc < 0) 
        {
            SaveError("ef_vi_alloc_from_pd failed", rc);
            return false;
        }

        size_t alloc_size = BUFFER_NUMBER * PKT_BUF_SIZE;
        m_MMapped = true;
        m_PKT_Buf = (uint8_t*)mmap(NULL, alloc_size, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE | MAP_HUGETLB, -1, 0);
        if(MAP_FAILED == m_PKT_Buf) 
        {
            m_MMapped = false;
            rc = posix_memalign((void**)&m_PKT_Buf, 4096, alloc_size);
            if(0 != rc) 
            {
                SaveError("posix_memalign failed", -rc);
                return false;
            }
        }
        rc = ef_memreg_alloc(&m_Memreg, m_DH, &m_PD, m_DH, m_PKT_Buf, alloc_size);
        if(rc < 0) 
        {
            SaveError("ef_memreg_alloc failed", rc);
            return false;
        }

        for(int i = 0; i < BUFFER_NUMBER; i++) 
        {
            struct pkt_buf* pkt_buf = (struct pkt_buf*)(m_PKT_Buf + i * PKT_BUF_SIZE);
            pkt_buf->post_addr = ef_memreg_dma_addr(&m_Memreg, i * PKT_BUF_SIZE) + 64; // reserve a cache line for saving ef_addr...
            rc = ef_vi_receive_post(&m_VI, pkt_buf->post_addr, i);
            if(rc < 0) 
            {
                SaveError("ef_vi_receive_post failed", rc);
                return false;
            }
        }
        m_RXPrefixLen = ef_vi_receive_prefix_len(&m_VI);
        if(promiscuous)
        {
            ef_filter_spec fs;
            ef_filter_spec_init(&fs, EF_FILTER_FLAG_NONE);
            rc = ef_filter_spec_set_port_sniff(&fs, (int)promiscuous);
            if(rc < 0) 
            {
                SaveError("ef_filter_spec_set_port_sniff failed", rc);
                return false;
            }
            rc = ef_vi_filter_add(&m_VI, m_DH, &fs, NULL);
            if(rc < 0) 
            {
                SaveError("ef_vi_filter_add failed", rc);
                return false;
            }
        }
        else
        {
            m_UDPHeaderLen = 14 + 20 + 8;
            for(int i = 0; i < m_MultiCastAddr.size(); i++)
            {
                struct sockaddr_in sa_local;
                sa_local.sin_port = htons(m_MultiCastAddr.at(i).second);
                sa_local.sin_addr.s_addr = inet_addr(m_MultiCastAddr.at(i).first.c_str());
                ef_filter_spec filter_spec;
                ef_filter_spec_init(&filter_spec, EF_FILTER_FLAG_NONE);
                int rc = ef_filter_spec_set_ip4_local(&filter_spec, IPPROTO_UDP, sa_local.sin_addr.s_addr, sa_local.sin_port);
                if(rc < 0) 
                {
                    SaveError("EFVIReceiver::Init ef_filter_spec_set_ip4_local failed", rc);
                    return false;
                }
                rc = ef_vi_filter_add(&m_VI, m_DH, &filter_spec, NULL);
                if(rc < 0) 
                {
                    SaveError("EFVIReceiver::Init ef_vi_filter_add failed", rc);
                    return false;
                }
            }
        }
        return true;
    }

    template<typename Handler>
    bool Read(Handler handler)
    {
        ef_event evs;
        if(0 == ef_eventq_poll(&m_VI, &evs, 1)) 
            return false;

        int id = EF_EVENT_RX_RQ_ID(evs);
        struct pkt_buf* pkt_buf = (struct pkt_buf*)(m_PKT_Buf + id * PKT_BUF_SIZE);
        int type = EF_EVENT_TYPE(evs);
        bool ret = false;
        if(EF_EVENT_TYPE_RX == type) 
        {
            uint8_t* data = (uint8_t*)pkt_buf + 64 + m_RXPrefixLen;
            uint32_t len = EF_EVENT_RX_BYTES(evs) - m_RXPrefixLen;
            handler(data, len);
        }
        ef_vi_receive_post(&m_VI, pkt_buf->post_addr, id);
        return ret;
    }

    template<typename Handler>
    bool ReadUDP(Handler handler) 
    {
        ef_event evs;
        if(ef_eventq_poll(&m_VI, &evs, 1) == 0) 
            return false;

        int id = EF_EVENT_RX_RQ_ID(evs);
        struct pkt_buf* pkt_buf = (struct pkt_buf*)(m_PKT_Buf + id * PKT_BUF_SIZE);
        int type = EF_EVENT_TYPE(evs);
        bool ret = false;
        if(EF_EVENT_TYPE_RX == type) 
        {
            uint8_t* data = (uint8_t*)pkt_buf + m_UDPHeaderLen;
            uint16_t len = ntohs(*(uint16_t*)(data - 4)) - 8;
            handler(data, len);
            ret = true;
        }
        ef_vi_receive_post(&m_VI, pkt_buf->post_addr, id);
        return ret;
    }

    template<typename Handler>
    bool RecvUDPFrom(Handler handler) 
    {
        ef_event evs;
        if (0 == ef_eventq_poll(&m_VI, &evs, 1)) 
            return false;
        int id = EF_EVENT_RX_RQ_ID(evs);
        struct pkt_buf* pkt_buf = (struct pkt_buf*)(m_PKT_Buf + id * PKT_BUF_SIZE);
        uint8_t* data = (uint8_t*)pkt_buf + m_UDPHeaderLen;

        struct sockaddr_in src_addr;
        src_addr.sin_family = AF_INET;
        src_addr.sin_addr.s_addr = *(uint32_t*)(data - 16);
        src_addr.sin_port = *(uint16_t*)(data - 8);
        uint16_t len = ntohs(*(uint16_t*)(data - 4)) - 8;

        handler(data, len, src_addr);
        ef_vi_receive_post(&m_VI, pkt_buf->post_addr, id);
        return true;
    }

    ~EFVIReceiver() 
    { 
        Close();
    }

protected:
    void SaveError(const char* msg, int rc) 
    {
        snprintf(m_LastError, sizeof(m_LastError), "%s %s", msg, rc < 0 ? (const char*)strerror(-rc) : "Unkown Error");
        fprintf(stderr, "%s\n", m_LastError);
    }

    const char* GetLastError() 
    { 
        return m_LastError; 
    };

    bool IsClosed() 
    { 
        return m_DH < 0; 
    }

    void Close() 
    {
        if(m_DH >= 0) 
        {
            ef_driver_close(m_DH);
            m_DH = -1;
        }
        if(m_PKT_Buf) 
        {
            if(m_MMapped) 
            {
                munmap(m_PKT_Buf, BUFFER_NUMBER * PKT_BUF_SIZE);
            }
            else 
            {
                free(m_PKT_Buf);
            }
            m_PKT_Buf = NULL;
        }
        for(int i = 0; i < m_Sockets.size(); i++)
        {
            close(m_Sockets.at(i));
        }
    }
protected:
    static const int BUFFER_NUMBER = 512;
    static const int PKT_BUF_SIZE = 2048;
    struct pkt_buf
    {
        ef_addr post_addr;
    };

    struct ef_vi m_VI;
    uint8_t* m_PKT_Buf = NULL;
    ef_driver_handle m_DH = -1;
    struct ef_pd m_PD;
    struct ef_memreg m_Memreg;
    bool m_MMapped;
    char m_LastError[128] = "";
    int m_RXPrefixLen;
    int m_UDPHeaderLen;
    std::vector<uint16_t> m_Sockets;
    std::vector<std::pair<std::string, uint16_t>> m_MultiCastAddr;
};

class UDPSender
{
protected:
    struct ether_hdr
    {
        uint8_t ether_dhost[6];
        uint8_t ether_shost[6];
        uint16_t ether_type;
    } __attribute__((aligned(1)));

    struct ip4_hdr
    {
        uint8_t ip_ihl_version;
        uint8_t ip_tos;
        uint16_t ip_tot_len_be16;
        uint16_t ip_id_be16;
        uint16_t ip_frag_off_be16;
        uint8_t ip_ttl;
        uint8_t ip_protocol;
        uint16_t ip_check_be16;
        uint32_t ip_saddr_be32;
        uint32_t ip_daddr_be32;
        /* ...options... */
    }__attribute__((aligned(1)));

    struct udp_hdr
    {
        uint16_t udp_source_be16;
        uint16_t udp_dest_be16;
        uint16_t udp_len_be16;
        uint16_t udp_check_be16;
    }__attribute__((aligned(1)));

    struct pkt_buf
    {
        ef_addr post_addr;
        ether_hdr eth;
        ip4_hdr ip4;
        udp_hdr udp;
    }__attribute__((aligned(1)));

    inline int UpdateUDP(void* buf, uint32_t paylen) 
    {
        struct ether_hdr* eth = (struct ether_hdr*)buf;
        struct ip4_hdr* ip4 = (struct ip4_hdr*)(eth + 1);
        struct udp_hdr* udp = (struct udp_hdr*)(ip4 + 1);
        uint16_t iplen = htons(28 + paylen);
        ip4->ip_tot_len_be16 = iplen;
        uint32_t ipsum = m_IPSum + iplen;
        ipsum += (ipsum >> 16u);
        ip4->ip_check_be16 = ~ipsum & 0xffff;
        udp->udp_len_be16 = htons(8 + paylen);
        return 42 + paylen;
    }

    void IP4HdrInit(struct ip4_hdr* ip, int opts_len, int tot_len, int id_be16, int protocol, unsigned saddr_be32, unsigned daddr_be32) 
    {
        #define IP4_IHL_VERSION(ihl) ((4u << 4u) | ((ihl) >> 2u))
        ip->ip_ihl_version = IP4_IHL_VERSION(sizeof(*ip) + opts_len);
        ip->ip_tos = 0;
        ip->ip_tot_len_be16 = htons(tot_len);
        ip->ip_id_be16 = id_be16;
        ip->ip_frag_off_be16 = 0x0040;
        ip->ip_ttl = 64;
        ip->ip_protocol = protocol;
        ip->ip_saddr_be32 = saddr_be32;
        ip->ip_daddr_be32 = daddr_be32;
        ip->ip_check_be16 = 0;
    }

    void UDPHdrInit(struct udp_hdr* udp, unsigned sport_be16, unsigned dport_be16, int payload_len) 
    {
        udp->udp_source_be16 = sport_be16;
        udp->udp_dest_be16 = dport_be16;
        udp->udp_len_be16 = htons(sizeof(*udp) + payload_len);
        udp->udp_check_be16 = 0;
    }
public:
    bool Init(const char* interface, const char* local_ip, uint16_t local_port, const char* dest_ip, uint16_t dest_port) 
    {
        struct sockaddr_in local_addr;
        local_addr.sin_port = htons(local_port);
        inet_pton(AF_INET, local_ip, &(local_addr.sin_addr));

        struct sockaddr_in dest_addr;
        dest_addr.sin_port = htons(local_port);
        inet_pton(AF_INET, local_ip, &(dest_addr.sin_addr));

        uint8_t local_mac[6] = {0};
        uint8_t dest_mac[6] = {0};
        if((0xff & dest_addr.sin_addr.s_addr) < 224) 
        { // unicast
            char dest_mac_addr[64];
            if(!GetMacFromARP(interface, local_ip, dest_mac_addr)) 
            {
                char gw[64];
                if(!GetGW(local_ip, gw) || !GetMacFromARP(interface, gw, dest_mac_addr)) 
                {
                    SaveError("Can't find dest ip from arp cache, please ping dest ip first", 0);
                    return false;
                }
            }
            if(17 != strlen(dest_mac_addr)) 
            {
                SaveError("invalid dest_mac_addr", 0);
                return false;
            }
            for(int i = 0; i < 6; ++i) 
            {
                dest_mac[i] = HEXToInt(dest_mac_addr[3 * i]) * 16 + HEXToInt(dest_mac_addr[3 * i + 1]);
            }
        }
        else 
        { // multicast
            dest_mac[0] = 0x1;
            dest_mac[1] = 0;
            dest_mac[2] = 0x5e;
            dest_mac[3] = 0x7f & (dest_addr.sin_addr.s_addr >> 8);
            dest_mac[4] = 0xff & (dest_addr.sin_addr.s_addr >> 16);
            dest_mac[5] = 0xff & (dest_addr.sin_addr.s_addr >> 24);
        }

        int rc = ef_driver_open(&m_DH);
        if(rc < 0) 
        {
            SaveError("ef_driver_open failed", rc);
            return false;
        }
        rc = ef_pd_alloc_by_name(&m_PD, m_DH, interface, EF_PD_DEFAULT);
        if(rc < 0) 
        {
            SaveError("ef_pd_alloc_by_name failed", rc);
            return false;
        }

        int vi_flags = EF_VI_FLAGS_DEFAULT;
        int ifindex = if_nametoindex(interface);
        unsigned long capability_val = 0;
        if(ef_vi_capabilities_get(m_DH, ifindex, EF_VI_CAP_CTPIO, &capability_val) == 0 && capability_val) 
        {
            m_CTPIO = true;
            vi_flags |= EF_VI_TX_CTPIO;
        }

        rc = ef_vi_alloc_from_pd(&m_VI, m_DH, &m_PD, m_DH, -1, 0, BUFFER_NUMBER + 1, NULL, -1, (enum ef_vi_flags)vi_flags);
        if(rc < 0) 
        {
            SaveError("ef_vi_alloc_from_pd failed", rc);
            return false;
        }
        ef_vi_get_mac(&m_VI, m_DH, local_mac);
        size_t alloc_size = BUFFER_NUMBER * PKT_BUF_SIZE;
        m_MMapped = true;
        m_PKT_Buf = (uint8_t*)mmap(NULL, alloc_size, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE | MAP_HUGETLB, -1, 0);
        if(MAP_FAILED == m_PKT_Buf) 
        {
            m_MMapped = false;
            rc = posix_memalign((void**)&m_PKT_Buf, 4096, alloc_size);
            if (rc != 0) 
            {
                SaveError("posix_memalign failed", -rc);
                return false;
            }
        }
        rc = ef_memreg_alloc(&m_Memreg, m_DH, &m_PD, m_DH, m_PKT_Buf, alloc_size);
        if(rc < 0) 
        {
            SaveError("ef_memreg_alloc failed", rc);
            return false;
        }

        for(int i = 0; i < BUFFER_NUMBER; i++) 
        {
            struct pkt_buf* pkt = (struct pkt_buf*)(m_PKT_Buf + i * PKT_BUF_SIZE);
            pkt->post_addr = ef_memreg_dma_addr(&m_Memreg, i * PKT_BUF_SIZE) + sizeof(ef_addr);
            InitUDP(&(pkt->eth), local_addr, local_mac, dest_addr, dest_mac);
        }

        uint16_t* ip4 = (uint16_t*)&((struct pkt_buf*)m_PKT_Buf)->ip4;
        m_IPSum = 0;
        for(int i = 0; i < 10; i++) 
        {
            m_IPSum += ip4[i];
        }
        m_IPSum = (m_IPSum >> 16u) + (m_IPSum & 0xffff);
        m_IPSum += (m_IPSum >> 16u);

        return true;
    }

    ~UDPSender() 
    { 
        Close(); 
    }

    const char* GetLastError() 
    { 
        return m_LastError; 
    };

    bool IsClosed() 
    { 
        return m_DH < 0; 
    }

    void Close() 
    {
        if(m_DH >= 0) 
        {
            ef_driver_close(m_DH);
            m_DH = -1;
        }
        if(m_PKT_Buf) 
        {
            if(m_MMapped) 
            {
                munmap(m_PKT_Buf, BUFFER_NUMBER * PKT_BUF_SIZE);
            }
            else 
            {
                free(m_PKT_Buf);
            }
            m_PKT_Buf = NULL;
        }
    }

    bool Write(const void* data, uint32_t size) 
    {
        struct pkt_buf* pkt = (struct pkt_buf*)(m_PKT_Buf + m_BufferIndex * PKT_BUF_SIZE);
        struct ether_hdr* eth = &pkt->eth;
        struct ip4_hdr* ip4 = (struct ip4_hdr*)(eth + 1);
        struct udp_hdr* udp = (struct udp_hdr*)(ip4 + 1);
        uint16_t iplen = htons(28 + size);
        ip4->ip_tot_len_be16 = iplen;
        udp->udp_len_be16 = htons(8 + size);
        memcpy(pkt + 1, data, size);
        uint32_t frame_len = 42 + size;
        int rc;
        if(m_CTPIO) 
        {
            uint32_t ipsum = m_IPSum + iplen;
            ipsum += (ipsum >> 16u);
            ip4->ip_check_be16 = ~ipsum & 0xffff;
            ef_vi_transmit_ctpio(&m_VI, &pkt->eth, frame_len, 40);
            rc = ef_vi_transmit_ctpio_fallback(&m_VI, pkt->post_addr, frame_len, m_BufferIndex);
        }
        else 
        {
            rc = ef_vi_transmit(&m_VI, pkt->post_addr, frame_len, m_BufferIndex);
        }
        m_BufferIndex = (m_BufferIndex + 1) % BUFFER_NUMBER;

        ef_event evs[BUFFER_NUMBER];
        ef_request_id ids[BUFFER_NUMBER];
        int events = ef_eventq_poll(&m_VI, evs, BUFFER_NUMBER);
        for(int i = 0; i < events; ++i) 
        {
            if(EF_EVENT_TYPE_TX == EF_EVENT_TYPE(evs[i])) 
            {
                ef_vi_transmit_unbundle(&m_VI, &evs[i], ids);
            }
        }
        return rc == 0;
    }

private:
    bool GetMacFromARP(const char* interface, const char* local_ip, char* dest_mac) 
    {
        FILE* arp_file = fopen("/proc/net/arp", "r");
        if(!arp_file) 
        {
            SaveError("Can't open /proc/net/arp", -errno);
            return false;
        }
        char header[1024];
        if(!fgets(header, sizeof(header), arp_file)) 
        {
            SaveError("Invalid file /proc/net/arp", 0);
            fclose(arp_file);
            return false;
        }
        char ip[64], hw[64], device[64];
        while(3 == fscanf(arp_file, "%63s %*s %*s %63s %*s %63s", ip, hw, device)) 
        {
            if(!strcmp(ip, local_ip) && !strcmp(interface, device)) 
            {
                strcpy(dest_mac, hw);
                fclose(arp_file);
                return true;
            }
        }
        fclose(arp_file);
        return false;
    }

    bool GetGW(const char* ip, char* gw) 
    {
        char buf[1024];
        sprintf(buf, "/usr/sbin/ip route get %s", ip);
        FILE* pipe = popen(buf, "r");
        if(!pipe) 
            return false;
        while(fgets(buf, sizeof(buf), pipe)) 
        {
            if(sscanf(buf, "%*s via %s", gw) == 1) 
            {
                fclose(pipe);
                return true;
            }
        }
        fclose(pipe);
        return false;
    }

    void SaveError(const char* msg, int rc) 
    {
        snprintf(m_LastError, sizeof(m_LastError), "%s %s", msg, rc < 0 ? (const char*)strerror(-rc) : "");
        fprintf(stderr, "%s\n", m_LastError);
    }

    uint8_t HEXToInt(char c) 
    {
        if (c >= '0' && c <= '9')
            return c - '0';
        else if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        else if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        else
            return 0;
    }

    void InitUDP(void* buf, struct sockaddr_in& local_addr, uint8_t* local_mac, struct sockaddr_in& dest_addr, uint8_t* dest_mac) 
    {
        struct ether_hdr* eth = (struct ether_hdr*)buf;
        struct ip4_hdr* ip4 = (struct ip4_hdr*)(eth + 1);
        struct udp_hdr* udp = (struct udp_hdr*)(ip4 + 1);

        eth->ether_type = htons(0x0800);
        memcpy(eth->ether_shost, local_mac, 6);
        memcpy(eth->ether_dhost, dest_mac, 6);

        IP4HdrInit(ip4, 0, 0, 0, IPPROTO_UDP, local_addr.sin_addr.s_addr, dest_addr.sin_addr.s_addr);
        UDPHdrInit(udp, local_addr.sin_port, dest_addr.sin_port, 0);
    }
protected:
    static const int BUFFER_NUMBER = 512;
    static const int PKT_BUF_SIZE = 2048;
    struct ef_vi m_VI;
    ef_driver_handle m_DH = -1;
    struct ef_pd m_PD;
    struct ef_memreg m_Memreg;
    uint8_t* m_PKT_Buf = NULL;
    bool m_CTPIO = false;
    uint32_t m_IPSum;
    uint32_t m_BufferIndex = 0;
    bool m_MMapped;
    char m_LastError[128] = "";
};

}

#endif // ETHERFABRIC_HPP