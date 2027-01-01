#ifndef RAWMARKETGATEWAY_HPP
#define RAWMARKETGATEWAY_HPP

#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <string>
#include <net/if.h>
#include <string>

#include "MarketGateWay.hpp"
#include "TimeUtil.hpp"
#include "EtherFabric.hpp"

class RawMarketGateWay : public MarketGateWay
{
public:
    void JoinMultiCast(const char* multi_cast_addr, uint16_t multi_cast_port, const char* local_ip)
    {
        bool ret = m_Receiver.JoinMultiCast(multi_cast_addr, multi_cast_port, local_ip);
        if(!ret)
        {
            FMTLOG(fmtlog::ERR, "RawMarketGateWay::JoinMultiCast MultiCastIP:{} MultiCastPort:{} LocalIP:{}", 
                    multi_cast_addr, multi_cast_port, local_ip);
            sleep(1);
            exit(-1);
        }
    }
    void Init(const char* interface, bool promiscuous = true)
    {
        bool ret = m_Receiver.Init(interface, promiscuous);
        if(!ret)
        {
            FMTLOG(fmtlog::ERR, "RawMarketGateWay::Run Init Interface:{} Error:{}", interface, ret);
            sleep(1);
            exit(-1);
        }
    }
    virtual void Run()
    {
        FMTLOG(fmtlog::INF, "RawMarketGateWay::Run Start");
        const uint16_t UDPHeaderLen = 14 + 20 + 8;
        while(true)
        {
            m_Receiver.Read([&](uint8_t* data, uint32_t len) {
                HandleMarketData(data + UDPHeaderLen, len - UDPHeaderLen);
            });
        }
    }
protected:
    virtual void HandleMarketData(uint8_t *buffer, uint32_t len) = 0;
protected:
    EtherFabric::PacketReceiver m_Receiver;
};


#endif // RAWMARKETGATEWAY_HPP