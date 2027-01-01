#include "ToraL2MarketGateWay.h"
#include "XPluginEngine.hpp"


CreateObjectFunc(ToraL2MarketGateWay);


static bool ToraL2Exchange(int exchangeID, Message::EExchange& exchange, const char*& prefix)
{
    if(exchangeID == TORALEV2API::TORA_TSTP_EXD_SSE)
    {
        exchange = Message::EExchange::SSE;
        prefix = "SH";
        return true;
    }
    if(exchangeID == TORALEV2API::TORA_TSTP_EXD_SZSE)
    {
        exchange = Message::EExchange::SZE;
        prefix = "SZ";
        return true;
    }
    return false;
}

template<size_t N>
static bool FormatToraL2Symbol(
    char (&symbol)[N], const char* prefix, const char* securityID)
{
    const size_t length = strnlen(securityID, 16);
    if(length == 0 || length > 6)
    {
        return false;
    }
    const int written = std::snprintf(
        symbol, N, "%s%.*s", prefix, static_cast<int>(length), securityID);
    return written >= 0 && static_cast<size_t>(written) < N;
}

ToraL2MarketGateWay::ToraL2MarketGateWay()
{

}

ToraL2MarketGateWay::~ToraL2MarketGateWay()
{
    if(m_pMdAPI != NULL)
    {
        m_pMdAPI->Release();
    }
}

bool ToraL2MarketGateWay::LoadAPIConfig()
{
    std::string errorBuffer;
    if(ConfigUtil::LoadToraMarketConfig(m_MarketCenterConfig.APIConfig.c_str(), m_ToraMarketConfig, errorBuffer))
    {
        FMTLOG(fmtlog::INF,
               "ToraL2MarketGateWay::LoadAPIConfig success, Config:{} FrontAddr:{} Multicast:{} InterfaceIP:{} SourceIP:{} InterfaceName:{} CPUSET:{} LocalPort:{}",
               m_MarketCenterConfig.APIConfig, m_ToraMarketConfig.FrontAddr,
               m_ToraMarketConfig.Multicast, m_ToraMarketConfig.InterfaceIP,
               m_ToraMarketConfig.SourceIP, m_ToraMarketConfig.InterfaceName,
               m_ToraMarketConfig.CPUSET, m_ToraMarketConfig.LocalPort);
        CreateSHMQueue();
    }
    else
    {
        FMTLOG(fmtlog::ERR,
               "ToraL2MarketGateWay::LoadAPIConfig failed, Config:{} Error:{}",
               m_MarketCenterConfig.APIConfig, errorBuffer);
        return false;
    }
    return true;
}

void ToraL2MarketGateWay::Run()
{
    if(m_ToraMarketConfig.Multicast)
    {
        // 创建行情API实例
        m_pMdAPI = TORALEV2API::CTORATstpLev2MdApi::CreateTstpLev2MdApi(TORALEV2API::TORA_TSTP_MST_MCAST, TORALEV2API::TORA_TSTP_MST_MCAST);
        // 注册事件类
        m_pMdAPI->RegisterSpi(this);
        if(m_ToraMarketConfig.LocalPort > 0)
        {
            m_pMdAPI->RegisterMulticast(const_cast<char *>(m_ToraMarketConfig.FrontAddr.c_str()), 
                                    const_cast<char *>(m_ToraMarketConfig.InterfaceIP.c_str()), 
                                    const_cast<char *>(m_ToraMarketConfig.SourceIP.c_str()),
                                    m_ToraMarketConfig.InterfaceName.c_str(),
                                    m_ToraMarketConfig.LocalPort, 
                                    true);
        }
        else
        {
            m_pMdAPI->RegisterMulticast(const_cast<char *>(m_ToraMarketConfig.FrontAddr.c_str()), const_cast<char *>(m_ToraMarketConfig.InterfaceIP.c_str()), NULL);
        }
        FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::Run RegisterMulticast FrontAddr:{} InterfaceIP:{} SourceIP:{} InterfaceName:{} rxqCapacity:{}", 
                m_ToraMarketConfig.FrontAddr, m_ToraMarketConfig.InterfaceIP, m_ToraMarketConfig.SourceIP, m_ToraMarketConfig.InterfaceName, m_ToraMarketConfig.LocalPort);
    }
    else
    {
        // 创建行情API实例
        m_pMdAPI = TORALEV2API::CTORATstpLev2MdApi::CreateTstpLev2MdApi(TORALEV2API::TORA_TSTP_MST_TCP, TORALEV2API::TORA_TSTP_MST_TCP);
        // 注册事件类
        m_pMdAPI->RegisterSpi(this);
        m_pMdAPI->RegisterFront(const_cast<char *>(m_ToraMarketConfig.FrontAddr.c_str()));
        FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::Run RegisterFront FrontAddr:{} CPUSET:{}", m_ToraMarketConfig.FrontAddr, m_ToraMarketConfig.CPUSET);
    }
    m_pMdAPI->Init(m_ToraMarketConfig.CPUSET.c_str());
    // 等到线程退出
    m_pMdAPI->Join();
}

void ToraL2MarketGateWay::GetAPIVersion(std::string& APIVersion)
{
    APIVersion = TORA_LEVEL2_API_VERSION;
}

void ToraL2MarketGateWay::GetCommitID(std::string& CommitID, std::string& UtilsCommitID)
{
    CommitID = SO_COMMITID;
    UtilsCommitID = SO_UTILS_COMMITID;
}

void ToraL2MarketGateWay::CreateSHMQueue()
{
    uint32_t capacity = 0;
    uint32_t sec = 0;
    for(int i = 0; i < m_MarketCenterConfig.IntContinuousAuctionPeriod.size(); i++)
    {
        ConfigUtil::Int64TradingPeriod item = m_MarketCenterConfig.IntContinuousAuctionPeriod.at(i);
        sec += (item.second - item.first);
    }

    int SHTickerCount = 0;
    int SZTickerCount = 0;
    for(auto it = m_TickerPropertyList.begin(); it != m_TickerPropertyList.end(); it++)
    {
        if(it->ExchangeID == "SH")
        {
            SHTickerCount += 1;
        }
        else if(it->ExchangeID == "SZ")
        {
            SZTickerCount += 1;
        }
    }
    FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::LoadTickerList SHTickerCount:{} SZTickerCount:{}", SHTickerCount, SZTickerCount);
    capacity = SHTickerCount * 200 * sec; // 每秒200笔逐笔
    capacity = ((capacity / 100 ) + 1) * 100;
    std::string SSETickOrder;
    if(PerfUtil::EndWith(m_MarketCenterConfig.SSETickOrder, ".shm"))
    {
        SSETickOrder = m_MarketCenterConfig.SSETickOrder.substr(0, m_MarketCenterConfig.SSETickOrder.size() - 4);
    }
    else
    {
        SSETickOrder = m_MarketCenterConfig.SSETickOrder;
    }
    SSETickOrder = SSETickOrder + ".shm";
    m_SSETickOrderQueue = PerfUtil::SHMSPMCQueue<Message::TSSETickOrder>::Create(SSETickOrder.c_str(), capacity);
    if(m_SSETickOrderQueue.Valid())
    {
        FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::SHMSPSCQueue Create successed, SSETickOrder:{}", SSETickOrder);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::SHMSPSCQueue Create failed, SSETickOrder:{}", SSETickOrder);
    }
    std::string SSETickTrade;
    if(PerfUtil::EndWith(m_MarketCenterConfig.SSETickTrade, ".shm"))
    {
        SSETickTrade = m_MarketCenterConfig.SSETickTrade.substr(0, m_MarketCenterConfig.SSETickTrade.size() - 4);
    }
    else
    {
        SSETickTrade = m_MarketCenterConfig.SSETickTrade;
    }
    SSETickTrade = SSETickTrade + ".shm";
    m_SSETickTradeQueue = PerfUtil::SHMSPMCQueue<Message::TSSETickTrade>::Create(SSETickTrade.c_str(), capacity);
    if(m_SSETickTradeQueue.Valid())
    {
        FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::SHMSPSCQueue Create successed, SSETickTrade:{}", SSETickTrade);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::SHMSPSCQueue Create failed, SSETickTrade:{}", SSETickTrade);
    }
    capacity = SHTickerCount * sec / 3; // 每3秒一次快照
    capacity = ((capacity / 100 ) + 1) * 100;
    std::string SSESnapShot;
    if(PerfUtil::EndWith(m_MarketCenterConfig.SSESnapShot, ".shm"))
    {
        SSESnapShot = m_MarketCenterConfig.SSESnapShot.substr(0, m_MarketCenterConfig.SSESnapShot.size() - 4);
    }
    else
    {
        SSESnapShot = m_MarketCenterConfig.SSESnapShot;
    }
    SSESnapShot = SSESnapShot + ".shm";
    m_SSESnapShotQueue = PerfUtil::SHMSPMCQueue<Message::TSSESnapShot>::Create(SSESnapShot.c_str(), capacity);
    if(m_SSESnapShotQueue.Valid())
    {
        FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::SHMSPSCQueue Create successed, SSESnapShot:{}", SSESnapShot);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::SHMSPSCQueue Create failed, SSESnapShot:{}", SSESnapShot);
    }
    capacity = SZTickerCount * 200 * sec; // 每秒200笔逐笔
    capacity = ((capacity / 100 ) + 1) * 100;
    std::string SZETickOrder;
    if(PerfUtil::EndWith(m_MarketCenterConfig.SZETickOrder, ".shm"))
    {
        SZETickOrder = m_MarketCenterConfig.SZETickOrder.substr(0, m_MarketCenterConfig.SZETickOrder.size() - 4);
    }
    else
    {
        SZETickOrder = m_MarketCenterConfig.SZETickOrder;
    }
    SZETickOrder = SZETickOrder + ".shm";
    m_SZETickOrderQueue = PerfUtil::SHMSPMCQueue<Message::TSZETickOrder>::Create(SZETickOrder.c_str(), capacity);
    if(m_SZETickOrderQueue.Valid())
    {
        FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::SHMSPSCQueue Create successed, SZETickOrder:{}", SZETickOrder);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::SHMSPSCQueue Create failed, SZETickOrder:{}", SZETickOrder);
    }
    std::string SZETickTrade;
    if(PerfUtil::EndWith(m_MarketCenterConfig.SZETickTrade, ".shm"))
    {
        SZETickTrade = m_MarketCenterConfig.SZETickTrade.substr(0, m_MarketCenterConfig.SZETickTrade.size() - 4);
    }
    else
    {
        SZETickTrade = m_MarketCenterConfig.SZETickTrade;
    }
    SZETickTrade = SZETickTrade + ".shm";
    m_SZETickTradeQueue = PerfUtil::SHMSPMCQueue<Message::TSZETickTrade>::Create(SZETickTrade.c_str(), capacity);
    if(m_SZETickTradeQueue.Valid())
    {
        FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::SHMSPSCQueue Create successed, SZETickTrade:{}", SZETickTrade);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::SHMSPSCQueue Create failed, SZETickTrade:{}", SZETickTrade);
    }
    capacity = SZTickerCount * sec / 3; // 每3秒一次快照
    capacity = ((capacity / 100 ) + 1) * 100;
    std::string SZESnapShot;
    if(PerfUtil::EndWith(m_MarketCenterConfig.SZESnapShot, ".shm"))
    {
        SZESnapShot = m_MarketCenterConfig.SZESnapShot.substr(0, m_MarketCenterConfig.SZESnapShot.size() - 4);
    }
    else
    {
        SZESnapShot = m_MarketCenterConfig.SZESnapShot;
    }
    SZESnapShot = SZESnapShot + ".shm";
    m_SZESnapShotQueue = PerfUtil::SHMSPMCQueue<Message::TSZESnapShot>::Create(SZESnapShot.c_str(), capacity);
    if(m_SZESnapShotQueue.Valid())
    {
        FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::SHMSPSCQueue Create successed, SZESnapShot:{}", SZESnapShot);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::SHMSPSCQueue Create failed, SZESnapShot:{}", SZESnapShot);
    }
}

void ToraL2MarketGateWay::SubscribeMarketData(uint32_t mode)
{
    if(0 == mode)
    {
        char* sub_arr[1];
        sub_arr[0] = (char*)"00000000";//全市场订阅
        // SZ
        int ret = m_pMdAPI->SubscribeMarketData(sub_arr, 1, TORALEV2API::TORA_TSTP_EXD_SZSE);
        if (ret != 0)
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::SubscribeMarketData SZ, ret:{}", ret);
        }
        else
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::SubscribeMarketData SZ successed");
        }
        // SH
        ret = m_pMdAPI->SubscribeMarketData(sub_arr, 1, TORALEV2API::TORA_TSTP_EXD_SSE);
        if (ret != 0)
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::SubscribeMarketData SH, ret:{}", ret);
        }
        else
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::SubscribeMarketData SH successed");
        }
        ret = m_pMdAPI->SubscribeNGTSTick(sub_arr, 1, TORALEV2API::TORA_TSTP_EXD_SSE);
        if (ret != 0)
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::SubscribeNGTSTick SH, ret:{}", ret);
        }
        else
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::SubscribeNGTSTick SH successed");
        }
    }
    else
    {
        std::vector<std::string> SHTickers, SZTickers;
        for(const auto& it : TickerPropertyMap())
        {
            if(it.second.ExchangeID == "SH")
            {
                SHTickers.push_back(it.second.Ticker);
            }
            else if(it.second.ExchangeID == "SZ")
            {
                SZTickers.push_back(it.second.Ticker);
            }
        }
        if(SHTickers.size() > 0)
        {
            char** SHTickerArray = new char*[SHTickers.size()];
            for(int i = 0; i < SHTickers.size(); i++)
            {
                SHTickerArray[i] = new char[8];
                memcpy(SHTickerArray[i], SHTickers.at(i).c_str() + 2, 6);
            }
            int ret = m_pMdAPI->SubscribeMarketData(SHTickerArray, SHTickers.size(), TORALEV2API::TORA_TSTP_EXD_SSE);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::SubscribeMarketData, ret:{}", ret);
            }

            ret = m_pMdAPI->SubscribeNGTSTick(SHTickerArray, SHTickers.size(), TORALEV2API::TORA_TSTP_EXD_SSE);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::SubscribeNGTSTick SH, ret:{}", ret);
            }
            else
            {
                FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::SubscribeNGTSTick SH successed");
            }

            for(int i = 0; i < SHTickers.size(); i++)
            {
                delete SHTickerArray[i];
                SHTickerArray[i] = NULL;
            }
            delete SHTickerArray;
            SHTickerArray = NULL;
        }

        if(SZTickers.size() > 0)
        {
            char** SZTickerArray = new char*[SZTickers.size()];
            for(int i = 0; i < SZTickers.size(); i++)
            {
                SZTickerArray[i] = new char[8];
                memcpy(SZTickerArray[i], SZTickers.at(i).c_str() + 2, 6);
            }
            int ret = m_pMdAPI->SubscribeMarketData(SZTickerArray, SZTickers.size(), TORALEV2API::TORA_TSTP_EXD_SZSE);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::SubscribeMarketData, ret:{}", ret);
            }
            for(int i = 0; i < SZTickers.size(); i++)
            {
                delete SZTickerArray[i];
                SZTickerArray[i] = NULL;
            }
            delete SZTickerArray;
            SZTickerArray = NULL;
        }
        FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::SubscribeMarketData SH:{} SZ:{}", SHTickers.size(), SZTickers.size());
    }
}

void ToraL2MarketGateWay::OnFrontConnected()
{
    FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnFrontConnected FrontAddr:{}", m_ToraMarketConfig.FrontAddr);

    TORALEV2API::CTORATstpReqUserLoginField loginReq;
    memset(&loginReq, 0, sizeof(loginReq));
    static int requestID = 0;
    int rt = m_pMdAPI->ReqUserLogin(&loginReq, requestID++);
    if (!rt)
        FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::ReqUserLogin successed");
    else
        FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::ReqUserLogin failed");
}

void ToraL2MarketGateWay::OnFrontDisconnected(int nReason)
{
    FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::OnFrontDisconnected, ErrorCode:{:#X}", nReason);
}

void ToraL2MarketGateWay::OnRspError(TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    char buffer[256] = {0};
    StringUtil::CodeConvert(pRspInfo->ErrorMsg, sizeof(pRspInfo->ErrorMsg), buffer,
                            sizeof(buffer), "gb2312", "utf-8");
    FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::OnRspError, ErrorID:{} ErrorMsg:{}", pRspInfo->ErrorID, buffer);
}

void ToraL2MarketGateWay::OnRspUserLogin(TORALEV2API::CTORATstpRspUserLoginField *pRspUserLogin, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pRspUserLogin != NULL)
    {
        char buffer[256] = {0};
        StringUtil::CodeConvert(pRspInfo->ErrorMsg, sizeof(pRspInfo->ErrorMsg), buffer,
                                sizeof(buffer), "gb2312", "utf-8");
        FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUserLogin, LogInAccount:{} SystemName:{} TradingDay:{} UserName:{} ErrorID:{} ErrorMsg:{}", 
                pRspUserLogin->LogInAccount, pRspUserLogin->SystemName, pRspUserLogin->TradingDay, pRspUserLogin->UserName, 
                pRspInfo->ErrorID, buffer);
    }
    if(bIsLast)
    {
        SubscribeMarketData(1);
    }
}

void ToraL2MarketGateWay::OnRspUserLogout(TORALEV2API::CTORATstpUserLogoutField *pUserLogout, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pUserLogout != NULL)
    {
        FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUserLogout, UserID:{} ErrorID:{} ErrorMsg:{}", 
                pUserLogout->UserID, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
    }
}

void ToraL2MarketGateWay::OnRspSubMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubMarketData, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubMarketData, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubMarketData, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubMarketData, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubIndex(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubIndex, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubIndex, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubIndex(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubIndex, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubIndex, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}
void ToraL2MarketGateWay::OnRspSubTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubTransaction, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubTransaction, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubTransaction, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubTransaction, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubPHMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubPHMarketData, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubPHMarketData, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubPHMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubPHMarketData, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubPHMarketData, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubPHTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubPHTransaction, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubPHTransaction, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubPHTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubPHTransaction, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubPHTransaction, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubResendTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubResendTransaction, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubResendTransaction, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubResendTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubResendTransaction, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubResendTransaction, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubResendOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubResendOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubResendOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubResendOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubResendOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubResendOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubXTSMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubXTSMarketData, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubXTSMarketData, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubXTSMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubXTSMarketData, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubXTSMarketData, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubXTSTick(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubXTSTick, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubXTSTick, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubXTSTick(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubXTSTick, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubXTSTick, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubNGTSTick(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubNGTSTick, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubNGTSTick, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubNGTSTick(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubNGTSTick, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubNGTSTick, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubBondMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubBondMarketData, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubBondMarketData, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubBondMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubBondMarketData, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubBondMarketData, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubBondTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubBondTransaction, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubBondTransaction, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubBondTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubBondTransaction, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubBondTransaction, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspSubBondOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspSubBondOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspSubBondOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRspUnSubBondOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if(pSpecificSecurity != NULL)
    {
        if(pRspInfo->ErrorID == 0)
        {
            FMTLOG(fmtlog::INF, "ToraL2MarketGateWay::OnRspUnSubBondOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast);
        }
        else
        {
            FMTLOG(fmtlog::WRN, "ToraL2MarketGateWay::OnRspUnSubBondOrderDetail, ExchangeID:{} SecurityID:{} bIsLast:{} ErrorID:{} ErrorMsg:{}", 
                    pSpecificSecurity->ExchangeID, pSpecificSecurity->SecurityID, bIsLast, pRspInfo->ErrorID, pRspInfo->ErrorMsg);
        }
    }
}

void ToraL2MarketGateWay::OnRtnMarketData(TORALEV2API::CTORATstpLev2MarketDataField *pMarketData, const int FirstLevelBuyNum, const int FirstLevelBuyOrderVolumes[], const int FirstLevelSellNum, const int FirstLevelSellOrderVolumes[])
{
    if(pMarketData == nullptr)
    {
        return;
    }
    Message::EExchange exchange;
    const char* prefix = nullptr;
    if(!ToraL2Exchange(pMarketData->ExchangeID, exchange, prefix))
    {
        return;
    }
    const uint64_t recvMarketTime = TimeUtil::GetTimeNs();
    if(exchange == Message::EExchange::SSE)
    {
        Message::TSSESnapShot data = {};
        if(!FormatToraL2Symbol(data.Symbol, prefix, pMarketData->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.Header.SendTime = pMarketData->DataTimeStamp;
        data.QuoteUpdateTime = pMarketData->DataTimeStamp;
        data.LastPrice = pMarketData->LastPrice;
        data.TotalVolume = pMarketData->TotalVolumeTrade;
        data.TotalValue = pMarketData->TotalValueTrade;
        data.TradesNumber = static_cast<uint32_t>(pMarketData->NumTrades);
        data.OpenPrice = pMarketData->OpenPrice;
        data.ClosePrice = pMarketData->ClosePrice;
        data.PrevClose = pMarketData->PreClosePrice;
        data.HighPrice = pMarketData->HighestPrice;
        data.LowPrice = pMarketData->LowestPrice;
        data.TotalBidQty = pMarketData->TotalBidVolume;
        data.WeightedAvgBidPx = pMarketData->AvgBidPrice;
        data.TotalAskQty = pMarketData->TotalAskVolume;
        data.WeightedAvgAskPx = pMarketData->AvgAskPrice;
        data.BidDepth = 10;
        data.AskDepth = 10;
        data.Bids[0] = {pMarketData->BidPrice1, static_cast<double>(pMarketData->BidVolume1)};
        data.Bids[1] = {pMarketData->BidPrice2, static_cast<double>(pMarketData->BidVolume2)};
        data.Bids[2] = {pMarketData->BidPrice3, static_cast<double>(pMarketData->BidVolume3)};
        data.Bids[3] = {pMarketData->BidPrice4, static_cast<double>(pMarketData->BidVolume4)};
        data.Bids[4] = {pMarketData->BidPrice5, static_cast<double>(pMarketData->BidVolume5)};
        data.Bids[5] = {pMarketData->BidPrice6, static_cast<double>(pMarketData->BidVolume6)};
        data.Bids[6] = {pMarketData->BidPrice7, static_cast<double>(pMarketData->BidVolume7)};
        data.Bids[7] = {pMarketData->BidPrice8, static_cast<double>(pMarketData->BidVolume8)};
        data.Bids[8] = {pMarketData->BidPrice9, static_cast<double>(pMarketData->BidVolume9)};
        data.Bids[9] = {pMarketData->BidPrice10, static_cast<double>(pMarketData->BidVolume10)};
        data.Asks[0] = {pMarketData->AskPrice1, static_cast<double>(pMarketData->AskVolume1)};
        data.Asks[1] = {pMarketData->AskPrice2, static_cast<double>(pMarketData->AskVolume2)};
        data.Asks[2] = {pMarketData->AskPrice3, static_cast<double>(pMarketData->AskVolume3)};
        data.Asks[3] = {pMarketData->AskPrice4, static_cast<double>(pMarketData->AskVolume4)};
        data.Asks[4] = {pMarketData->AskPrice5, static_cast<double>(pMarketData->AskVolume5)};
        data.Asks[5] = {pMarketData->AskPrice6, static_cast<double>(pMarketData->AskVolume6)};
        data.Asks[6] = {pMarketData->AskPrice7, static_cast<double>(pMarketData->AskVolume7)};
        data.Asks[7] = {pMarketData->AskPrice8, static_cast<double>(pMarketData->AskVolume8)};
        data.Asks[8] = {pMarketData->AskPrice9, static_cast<double>(pMarketData->AskVolume9)};
        data.Asks[9] = {pMarketData->AskPrice10, static_cast<double>(pMarketData->AskVolume10)};
        data.RecvMarketTime = recvMarketTime;
        if(!m_SSESnapShotQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::OnRtnMarketData Push msg to Queue failed");
            log_sse_snapshot(data, fmtlog::ERR);
        }
        else
        {
            log_sse_snapshot(data);
        }
    }
    else
    {
        Message::TSZESnapShot data = {};
        if(!FormatToraL2Symbol(data.Header.Symbol, prefix, pMarketData->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.Header.QuoteUpdateTime = pMarketData->DataTimeStamp;
        data.LastPrice = pMarketData->LastPrice;
        data.TotalVolume = pMarketData->TotalVolumeTrade;
        data.TotalValue = pMarketData->TotalValueTrade;
        data.TradesNumber = pMarketData->NumTrades;
        data.OpenPrice = pMarketData->OpenPrice;
        data.ClosePrice = pMarketData->ClosePrice;
        data.PrevClose = pMarketData->PreClosePrice;
        data.HighPrice = pMarketData->HighestPrice;
        data.LowPrice = pMarketData->LowestPrice;
        data.UpperLimitPrice = pMarketData->UpperLimitPrice;
        data.LowerLimitPrice = pMarketData->LowerLimitPrice;
        data.Bids[0] = {pMarketData->BidPrice1, static_cast<double>(pMarketData->BidVolume1)};
        data.Bids[1] = {pMarketData->BidPrice2, static_cast<double>(pMarketData->BidVolume2)};
        data.Bids[2] = {pMarketData->BidPrice3, static_cast<double>(pMarketData->BidVolume3)};
        data.Bids[3] = {pMarketData->BidPrice4, static_cast<double>(pMarketData->BidVolume4)};
        data.Bids[4] = {pMarketData->BidPrice5, static_cast<double>(pMarketData->BidVolume5)};
        data.Bids[5] = {pMarketData->BidPrice6, static_cast<double>(pMarketData->BidVolume6)};
        data.Bids[6] = {pMarketData->BidPrice7, static_cast<double>(pMarketData->BidVolume7)};
        data.Bids[7] = {pMarketData->BidPrice8, static_cast<double>(pMarketData->BidVolume8)};
        data.Bids[8] = {pMarketData->BidPrice9, static_cast<double>(pMarketData->BidVolume9)};
        data.Bids[9] = {pMarketData->BidPrice10, static_cast<double>(pMarketData->BidVolume10)};
        data.Asks[0] = {pMarketData->AskPrice1, static_cast<double>(pMarketData->AskVolume1)};
        data.Asks[1] = {pMarketData->AskPrice2, static_cast<double>(pMarketData->AskVolume2)};
        data.Asks[2] = {pMarketData->AskPrice3, static_cast<double>(pMarketData->AskVolume3)};
        data.Asks[3] = {pMarketData->AskPrice4, static_cast<double>(pMarketData->AskVolume4)};
        data.Asks[4] = {pMarketData->AskPrice5, static_cast<double>(pMarketData->AskVolume5)};
        data.Asks[5] = {pMarketData->AskPrice6, static_cast<double>(pMarketData->AskVolume6)};
        data.Asks[6] = {pMarketData->AskPrice7, static_cast<double>(pMarketData->AskVolume7)};
        data.Asks[7] = {pMarketData->AskPrice8, static_cast<double>(pMarketData->AskVolume8)};
        data.Asks[8] = {pMarketData->AskPrice9, static_cast<double>(pMarketData->AskVolume9)};
        data.Asks[9] = {pMarketData->AskPrice10, static_cast<double>(pMarketData->AskVolume10)};
        data.RecvMarketTime = recvMarketTime;
        if(!m_SZESnapShotQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::OnRtnMarketData Push msg to Queue failed");
            log_sze_snapshot(data, fmtlog::ERR);
        }
        else
        {
            log_sze_snapshot(data);
        }
    }
}

void ToraL2MarketGateWay::OnRtnIndex(TORALEV2API::CTORATstpLev2IndexField *pIndex)
{
    Message::EExchange exchange;
    const char* prefix = nullptr;
    if(!ToraL2Exchange(pIndex->ExchangeID, exchange, prefix))
    {
        return;
    }

    const uint64_t recvMarketTime = TimeUtil::GetTimeNs();
    if(exchange == Message::EExchange::SSE)
    {
        Message::TSSEIndex data;
        memset(&data, 0, sizeof(data));
        if(!FormatToraL2Symbol(data.Symbol, prefix, pIndex->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.Header.SendTime = pIndex->DataTimeStamp;
        data.QuoteUpdateTime = pIndex->DataTimeStamp;
        data.PrevClose = pIndex->PreCloseIndex;
        data.OpenPrice = pIndex->OpenIndex;
        data.HighPrice = pIndex->HighIndex;
        data.LowPrice = pIndex->LowIndex;
        data.LastPrice = pIndex->LastIndex;
        data.TotalValue = pIndex->Turnover;
        data.TotalVolume = pIndex->TotalVolumeTraded;
        data.ClosePrice = pIndex->CloseIndex;
        data.RecvMarketTime = recvMarketTime;
    }
    else
    {
        Message::TSZEIndex data;
        memset(&data, 0, sizeof(data));
        if(!FormatToraL2Symbol(data.Header.Symbol, prefix, pIndex->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.Header.QuoteUpdateTime = pIndex->DataTimeStamp;
        data.TradesNumber = 0;
        data.TotalVolume = pIndex->TotalVolumeTraded;
        data.TotolValue = pIndex->Turnover;
        data.LastPrice = pIndex->LastIndex;
        data.PrevClose = pIndex->PreCloseIndex;
        data.OpenPrice = pIndex->OpenIndex;
        data.HighPrice = pIndex->HighIndex;
        data.LowPrice = pIndex->LowIndex;
        data.ClosePrice = pIndex->CloseIndex;
        data.RecvMarketTime = recvMarketTime;
    }
}

void ToraL2MarketGateWay::OnRtnTransaction(TORALEV2API::CTORATstpLev2TransactionField *pTransaction)
{
    if(pTransaction == nullptr)
    {
        return;
    }

    Message::EExchange exchange;
    const char* prefix = nullptr;
    if(!ToraL2Exchange(pTransaction->ExchangeID, exchange, prefix))
    {
        return;
    }

    const uint64_t recvMarketTime = TimeUtil::GetTimeNs();
    if(exchange == Message::EExchange::SSE)
    {
        Message::TSSETickTrade data = {};
        if(!FormatToraL2Symbol(data.Symbol, prefix, pTransaction->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.TradeIndex = static_cast<uint32_t>(pTransaction->SubSeq);
        data.ChannelID = static_cast<uint32_t>(pTransaction->MainSeq);
        data.TradeTime = pTransaction->TradeTime;
        data.TradePrice = pTransaction->TradePrice;
        data.TradeVolume = pTransaction->TradeVolume;
        data.TradeBuyNo = pTransaction->BuyNo;
        data.TradeSellNo = pTransaction->SellNo;
        data.TradeBSFlag = static_cast<char>(pTransaction->TradeBSFlag);
        data.BizIndex = pTransaction->BizIndex;
        data.RecvMarketTime = recvMarketTime;
        if(!m_SSETickTradeQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::OnRtnTransaction Push msg to Queue failed");
            log_sse_ticktrade(data, fmtlog::ERR);
        }
        else
        {
            log_sse_ticktrade(data);
        }
    }
    else
    {
        Message::TSZETickTrade data = {};
        if(!FormatToraL2Symbol(data.Header.Symbol, prefix, pTransaction->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.Header.QuoteUpdateTime = pTransaction->TradeTime;
        data.Header.ChannelNo = static_cast<uint16_t>(pTransaction->MainSeq);
        data.Header.SequenceNum = pTransaction->SubSeq;
        data.TradeBuyNo = pTransaction->BuyNo;
        data.TradeSellNo = pTransaction->SellNo;
        data.TradePrice = pTransaction->TradePrice;
        data.TradeVolume = pTransaction->TradeVolume;
        data.ExecType = static_cast<char>(pTransaction->ExecType);
        data.RecvMarketTime = recvMarketTime;
        if(!m_SZETickTradeQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::OnRtnTransaction Push msg to Queue failed");
            log_sze_ticktrade(data, fmtlog::ERR);
        }
        else
        {
            log_sze_ticktrade(data);
        }
    }
}

void ToraL2MarketGateWay::OnRtnOrderDetail(TORALEV2API::CTORATstpLev2OrderDetailField *pOrderDetail)
{
    if(pOrderDetail == nullptr)
    {
        return;
    }

    Message::EExchange exchange;
    const char* prefix = nullptr;
    if(!ToraL2Exchange(pOrderDetail->ExchangeID, exchange, prefix))
    {
        return;
    }

    const uint64_t recvMarketTime = TimeUtil::GetTimeNs();
    if(exchange == Message::EExchange::SSE)
    {
        Message::TSSETickOrder data = {};
        if(!FormatToraL2Symbol(data.Symbol, prefix, pOrderDetail->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.OrderIndex = static_cast<uint32_t>(pOrderDetail->SubSeq);
        data.ChannelID = static_cast<uint32_t>(pOrderDetail->MainSeq);
        data.OrderTime = pOrderDetail->OrderTime;
        data.OrderType = static_cast<char>(pOrderDetail->OrderType);
        data.OrderNo = pOrderDetail->OrderNO;
        data.OrderPrice = pOrderDetail->Price;
        data.Balance = pOrderDetail->Volume;
        data.OrderBSFlag = static_cast<char>(pOrderDetail->Side);
        data.BizIndex = pOrderDetail->BizIndex;
        data.RecvMarketTime = recvMarketTime;
        if(!m_SSETickOrderQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::OnRtnOrderDetail Push msg to Queue failed");
            log_sse_tickorder(data, fmtlog::ERR);
        }
        else
        {
            log_sse_tickorder(data);
        }
    }
    else
    {
        Message::TSZETickOrder data = {};
        if(!FormatToraL2Symbol(data.Header.Symbol, prefix, pOrderDetail->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.Header.QuoteUpdateTime = pOrderDetail->OrderTime;
        data.Header.ChannelNo = static_cast<uint16_t>(pOrderDetail->MainSeq);
        data.Header.SequenceNum = pOrderDetail->SubSeq;
        data.Price = pOrderDetail->Price;
        data.Volume = pOrderDetail->Volume;
        data.Side = static_cast<char>(pOrderDetail->Side);
        data.OrderType = static_cast<char>(pOrderDetail->OrderType);
        data.RecvMarketTime = recvMarketTime;
        if(!m_SZETickOrderQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "ToraL2MarketGateWay::OnRtnOrderDetail Push msg to Queue failed");
            log_sze_tickorder(data, fmtlog::ERR);
        }
        else
        {
            log_sze_tickorder(data);
        }
    }
}

void ToraL2MarketGateWay::OnRtnPHMarketData(TORALEV2API::CTORATstpLev2PHMarketDataField *pPHMarketData, const int FirstLevelBuyNum, const int FirstLevelBuyOrderVolumes[], const int FirstLevelSellNum, const int FirstLevelSellOrderVolumes[])
{

}

void ToraL2MarketGateWay::OnRtnPHTransaction(TORALEV2API::CTORATstpLev2PHTransactionField *pTransaction)
{

}

void ToraL2MarketGateWay::OnRtnResendTransaction(TORALEV2API::CTORATstpLev2ResendTransactionField *pTransaction)
{

}

void ToraL2MarketGateWay::OnRtnResendOrderDetail(TORALEV2API::CTORATstpLev2ResendOrderDetailField *pOrderDetail)
{

}

void ToraL2MarketGateWay::OnRtnXTSMarketData(TORALEV2API::CTORATstpLev2XTSMarketDataField *pMarketData, const int FirstLevelBuyNum, const int FirstLevelBuyOrderVolumes[], const int FirstLevelSellNum, const int FirstLevelSellOrderVolumes[])
{

}

void ToraL2MarketGateWay::OnRtnXTSTick(TORALEV2API::CTORATstpLev2XTSTickField *pTick)
{

}

void ToraL2MarketGateWay::OnRtnNGTSTick(TORALEV2API::CTORATstpLev2NGTSTickField *pTick)
{
}

void ToraL2MarketGateWay::OnRtnBondMarketData(TORALEV2API::CTORATstpLev2BondMarketDataField *pMarketData, const int FirstLevelBuyNum, const int FirstLevelBuyOrderVolumes[], const int FirstLevelSellNum, const int FirstLevelSellOrderVolumes[])
{
}

void ToraL2MarketGateWay::OnRtnBondTransaction(TORALEV2API::CTORATstpLev2BondTransactionField *pTransaction)
{
}

void ToraL2MarketGateWay::OnRtnBondOrderDetail(TORALEV2API::CTORATstpLev2BondOrderDetailField *pOrderDetail)
{
}

