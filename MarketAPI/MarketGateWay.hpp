#ifndef MARKETGATEWAY_H
#define MARKETGATEWAY_H

#include "LockFreeQueue.hpp"
#include "PackMessage.hpp"
#include "YMLConfig.hpp"
#include "FMTLogger.hpp"
#include "phmap.h"

class MarketGateWay
{
public:
    virtual bool LoadAPIConfig() = 0;
    virtual void Run() = 0;
    virtual void GetCommitID(std::string& CommitID, std::string& UtilsCommitID) = 0;
    virtual void GetAPIVersion(std::string& APIVersion) = 0;
public:
    explicit MarketGateWay(): m_MarketMessageQueue(1 << 14)
    {
    }

    void SetMarketConfig(const Utils::MarketCenterConfig& config)
    {
        m_MarketCenterConfig = config;
        LoadAPIConfig();
        std::string errorString;
        bool ok = Utils::LoadTickerList(m_MarketCenterConfig.TickerListPath.c_str(), m_TickerPropertyList, errorString);
        if(ok)
        {
            FMTLOG(fmtlog::INF, "MarketGateWay::LoadTickerList {} successed", m_MarketCenterConfig.TickerListPath);
            for(auto it = m_TickerPropertyList.begin(); it != m_TickerPropertyList.end(); it++)
            {
                m_TickerExchangeMap[it->Ticker] = it->ExchangeID;
                m_TickerPropertyMap[it->Ticker] = *it;
                // FMTLOG(fmtlog::INF, "MarketGateWay::LoadTickerList Ticker:{}", it->Ticker);
            }
        }
        else
        {
            FMTLOG(fmtlog::WRN, "MarketGateWay::LoadTickerList {} failed, {}", m_MarketCenterConfig.TickerListPath, errorString);
        }
    }
protected:
    void PrintMarketData(const MarketData::TFutureMarketData &data)
    {
        FMTLOG(fmtlog::DBG, "================PrintMarketData=================");
        FMTLOG(fmtlog::DBG, "Tick:{}", data.Tick);
        FMTLOG(fmtlog::DBG, "Ticker:{}", data.Ticker);
        FMTLOG(fmtlog::DBG, "ExchangeID:{}", data.ExchangeID);
        FMTLOG(fmtlog::DBG, "UpdateTime:{}", data.UpdateTime);
        FMTLOG(fmtlog::DBG, "MillSec:{}", data.MillSec);
        FMTLOG(fmtlog::DBG, "LastPrice:{}", data.LastPrice);
        FMTLOG(fmtlog::DBG, "Turnover:{}", data.Turnover);
        FMTLOG(fmtlog::DBG, "OpenPrice:{}", data.OpenPrice);
        FMTLOG(fmtlog::DBG, "HighestPrice:{}", data.HighestPrice);
        FMTLOG(fmtlog::DBG, "LowestPrice:{}", data.LowestPrice);
        FMTLOG(fmtlog::DBG, "OpenInterest:{}", data.OpenInterest);
        FMTLOG(fmtlog::DBG, "PreSettlementPrice:{}", data.PreSettlementPrice);
        FMTLOG(fmtlog::DBG, "PreClosePrice:{}", data.PreClosePrice);
        FMTLOG(fmtlog::DBG, "AskPrice5:{}", data.AskPrice5);
        FMTLOG(fmtlog::DBG, "AskPrice4:{}", data.AskPrice4);
        FMTLOG(fmtlog::DBG, "AskPrice3:{}", data.AskPrice3);
        FMTLOG(fmtlog::DBG, "AskPrice2:{}", data.AskPrice2);
        FMTLOG(fmtlog::DBG, "AskPrice1:{}", data.AskPrice1);
        FMTLOG(fmtlog::DBG, "BidPrice1:{}", data.BidPrice1);
        FMTLOG(fmtlog::DBG, "BidPrice2:{}", data.BidPrice2);
        FMTLOG(fmtlog::DBG, "BidPrice3:{}", data.BidPrice3);
        FMTLOG(fmtlog::DBG, "BidPrice4:{}", data.BidPrice4);
        FMTLOG(fmtlog::DBG, "BidPrice5:{}", data.BidPrice5);
        FMTLOG(fmtlog::DBG, "AskVolume5:{}", data.AskVolume5);
        FMTLOG(fmtlog::DBG, "AskVolume4:{}", data.AskVolume4);
        FMTLOG(fmtlog::DBG, "AskVolume3:{}", data.AskVolume3);
        FMTLOG(fmtlog::DBG, "AskVolume2:{}", data.AskVolume2);
        FMTLOG(fmtlog::DBG, "AskVolume1:{}", data.AskVolume1);
        FMTLOG(fmtlog::DBG, "BidVolume1:{}", data.BidVolume1);
        FMTLOG(fmtlog::DBG, "BidVolume2:{}", data.BidVolume2);
        FMTLOG(fmtlog::DBG, "BidVolume3:{}", data.BidVolume3);
        FMTLOG(fmtlog::DBG, "BidVolume4:{}", data.BidVolume4);
        FMTLOG(fmtlog::DBG, "BidVolume5:{}", data.BidVolume5);
    }
public:
    Utils::LockFreeQueue<Message::PackMessage> m_MarketMessageQueue;
protected:
    Utils::MarketCenterConfig m_MarketCenterConfig;
    std::vector<Utils::TickerProperty> m_TickerPropertyList;
    phmap::flat_hash_map<std::string, std::string,
                         phmap::Hash<std::string>,
                         phmap::EqualTo<std::string>> m_TickerExchangeMap;
    phmap::flat_hash_map<std::string, Utils::TickerProperty,
                         phmap::Hash<std::string>,
                         phmap::EqualTo<std::string>> m_TickerPropertyMap;
};

#endif // MARKETGATEWAY_H
