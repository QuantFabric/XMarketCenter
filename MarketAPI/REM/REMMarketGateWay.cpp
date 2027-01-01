#include "REMMarketGateWay.h"
#include "XPluginEngine.hpp"

CreateObjectFunc(REMMarketGateWay);

REMMarketGateWay::REMMarketGateWay() : MarketGateWay()
{

}

bool REMMarketGateWay::LoadAPIConfig()
{
    bool ret = true;
    std::string errorBuffer;
    if(ConfigUtil::LoadREMMarkeConfig(m_MarketCenterConfig.APIConfig.c_str(), m_REMMarketConfig, errorBuffer))
    {
        FMTLOG(fmtlog::INF, "REMMarketGateWay::LoadREMMarkeSourceConfig {} successed", m_MarketCenterConfig.APIConfig);
        FMTLOG(fmtlog::INF, "REMMarketGateWay Account:{} Password:{} FrontIP:{} FrontPort:{} MultiCastIP:{} MultiCastPort:{} LocalIP:{} LocalPort:{} TickerListPath:{}",
                            m_REMMarketConfig.Account, m_REMMarketConfig.Password,
                            m_REMMarketConfig.FrontIP, m_REMMarketConfig.FrontPort,
                            m_REMMarketConfig.MultiCastIP, m_REMMarketConfig.MultiCastPort,
                            m_REMMarketConfig.LocalIP, m_REMMarketConfig.LocalPort,
                            m_REMMarketConfig.TickerListPath);
        uint32_t sec = 0;
        for(int i = 0; i < m_MarketCenterConfig.IntContinuousAuctionPeriod.size(); i++)
        {
            ConfigUtil::Int64TradingPeriod item = m_MarketCenterConfig.IntContinuousAuctionPeriod.at(i);
            sec += (item.second - item.first);
        }
        uint32_t capacity = m_TickerPropertyMap.size() * sec * 2;
        capacity = ((capacity / 100 ) + 1) * 100;
        m_SharedQueue = PerfUtil::SHMSPMCQueue<Message::TFutureMarketData>::Create(m_MarketCenterConfig.FutureL2.c_str(), capacity);
        if(m_SharedQueue.Valid())
        {
            FMTLOG(fmtlog::INF, "REMMarketGateWay::SHMSPMCQueue Create successed, FutureL2:{}", m_MarketCenterConfig.FutureL2);
        }  
        else
        {
            FMTLOG(fmtlog::ERR, "REMMarketGateWay::SHMSPMCQueue Create failed, FutureL2:{}", m_MarketCenterConfig.FutureL2);
        } 
    }
    else
    {
        ret = false;
        FMTLOG(fmtlog::ERR, "REMMarketGateWay::LoadREMMarkeSourceConfig {} failed, {}", m_MarketCenterConfig.APIConfig, errorBuffer);
    }
    return ret;
}

void REMMarketGateWay::Run()
{
    m_pEESQuoteApi = CreateEESQuoteApi();
    if(m_pEESQuoteApi == NULL)
    {
        FMTLOG(fmtlog::ERR, "REMMarketGateWay::Run CreateEESQuoteApi failed");
        return;
    }
    if(true) // TCP 
    {
        EqsTcpInfo addressInfo;
        memset(&addressInfo, 0, sizeof(addressInfo));
        strncpy(addressInfo.m_eqsIp, m_REMMarketConfig.FrontIP.c_str(), sizeof(addressInfo.m_eqsIp));
        addressInfo.m_eqsPort = m_REMMarketConfig.FrontPort;
        std::vector<EqsTcpInfo> TCPVector;
        TCPVector.push_back(addressInfo);
        m_pEESQuoteApi->ConnServer(TCPVector, this);
    }
    else  // UDP MultiCast
    {
        EqsMulticastInfo MultiCastAddress;
        memset(&MultiCastAddress, 0, sizeof(MultiCastAddress));
        strncpy(MultiCastAddress.m_mcIp, m_REMMarketConfig.MultiCastIP.c_str(), sizeof(MultiCastAddress.m_mcIp));
        MultiCastAddress.m_mcPort = m_REMMarketConfig.MultiCastPort;
        strncpy(MultiCastAddress.m_mcLoacalIp, m_REMMarketConfig.LocalIP.c_str(), sizeof(MultiCastAddress.m_mcLoacalIp));
        MultiCastAddress.m_mcLocalPort = m_REMMarketConfig.LocalPort;
        // CFFEX, DCE, CZCE, SHFE, SHH, SHZ
        strncpy(MultiCastAddress.m_exchangeId, m_MarketCenterConfig.ExchangeID.c_str(), sizeof(MultiCastAddress.m_exchangeId));
        std::vector<EqsMulticastInfo> UDPVector;
        UDPVector.push_back(MultiCastAddress);
        m_pEESQuoteApi->InitMulticast(UDPVector, this);
    }
}

void REMMarketGateWay::GetCommitID(std::string& CommitID, std::string& UtilsCommitID)
{
    CommitID = SO_COMMITID;
    UtilsCommitID = SO_UTILS_COMMITID;
}

void REMMarketGateWay::GetAPIVersion(std::string& APIVersion)
{
    APIVersion = API_VERSION;
}

void REMMarketGateWay::ParseMarketData(const EESMarketDepthQuoteData& DepthQuoteData, Message::TFutureMarketData& tickData)
{
    strncpy(tickData.Ticker, DepthQuoteData.InstrumentID, sizeof(tickData.Ticker));
    strncpy(tickData.TradingDay, DepthQuoteData.TradingDay, sizeof(tickData.TradingDay));
    strncpy(tickData.ActionDay, TimeUtil::GetCurrentNumberDay(), sizeof(tickData.ActionDay));
    strncpy(tickData.UpdateTime, DepthQuoteData.UpdateTime, sizeof(tickData.UpdateTime));
    tickData.MillSec = DepthQuoteData.UpdateMillisec;
    tickData.LastPrice = DepthQuoteData.LastPrice;
    tickData.Volume = DepthQuoteData.Volume;
    tickData.Turnover = DepthQuoteData.Turnover;
    tickData.PreSettlementPrice = DepthQuoteData.PreSettlementPrice;
    tickData.SettlementPrice = DepthQuoteData.SettlementPrice;
    tickData.PreOpenInterest = DepthQuoteData.PreOpenInterest;
    tickData.OpenInterest = DepthQuoteData.OpenInterest;
    tickData.OpenPrice = DepthQuoteData.OpenPrice;
    tickData.ClosePrice = DepthQuoteData.ClosePrice;
    tickData.PreClosePrice = DepthQuoteData.PreClosePrice;
    tickData.HighPrice = DepthQuoteData.HighestPrice;
    tickData.LowPrice = DepthQuoteData.LowestPrice;
    tickData.UpperLimitPrice = DepthQuoteData.UpperLimitPrice;
    tickData.LowerLimitPrice = DepthQuoteData.LowerLimitPrice;
    tickData.PreDelta = DepthQuoteData.PreDelta;
    tickData.CurrDelta = DepthQuoteData.CurrDelta;

    tickData.BidPrice1 = DepthQuoteData.BidPrice1;
    tickData.BidVolume1 = DepthQuoteData.BidVolume1;
    tickData.AskPrice1 = DepthQuoteData.AskPrice1;
    tickData.AskVolume1 = DepthQuoteData.AskVolume1;

    tickData.BidPrice2 = DepthQuoteData.BidPrice2;
    tickData.BidVolume2 = DepthQuoteData.BidVolume2;
    tickData.AskPrice2 = DepthQuoteData.AskPrice2;
    tickData.AskVolume2 = DepthQuoteData.AskVolume2;

    tickData.BidPrice3 = DepthQuoteData.BidPrice3;
    tickData.BidVolume3 = DepthQuoteData.BidVolume3;
    tickData.AskPrice3 = DepthQuoteData.AskPrice3;
    tickData.AskVolume3 = DepthQuoteData.AskVolume3;

    tickData.BidPrice4 = DepthQuoteData.BidPrice4;
    tickData.BidVolume4 = DepthQuoteData.BidVolume4;
    tickData.AskPrice4 = DepthQuoteData.AskPrice4;
    tickData.AskVolume4 = DepthQuoteData.AskVolume4;

    tickData.BidPrice5 = DepthQuoteData.BidPrice5;
    tickData.BidVolume5 = DepthQuoteData.BidVolume5;
    tickData.AskPrice5 = DepthQuoteData.AskPrice5;
    tickData.AskVolume5 = DepthQuoteData.AskVolume5;

    tickData.AveragePrice = DepthQuoteData.AveragePrice;
    strncpy(tickData.RecvMarketTime, TimeUtil::GetCurrentTimeUs(), sizeof(tickData.RecvMarketTime));
}

void REMMarketGateWay::OnEqsConnected()
{
    EqsLoginParam loginParam;
    memset(&loginParam, 0, sizeof(loginParam));
    strncpy(loginParam.m_loginId, m_REMMarketConfig.Account.c_str(), sizeof(loginParam.m_loginId));
    strncpy(loginParam.m_password, m_REMMarketConfig.Password.c_str(), sizeof(loginParam.m_password));
    m_pEESQuoteApi->LoginToEqs(loginParam);
}

void REMMarketGateWay::OnEqsDisconnected()
{
    FMTLOG(fmtlog::WRN, "REMMarketGateWay::OnEqsDisconnected");
}

void REMMarketGateWay::OnLoginResponse(bool bSuccess, const char* pReason)
{
    FMTLOG(fmtlog::INF, "REMMarketGateWay::OnLoginResponse");
    for(auto it = m_TickerPropertyList.begin(); it != m_TickerPropertyList.end(); it++)
    {
        m_pEESQuoteApi->RegisterSymbol(EesEqsIntrumentType::EQS_FUTURE, it->Ticker.c_str());
    }
}

void REMMarketGateWay::OnQuoteUpdated(EesEqsIntrumentType chInstrumentType, EESMarketDepthQuoteData* pDepthQuoteData)
{
    if(EesEqsIntrumentType::EQS_FUTURE == chInstrumentType)
    {
        // 处理订阅合约行情数据
        auto it = m_TickerExchangeMap.find(pDepthQuoteData->InstrumentID);
        if (it != m_TickerExchangeMap.end())
        {
            memset(&m_MarketData, 0, sizeof(m_MarketData));
            ParseMarketData(*pDepthQuoteData, m_MarketData);
            // 写入共享内存队列
            if(!m_SharedQueue->Push(m_MarketData))
            {
                FMTLOG(fmtlog::ERR, "REMMarketGateWay::ParseMarketData Push msg to Queue failed");
                log_future_data(m_MarketData, fmtlog::ERR);
            }
            else
            {
                log_future_data(m_MarketData);
            }
        }
    }
}

void REMMarketGateWay::OnWriteTextLog(EesEqsLogLevel nlevel, const char* pLogText, int nLogLen)
{
    if(EesEqsLogLevel::QUOTE_LOG_LV_DEBUG == nlevel)
    {
        FMTLOG(fmtlog::DBG, "REMMarketGateWay::OnWriteTextLog {}", pLogText);
    }
    else if(EesEqsLogLevel::QUOTE_LOG_LV_INFO == nlevel)
    {
        FMTLOG(fmtlog::INF, "REMMarketGateWay::OnWriteTextLog {}", pLogText);
    }
    else if(EesEqsLogLevel::QUOTE_LOG_LV_WARN == nlevel)
    {
        FMTLOG(fmtlog::WRN, "REMMarketGateWay::OnWriteTextLog {}", pLogText);
    }
    else if(EesEqsLogLevel::QUOTE_LOG_LV_ERROR == nlevel)
    {
        FMTLOG(fmtlog::ERR, "REMMarketGateWay::OnWriteTextLog {}", pLogText);
    }
    else if(EesEqsLogLevel::QUOTE_LOG_LV_FATAL == nlevel)
    {
        FMTLOG(fmtlog::ERR, "REMMarketGateWay::OnWriteTextLog {}", pLogText);
    }
}

void REMMarketGateWay::OnSymbolRegisterResponse(EesEqsIntrumentType chInstrumentType, const char* pSymbol, bool bSuccess)
{
    FMTLOG(fmtlog::INF, "REMMarketGateWay::OnSymbolRegisterResponse Ticker:{} bSuccess:{}", pSymbol, bSuccess);
    if(!bSuccess)
    {
        m_pEESQuoteApi->RegisterSymbol(chInstrumentType, pSymbol);
    }
}

void REMMarketGateWay::OnSymbolUnregisterResponse(EesEqsIntrumentType chInstrumentType, const char* pSymbol, bool bSuccess)
{
    FMTLOG(fmtlog::INF, "REMMarketGateWay::OnSymbolUnregisterResponse Ticker:{} bSuccess:{}", pSymbol, bSuccess);
}

void REMMarketGateWay::OnSymbolListResponse(EesEqsIntrumentType chInstrumentType, const char* pSymbol, bool bLast)
{
    FMTLOG(fmtlog::INF, "REMMarketGateWay::OnSymbolListResponse Ticker:{} bSuccess:{}", pSymbol, bLast);
}
