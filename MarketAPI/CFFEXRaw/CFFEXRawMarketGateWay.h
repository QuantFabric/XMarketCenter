#ifndef CFFEXRAWMARKETGATEWAY_H
#define CFFEXRAWMARKETGATEWAY_H

#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <string>
#include <net/if.h>
#include <string>
#include "TimeUtil.hpp"
#include "RawMarketGateWay.hpp"
#include "MemoryPool.hpp"

class CFFEXRawMarketGateWay : public RawMarketGateWay
{
public:
    explicit CFFEXRawMarketGateWay();
public:
    virtual bool LoadAPIConfig();
    virtual void GetCommitID(std::string& CommitID, std::string& UtilsCommitID);
    virtual void GetAPIVersion(std::string& APIVersion);
protected:
    virtual void HandleMarketData(uint8_t *buffer, uint32_t len);
    void ParseTicker(uint8_t *buffer, std::string& Ticker);
    void ParseMarketData(uint8_t *buffer, double PriceTick, Message::TCFFEXSnapShot& tickData);
private:
    int m_DataLen;
    std::string m_Ticker;
    Message::TCFFEXSnapShot m_MarketData;
    PerfUtil::SHMSPMCQueue<Message::TCFFEXSnapShot> m_SharedQueue;
};

#endif // CFFEXRAWMARKETGATEWAY_H
