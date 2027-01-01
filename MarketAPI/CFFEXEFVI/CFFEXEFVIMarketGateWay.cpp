#include "CFFEXEFVIMarketGateWay.h"
#include "XPluginEngine.hpp"

CreateObjectFunc(CFFEXEFVIMarketGateWay);


CFFEXEFVIMarketGateWay::CFFEXEFVIMarketGateWay()
{
    // CFFEX报文长度
    m_DataLen = 308;
}

bool CFFEXEFVIMarketGateWay::LoadAPIConfig()
{
    bool ret = true;

    uint32_t sec = 0;
    for(int i = 0; i < m_MarketCenterConfig.IntContinuousAuctionPeriod.size(); i++)
    {
        ConfigUtil::Int64TradingPeriod item = m_MarketCenterConfig.IntContinuousAuctionPeriod.at(i);
        sec += (item.second - item.first);
    }
    uint32_t capacity = m_TickerPropertyMap.size() * sec * 2;
    capacity = ((capacity / 100 ) + 1) * 100;
    m_SharedQueue = PerfUtil::SHMSPMCQueue<Message::TCFFEXSnapShot>::Create(m_MarketCenterConfig.FutureL2.c_str(), capacity);
    if(m_SharedQueue.Valid())
    {
        FMTLOG(fmtlog::INF, "CFFEXEFVIMarketGateWay::SHMSPMCQueue Create successed, FutureL2:{}", m_MarketCenterConfig.FutureL2);
    }  
    else
    {
        FMTLOG(fmtlog::ERR, "CFFEXEFVIMarketGateWay::SHMSPMCQueue Create failed, FutureL2:{}", m_MarketCenterConfig.FutureL2);
    } 
    return ret;
}

void CFFEXEFVIMarketGateWay::GetAPIVersion(std::string& APIVersion)
{
    APIVersion = "onload-9.0.2";
}

void CFFEXEFVIMarketGateWay::GetCommitID(std::string& CommitID, std::string& UtilsCommitID)
{
    CommitID = SO_COMMITID;
    UtilsCommitID = SO_UTILS_COMMITID;
}


void CFFEXEFVIMarketGateWay::HandleMarketData(uint8_t *buffer, uint32_t len)
{
    static phmap::flat_hash_set<std::string> TickerSet;
    if(len == m_DataLen)
    {
        ParseTicker(buffer, m_Ticker);
        auto it = m_TickerPropertyMap.find(m_Ticker);
        if (it != m_TickerPropertyMap.end())
        {
            memset(&m_MarketData, 0, sizeof(m_MarketData));
            ParseMarketData(buffer, it->second.PriceTick, m_MarketData);
            m_MarketData.RecvMarketTime = TimeUtil::GetTimeNs();
            // 写入共享内存队列
            if(!m_SharedQueue->Push(m_MarketData))
            {
                FMTLOG(fmtlog::ERR, "CFFEXEFVIMarketGateWay::HandleMarketData Push msg to Queue failed");
                log_cffex_data(m_MarketData, fmtlog::ERR);
            }
            else
            {
                log_cffex_data(m_MarketData);
            }
        }
    }
}

void CFFEXEFVIMarketGateWay::ParseTicker(uint8_t *buffer, std::string& Ticker)
{

}

void CFFEXEFVIMarketGateWay::ParseMarketData(uint8_t *buffer, double PriceTick, Message::TCFFEXSnapShot& tickData)
{

}
