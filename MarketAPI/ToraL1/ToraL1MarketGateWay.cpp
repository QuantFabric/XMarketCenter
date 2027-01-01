#include "ToraL1MarketGateWay.h"
#include "XPluginEngine.hpp"

CreateObjectFunc(ToraL1MarketGateWay);

static bool ToraL1Exchange(int exchangeID, Message::EExchange& exchange, const char*& prefix)
{
    if(exchangeID == TORALEV1API::TORA_TSTP_EXD_SSE)
    {
        exchange = Message::EExchange::SSE;
        prefix = "SH";
        return true;
    }
    if(exchangeID == TORALEV1API::TORA_TSTP_EXD_SZSE)
    {
        exchange = Message::EExchange::SZE;
        prefix = "SZ";
        return true;
    }
    return false;
}

template<size_t N>
static bool FormatToraL1Symbol(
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

static uint32_t ToraL1MarketTime(const char* updateTime, int millisecond)
{
    if(updateTime == nullptr || strnlen(updateTime, 9) != 8 ||
       millisecond < 0 || millisecond > 999 ||
       updateTime[2] != ':' || updateTime[5] != ':')
    {
        return 0;
    }

    const int digitIndexes[] = {0, 1, 3, 4, 6, 7};
    for(int index : digitIndexes)
    {
        if(updateTime[index] < '0' || updateTime[index] > '9')
        {
            return 0;
        }
    }

    const int hour = (updateTime[0] - '0') * 10 + updateTime[1] - '0';
    const int minute = (updateTime[3] - '0') * 10 + updateTime[4] - '0';
    const int second = (updateTime[6] - '0') * 10 + updateTime[7] - '0';
    if(hour > 23 || minute > 59 || second > 59)
    {
        return 0;
    }

    return static_cast<uint32_t>(
        (hour * 10000 + minute * 100 + second) * 1000 + millisecond);
}

ToraL1MarketGateWay::ToraL1MarketGateWay()
{
    m_pMdAPI = NULL;
}

ToraL1MarketGateWay::~ToraL1MarketGateWay()
{
    if(m_pMdAPI != NULL)
    {
        m_pMdAPI->Release();
    }
}

bool ToraL1MarketGateWay::LoadAPIConfig()
{
    std::string errorBuffer;
    if(ConfigUtil::LoadToraMarketConfig(m_MarketCenterConfig.APIConfig.c_str(), m_ToraMarketConfig, errorBuffer))
    {
        FMTLOG(fmtlog::INF,
               "ToraL1MarketGateWay::LoadAPIConfig success, Config:{} FrontAddr:{} Multicast:{} InterfaceIP:{} DeriveFrontAddr:{} DeriveInterfaceIP:{} CPUSET:{}",
               m_MarketCenterConfig.APIConfig, m_ToraMarketConfig.FrontAddr,
               m_ToraMarketConfig.Multicast, m_ToraMarketConfig.InterfaceIP,
               m_ToraMarketConfig.DeriveFrontAddr, m_ToraMarketConfig.DeriveInterfaceIP,
               m_ToraMarketConfig.CPUSET);
        CreateSHMQueue();
    }
    else
    {
        FMTLOG(fmtlog::ERR, "ToraL1MarketGateWay::LoadAPIConfig failed, Config:{} Error:{}", m_MarketCenterConfig.APIConfig, errorBuffer);
        return false;
    }

    return true;
}

void ToraL1MarketGateWay::Run()
{
    if(m_ToraMarketConfig.Multicast)
    {
        // 创建行情API实例
        m_pMdAPI = TORALEV1API::CTORATstpXMdApi::CreateTstpXMdApi(TORALEV1API::TORA_TSTP_MST_MCAST, TORALEV1API::TORA_TSTP_MST_MCAST);
        // 注册事件类
        m_pMdAPI->RegisterSpi(this);
        m_pMdAPI->RegisterMulticast(const_cast<char *>(m_ToraMarketConfig.FrontAddr.c_str()), const_cast<char *>(m_ToraMarketConfig.InterfaceIP.c_str()), NULL);
        if(!m_ToraMarketConfig.DeriveFrontAddr.empty())
        {
            m_pMdAPI->RegisterDeriveMulticast(const_cast<char *>(m_ToraMarketConfig.DeriveFrontAddr.c_str()), const_cast<char *>(m_ToraMarketConfig.DeriveInterfaceIP.c_str()), NULL);
        }
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::Run RegisterMulticast FrontAddr:{} InterfaceIP:{} DeriveFrontAddress:{} DeriveInterfaceIP:{}", 
                m_ToraMarketConfig.FrontAddr, m_ToraMarketConfig.InterfaceIP, m_ToraMarketConfig.DeriveFrontAddr, m_ToraMarketConfig.DeriveInterfaceIP);
    }
    else
    {
        // 创建行情API实例
        m_pMdAPI = TORALEV1API::CTORATstpXMdApi::CreateTstpXMdApi(TORALEV1API::TORA_TSTP_MST_TCP, TORALEV1API::TORA_TSTP_MST_TCP);
        // 注册事件类
        m_pMdAPI->RegisterSpi(this);
        m_pMdAPI->RegisterFront(const_cast<char *>(m_ToraMarketConfig.FrontAddr.c_str()));
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::Run RegisterFront FrontAddr:{} CPUSET:{}", m_ToraMarketConfig.FrontAddr, m_ToraMarketConfig.CPUSET);
    }
    m_pMdAPI->Init(m_ToraMarketConfig.CPUSET.c_str());
    // 等到线程退出
    m_pMdAPI->Join();
}

void ToraL1MarketGateWay::GetCommitID(std::string& CommitID, std::string& UtilsCommitID)
{
    CommitID = SO_COMMITID;
    UtilsCommitID = SO_UTILS_COMMITID;
}

void ToraL1MarketGateWay::GetAPIVersion(std::string& APIVersion)
{
    APIVersion = TORA_LEVEL1_API_VERSION;
}

void ToraL1MarketGateWay::CreateSHMQueue()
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
    FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::LoadTickerList SHTickerCount:{} SZTickerCount:{}", SHTickerCount, SZTickerCount);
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
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::SHMSPSCQueue Create successed, SSESnapShot:{}", SSESnapShot);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "ToraL1MarketGateWay::SHMSPSCQueue Create failed, SSESnapShot:{}", SSESnapShot);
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
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::SHMSPSCQueue Create successed, SZESnapShot:{}", SZESnapShot);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "ToraL1MarketGateWay::SHMSPSCQueue Create failed, SZESnapShot:{}", SZESnapShot);
    }
}

void ToraL1MarketGateWay::SubscribeMarketData(uint32_t mode)
{
    if(0 == mode)
    {
        char* sub_arr[1];
        sub_arr[0] = (char*)"00000000";//全市场订阅
        char exchange_id = 0;
        int ret = m_pMdAPI->SubscribeMarketData(sub_arr, 1, exchange_id);
        if (ret != 0)
        {
            FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::SubscribeMarketData, ret:{}", ret);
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
            int ret = m_pMdAPI->SubscribeMarketData(SHTickerArray, SHTickers.size(), TORALEV1API::TORA_TSTP_EXD_SSE);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::SubscribeMarketData, ret:{}", ret);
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
            int ret = m_pMdAPI->SubscribeMarketData(SZTickerArray, SZTickers.size(), TORALEV1API::TORA_TSTP_EXD_SZSE);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::SubscribeMarketData, ret:{}", ret);
            }
            for(int i = 0; i < SZTickers.size(); i++)
            {
                delete SZTickerArray[i];
                SZTickerArray[i] = NULL;
            }
            delete SZTickerArray;
            SZTickerArray = NULL;
        }

        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::SubscribeMarketData SH:{} SZ:{}", SHTickers.size(), SZTickers.size());
    }
}

void ToraL1MarketGateWay::SubscribeRapidMarketData(uint32_t mode)
{
    if(0 == mode)
    {
        char* sub_arr[1];
        sub_arr[0] = (char*)"00000000";//全市场订阅
        char exchange_id = 0;
        int ret = m_pMdAPI->SubscribeRapidMarketData(sub_arr, 1, exchange_id);
        if (ret != 0)
        {
            FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::SubscribeRapidMarketData, ret:{}", ret);
        }
    }
    else
    {
        std::vector<std::string> SHTickers, SZTickers, BJTickers, HKTickers;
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
            else if(it.second.ExchangeID == "BJ")
            {
                BJTickers.push_back(it.second.Ticker);
            }
            else if(it.second.ExchangeID == "HK")
            {
                HKTickers.push_back(it.second.Ticker);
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

            int ret = m_pMdAPI->SubscribeRapidMarketData(SHTickerArray, SHTickers.size(), TORALEV1API::TORA_TSTP_EXD_SSE);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::SubscribeRapidMarketData, ret:{}", ret);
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
            int ret = m_pMdAPI->SubscribeRapidMarketData(SZTickerArray, SZTickers.size(), TORALEV1API::TORA_TSTP_EXD_SZSE);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::SubscribeRapidMarketData, ret:{}", ret);
            }
            for(int i = 0; i < SZTickers.size(); i++)
            {
                delete SZTickerArray[i];
                SZTickerArray[i] = NULL;
            }
            delete SZTickerArray;
            SZTickerArray = NULL;
        }

        if(BJTickers.size() > 0)
        {
            char** BJTickerArray = new char*[BJTickers.size()];
            for(int i = 0; i < BJTickers.size(); i++)
            {
                BJTickerArray[i] = new char[8];
                memcpy(BJTickerArray[i], BJTickers.at(i).c_str() + 2, 6);
            }
            int ret = m_pMdAPI->SubscribeRapidMarketData(BJTickerArray, BJTickers.size(), TORALEV1API::TORA_TSTP_EXD_BSE);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::SubscribeRapidMarketData, ret:{}", ret);
            }
            for(int i = 0; i < BJTickers.size(); i++)
            {
                delete BJTickerArray[i];
                BJTickerArray[i] = NULL;
            }
            delete BJTickerArray;
            BJTickerArray = NULL;
        }

        if(HKTickers.size() > 0)
        {
            char** HKTickerArray = new char*[HKTickers.size()];
            for(int i = 0; i < HKTickers.size(); i++)
            {
                HKTickerArray[i] = new char[8];
                memcpy(HKTickerArray[i], HKTickers.at(i).c_str() + 2, 6);
            }
            int ret = m_pMdAPI->SubscribeRapidMarketData(HKTickerArray, HKTickers.size(), TORALEV1API::TORA_TSTP_EXD_HK);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::SubscribeRapidMarketData, ret:{}", ret);
            }
            for(int i = 0; i < HKTickers.size(); i++)
            {
                delete HKTickerArray[i];
                HKTickerArray[i] = NULL;
            }
            delete HKTickerArray;
            HKTickerArray = NULL;
        }

        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::SubscribeRapidMarketData SH:{} SZ:{} BJ:{} HK:{}", 
                SHTickers.size(), SZTickers.size(), BJTickers.size(), HKTickers.size());
    }
}

void ToraL1MarketGateWay::OnFrontConnected()
{
    FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnFrontConnected FrontAddr:{}", m_ToraMarketConfig.FrontAddr);
    TORALEV1API::CTORATstpReqUserLoginField loginReq;
    memset(&loginReq, 0, sizeof(loginReq));
    static int requestID = 0;
    int rt = m_pMdAPI->ReqUserLogin(&loginReq, requestID++);
    if (!rt)
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::ReqUserLogin successed");
    else
        FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::ReqUserLogin failed, ret:{}", rt);
}

void ToraL1MarketGateWay::OnFrontDisconnected(int nReason)
{
    FMTLOG(fmtlog::ERR, "ToraL1MarketGateWay::OnFrontDisconnected, ErrorCode:{:#X}", nReason);
}

void ToraL1MarketGateWay::OnRspGetConnectionInfo(TORALEV1API::CTORATstpConnectionInfoField *pConnectionInfoField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID)
{

}

void ToraL1MarketGateWay::OnRspUserLogin(TORALEV1API::CTORATstpRspUserLoginField *pRspUserLoginField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID)
{
    char buffer[256] = {0};
    StringUtil::CodeConvert(pRspInfoField->ErrorMsg, sizeof(pRspInfoField->ErrorMsg), buffer,
                            sizeof(buffer), "gb2312", "utf-8");
    FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspUserLogin, LogInAccount:{} SystemName:{} TradingDay:{} UserName:{} ErrorID:{} ErrorMsg:{}", 
            pRspUserLoginField->LogInAccount, pRspUserLoginField->SystemName, pRspUserLoginField->TradingDay, pRspUserLoginField->UserName, 
            pRspInfoField->ErrorID, buffer);
    if(pRspInfoField->ErrorID == 0)
    {
        if(m_ToraMarketConfig.DeriveFrontAddr.size() > 5)
        {
            SubscribeRapidMarketData(1);
            // SubscribeRapidMarketData(0); // 全市场订阅
        }
        else
        {
            SubscribeMarketData(1);
            // SubscribeMarketData(0); // 全市场订阅
        }
    }
}

void ToraL1MarketGateWay::OnRspUserLogout(TORALEV1API::CTORATstpUserLogoutField *pUserLogoutField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID)
{
    char buffer[256] = {0};
    StringUtil::CodeConvert(pRspInfoField->ErrorMsg, sizeof(pRspInfoField->ErrorMsg), buffer,
                            sizeof(buffer), "gb2312", "utf-8");
    FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspUserLogout, UserID:{} ErrorID:{} ErrorMsg:{}", 
            pUserLogoutField->UserID, pRspInfoField->ErrorID, buffer);
}

void ToraL1MarketGateWay::OnRspSubMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    char buffer[256] = {0};
    StringUtil::CodeConvert(pRspInfoField->ErrorMsg, sizeof(pRspInfoField->ErrorMsg), buffer,
                            sizeof(buffer), "gb2312", "utf-8");
    FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspSubMarketData, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
            pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, buffer);
}

void ToraL1MarketGateWay::OnRspUnSubMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    char buffer[256] = {0};
    StringUtil::CodeConvert(pRspInfoField->ErrorMsg, sizeof(pRspInfoField->ErrorMsg), buffer,
                            sizeof(buffer), "gb2312", "utf-8");
    FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspUnSubMarketData, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
            pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, buffer);
}

void ToraL1MarketGateWay::OnRspSubPHMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    char buffer[256] = {0};
    StringUtil::CodeConvert(pRspInfoField->ErrorMsg, sizeof(pRspInfoField->ErrorMsg), buffer,
                            sizeof(buffer), "gb2312", "utf-8");
    FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspSubPHMarketData, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
            pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, buffer);
}

void ToraL1MarketGateWay::OnRspUnSubPHMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    char buffer[256] = {0};
    StringUtil::CodeConvert(pRspInfoField->ErrorMsg, sizeof(pRspInfoField->ErrorMsg), buffer,
                            sizeof(buffer), "gb2312", "utf-8");
    FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspUnSubPHMarketData, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
            pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, buffer);
}

void ToraL1MarketGateWay::OnRspSubSpecialMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    if(pRspInfoField->ErrorID == 0)
    {
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspSubSpecialMarketData, ExchangeID:{} SecurityID:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspSubSpecialMarketData, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, pRspInfoField->ErrorMsg);
    }
}

void ToraL1MarketGateWay::OnRspUnSubSpecialMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    if(pRspInfoField->ErrorID == 0)
    {
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspUnSubSpecialMarketData, ExchangeID:{} SecurityID:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspUnSubSpecialMarketData, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, pRspInfoField->ErrorMsg);
    }
}

void ToraL1MarketGateWay::OnRspSubSimplifyMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    if(pRspInfoField->ErrorID == 0)
    {
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspSubSimplifyMarketData, ExchangeID:{} SecurityID:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspSubSimplifyMarketData, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, pRspInfoField->ErrorMsg);
    }
}

void ToraL1MarketGateWay::OnRspUnSubSimplifyMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    if(pRspInfoField->ErrorID == 0)
    {
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspUnSubSimplifyMarketData, ExchangeID:{} SecurityID:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspUnSubSimplifyMarketData, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, pRspInfoField->ErrorMsg);
    }
}

void ToraL1MarketGateWay::OnRspSubSecurityStatus(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    if(pRspInfoField->ErrorID == 0)
    {
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspSubSecurityStatus, ExchangeID:{} SecurityID:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspSubSecurityStatus, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, pRspInfoField->ErrorMsg);
    }
}

void ToraL1MarketGateWay::OnRspUnSubSecurityStatus(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    if(pRspInfoField->ErrorID == 0)
    {
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspUnSubSecurityStatus, ExchangeID:{} SecurityID:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspUnSubSecurityStatus, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
                pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, pRspInfoField->ErrorMsg);
    }
}

void ToraL1MarketGateWay::OnRspSubMarketStatus(TORALEV1API::CTORATstpSpecificMarketField *pSpecificMarketField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    if(pRspInfoField->ErrorID == 0)
    {
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspSubMarketStatus, MarketID:{}", pSpecificMarketField->MarketID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspSubMarketStatus, MarketID:{} ErrorID:{} ErrorMsg:{}", 
                pSpecificMarketField->MarketID, pRspInfoField->ErrorID, pRspInfoField->ErrorMsg);
    }
}

void ToraL1MarketGateWay::OnRspUnSubMarketStatus(TORALEV1API::CTORATstpSpecificMarketField *pSpecificMarketField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    if(pRspInfoField->ErrorID == 0)
    {
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspUnSubMarketStatus, MarketID:{}", pSpecificMarketField->MarketID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspUnSubMarketStatus, MarketID:{}ErrorID:{} ErrorMsg:{}", 
                pSpecificMarketField->MarketID, pRspInfoField->ErrorID, pRspInfoField->ErrorMsg);
    }
}

void ToraL1MarketGateWay::OnRspSubImcParams(TORALEV1API::CTORATstpSpecificMarketField *pSpecificMarketField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    if(pRspInfoField->ErrorID == 0)
    {
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspSubImcParams, MarketID:{}", pSpecificMarketField->MarketID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspSubImcParams, MarketID:{} ErrorID:{} ErrorMsg:{}", 
                pSpecificMarketField->MarketID, pRspInfoField->ErrorID, pRspInfoField->ErrorMsg);
    }
}

void ToraL1MarketGateWay::OnRspUnSubImcParams(TORALEV1API::CTORATstpSpecificMarketField *pSpecificMarketField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    if(pRspInfoField->ErrorID == 0)
    {
        FMTLOG(fmtlog::INF, "ToraL1MarketGateWay::OnRspUnSubImcParams, MarketID:{}", pSpecificMarketField->MarketID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspUnSubImcParams, MarketID:{} ErrorID:{} ErrorMsg:{}", 
                pSpecificMarketField->MarketID, pRspInfoField->ErrorID, pRspInfoField->ErrorMsg);
    }
}

void ToraL1MarketGateWay::OnRspInquiryMarketDataMirror(TORALEV1API::CTORATstpMarketDataField *pMarketDataField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID, bool bIsLast)
{

}

void ToraL1MarketGateWay::OnRspInquiryPHMarketDataMirror(TORALEV1API::CTORATstpPHMarketDataField *pPHMarketDataField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID, bool bIsLast)
{

}

void ToraL1MarketGateWay::OnRspInquirySpecialMarketDataMirror(TORALEV1API::CTORATstpSpecialMarketDataField *pMarketDataField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID, bool bIsLast)
{

}

void ToraL1MarketGateWay::OnRtnMarketData(TORALEV1API::CTORATstpMarketDataField *pMarketDataField)
{
    if(pMarketDataField == nullptr)
    {
        return;
    }

    Message::EExchange exchange;
    const char* prefix = nullptr;
    if(!ToraL1Exchange(pMarketDataField->ExchangeID, exchange, prefix))
    {
        return;
    }

    const uint64_t recvMarketTime = TimeUtil::GetTimeNs();
    const uint32_t marketTime = ToraL1MarketTime(
        pMarketDataField->UpdateTime, pMarketDataField->UpdateMillisec);
    if(exchange == Message::EExchange::SSE)
    {
        Message::TSSESnapShot data = {};
        if(!FormatToraL1Symbol(data.Symbol, prefix, pMarketDataField->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.Header.SendTime = marketTime;
        data.QuoteUpdateTime = marketTime;
        data.LastPrice = pMarketDataField->LastPrice;
        data.TotalVolume = pMarketDataField->Volume;
        data.TotalValue = pMarketDataField->Turnover;
        data.TradesNumber = static_cast<uint32_t>(pMarketDataField->TradingCount);
        data.OpenPrice = pMarketDataField->OpenPrice;
        data.ClosePrice = pMarketDataField->ClosePrice;
        data.PrevClose = pMarketDataField->PreClosePrice;
        data.HighPrice = pMarketDataField->HighestPrice;
        data.LowPrice = pMarketDataField->LowestPrice;
        data.BidDepth = 5;
        data.AskDepth = 5;
        data.Bids[0] = {pMarketDataField->BidPrice1, static_cast<double>(pMarketDataField->BidVolume1)};
        data.Bids[1] = {pMarketDataField->BidPrice2, static_cast<double>(pMarketDataField->BidVolume2)};
        data.Bids[2] = {pMarketDataField->BidPrice3, static_cast<double>(pMarketDataField->BidVolume3)};
        data.Bids[3] = {pMarketDataField->BidPrice4, static_cast<double>(pMarketDataField->BidVolume4)};
        data.Bids[4] = {pMarketDataField->BidPrice5, static_cast<double>(pMarketDataField->BidVolume5)};
        data.Asks[0] = {pMarketDataField->AskPrice1, static_cast<double>(pMarketDataField->AskVolume1)};
        data.Asks[1] = {pMarketDataField->AskPrice2, static_cast<double>(pMarketDataField->AskVolume2)};
        data.Asks[2] = {pMarketDataField->AskPrice3, static_cast<double>(pMarketDataField->AskVolume3)};
        data.Asks[3] = {pMarketDataField->AskPrice4, static_cast<double>(pMarketDataField->AskVolume4)};
        data.Asks[4] = {pMarketDataField->AskPrice5, static_cast<double>(pMarketDataField->AskVolume5)};
        data.RecvMarketTime = recvMarketTime;
        if(!m_SSESnapShotQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "ToraL1MarketGateWay::OnRtnMarketData Push msg to Queue failed");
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
        if(!FormatToraL1Symbol(data.Header.Symbol, prefix, pMarketDataField->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.Header.QuoteUpdateTime = marketTime;
        data.LastPrice = pMarketDataField->LastPrice;
        data.TotalVolume = pMarketDataField->Volume;
        data.TotalValue = pMarketDataField->Turnover;
        data.TradesNumber = pMarketDataField->TradingCount;
        data.OpenPrice = pMarketDataField->OpenPrice;
        data.ClosePrice = pMarketDataField->ClosePrice;
        data.PrevClose = pMarketDataField->PreClosePrice;
        data.HighPrice = pMarketDataField->HighestPrice;
        data.LowPrice = pMarketDataField->LowestPrice;
        data.UpperLimitPrice = pMarketDataField->UpperLimitPrice;
        data.LowerLimitPrice = pMarketDataField->LowerLimitPrice;
        data.Bids[0] = {pMarketDataField->BidPrice1, static_cast<double>(pMarketDataField->BidVolume1)};
        data.Bids[1] = {pMarketDataField->BidPrice2, static_cast<double>(pMarketDataField->BidVolume2)};
        data.Bids[2] = {pMarketDataField->BidPrice3, static_cast<double>(pMarketDataField->BidVolume3)};
        data.Bids[3] = {pMarketDataField->BidPrice4, static_cast<double>(pMarketDataField->BidVolume4)};
        data.Bids[4] = {pMarketDataField->BidPrice5, static_cast<double>(pMarketDataField->BidVolume5)};
        data.Asks[0] = {pMarketDataField->AskPrice1, static_cast<double>(pMarketDataField->AskVolume1)};
        data.Asks[1] = {pMarketDataField->AskPrice2, static_cast<double>(pMarketDataField->AskVolume2)};
        data.Asks[2] = {pMarketDataField->AskPrice3, static_cast<double>(pMarketDataField->AskVolume3)};
        data.Asks[3] = {pMarketDataField->AskPrice4, static_cast<double>(pMarketDataField->AskVolume4)};
        data.Asks[4] = {pMarketDataField->AskPrice5, static_cast<double>(pMarketDataField->AskVolume5)};
        data.RecvMarketTime = recvMarketTime;
        if(!m_SZESnapShotQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "ToraL1MarketGateWay::OnRtnMarketData Push msg to Queue failed");
            log_sze_snapshot(data, fmtlog::ERR);
        }
        else
        {
            log_sze_snapshot(data);
        }
    }
}

void ToraL1MarketGateWay::OnRtnPHMarketData(TORALEV1API::CTORATstpPHMarketDataField *pPHMarketDataField)
{

}

void ToraL1MarketGateWay::OnRtnSpecialMarketData(TORALEV1API::CTORATstpSpecialMarketDataField *pSpecialMarketDataField)
{

}

void ToraL1MarketGateWay::OnRtnSimplifyMarketData(TORALEV1API::CTORATstpSimplifyMarketDataField *pSimplifyMarketDataField)
{

}

void ToraL1MarketGateWay::OnRtnSecurityStatus(TORALEV1API::CTORATstpSecurityStatusField *pSecurityStatusField)
{

}

void ToraL1MarketGateWay::OnRtnMarketStatus(TORALEV1API::CTORATstpMarketStatusField *pMarketStatusField)
{

}

void ToraL1MarketGateWay::OnRspSubRapidMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    char buffer[256] = {0};
    StringUtil::CodeConvert(pRspInfoField->ErrorMsg, sizeof(pRspInfoField->ErrorMsg), buffer,
                            sizeof(buffer), "gb2312", "utf-8");
    FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspSubRapidMarketData, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
            pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, buffer);
}

void ToraL1MarketGateWay::OnRspUnSubRapidMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField)
{
    char buffer[256] = {0};
    StringUtil::CodeConvert(pRspInfoField->ErrorMsg, sizeof(pRspInfoField->ErrorMsg), buffer,
                            sizeof(buffer), "gb2312", "utf-8");
    FMTLOG(fmtlog::WRN, "ToraL1MarketGateWay::OnRspUnSubRapidMarketData, ExchangeID:{} SecurityID:{} ErrorID:{} ErrorMsg:{}", 
            pSpecificSecurityField->ExchangeID, pSpecificSecurityField->SecurityID, pRspInfoField->ErrorID, buffer);
}

void ToraL1MarketGateWay::OnRtnRapidMarketData(TORALEV1API::CTORATstpRapidMarketDataField *pMarketDataField)
{
    if(pMarketDataField == nullptr)
    {
        return;
    }

    Message::EExchange exchange;
    const char* prefix = nullptr;
    if(!ToraL1Exchange(pMarketDataField->ExchangeID, exchange, prefix))
    {
        return;
    }

    const uint64_t recvMarketTime = TimeUtil::GetTimeNs();
    const uint32_t marketTime = pMarketDataField->DataTimeStamp < 0
                                    ? 0
                                    : static_cast<uint32_t>(pMarketDataField->DataTimeStamp);
    if(exchange == Message::EExchange::SSE)
    {
        Message::TSSESnapShot data = {};
        if(!FormatToraL1Symbol(data.Symbol, prefix, pMarketDataField->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.Header.SendTime = marketTime;
        data.QuoteUpdateTime = marketTime;
        data.LastPrice = pMarketDataField->LastPrice;
        data.TotalVolume = pMarketDataField->TotalVolumeTrade;
        data.TotalValue = pMarketDataField->TotalValueTrade;
        data.TradesNumber = static_cast<uint32_t>(pMarketDataField->NumTrades);
        data.OpenPrice = pMarketDataField->OpenPrice;
        data.ClosePrice = pMarketDataField->ClosePrice;
        data.PrevClose = pMarketDataField->PreClosePrice;
        data.HighPrice = pMarketDataField->HighestPrice;
        data.LowPrice = pMarketDataField->LowestPrice;
        data.BidDepth = 10;
        data.AskDepth = 10;
        data.Bids[0] = {pMarketDataField->BidPrice1, static_cast<double>(pMarketDataField->BidVolume1)};
        data.Bids[1] = {pMarketDataField->BidPrice2, static_cast<double>(pMarketDataField->BidVolume2)};
        data.Bids[2] = {pMarketDataField->BidPrice3, static_cast<double>(pMarketDataField->BidVolume3)};
        data.Bids[3] = {pMarketDataField->BidPrice4, static_cast<double>(pMarketDataField->BidVolume4)};
        data.Bids[4] = {pMarketDataField->BidPrice5, static_cast<double>(pMarketDataField->BidVolume5)};
        data.Bids[5] = {pMarketDataField->BidPrice6, static_cast<double>(pMarketDataField->BidVolume6)};
        data.Bids[6] = {pMarketDataField->BidPrice7, static_cast<double>(pMarketDataField->BidVolume7)};
        data.Bids[7] = {pMarketDataField->BidPrice8, static_cast<double>(pMarketDataField->BidVolume8)};
        data.Bids[8] = {pMarketDataField->BidPrice9, static_cast<double>(pMarketDataField->BidVolume9)};
        data.Bids[9] = {pMarketDataField->BidPrice10, static_cast<double>(pMarketDataField->BidVolume10)};
        data.Asks[0] = {pMarketDataField->AskPrice1, static_cast<double>(pMarketDataField->AskVolume1)};
        data.Asks[1] = {pMarketDataField->AskPrice2, static_cast<double>(pMarketDataField->AskVolume2)};
        data.Asks[2] = {pMarketDataField->AskPrice3, static_cast<double>(pMarketDataField->AskVolume3)};
        data.Asks[3] = {pMarketDataField->AskPrice4, static_cast<double>(pMarketDataField->AskVolume4)};
        data.Asks[4] = {pMarketDataField->AskPrice5, static_cast<double>(pMarketDataField->AskVolume5)};
        data.Asks[5] = {pMarketDataField->AskPrice6, static_cast<double>(pMarketDataField->AskVolume6)};
        data.Asks[6] = {pMarketDataField->AskPrice7, static_cast<double>(pMarketDataField->AskVolume7)};
        data.Asks[7] = {pMarketDataField->AskPrice8, static_cast<double>(pMarketDataField->AskVolume8)};
        data.Asks[8] = {pMarketDataField->AskPrice9, static_cast<double>(pMarketDataField->AskVolume9)};
        data.Asks[9] = {pMarketDataField->AskPrice10, static_cast<double>(pMarketDataField->AskVolume10)};
        data.RecvMarketTime = recvMarketTime;
        if(!m_SSESnapShotQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "ToraL1MarketGateWay::OnRtnRapidMarketData Push msg to Queue failed");
        }
    }
    else
    {
        Message::TSZESnapShot data = {};
        if(!FormatToraL1Symbol(data.Header.Symbol, prefix, pMarketDataField->SecurityID))
        {
            return;
        }
        data.Header.ExchangeID = exchange;
        data.Header.QuoteUpdateTime = marketTime;
        data.LastPrice = pMarketDataField->LastPrice;
        data.TotalVolume = pMarketDataField->TotalVolumeTrade;
        data.TotalValue = pMarketDataField->TotalValueTrade;
        data.TradesNumber = pMarketDataField->NumTrades;
        data.OpenPrice = pMarketDataField->OpenPrice;
        data.ClosePrice = pMarketDataField->ClosePrice;
        data.PrevClose = pMarketDataField->PreClosePrice;
        data.HighPrice = pMarketDataField->HighestPrice;
        data.LowPrice = pMarketDataField->LowestPrice;
        data.UpperLimitPrice = pMarketDataField->UpperLimitPrice;
        data.LowerLimitPrice = pMarketDataField->LowerLimitPrice;
        data.Bids[0] = {pMarketDataField->BidPrice1, static_cast<double>(pMarketDataField->BidVolume1)};
        data.Bids[1] = {pMarketDataField->BidPrice2, static_cast<double>(pMarketDataField->BidVolume2)};
        data.Bids[2] = {pMarketDataField->BidPrice3, static_cast<double>(pMarketDataField->BidVolume3)};
        data.Bids[3] = {pMarketDataField->BidPrice4, static_cast<double>(pMarketDataField->BidVolume4)};
        data.Bids[4] = {pMarketDataField->BidPrice5, static_cast<double>(pMarketDataField->BidVolume5)};
        data.Bids[5] = {pMarketDataField->BidPrice6, static_cast<double>(pMarketDataField->BidVolume6)};
        data.Bids[6] = {pMarketDataField->BidPrice7, static_cast<double>(pMarketDataField->BidVolume7)};
        data.Bids[7] = {pMarketDataField->BidPrice8, static_cast<double>(pMarketDataField->BidVolume8)};
        data.Bids[8] = {pMarketDataField->BidPrice9, static_cast<double>(pMarketDataField->BidVolume9)};
        data.Bids[9] = {pMarketDataField->BidPrice10, static_cast<double>(pMarketDataField->BidVolume10)};
        data.Asks[0] = {pMarketDataField->AskPrice1, static_cast<double>(pMarketDataField->AskVolume1)};
        data.Asks[1] = {pMarketDataField->AskPrice2, static_cast<double>(pMarketDataField->AskVolume2)};
        data.Asks[2] = {pMarketDataField->AskPrice3, static_cast<double>(pMarketDataField->AskVolume3)};
        data.Asks[3] = {pMarketDataField->AskPrice4, static_cast<double>(pMarketDataField->AskVolume4)};
        data.Asks[4] = {pMarketDataField->AskPrice5, static_cast<double>(pMarketDataField->AskVolume5)};
        data.Asks[5] = {pMarketDataField->AskPrice6, static_cast<double>(pMarketDataField->AskVolume6)};
        data.Asks[6] = {pMarketDataField->AskPrice7, static_cast<double>(pMarketDataField->AskVolume7)};
        data.Asks[7] = {pMarketDataField->AskPrice8, static_cast<double>(pMarketDataField->AskVolume8)};
        data.Asks[8] = {pMarketDataField->AskPrice9, static_cast<double>(pMarketDataField->AskVolume9)};
        data.Asks[9] = {pMarketDataField->AskPrice10, static_cast<double>(pMarketDataField->AskVolume10)};
        data.RecvMarketTime = recvMarketTime;
        if(!m_SZESnapShotQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "ToraL1MarketGateWay::OnRtnRapidMarketData Push msg to Queue failed");
        }
    }
}

