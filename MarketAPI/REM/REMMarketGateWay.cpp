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
    if(Utils::LoadREMMarkeSourceConfig(m_MarketCenterConfig.APIConfig.c_str(), m_REMMarketSourceConfig, errorBuffer))
    {
        FMTLOG(fmtlog::INF, "REMMarketGateWay::LoadREMMarkeSourceConfig {} successed", m_MarketCenterConfig.APIConfig);
        FMTLOG(fmtlog::INF, "REMMarketGateWay Account:{} Password:{} FrontIP:{} FrontPort:{} MultiCastIP:{} MultiCastPort:{} LocalIP:{} LocalPort:{} TickerListPath:{}",
                            m_REMMarketSourceConfig.Account, m_REMMarketSourceConfig.Password,
                            m_REMMarketSourceConfig.FrontIP, m_REMMarketSourceConfig.FrontPort,
                            m_REMMarketSourceConfig.MultiCastIP, m_REMMarketSourceConfig.MultiCastPort,
                            m_REMMarketSourceConfig.LocalIP, m_REMMarketSourceConfig.LocalPort,
                            m_REMMarketSourceConfig.TickerListPath);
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
        strncpy(addressInfo.m_eqsIp, m_REMMarketSourceConfig.FrontIP.c_str(), sizeof(addressInfo.m_eqsIp));
        addressInfo.m_eqsPort = m_REMMarketSourceConfig.FrontPort;
        std::vector<EqsTcpInfo> TCPVector;
        TCPVector.push_back(addressInfo);
        m_pEESQuoteApi->ConnServer(TCPVector, this);
    }
    else  // UDP MultiCast
    {
        EqsMulticastInfo MultiCastAddress;
        memset(&MultiCastAddress, 0, sizeof(MultiCastAddress));
        strncpy(MultiCastAddress.m_mcIp, m_REMMarketSourceConfig.MultiCastIP.c_str(), sizeof(MultiCastAddress.m_mcIp));
        MultiCastAddress.m_mcPort = m_REMMarketSourceConfig.MultiCastPort;
        strncpy(MultiCastAddress.m_mcLoacalIp, m_REMMarketSourceConfig.LocalIP.c_str(), sizeof(MultiCastAddress.m_mcLoacalIp));
        MultiCastAddress.m_mcLocalPort = m_REMMarketSourceConfig.LocalPort;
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

void REMMarketGateWay::ParseMarketData(const EESMarketDepthQuoteData& DepthQuoteData, MarketData::TFutureMarketData& tickData)
{
    strncpy(tickData.Ticker, DepthQuoteData.InstrumentID, sizeof(tickData.Ticker));
    strncpy(tickData.TradingDay, DepthQuoteData.TradingDay, sizeof(tickData.TradingDay));
    strncpy(tickData.ActionDay, Utils::getCurrentDay(), sizeof(tickData.ActionDay));
    strncpy(tickData.UpdateTime, DepthQuoteData.UpdateTime, sizeof(tickData.UpdateTime));
    strncpy(tickData.ExchangeID, DepthQuoteData.ExchangeID, sizeof(tickData.ExchangeID));
    tickData.MillSec = DepthQuoteData.UpdateMillisec;
    tickData.LastPrice = DepthQuoteData.LastPrice;
    tickData.Volume = DepthQuoteData.Volume;
    tickData.Turnover = DepthQuoteData.Turnover;
    tickData.PreSettlementPrice = DepthQuoteData.PreSettlementPrice;
    tickData.PreClosePrice = DepthQuoteData.PreClosePrice;
    tickData.OpenInterest = DepthQuoteData.OpenInterest;
    tickData.OpenPrice = DepthQuoteData.OpenPrice;
    tickData.HighestPrice = DepthQuoteData.HighestPrice;
    tickData.LowestPrice = DepthQuoteData.LowestPrice;
    tickData.UpperLimitPrice = DepthQuoteData.UpperLimitPrice;
    tickData.LowerLimitPrice = DepthQuoteData.LowerLimitPrice;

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
}

void REMMarketGateWay::PrintDepthMarketData(const EESMarketDepthQuoteData* pDepthMarketData)
{
    FMTLOG(fmtlog::DBG, "====================================={}===============================", pDepthMarketData->InstrumentID);
    FMTLOG(fmtlog::DBG, "TradingDay {}", pDepthMarketData->TradingDay);
    FMTLOG(fmtlog::DBG, "ExchangeID {}", pDepthMarketData->ExchangeID);
    FMTLOG(fmtlog::DBG, "Ticker {}", pDepthMarketData->InstrumentID);
    FMTLOG(fmtlog::DBG, "ExchangeInstID {}", pDepthMarketData->ExchangeInstID);
    FMTLOG(fmtlog::DBG, "LastPrice {}", pDepthMarketData->LastPrice);
    FMTLOG(fmtlog::DBG, "Volume {}", pDepthMarketData->Volume);
    FMTLOG(fmtlog::DBG, "PreSettlementPrice {}", pDepthMarketData->PreSettlementPrice);
    FMTLOG(fmtlog::DBG, "PreClosePrice {}", pDepthMarketData->PreClosePrice);
    FMTLOG(fmtlog::DBG, "PreOpenInterest {}", pDepthMarketData->PreOpenInterest);
    FMTLOG(fmtlog::DBG, "OpenPrice {}", pDepthMarketData->OpenPrice);
    FMTLOG(fmtlog::DBG, "HighestPrice {}", pDepthMarketData->HighestPrice);
    FMTLOG(fmtlog::DBG, "LowestPrice {}", pDepthMarketData->LowestPrice);
    FMTLOG(fmtlog::DBG, "Turnover {}", pDepthMarketData->Turnover);
    FMTLOG(fmtlog::DBG, "OpenInterest {}", pDepthMarketData->OpenInterest);
    FMTLOG(fmtlog::DBG, "ClosePrice {}", pDepthMarketData->ClosePrice);
    FMTLOG(fmtlog::DBG, "SettlementPrice {}", pDepthMarketData->SettlementPrice);
    FMTLOG(fmtlog::DBG, "UpperLimitPrice {}", pDepthMarketData->UpperLimitPrice);
    FMTLOG(fmtlog::DBG, "PreDelta {}", pDepthMarketData->PreDelta);
    FMTLOG(fmtlog::DBG, "CurrDelta {}", pDepthMarketData->CurrDelta);
    FMTLOG(fmtlog::DBG, "UpdateTime {}", pDepthMarketData->UpdateTime);
    FMTLOG(fmtlog::DBG, "UpdateMillisec {}", pDepthMarketData->UpdateMillisec);
    FMTLOG(fmtlog::DBG, "BidPrice1 {}", pDepthMarketData->BidPrice1);
    FMTLOG(fmtlog::DBG, "BidVolume1 {}", pDepthMarketData->BidVolume1);
    FMTLOG(fmtlog::DBG, "AskPrice1 {}", pDepthMarketData->AskPrice1);
    FMTLOG(fmtlog::DBG, "AskVolume1 {}", pDepthMarketData->AskVolume1);
    FMTLOG(fmtlog::DBG, "BidPrice2 {}", pDepthMarketData->BidPrice2);
    FMTLOG(fmtlog::DBG, "BidVolume2 {}", pDepthMarketData->BidVolume2);
    FMTLOG(fmtlog::DBG, "AskPrice2 {}", pDepthMarketData->AskPrice2);
    FMTLOG(fmtlog::DBG, "AskVolume2 {}", pDepthMarketData->AskVolume2);
    FMTLOG(fmtlog::DBG, "BidPrice3 {}", pDepthMarketData->BidPrice3);
    FMTLOG(fmtlog::DBG, "BidVolume3 {}", pDepthMarketData->BidVolume3);
    FMTLOG(fmtlog::DBG, "AskPrice3 {}", pDepthMarketData->AskPrice3);
    FMTLOG(fmtlog::DBG, "AskVolume3 {}", pDepthMarketData->AskVolume3);
    FMTLOG(fmtlog::DBG, "BidPrice4 {}", pDepthMarketData->BidPrice4);
    FMTLOG(fmtlog::DBG, "BidVolume4 {}", pDepthMarketData->BidVolume4);
    FMTLOG(fmtlog::DBG, "AskPrice4 {}", pDepthMarketData->AskPrice4);
    FMTLOG(fmtlog::DBG, "AskVolume4 {}", pDepthMarketData->AskVolume4);
    FMTLOG(fmtlog::DBG, "BidPrice5 {}", pDepthMarketData->BidPrice5);
    FMTLOG(fmtlog::DBG, "BidVolume5 {}", pDepthMarketData->BidVolume5);
    FMTLOG(fmtlog::DBG, "AskPrice5 {}", pDepthMarketData->AskPrice5);
    FMTLOG(fmtlog::DBG, "AskVolume5 {}", pDepthMarketData->AskVolume5);
    FMTLOG(fmtlog::DBG, "AveragePrice {}", pDepthMarketData->AveragePrice);
}

void REMMarketGateWay::OnEqsConnected()
{
    EqsLoginParam loginParam;
    memset(&loginParam, 0, sizeof(loginParam));
    strncpy(loginParam.m_loginId, m_REMMarketSourceConfig.Account.c_str(), sizeof(loginParam.m_loginId));
    strncpy(loginParam.m_password, m_REMMarketSourceConfig.Password.c_str(), sizeof(loginParam.m_password));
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
        std::string Ticker = pDepthQuoteData->InstrumentID;
        auto it = m_TickerExchangeMap.find(Ticker);
        if(it != m_TickerExchangeMap.end())
        {
            ParseMarketData(*pDepthQuoteData, m_MarketData);
            Message::PackMessage message;
            memset(&message, 0, sizeof(message));
            message.MessageType = Message::EMessageType::EFutureMarketData;
            memcpy(&message.FutureMarketData, &m_MarketData, sizeof(message.FutureMarketData));
            while(!m_MarketMessageQueue.Push(message));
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