#include "XTPMarketGateWay.h"
#include "XPluginEngine.hpp"

CreateObjectFunc(XTPMarketGateWay);


XTPMarketGateWay::XTPMarketGateWay() : MarketGateWay()
{
    m_pQuoteApi = NULL;
}

bool XTPMarketGateWay::LoadAPIConfig()
{
    std::string errorBuffer;
    if(ConfigUtil::LoadXTPMarketConfig(m_MarketCenterConfig.APIConfig.c_str(), m_XTPMarketConfig, errorBuffer))
    {
        FMTLOG(fmtlog::INF,
               "XTPMarketGateWay::LoadAPIConfig success, Config:{} TradeServerIP:{} TradeServerPort:{} ClientID:{} LocalIP:{}",
               m_MarketCenterConfig.APIConfig, m_XTPMarketConfig.TradeServerIP,
               m_XTPMarketConfig.TradeServerPort, m_XTPMarketConfig.ClientID,
               m_XTPMarketConfig.LocalIP);
        CreateSHMQueue();
    }
    else
    {
        FMTLOG(fmtlog::ERR,
               "XTPMarketGateWay::LoadAPIConfig failed, Config:{} Error:{}",
               m_MarketCenterConfig.APIConfig, errorBuffer);
        return false;
    }
    m_Mode = XTP_PROTOCOL_TCP;
    return true;
}

void XTPMarketGateWay::Run()
{
    std::string app_log_path;
    char* p = getenv("APP_LOG_PATH");
    if(p == NULL)
    {
        char buffer[256] = {0};
        getcwd(buffer, sizeof(buffer));
        app_log_path = buffer;
    }
    else
    {
        app_log_path = p;
    }

    if(m_XTPMarketConfig.ClientID < 1 || m_XTPMarketConfig.ClientID > 99)
    {
        FMTLOG(fmtlog::ERR, "XTPMarketGateWay::Run invalid ClientID:{}, expected 1-99",
               m_XTPMarketConfig.ClientID);
        return;
    }
    uint32_t client_id = m_XTPMarketConfig.ClientID;
    XTP_LOG_LEVEL log_level = XTP_LOG_LEVEL_DEBUG;
    // XTP_LOG_LEVEL log_level = XTP_LOG_LEVEL_INFO; // 发布版本使用

    // 创建行情API实例
    m_pQuoteApi = XTP::API::QuoteApi::CreateQuoteApi(client_id, app_log_path.c_str(), log_level);
    m_pQuoteApi->SetHeartBeatInterval(15);
    //设定UDP本地缓存buffer大小，单位为MB
	m_pQuoteApi->SetUDPBufferSize(512);
    //设定是否输出异步日志，刚实盘运行时，或者调试测试时，建议开启，实盘运行正常后，可以关闭
	m_pQuoteApi->SetUDPSeqLogOutPutFlag(true);
    // 注册事件类
    m_pQuoteApi->RegisterSpi(this);

    int ret = m_pQuoteApi->Login(
                                 m_XTPMarketConfig.TradeServerIP.c_str(),
                                 static_cast<int>(m_XTPMarketConfig.TradeServerPort),
                                 m_XTPMarketConfig.Account.c_str(),
                                 "", m_Mode, m_XTPMarketConfig.LocalIP.c_str());
	if(0 != ret)
	{
		// 登录失败，获取错误信息
		XTPRI* error_info = m_pQuoteApi->GetApiLastError();
        FMTLOG(fmtlog::ERR, "XTPMarketGateWay::Login failed Front:{}:{}, {}", m_XTPMarketConfig.TradeServerIP, m_XTPMarketConfig.TradeServerPort, error_info->error_msg);
	}
    else
    {   
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::Login success, Front:{}:{}", m_XTPMarketConfig.TradeServerIP, m_XTPMarketConfig.TradeServerPort);
        SubscribeMarketData(m_Mode);
    }
}

void XTPMarketGateWay::GetCommitID(std::string& CommitID, std::string& UtilsCommitID)
{
    CommitID = SO_COMMITID;
    UtilsCommitID = SO_UTILS_COMMITID;
}

void XTPMarketGateWay::GetAPIVersion(std::string& APIVersion)
{
    APIVersion = APIVERSION;
}

void XTPMarketGateWay::CreateSHMQueue()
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
    FMTLOG(fmtlog::INF, "XTPMarketGateWay::LoadTickerList SHTickerCount:{} SZTickerCount:{}", SHTickerCount, SZTickerCount);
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
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::SHMSPSCQueue Create successed, SSETickOrder:{}", SSETickOrder);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "XTPMarketGateWay::SHMSPSCQueue Create failed, SSETickOrder:{}", SSETickOrder);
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
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::SHMSPSCQueue Create successed, SSETickTrade:{}", SSETickTrade);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "XTPMarketGateWay::SHMSPSCQueue Create failed, SSETickTrade:{}", SSETickTrade);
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
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::SHMSPSCQueue Create successed, SSESnapShot:{}", SSESnapShot);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "XTPMarketGateWay::SHMSPSCQueue Create failed, SSESnapShot:{}", SSESnapShot);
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
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::SHMSPSCQueue Create successed, SZETickOrder:{}", SZETickOrder);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "XTPMarketGateWay::SHMSPSCQueue Create failed, SZETickOrder:{}", SZETickOrder);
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
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::SHMSPSCQueue Create successed, SZETickTrade:{}", SZETickTrade);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "XTPMarketGateWay::SHMSPSCQueue Create failed, SZETickTrade:{}", SZETickTrade);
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
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::SHMSPSCQueue Create successed, SZESnapShot:{}", SZESnapShot);
    } 
    else
    {
        FMTLOG(fmtlog::ERR, "XTPMarketGateWay::SHMSPSCQueue Create failed, SZESnapShot:{}", SZESnapShot);
    }
}

void XTPMarketGateWay::SubscribeMarketData(XTP_PROTOCOL_TYPE mode)
{
    if(XTP_PROTOCOL_TCP == mode)
    {
        std::vector<std::string> SHTickers, SZTickers, BJTickers;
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
        }
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::SubscribeMarketData SH:{} SZ:{} BJ:{}", SHTickers.size(), SZTickers.size(), BJTickers.size()); 
        if(SHTickers.size() > 0)
        {
            char** SHTickerArray = new char*[SHTickers.size()];
            for(int i = 0; i < SHTickers.size(); i++)
            {
                SHTickerArray[i] = new char[8];
                memcpy(SHTickerArray[i], SHTickers.at(i).c_str() + 2, 6);
            }
            int ret = m_pQuoteApi->SubscribeMarketData(SHTickerArray, SHTickers.size(), XTP_EXCHANGE_SH);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeMarketData SH, ret:{}", ret);
            }
            ret = m_pQuoteApi->SubscribeOrderBook(SHTickerArray, SHTickers.size(), XTP_EXCHANGE_SH);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeOrderBook SH, ret:{}", ret);
            }
            ret = m_pQuoteApi->SubscribeTickByTick(SHTickerArray, SHTickers.size(), XTP_EXCHANGE_SH);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeTickByTick SH, ret:{}", ret);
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
            int ret = m_pQuoteApi->SubscribeMarketData(SZTickerArray, SZTickers.size(), XTP_EXCHANGE_SZ);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeMarketData SZ, ret:{}", ret);
            }
            ret = m_pQuoteApi->SubscribeOrderBook(SZTickerArray, SZTickers.size(), XTP_EXCHANGE_SZ);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeOrderBook SZ, ret:{}", ret);
            }
            ret = m_pQuoteApi->SubscribeTickByTick(SZTickerArray, SZTickers.size(), XTP_EXCHANGE_SZ);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeTickByTick SZ, ret:{}", ret);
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
            int ret = m_pQuoteApi->SubscribeMarketData(BJTickerArray, BJTickers.size(), XTP_EXCHANGE_NQ);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeMarketData BJ, ret:{}", ret);
            }
            ret = m_pQuoteApi->SubscribeOrderBook(BJTickerArray, BJTickers.size(), XTP_EXCHANGE_NQ);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeOrderBook BJ, ret:{}", ret);
            }
            ret = m_pQuoteApi->SubscribeTickByTick(BJTickerArray, BJTickers.size(), XTP_EXCHANGE_NQ);
            if (ret != 0)
            {
                FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeTickByTick BJ, ret:{}", ret);
            }
            for(int i = 0; i < BJTickers.size(); i++)
            {
                delete BJTickerArray[i];
                BJTickerArray[i] = NULL;
            }
            delete BJTickerArray;
            BJTickerArray = NULL;  
        }
    }
    else if(XTP_PROTOCOL_UDP == mode)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::SubscribeMarketData AllMarketData, AllOrderBook, AllTickByTick");
        // 沪深全市场
        int ret = m_pQuoteApi->SubscribeAllMarketData(XTP_EXCHANGE_UNKNOWN); 
        if (ret != 0)
        {
            FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeAllMarketData, ret:{}", ret);
        }
        ret = m_pQuoteApi->SubscribeAllOrderBook(XTP_EXCHANGE_UNKNOWN);
        if (ret != 0)
        {
            FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeAllOrderBook, ret:{}", ret);
        }
        ret = m_pQuoteApi->SubscribeAllTickByTick(XTP_EXCHANGE_UNKNOWN);
        if (ret != 0)
        {
            FMTLOG(fmtlog::WRN, "XTPMarketGateWay::SubscribeAllTickByTick, ret:{}", ret);
        }
    }
}

void XTPMarketGateWay::OnDisconnected(int reason)
{
    FMTLOG(fmtlog::ERR, "XTPMarketGateWay::OnDisconnected reason:{}", reason);
    int ret = 1;
    while(ret != 0)
    {
        ret = m_pQuoteApi->Login(
                                 m_XTPMarketConfig.TradeServerIP.c_str(),
                                 static_cast<int>(m_XTPMarketConfig.TradeServerPort),
                                 m_XTPMarketConfig.Account.c_str(),
                                 "", m_Mode, m_XTPMarketConfig.LocalIP.c_str());
        if(0 != ret)
        {
            // 登录失败，获取错误信息
            XTPRI* error_info = m_pQuoteApi->GetApiLastError();
            FMTLOG(fmtlog::ERR, "XTPMarketGateWay::OnDisconnected Login failed, Front:{}:{} {}", 
                    m_XTPMarketConfig.TradeServerIP, m_XTPMarketConfig.TradeServerPort, error_info->error_msg);
            sleep(10);
        }
    }
    if(XTP_PROTOCOL_TCP == m_Mode)
    {
        SubscribeMarketData(m_Mode);
    }
}

void XTPMarketGateWay::OnError(XTPRI *error_info)
{
    FMTLOG(fmtlog::ERR, "XTPMarketGateWay::OnError ErrorID:{} ErrorMsg:{}", error_info->error_id, error_info->error_msg);
}

void XTPMarketGateWay::OnSubMarketData(XTPST *ticker, XTPRI *error_info, bool is_last)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnSubMarketData, ExchangeID:{} Ticker:{} is_last:{}", 
                ticker->exchange_id, ticker->ticker, is_last);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnSubMarketData, ExchangeID:{} Ticker:{} is_last:{} ErrorID:{} ErrorMsg:{}", 
                ticker->exchange_id, ticker->ticker, is_last, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnUnSubMarketData(XTPST *ticker, XTPRI *error_info, bool is_last)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnUnSubMarketData, ExchangeID:{} Ticker:{} is_last:{}", 
                ticker->exchange_id, ticker->ticker, is_last);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnUnSubMarketData, ExchangeID:{} Ticker:{} is_last:{} ErrorID:{} ErrorMsg:{}", 
                ticker->exchange_id, ticker->ticker, is_last, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnSubOrderBook(XTPST *ticker, XTPRI *error_info, bool is_last)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnSubOrderBook, ExchangeID:{} Ticker:{} is_last:{}", 
                ticker->exchange_id, ticker->ticker, is_last);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnSubOrderBook, ExchangeID:{} Ticker:{} is_last:{} ErrorID:{} ErrorMsg:{}", 
                ticker->exchange_id, ticker->ticker, is_last, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnUnSubOrderBook(XTPST *ticker, XTPRI *error_info, bool is_last)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnUnSubOrderBook, ExchangeID:{} Ticker:{} is_last:{}", 
                ticker->exchange_id, ticker->ticker, is_last);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnUnSubOrderBook, ExchangeID:{} Ticker:{} is_last:{} ErrorID:{} ErrorMsg:{}", 
                ticker->exchange_id, ticker->ticker, is_last, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnSubTickByTick(XTPST *ticker, XTPRI *error_info, bool is_last)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnSubTickByTick, ExchangeID:{} Ticker:{} is_last:{}", 
                ticker->exchange_id, ticker->ticker, is_last);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnSubTickByTick, ExchangeID:{} Ticker:{} is_last:{} ErrorID:{} ErrorMsg:{}", 
                ticker->exchange_id, ticker->ticker, is_last, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnUnSubTickByTick(XTPST *ticker, XTPRI *error_info, bool is_last)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnUnSubTickByTick, ExchangeID:{} Ticker:{} is_last:{}", 
                ticker->exchange_id, ticker->ticker, is_last);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnUnSubTickByTick, ExchangeID:{} Ticker:{} is_last:{} ErrorID:{} ErrorMsg:{}", 
                ticker->exchange_id, ticker->ticker, is_last, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnSubscribeAllMarketData(XTP_EXCHANGE_TYPE exchange_id, XTPRI *error_info)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnSubscribeAllMarketData, exchange_id:{}", exchange_id);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnSubscribeAllMarketData, exchange_id:{} ErrorID:{} ErrorMsg:{}", 
                exchange_id, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnUnSubscribeAllMarketData(XTP_EXCHANGE_TYPE exchange_id, XTPRI *error_info)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnUnSubscribeAllMarketData, exchange_id:{}", exchange_id);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnUnSubscribeAllMarketData, exchange_id:{} ErrorID:{} ErrorMsg:{}", 
                exchange_id, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnSubscribeAllOrderBook(XTP_EXCHANGE_TYPE exchange_id, XTPRI *error_info)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnSubscribeAllOrderBook, exchange_id:{}", exchange_id);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnSubscribeAllOrderBook, exchange_id:{} ErrorID:{} ErrorMsg:{}", 
                exchange_id, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnUnSubscribeAllOrderBook(XTP_EXCHANGE_TYPE exchange_id, XTPRI *error_info)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnUnSubscribeAllOrderBook, exchange_id:{}", exchange_id);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnUnSubscribeAllOrderBook, exchange_id:{} ErrorID:{} ErrorMsg:{}", 
                exchange_id, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnSubscribeAllTickByTick(XTP_EXCHANGE_TYPE exchange_id, XTPRI *error_info)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnSubscribeAllTickByTick, exchange_id:{}", exchange_id);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnSubscribeAllTickByTick, exchange_id:{} ErrorID:{} ErrorMsg:{}", 
                exchange_id, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnUnSubscribeAllTickByTick(XTP_EXCHANGE_TYPE exchange_id, XTPRI *error_info)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnUnSubscribeAllTickByTick, exchange_id:{}", exchange_id);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnUnSubscribeAllTickByTick, exchange_id:{} ErrorID:{} ErrorMsg:{}", 
                exchange_id, error_info->error_id, error_info->error_msg);
    }
}

static const char* XTPExchangePrefix(int exchangeID)
{
    if(exchangeID == XTP_EXCHANGE_SH) return "SH";
    if(exchangeID == XTP_EXCHANGE_SZ) return "SZ";
    return nullptr;
}

template<size_t N>
static bool FormatXTPSymbol(
    char (&symbol)[N], int exchangeID, const char* ticker, size_t tickerLength)
{
    const char* prefix = XTPExchangePrefix(exchangeID);
    if(prefix == nullptr || ticker == nullptr || tickerLength > 6)
    {
        return false;
    }
    const int length = std::snprintf(
        symbol, N, "%s%.*s", prefix, static_cast<int>(tickerLength), ticker);
    return length >= 0 && static_cast<size_t>(length) < N;
}

void XTPMarketGateWay::OnDepthMarketData(
    XTPMD *market_data, int64_t bid1_qty[], int32_t bid1_count,
    int32_t max_bid1_count, int64_t ask1_qty[], int32_t ask1_count,
    int32_t max_ask1_count)
{
    if(XTPExchangePrefix(market_data->exchange_id) == nullptr)
    {
        return;
    }

    const size_t tickerLength = strnlen(market_data->ticker, 6);
    const uint64_t recvMarketTime = TimeUtil::GetTimeNs();
    if(market_data->exchange_id == XTP_EXCHANGE_SH)
    {
        Message::TSSESnapShot data;
        memset(&data, 0, sizeof(data));
        if(!FormatXTPSymbol(data.Symbol, market_data->exchange_id, market_data->ticker, tickerLength))
        {
            return;
        }
        
        data.Header.ExchangeID = Message::EExchange::SSE;
        data.Header.SendTime = market_data->data_time;
        data.QuoteUpdateTime = market_data->data_time;
        data.PrevClose = market_data->pre_close_price;
        data.OpenPrice = market_data->open_price;
        data.HighPrice = market_data->high_price;
        data.LowPrice = market_data->low_price;
        data.LastPrice = market_data->last_price;
        data.ClosePrice = market_data->close_price;
        data.TradesNumber = market_data->trades_count;
        data.TotalVolume = market_data->qty;
        data.TotalValue = market_data->turnover;
        data.BidDepth = 10;
        data.AskDepth = 10;
        for(size_t i = 0; i < 10; ++i)
        {
            data.Bids[i] = {market_data->bid[i], static_cast<double>(market_data->bid_qty[i])};
            data.Asks[i] = {market_data->ask[i], static_cast<double>(market_data->ask_qty[i])};
        }
        data.RecvMarketTime = recvMarketTime;
        // 写入共享内存队列
        if(!m_SSESnapShotQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "XTPMarketGateWay::ParseMarketData Push msg to Queue failed");
            log_sse_snapshot(data, fmtlog::ERR);
        }
        else
        {
            log_sse_snapshot(data);
        }
    }
    else if(XTP_EXCHANGE_SZ)
    {
        Message::TSZESnapShot data;
        memset(&data, 0, sizeof(data));
        if(!FormatXTPSymbol(data.Header.Symbol, market_data->exchange_id, market_data->ticker, tickerLength))
        {
            return;
        }
        data.Header.ExchangeID = Message::EExchange::SZE;
        data.Header.QuoteUpdateTime = market_data->data_time;
        data.TradesNumber = market_data->trades_count;
        data.TotalVolume = market_data->qty;
        data.TotalValue = market_data->turnover;
        data.PrevClose = market_data->pre_close_price;
        data.OpenPrice = market_data->open_price;
        data.HighPrice = market_data->high_price;
        data.LowPrice = market_data->low_price;
        data.LastPrice = market_data->last_price;
        data.ClosePrice = market_data->close_price;
        data.UpperLimitPrice = market_data->upper_limit_price;
        data.LowerLimitPrice = market_data->lower_limit_price;
        for(size_t i = 0; i < 10; ++i)
        {
            data.Bids[i] = {market_data->bid[i], static_cast<double>(market_data->bid_qty[i])};
            data.Asks[i] = {market_data->ask[i], static_cast<double>(market_data->ask_qty[i])};
        }
        data.RecvMarketTime = recvMarketTime;
        // 写入共享内存队列
        if(!m_SZESnapShotQueue->Push(data))
        {
            FMTLOG(fmtlog::ERR, "XTPMarketGateWay::ParseMarketData Push msg to Queue failed");
            log_sze_snapshot(data, fmtlog::ERR);
        }
        else
        {
            log_sze_snapshot(data);
        }
    }
}

void XTPMarketGateWay::OnOrderBook(XTPOB *order_book)
{
    FMTLOG(fmtlog::DBG, "XTPMarketGateWay::OnOrderBook ExchangeID:{} Ticker:{}",
           order_book->exchange_id, order_book->ticker);
}

void XTPMarketGateWay::OnTickByTick(XTPTBT *tbt_data)
{
    if(XTPExchangePrefix(tbt_data->exchange_id) == nullptr)
    {
        return;
    }
    const size_t tickerLength = strnlen(tbt_data->ticker, 6);
    const uint64_t recvMarketTime = TimeUtil::GetTimeNs();
    if(XTP_TBT_ENTRUST == tbt_data->type)
    {
        if(tbt_data->exchange_id == XTP_EXCHANGE_SH)
        {
            Message::TSSETickOrder data;
            memset(&data, 0, sizeof(data));
            if(!FormatXTPSymbol(data.Symbol, tbt_data->exchange_id, tbt_data->ticker, tickerLength))
            {
                return;
            }
            data.Header.ExchangeID = Message::EExchange::SSE;
            data.OrderIndex = static_cast<uint32_t>(tbt_data->entrust.seq);
            data.ChannelID = tbt_data->entrust.channel_no;
            data.OrderType = tbt_data->entrust.ord_type;
            data.OrderNo = tbt_data->entrust.order_no;
            data.OrderPrice = tbt_data->entrust.price;
            data.Balance = tbt_data->entrust.qty;
            data.OrderBSFlag = tbt_data->entrust.side;
            data.RecvMarketTime = recvMarketTime;
            // 写入共享内存队列
            if(!m_SSETickOrderQueue->Push(data))
            {
                FMTLOG(fmtlog::ERR, "XTPMarketGateWay::ParseMarketData Push msg to Queue failed");
                log_sse_tickorder(data, fmtlog::ERR);
            }
            else
            {
                log_sse_tickorder(data);
            }
        }
        else if(tbt_data->exchange_id == XTP_EXCHANGE_SZ)
        {
            Message::TSZETickOrder data;
            memset(&data, 0, sizeof(data));
            if(!FormatXTPSymbol(data.Header.Symbol, tbt_data->exchange_id, tbt_data->ticker, tickerLength))
            {
                return;
            }
            data.Header.ExchangeID = Message::EExchange::SZE;
            data.Header.ChannelNo = tbt_data->entrust.channel_no;
            data.Header.SequenceNum = tbt_data->entrust.seq;
            data.Price = tbt_data->entrust.price;
            data.Volume = tbt_data->entrust.qty;
            data.Side = tbt_data->entrust.side;
            data.OrderType = tbt_data->entrust.ord_type;
            data.RecvMarketTime = recvMarketTime;
            // 写入共享内存队列
            if(!m_SZETickOrderQueue->Push(data))
            {
                FMTLOG(fmtlog::ERR, "XTPMarketGateWay::ParseMarketData Push msg to Queue failed");
                log_sze_tickorder(data, fmtlog::ERR);
            }
            else
            {
                log_sze_tickorder(data);
            }
        }
    }
    else if(XTP_TBT_TRADE == tbt_data->type)
    {
        if(tbt_data->exchange_id == XTP_EXCHANGE_SH)
        {
            Message::TSSETickTrade data;
            memset(&data, 0, sizeof(data));
            if(!FormatXTPSymbol(data.Symbol, tbt_data->exchange_id, tbt_data->ticker, tickerLength))
            {
                return;
            }
            data.Header.ExchangeID = Message::EExchange::SSE;
            data.TradeIndex = static_cast<uint32_t>(tbt_data->trade.seq);
            data.ChannelID = tbt_data->trade.channel_no;
            data.TradePrice = tbt_data->trade.price;
            data.TradeVolume = tbt_data->trade.qty;
            data.TradeBuyNo = tbt_data->trade.bid_no;
            data.TradeSellNo = tbt_data->trade.ask_no;
            data.RecvMarketTime = recvMarketTime;
            // 写入共享内存队列
            if(!m_SSETickTradeQueue->Push(data))
            {
                FMTLOG(fmtlog::ERR, "XTPMarketGateWay::ParseMarketData Push msg to Queue failed");
                log_sse_ticktrade(data, fmtlog::ERR);
            }
            else
            {
                log_sse_ticktrade(data);
            }
        }
        else
        {
            Message::TSZETickTrade data;
            memset(&data, 0, sizeof(data));
            if(!FormatXTPSymbol(data.Header.Symbol, tbt_data->exchange_id, tbt_data->ticker, tickerLength))
            {
                return;
            }
            data.Header.ExchangeID = Message::EExchange::SZE;
            data.Header.ChannelNo = tbt_data->trade.channel_no;
            data.Header.SequenceNum = tbt_data->trade.seq;
            data.TradeBuyNo = tbt_data->trade.bid_no;
            data.TradeSellNo = tbt_data->trade.ask_no;
            data.TradePrice = tbt_data->trade.price;
            data.TradeVolume = tbt_data->trade.qty;
            data.RecvMarketTime = recvMarketTime;

            // 写入共享内存队列
            if(!m_SZETickTradeQueue->Push(data))
            {
                FMTLOG(fmtlog::ERR, "XTPMarketGateWay::ParseMarketData Push msg to Queue failed");
                log_sze_ticktrade(data, fmtlog::ERR);
            }
            else
            {
                log_sze_ticktrade(data);
            }
        }
    }
    else
    {
        return;
    }
}

void XTPMarketGateWay::OnQueryAllTickers(XTPQSI* ticker_info, XTPRI *error_info, bool is_last)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnQueryAllTickers, ExchangeID:{} Ticker:{} is_last:{}", 
                ticker_info->exchange_id, ticker_info->ticker, is_last);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnQueryAllTickers, ExchangeID:{} Ticker:{} is_last:{}, ErrorID:{} ErrorMsg:{}", 
                ticker_info->exchange_id, ticker_info->ticker, is_last, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnQueryTickersPriceInfo(XTPTPI* ticker_info, XTPRI *error_info, bool is_last)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnQueryTickersPriceInfo, ExchangeID:{} Ticker:{} is_last:{}", 
                ticker_info->exchange_id, ticker_info->ticker, is_last);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnQueryTickersPriceInfo, ExchangeID:{} Ticker:{} is_last:{} ErrorID:{} ErrorMsg:{}", 
                ticker_info->exchange_id, ticker_info->ticker, is_last, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnQueryAllTickersFullInfo(XTPQFI* ticker_info, XTPRI *error_info, bool is_last)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnQueryAllTickersFullInfo, ExchangeID:{} Ticker:{} is_last:{}", 
                ticker_info->exchange_id, ticker_info->ticker, is_last);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnQueryAllTickersFullInfo, ExchangeID:{} Ticker:{} is_last:{} ErrorID:{} ErrorMsg:{}", 
                ticker_info->exchange_id, ticker_info->ticker, is_last, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnQueryAllNQTickersFullInfo(XTPNQFI* ticker_info, XTPRI *error_info, bool is_last)
{
    if(error_info->error_id == 0)
    {
        FMTLOG(fmtlog::INF, "XTPMarketGateWay::OnQueryAllNQTickersFullInfo, ExchangeID:{} Ticker:{} is_last:{}", 
                ticker_info->exchange_id, ticker_info->ticker, is_last);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "XTPMarketGateWay::OnQueryAllNQTickersFullInfo, ExchangeID:{} Ticker:{} is_last:{} ErrorID:{} ErrorMsg:{}", 
                ticker_info->exchange_id, ticker_info->ticker, is_last, error_info->error_id, error_info->error_msg);
    }
}

void XTPMarketGateWay::OnRebuildQuoteServerDisconnected(int reason)
{

}

void XTPMarketGateWay::OnRequestRebuildQuote(XTPQuoteRebuildResultRsp* rebuild_result)
{

}

void XTPMarketGateWay::OnRebuildTickByTick(XTPTBT *tbt_data)
{

}

void XTPMarketGateWay::OnRebuildMarketData(XTPMD *md_data)
{

}
